#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

//=====================================================================
//  万華鏡弾幕「八瓣の玉庭（はっぺいのたまにわ）」            enemyPat_Tmp.cpp
//---------------------------------------------------------------------
//  【コンセプト】鏡素材なしで万華鏡を表現する
//    鏡オブジェクトは作れないため、発射時の弾生成だけで
//      (1) 回転対称 … 基準半扇(180/N 度)の弾群を N 扇ぶん回転コピー
//      (2) 鏡映対称 … 扇の軸線に対して左右反転角度に同色・同配置の弾を複製
//    の2操作で擬似鏡映を作る。「同配置＋同色の左右対称」は人間の目が
//    鏡と認識するため、既存弾の色分けだけで万華鏡模様が浮かび上がる。
//
//  【3レイヤー構成】（発射源は常に敵本体の現在位置）
//    焦点玉  中玉・白           : 万華鏡の「鏡の枠」。扇の境界と軸上に
//                                 隙間＝安全レーンを空けて展開する輪。
//    玉群A   鱗弾・黄↔シアン    : 扇内に花弁状に並ぶ主役。1.4→0.7→1.8 と
//                                 加減速し、全弾同位相の微揺れで
//                                 「ビーズが転がる」質感を追加。
//    玉群B   小玉・シアン↔黄    : 高速の砂粒。花弁の間を縫って飛ぶ。
//    玉群C   菱形弾・マゼンタ↔橙: 扇の境界際の高速破片。隣扇の鏡像と対に
//                                 なって内側に尖るV字を描く。
//
//  【時間変化】万華鏡の「回す／振る」操作の表現
//    ・扇軸を毎フレーム +0.2度 で回転、4秒ごとに回転方向を反転
//    ・12秒ごとに玉群AとBの色を入替（同じ構造が別の模様に見える）
//    ・開始30秒後 または HP100以下で 8扇→12扇 に再構成（難度上昇）。
//      再構成の4秒前に sound_enemyCharge で予告する。
//
//  【素材選定メモ】
//    ・鱗弾(4.0x3.0)    : 小玉より視認性が高く、細長い形状が花弁に見える → 玉群A
//    ・小玉(2.5x2.5)    : 数を敷いても鬱陶しくなりにくい細さ → 玉群B(砂粒)
//    ・菱形弾(4.5x2.5)  : 高速でも頭方向が読みやすく、V字の筋が通る → 玉群C
//    ・中玉(7.0x7.0)    : 輪の存在感が最も出る → 焦点玉(鏡の枠)
//    ・大玉/銃弾/中楕円弾/短レーザーは不使用
//      （大玉はこの密度では不公平、レーザーは「玉の万華鏡」と質感が合わない、
//        銃弾/中楕円弾は採用4種と役割が重複するため）
//    ・色は役割を固定：白=枠専用、黄/シアン=入替ペア、マゼンタ/橙=破片。
//      どの扇を見ても「同配置＝同色」が保たれるのが万華鏡らしさのコツ。
//
//  【仕様対応】
//    ・count / pEnemyShotSet->count / pEnemyShot->count はメインルーチンが
//      インクリメントするため、本ファイルでは読み取りのみ使用する。
//    ・画面外の弾の消去もメインルーチン側の仕様のため本ファイルでは行わない。
//    ・GetRand() は不使用（0〜x の x+1 種を返す仕様への配慮というより、
//      万華鏡は完全な対称性こそが見せ場なので、乱数による揺らぎを排除）。
//    ・同時存在弾数の目安: 約1100〜1350発（sEnemyShot プール4096に対し余裕あり）。
//=====================================================================

#include "DxLib.h"
#include "gv.h"
#include <math.h>

//---------------------------------------------------------------------
// 使用リソース（プロジェクト本体で定義済みのため extern 参照のみ）
//---------------------------------------------------------------------
extern int img_enemyShotSmallBall[];    // 小玉   (2.5x2.5) … 玉群B「砂粒」
extern int img_enemyShotScale[];        // 鱗弾   (4.0x3.0) … 玉群A「花弁」
extern int img_enemyShotDiamond[];      // 菱形弾 (4.5x2.5) … 玉群C「破片」
extern int img_enemyShotMediumBall[];   // 中玉   (7.0x7.0) … 焦点玉「鏡の枠」

