// ============================================================
//  弾幕パターン「ナックル・フラッター」 (Knuckle Flutter)
// ------------------------------------------------------------
//  ナックルボール(回転しない/遅い/捕手の前で不規則に暴れる)を
//  モチーフにした弾幕。専用素材は使わず、既存の弾と音の
//  組み合わせのみで表現する。ゲーム画面は 480x480 / 60fps 前提。
//
//  【構成】2種の弾セットを混在させる
//   (1) ナックル弾(主役)
//       ・遅い自機狙い弾(初速0.90〜1.20)。加速せず最後まで漂うように飛ぶ
//       ・揺れ周期ごと(自機が遠い:36F / 近い:24F)に進行方向が暴れる(15〜35度)
//         - 方向転換は6フレームかけて滑らかに補間(空気に流されるイメージ)
//         - 前回と同じ符号が2連続したら反対側へ倒す(一方向ドリフトの抑制)
//         - 自機に近いほど揺れ周期が短くなる(捕手の前で急に暴れるイメージ)
//         - 真下から60度以上反れる向きは選ばない(弾が画面上部に留まるのを防止)
//       ・揺れの12フレーム前から弾が「中玉(シアン)→小玉(白)」に差し替わり
//         チラつく = 縫い目の瞬き = 揺れの予告(読めるランダム性)
//   (2) ストレート弾(対比)
//       ・速い自機狙い3-way(初速4.00〜4.50)。直進のみ
//       ・「速くて真っ直ぐ」と「遅くて揺れる」の対比でナックルの不気味さを際立たせる
//
//  【素材選定】 enemyPat_sampleForAI.cpp の素材一覧から抜粋して使用
//   弾: 中玉(7.0x7.0)シアン = ナックル本体(遅い弾を追視しやすい大きさ)
//       小玉(2.5x2.5)白     = 揺れの前兆(サイズと色の変化でチラつきを強調)
//       銃弾(5.0x2.0)橙     = ストレート(進行方向に細長い形が速度感を出す)
//   音: sound_enemyCharge      = ナックル投げの予告音
//       sound_enemyShot_medium = ナックル発射音
//       sound_enemyShot_light  = ストレート発射音
//
//  【仕様上の注意】
//   ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//     画面外の弾の削除はメインルーチン側で行われるため、ここでは行わない
//     (揺れの管理は弾ごとに param_i / param_d を自前カウンタとして使用)
//   ・乱数は GetRand のみを使用(リプレイのseed保存で再現可能)
//   ・GetRand(x) は 0〜x の x+1 種類を返す。各呼び出し箇所に実際の範囲をコメントした
//
//  【難易度を変えるなら】先頭の定数を調整する
//   Easy   : KnuckleVolleyCount=1 / KnuckleDegMax=15 / KnuckleCycleFar=48
//   Normal : KnuckleVolleyCount=2 / KnuckleDegMax=25 / KnuckleCycleFar=36
//   この実装: KnuckleVolleyCount=3 / KnuckleDegMax=35 / KnuckleCycleFar=36(近距離24)
//
//  【使用方法】 敵パターンの関数ポインタに EnemyPat_KnuckleBall_Zai を登録して呼び出す
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============ 調整用定数(難易度はここでまとめて調整する) ============
static const int    KnuckleVolleyCount = 3;     // 1ボレーのナックル弾数
static const int    KnuckleVolleySpanDeg = 8;     // ボレー内の弾の開き角(度)
static const int    KnuckleDegMin = 15;    // 1回の暴れ角 下限(度)
static const int    KnuckleDegMax = 35;    // 1回の暴れ角 上限(度)
static const int    KnuckleCycleFar = 36;    // 揺れ周期: 自機から遠いとき(フレーム)
static const int    KnuckleCycleNear = 24;    // 揺れ周期: 自機に近いとき(フレーム)
static const double KnuckleNearDist = 160.0; // 揺れ周期が短くなる自機との距離(px)
static const int    KnuckleTelegraph = 12;    // 揺れの何フレーム前から前兆表示するか
static const int    KnuckleTurnFrames = 6;     // 方向転換の補間にかけるフレーム数
static const int    KnuckleChargeFrames = 12;    // 予告音からボレー発射までのフレーム数
static const int    KnuckleDriftLimitDeg = 60;    // 真下方向から許容する最大偏向角(度)
static const int    StraightWayCount = 3;     // ストレートのway数
static const int    StraightSpanDeg = 12;    // ストレートのway間隔(度)

// ------------------------------------------------------------
//  補助: 弾セットを生成して敵弾セットリストに登録する
// ------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc patternFunc,
    double x, double y, double muki, int kind)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// ------------------------------------------------------------
