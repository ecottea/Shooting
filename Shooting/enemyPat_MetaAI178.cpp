#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  万華鏡符「六花廻映 -Kaleidoscope-」
//  ファイル: EnemyPat_Kaleidoscope_MetaAI.cpp (新規1ファイル)
//  使い方: enemyPat_sampleForAI.cpp と同じプロジェクトに追加し、
//          既存の EnemyPat_SampleForAI() の代わりに EnemyPat_Kaleidoscope_MetaAI() を呼ぶこと。
//
//  前提 (メインルーチン側の仕様):
//   - count, pEnemyShotSet->count, pEnemyShot->count のインクリメントは
//     メインルーチンが自動で行う。ここではインクリメントしない。
//   - 画面外の弾の消去もメインルーチンが行う (sEnemyShot::margin 参照)。
//   - GetRand(x) は 0 以上 x 以下の x+1 種類の整数を返す。
//     例: GetRand(5) -> 0,1,2,3,4,5 の6通り。GetRand(360) -> 0..360 の361通り。
//   - ゲーム画面は 480x480。enemy / player / enemyShotSetHead /
//     sound_* / img_* / DX_PI / GetRand() はプロジェクト側で定義済みとする。
//
//  設計の要点 (専用の鏡オブジェクトなしで万華鏡を表現):
//   - 中心はこの ShotSet の発生位置 (pEnemyShotSet->x, y) に固定。
//     全ての弾は中心からの極座標 (角度, 半径) で管理し、
//     毎フレーム「角度 = 初期角度 + 全体回転」で位置を再計算する。
//     これで鏡の仕切りも模様も剛体として一緒に回る。
//   - 仕切り (鏡) = 白の小玉の点線。60度間隔で6本、中心から外へ伸びる。
//   - タネ = 1区画(0〜60度)の中だけで定義した模様を、残り5区画に
//     「回転コピー + 偶数区画はそのまま / 奇数区画は鏡像反転」で複製する。
//     本物の万華鏡と同じく、奇数区画で左右が反転するのがポイント。
//   - 内部的にはタネは1種類の動きしかないが、見た目は6倍の対称模様になる。
// ============================================================

// ---- 素材の選定理由 ----
//  弾の種類一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、
//                鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
//  弾の色一覧:   0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
//  選んだものだけを使う:
//   - 小玉・白(6)   : 鏡の仕切り。細くて地味なので模様を邪魔せず、点線にすると鏡の継ぎ目に見える。
//   - 中玉・色付き   : タネの核。万華鏡のビーズの中心。視認性が高く模様の芯になる。
//   - 菱形弾・色付き : タネの衛星。ガラスの破片のように見え、鏡像反転が分かりやすい。
//  使わなかったもの:
//   - 大玉: 太すぎて対称模様が潰れる / 当たり判定が厳しくなる。
//   - 銃弾・鱗弾・中楕円弾: 方向性が強すぎて鏡像の対称性が読みにくい。
//   - 短レーザー(64x4): 長すぎて回転時に他の区画と交差し、万華鏡の繊細さが崩れる。
//   - 黒(7): 背景に沈んで仕切りが見えなくなるため不使用。

static const double KALEIDO_ROT_SPEED = 0.0075; // 1フレームあたりの全体回転 [rad] 約0.43度
static const double KALEIDO_PI_60 = DX_PI / 3.0; // 60度