extern int sound_enemyShot_light;       // 扇弾群の発射音
extern int sound_enemyShot_medium;      // 色入替（万華鏡を振る）の音
extern int sound_enemyShot_heavy;       // 焦点玉（輪）の発射音
extern int sound_enemyShot_extreme;     // 12扇再構成の音
extern int sound_enemyCharge;           // 再構成の予告音

//---------------------------------------------------------------------
// 調整用定数（難易度調整はここをいじる）
//---------------------------------------------------------------------
namespace KaleidoConf {
    // --- 扇の回転（万華鏡の筒を回す） ---
    const double kRotSpeedDeg = 0.2;   // 回転速度 [度/フレーム]
    const int    kRotFlipFrames = 240;   // 回転反転の周期 [フレーム]（4秒）

    // --- 発射間隔 ---
    const int kEmitInterval1 = 20;       // 8扇時の扇弾群の間隔 [フレーム]
    const int kEmitInterval2 = 24;       // 12扇時の間隔（弾数増を抑える）
    const int kRingInterval = 180;      // 焦点玉（輪）の間隔 [フレーム]

    // --- 玉群A（花弁）の速度プロファイル: 1.4 → 0.7 → 1.8 ---
    const double kASpeed0 = 1.4;
    const double kASpeedMin = 0.7;
    const double kASpeedEnd = 1.8;
    const int    kADecelFrames = 90;     // 減速にかけるフレーム数
    const int    kAAccelFrames = 60;     // 再加速にかけるフレーム数
    const double kAWobbleAmp = 0.05;    // 揺れの振幅 [ラジアン]
    const double kAWobbleFreq = 0.045;   // 揺れの周波数

    // --- 玉群B/C/焦点玉の弾速 ---
    const double kBSpeed = 2.2;
    const double kCSpeed = 3.2;
    const double kRingSpeed = 1.0*0.9;

    // --- フェーズ進行 ---
    const int kColorSwapFrames = 720;  // 色入替の周期 [フレーム]（12秒）
    const int kReconfigFrames = 1800; // 12扇へ再構成する時刻 [フレーム]（30秒）
    const int kReconfigWarnAhead = 240;  // 予告音を鳴らす前倒し [フレーム]
    const int kReconfigHp = 100;  // このHP以下でも再構成
}

// 弾レイヤーID（sEnemyShot::param_i[0] に保存し移動処理を切り替える）
enum KaleidoLayer {
    kLayerRing = 0,  // 焦点玉（白い輪・等速）
    kLayerA = 1,  // 玉群A（花弁・加減速＋揺れ）
    kLayerB = 2,  // 玉群B（砂粒・等速）
    kLayerC = 3,  // 玉群C（破片・等速）
};

// 扇内の配置オフセット（半扇角 hw に対する比で定義 → 8扇/12扇で構造を共通化）
static const double kOffsA[5] = { 0.28, 0.38, 0.48, 0.58, 0.68 }; // 花弁5枚
static const double kOffsB[3] = { 0.13, 0.42, 0.72 };             // 砂粒
static const double kOffC = 0.85;                             // 破片（境界際）

//---------------------------------------------------------------------
// 内部ヘルパ
//---------------------------------------------------------------------

// 効果音再生（鳴っていたら止めてから鳴らす）
static void Kaleido_PlaySound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 弾を1発生成してセットの弾リストへ接続
static void Kaleido_SpawnShot(sEnemyShotSet* pSet, double muki, double speed,
    int kind, int layer, double baseMuki)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = enemy.x;              // 発射源は常に敵本体の現在位置
    p->y = enemy.y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->param_i[0] = layer;       // 移動処理の判別用
    p->param_d[0] = baseMuki;    // 玉群Aの揺れの基準角

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
}