//  補助: 弾を生成してセットの弾リストに登録する
//  (位置・向き・速度・種類などは呼び出し側で設定すること)
// ------------------------------------------------------------
static sEnemyShot* AddShot(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// ------------------------------------------------------------
//  ナックル弾(主役)
//  set->count 0  : 予告音(sound_enemyCharge)
//  set->count 12 : ナックル弾 KnuckleVolleyCount 発を発射
//  以後(弾ごと)  : 前兆つきのランダム揺れで自機へ向かって漂う
// ------------------------------------------------------------
static void ShotKnuckle(sEnemyShotSet* pEnemyShotSet)
{
    // ボレー発射
    if (pEnemyShotSet->count == KnuckleChargeFrames) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 予告中に自機が動いても狙えるよう、発射の瞬間に自機位置を取り直す
        double aim = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        for (int i = 0; i < KnuckleVolleyCount; i++) {
            sEnemyShot* pEnemyShot = AddShot(pEnemyShotSet);
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // 中央の弾を自機狙いにし、左右へ KnuckleVolleySpanDeg 度ずつ開く
            pEnemyShot->muki = aim
                + (i - (KnuckleVolleyCount - 1) / 2.0) * KnuckleVolleySpanDeg * DX_PI / 180.0;
            // GetRand(30) は 0〜30 の 31種 → 初速 0.90〜1.20 (通常弾の半分以下の低速)
            pEnemyShot->speed = 0.90 + GetRand(30) / 100.0;
            pEnemyShot->kind = img_enemyShotMediumBall[3]; // シアンの中玉

            // param_i[1]: 前回の揺れの符号(+1/-1)  param_i[2]: 同符号の連続数
            // param_i[3]: 揺れ周期カウンタ         param_i[4]: 補間進行フレーム
            // param_d[0]: 揺れ始めの向き           param_d[1]: 揺れ目標の向き
            pEnemyShot->param_d[0] = pEnemyShot->muki;
            pEnemyShot->param_d[1] = pEnemyShot->muki;
            pEnemyShot->param_i[4] = KnuckleTurnFrames; // 補間済みの状態から始める
        }
    }

    // 各弾の更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 自機との距離で揺れ周期を決める(捕手の前で急に暴れるナックルらしく、近いほど短い)
        double dx = player.x - pShot->x;
        double dy = player.y - pShot->y;
        int interval = (sqrt(dx * dx + dy * dy) < KnuckleNearDist) ? KnuckleCycleNear : KnuckleCycleFar;

        pShot->param_i[3]++;

        // 前兆: 揺れの KnuckleTelegraph フレーム前から小玉(白)に差し替わってチラつく
        if (pShot->param_i[3] >= interval - KnuckleTelegraph && pShot->param_i[3] < interval) {
            pShot->kind = img_enemyShotSmallBall[6];
        }
        // 揺れ: 周期が満ちたら新しい目標方向を決める
        if (pShot->param_i[3] >= interval) {
            pShot->param_i[3] = 0;
            pShot->param_i[4] = 0;
            pShot->kind = img_enemyShotMediumBall[3]; // 中玉へ戻す

            // GetRand(20) は 0〜20 の 21種 → 暴れ角 15〜35度
            int deg = KnuckleDegMin + GetRand(KnuckleDegMax - KnuckleDegMin);
            // GetRand(1) は 0〜1 の 2種 → 左右どちらかに倒す
            int sign = (GetRand(1) == 0) ? 1 : -1;
            // 前回と同じ符号が2連続していたら反対側へ倒す(一方向へのドリフトを抑制)
            if (sign == pShot->param_i[1] && pShot->param_i[2] >= 2) sign = -sign;
            if (sign == pShot->param_i[1]) pShot->param_i[2]++;
            else { pShot->param_i[1] = sign; pShot->param_i[2] = 1; }

            // 目標が真下から KnuckleDriftLimitDeg 度を超えて反れるなら逆側へ倒す
            double delta = sign * deg * DX_PI / 180.0;
            double dev = pShot->muki + delta - DX_PI / 2.0; // 真下(DX_PI/2)からの偏差
            if (dev > DX_PI) dev -= DX_PI * 2.0;
            if (dev < -DX_PI) dev += DX_PI * 2.0;
            if (dev > KnuckleDriftLimitDeg * DX_PI / 180.0 ||
                dev < -KnuckleDriftLimitDeg * DX_PI / 180.0) {
                delta = -delta;
            }

            pShot->param_d[0] = pShot->muki;
            pShot->param_d[1] = pShot->muki + delta;
        }
        // 方向転換は KnuckleTurnFrames フレームかけて滑らかに補間する
        if (pShot->param_i[4] < KnuckleTurnFrames) {
            pShot->param_i[4]++;
            double t = pShot->param_i[4] / (double)KnuckleTurnFrames;
            pShot->muki = pShot->param_d[0] + (pShot->param_d[1] - pShot->param_d[0]) * t;
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  ストレート弾(対比用)
//  set->count 0 : 3-wayを自機狙い基準で ±StraightSpanDeg 度に開いて発射、以後直進
// ------------------------------------------------------------
static void ShotStraight(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        for (int i = 0; i < StraightWayCount; i++) {
            sEnemyShot* pEnemyShot = AddShot(pEnemyShotSet);
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // 中央の弾を自機狙いにし、左右へ StraightSpanDeg 度ずつ開く
            pEnemyShot->muki = pEnemyShotSet->muki
                + (i - (StraightWayCount - 1) / 2.0) * StraightSpanDeg * DX_PI / 180.0;
            // GetRand(50) は 0〜50 の 51種 → 初速 4.00〜4.50 (ナックルの約4倍の速さ)
            pEnemyShot->speed = 4.00 + GetRand(50) / 100.0;
            pEnemyShot->kind = img_enemyShotBullet[8]; // 橙の銃弾
        }
    }

    // 等速直進
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  敵本体のパターン: ナックル・フラッター
//  動き: ゆっくり左右に揺れる(投手がマウンド上で揺れるイメージ)
//  発射: ストレート弾 … 30フレーム間隔
//        ナックル弾 … 60フレーム間隔(セット内で予告音12フレーム→発射)
// ------------------------------------------------------------
void EnemyPat_KnuckleBall_Zai()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += 0.8 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // ストレート弾: 30フレーム間隔(ナックルの発射音と音が重なりにくいよう位相をずらす)
    if (count % 30 == 20) {
        CreateShotSet(ShotStraight, enemy.x, enemy.y + 10.0,
            atan2(player.y - (enemy.y + 10.0), player.x - enemy.x), 1);
    }

    // ナックル弾: 60フレーム間隔
    if (count % 50 == 0) {
        CreateShotSet(ShotKnuckle, enemy.x, enemy.y + 10.0,
            atan2(player.y - (enemy.y + 10.0), player.x - enemy.x), 0);
    }
}