// 弾1発を追加するヘルパー
// angle0: 中心から見た初期角度 (鏡像反転込みで計算済みのもの)
// radius0: 初期半径
// radialSpeed: 半径の伸びる速さ (dot/frame)
// type: param_i[0] に保存する種別 0=仕切り, 1=タネの核, 2=タネの衛星
// imgKind: img_enemyShot*[*] のハンドル (色込み)
static void AddKaleidoShot(sEnemyShotSet* pSet, double angle0, double radius0, double radialSpeed, int type, int imgKind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->param_d[0] = angle0;
    pShot->param_d[1] = radius0;
    pShot->param_d[2] = radialSpeed;
    pShot->param_i[0] = type;
    pShot->kind = imgKind;
    pShot->speed = 0.0; // 位置は極座標で直接計算するので直進速度は使わない
    pShot->muki = angle0;
    // 初期位置 (count==0 の回転で計算。次フレーム以降は下の更新ループで再計算される)
    double rot0 = pSet->muki + pSet->count * KALEIDO_ROT_SPEED;
    pShot->x = pSet->x + radius0 * cos(angle0 + rot0);
    pShot->y = pSet->y + radius0 * sin(angle0 + rot0);

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// 万華鏡本体の ShotSet パターン関数
static void ShotKaleido(sEnemyShotSet* pEnemyShotSet)
{
    // --- 生成直後の1回だけ: 予告音 ---
    if (pEnemyShotSet->count == 0) {
        // 使える効果音: sound_enemyShot_light / medium / heavy / extreme / sound_enemyCharge
        // ここは万華鏡の切り替え合図なので Charge を使う。
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    const double rot = pEnemyShotSet->muki + pEnemyShotSet->count * KALEIDO_ROT_SPEED;

    // パレットを ShotSet の kind で切り替える (EnemyPat_Kaleidoscope_MetaAI が shot_count を渡す)
    // 0:赤+橙 / 1:シアン+青 / 2:マゼンタ+黄
    int palette = pEnemyShotSet->kind % 3;
    int coreColor = 0;
    int satColor = 8;
    if (palette == 1) { coreColor = 3; satColor = 4; }
    else if (palette == 2) { coreColor = 5; satColor = 1; }

    const int count = pEnemyShotSet->count;

    // --- A. 鏡の仕切り (白い小玉の点線) ---
    // 4フレームに1回、6方向に1個ずつ出す。中心から外へ伸びる点線になる。
    // 144フレームで止めると、仕切りは半径 16 + 1.25 * (弾の年齢) で外へ消えていく。
    if (count % 4 == 0 && count < 144) {
        for (int k = 0; k < 6; k++) {
            double angle0 = k * KALEIDO_PI_60; // 0,60,120,180,240,300度
            AddKaleidoShot(pEnemyShotSet, angle0, 16.0, 1.25, 0,
                img_enemyShotSmallBall[6]); // 白の小玉
        }
    }

    // --- B. タネの模様 (中玉の核 + 菱形弾の衛星) ---
    // 12フレームに1回、1区画分のタネを定義して6区画に鏡像コピーする。
    if (count % 12 == 0 && count < 144) {
        // 区画内でのタネの位置を少しずつずらして模様を変化させる
        // 0, 5, 10, 15度と振る (12フレーム毎の4周期)
        int step = (count / 12) % 4;
        double seedAngle = DX_PI / 12.0 + step * (DX_PI / 36.0); // 15度 + step*5度

        for (int k = 0; k < 6; k++) {
            // 鏡像コピー: 偶数区画はそのまま、奇数区画は区画内で反転 (60度 - seedAngle)
            double mirrored = (k % 2 == 0) ? seedAngle : (KALEIDO_PI_60 - seedAngle);
            double angle0 = k * KALEIDO_PI_60 + mirrored;

            // 核: 中玉
            AddKaleidoShot(pEnemyShotSet, angle0, 24.0, 1.55, 1,
                img_enemyShotMediumBall[coreColor]);

            // 衛星: 菱形弾を核の前後に2個。奇数区画では前後も反転させる。
            double off = 0.12; // 約6.9度
            if (k % 2 == 1) off = -off;
            AddKaleidoShot(pEnemyShotSet, angle0 + off, 24.0, 1.55, 2,
                img_enemyShotDiamond[satColor]);
            AddKaleidoShot(pEnemyShotSet, angle0 - off, 24.0, 1.55, 2,
                img_enemyShotDiamond[satColor]);
        }

        // タネが出るタイミングだけ軽い発射音 (連打にならないよう毎回止めてから鳴らす)
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
    }

    // --- C. 全弾の位置更新 (極座標で剛体回転) ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double angle0 = pShot->param_d[0];
        double radius = pShot->param_d[1] + pShot->param_d[2] * (double)pShot->count;
        double angle = angle0 + rot;

        // タネだけ少し呼吸させる (模様が拡縮して見える)。仕切りは揺らさない。
        if (pShot->param_i[0] != 0) {
            angle += sin(pShot->count * 0.05) * 0.06;
        }

        pShot->x = pEnemyShotSet->x + radius * cos(angle);
        pShot->y = pEnemyShotSet->y + radius * sin(angle);
        pShot->muki = angle; // 菱形弾の向きを進行方向に合わせる

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Kaleidoscope_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 140.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // サンプルと同じ往復移動。万華鏡の中心は ShotSet 生成時の位置に固定されるため、
        // 敵が動いても既に出た万華鏡は置いていかれる (本物の万華鏡を置いたイメージ)。
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 200フレームに1回、新しい万華鏡を1つ出す
    // 144フレームで生成が止まるので、次の万華鏡まで56フレームの「模様が消える間」ができる。
    // これが本物の万華鏡を「カラン」と回した時の切り替えの間になる。
    if (count % 158 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKaleido;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // 万華鏡の初期回転角。GetRand(360) は 0..360 の361通りを返す点に注意。
        // 0..360度を 0..2π に変換する。
        pEnemyShotSet->muki = (double)GetRand(360) / 180.0 * DX_PI;

        // kind はパレット切り替えに使う (ShotKaleido 内で %3 する)
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}