//---------------------------------------------------------------------
// 扇弾群の発射：基準半扇の配置を「鏡映×回転コピー」で全周へ展開する
//---------------------------------------------------------------------
static void Kaleido_EmitKaleido(sEnemyShotSet* pSet)
{
    const int    N = pSet->param_i[2];   // 扇の数
    const double hw = 180.0 / N;          // 半扇角 [度]
    const int    phase = pSet->param_i[1];   // 色フェーズ (0/1)
    const double th = pSet->param_d[0];   // 扇軸の現在角 [度]
    const int    nB = (N == 8) ? 3 : 2;   // 12扇では砂粒を間引き
    const double d2r = DX_PI / 180.0;

    // 色の入替: A(黄↔シアン) B(シアン↔黄) C(マゼンタ→橙)
    const int colA = (phase == 0) ? 1 : 3;
    const int colB = (phase == 0) ? 3 : 1;
    const int colC = (phase == 0) ? 5 : 8;

    for (int k = 0; k < N; k++) {
        const double axis = th + k * (360.0 / N);

        // 玉群A: 花弁（鱗弾5枚）— 軸線に対する鏡映対で花弁を形成
        for (int j = 0; j < 5; j++) {
            const double a = hw * kOffsA[j];
            const double muki = (axis + a) * d2r;
            const double mirr = (axis - a) * d2r;
            const int kind = img_enemyShotScale[colA];
            Kaleido_SpawnShot(pSet, muki, KaleidoConf::kASpeed0, kind, kLayerA, muki);
            Kaleido_SpawnShot(pSet, mirr, KaleidoConf::kASpeed0, kind, kLayerA, mirr);
        }
        // 玉群B: 砂粒（小玉）— 花弁の隙間を高速で抜ける
        for (int j = 0; j < nB; j++) {
            const double a = hw * kOffsB[j];
            const int kind = img_enemyShotSmallBall[colB];
            Kaleido_SpawnShot(pSet, (axis + a) * d2r, KaleidoConf::kBSpeed, kind, kLayerB, 0.0);
            Kaleido_SpawnShot(pSet, (axis - a) * d2r, KaleidoConf::kBSpeed, kind, kLayerB, 0.0);
        }
        // 玉群C: 破片（菱形弾）— 隣扇の鏡像と対になり境界にV字を描く
        {
            const double a = hw * kOffC;
            const int kind = img_enemyShotDiamond[colC];
            Kaleido_SpawnShot(pSet, (axis + a) * d2r, KaleidoConf::kCSpeed, kind, kLayerC, 0.0);
            Kaleido_SpawnShot(pSet, (axis - a) * d2r, KaleidoConf::kCSpeed, kind, kLayerC, 0.0);
        }
    }
}

//---------------------------------------------------------------------
// 焦点玉：白い輪（中玉）。扇の境界と軸上（j=0 と j=6 に相当）は空けて
// 安全レーンにする。8扇時は1輪80発。
//---------------------------------------------------------------------
static void Kaleido_EmitRing(sEnemyShotSet* pSet)
{
    const int    N = pSet->param_i[2];
    const double hw = 180.0 / N;
    const double th = pSet->param_d[0];
    const double d2r = DX_PI / 180.0;
    const int kind = img_enemyShotMediumBall[6];   // 白固定（鏡の枠）

    for (int k = 0; k < N; k++) {
        const double axis = th + k * (360.0 / N);
        for (int j = 1; j <= 5; j++) {
            const double a = hw * j / 6.0;
            Kaleido_SpawnShot(pSet, (axis + a) * d2r, KaleidoConf::kRingSpeed, kind, kLayerRing, 0.0);
            Kaleido_SpawnShot(pSet, (axis - a) * d2r, KaleidoConf::kRingSpeed, kind, kLayerRing, 0.0);
        }
    }
}

//---------------------------------------------------------------------
// 弾幕セットのパターン関数（メインルーチンから毎フレーム呼ばれる）
//---------------------------------------------------------------------
static void Kaleido_Shot(sEnemyShotSet* pSet)
{
    const int c = pSet->count;   // インクリメントはメインルーチン側で行われる

    // --- 扇軸の回転と反転（万華鏡の筒を回す） ---
    pSet->param_d[0] += KaleidoConf::kRotSpeedDeg * pSet->param_i[0];
    if (c > 0 && c % KaleidoConf::kRotFlipFrames == 0) {
        pSet->param_i[0] *= -1;
    }

    // --- 色の入替（万華鏡を振って模様を変える） ---
    if (c > 0 && c % KaleidoConf::kColorSwapFrames == 0) {
        pSet->param_i[1] ^= 1;
        Kaleido_PlaySound(sound_enemyShot_medium);
    }

    // --- 12扇への再構成（予告音 → 30秒後 または HP半分で発動） ---
    if (pSet->param_i[2] == 8 &&
        c == KaleidoConf::kReconfigFrames - KaleidoConf::kReconfigWarnAhead) {
        Kaleido_PlaySound(sound_enemyCharge);          // 予告音
    }
    if (pSet->param_i[2] == 8 &&
        (c >= KaleidoConf::kReconfigFrames || enemy.hp <= KaleidoConf::kReconfigHp)) {
        pSet->param_i[2] = 12;
        Kaleido_PlaySound(sound_enemyShot_extreme);
    }

    // --- 発射 ---
    const int interval = (pSet->param_i[2] == 8)
        ? KaleidoConf::kEmitInterval1 : KaleidoConf::kEmitInterval2;
    if (c % interval == 0) {
        Kaleido_EmitKaleido(pSet);
        Kaleido_PlaySound(sound_enemyShot_light);
    }
    if (c % KaleidoConf::kRingInterval == 0) {
        Kaleido_EmitRing(pSet);
        Kaleido_PlaySound(sound_enemyShot_heavy);
    }

    // --- 移動（pEnemyShot->count もメインルーチン側で +1 される） ---
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == kLayerA) {
            const int t = pShot->count;
            if (t < KaleidoConf::kADecelFrames) {
                pShot->speed = KaleidoConf::kASpeed0
                    - (KaleidoConf::kASpeed0 - KaleidoConf::kASpeedMin)
                    / KaleidoConf::kADecelFrames * t;
            }
            else if (t < KaleidoConf::kADecelFrames + KaleidoConf::kAAccelFrames) {
                pShot->speed = KaleidoConf::kASpeedMin
                    + (KaleidoConf::kASpeedEnd - KaleidoConf::kASpeedMin)
                    / KaleidoConf::kAAccelFrames * (t - KaleidoConf::kADecelFrames);
            }
            else {
                pShot->speed = KaleidoConf::kASpeedEnd;
            }
            // 全弾同位相の微小な揺れ → 対称性を崩さず「ビーズが転がる」質感に
            pShot->muki = pShot->param_d[0]
                + KaleidoConf::kAWobbleAmp * sin(t * KaleidoConf::kAWobbleFreq);
        }
        // kLayerRing / kLayerB / kLayerC は等速直線

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

//---------------------------------------------------------------------
// 弾幕セットの生成（自分のセットが無ければ作る。通常は初回の1回だけ）
//---------------------------------------------------------------------
static void Kaleido_EnsureSet(bool resetState)
{
    for (sEnemyShotSet* p = enemyShotSetHead.next; p != &enemyShotSetHead; p = p->next) {
        if (p->patternFunc == Kaleido_Shot) {
            if (resetState) {   // count が巻き戻った場合の保険で状態を初期化
                p->count = 0;
                p->param_i[0] = 1;     // 回転方向
                p->param_i[1] = 0;     // 色フェーズ
                p->param_i[2] = 8;     // 扇の数
                p->param_d[0] = 0.0;   // 扇軸の現在角
            }
            return;
        }
    }

    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = Kaleido_Shot;
    pEnemyShotSet->x = enemy.x;
    pEnemyShotSet->y = enemy.y;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = 0;
    pEnemyShotSet->param_i[0] = 1;     // 回転方向 (+1/-1)
    pEnemyShotSet->param_i[1] = 0;     // 色フェーズ (0/1)
    pEnemyShotSet->param_i[2] = 8;     // 扇の数 N
    pEnemyShotSet->param_d[0] = 0.0;   // 扇軸の現在角 [度]

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

//=====================================================================
// 敵本体のパターン（メインルーチンから毎フレーム呼ばれる）
//=====================================================================
void EnemyPat_Kaleidoscope_Zai()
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
        // 万華鏡の中心（発射源）ごとゆっくり平行移動する
        enemy.x += 0.5 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    Kaleido_EnsureSet(count == 1);
}
