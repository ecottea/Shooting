// ============================================================
//  enemyPat_tmp.cpp
//  恋符「マスタースパーク」風弾幕(敵パターン)
// ============================================================
//  [基本パターンA] ShotMasterSpark ... 自機狙いの極太レーザー
//    ・極太レーザー専用素材は無いので、通常弾(大玉 20x20)を敷き詰めて再現する。
//        直交方向: 20px 間隔 x 15個 = 300px 幅 (画面480pxの半分240pxを超える)
//        進行方向: 2Fおきに列を追加 (列間隔 = 速度5.0 x 2F = 10px < 大玉直径20px
//                  なので列同士が重なり、継ぎ目の無い連続した光柱に見える)
//    ・タイムライン(set->count 基準)
//        0〜39   : 充填(予告音 + ボス周囲から中心へ吸い込む光粒の演出)
//        40      : 転射開始。この瞬間の自機位置で照準を固定(自機狙い)。
//                  充填40Fがそのまま回避予告になる。
//        40〜159 : 2Fおきに大玉の横列を追加し続け、光柱を維持する。
//    ・始端/終端は列の幅を絞り(300px→180px)、スパークが太くなり/細くなる
//      演出を付けている。
//  [基本パターンB] ShotSlowRing ... 遅めの中玉全方位弾 (20発 / 速度1.7)
//  [基本パターンC] ShotFastRing ... 速めの中玉全方位弾 (32発 / 速度4.5)
//
//  [発射間隔] A=320F周期(かなり長め) / B=40F周期(短め) / C=150F周期(長め)
//             いずれも EnemyPat_MasterSpark_Zai からセットを連発し続ける。
//
//  [前提仕様]
//    ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//      画面外に出た弾の消去はメインルーチンで行う。
//      (このファイルは sample と同じく「弾の生成と移動」のみを担当する。
//       set->count==0 は生成フレームに呼ばれる前提 = sample の ShotScatter と同じ)
//    ・sEnemyShotSet->alive は存在保証フレーム。セット内の全弾が画面外に出て
//      消えきるまでのフレーム数以上を指定しないと、残弾が動かなくなるため
//      A=440 / B=360 / C=150 を指定している。
//      (A は周期320Fより alive が長いが、延長中の旧セットは転射済みで
//       残弾の移動処理だけが続くだけで問題ない)
//
//  [素材選定]
//    ・ビーム本体 = 大玉(20x20): 短レーザー(64x4)は太さ4px・長さ64px では
//      「画面半分を超える極太」を表現できないため不採用。
//      色3種を横に並べ、外周=橙(8) / 中層=黄(1) / 核心=白(6) の三層構造で
//      マスタースパークらしい白熱ビームを表現。
//    ・B/C の全方位弾 = 中玉(7x7): ビーム(白/黄/橙)と色を分け、
//      B=シアン(3)・C=マゼンタ(5) で識別性を確保。
//    ・充填演出 = 小玉(白6)12個をボス周囲から中心へ吸い込ませる。
//    ・音: 充填 = sound_enemyCharge(予告音) / 転射 = sound_enemyShot_extreme /
//          B = sound_enemyShot_light(高頻度なので軽い音) /
//          C = sound_enemyShot_heavy(速弾なので重い音)
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
//  共通: 弾を1発生成してセットのリストに繋ぐ(リンク処理は sample と同一)
// ------------------------------------------------------------
static sEnemyShot* AddEnemyShot(sEnemyShotSet* pEnemyShotSet,
    double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;
    pEnemyShot->margin = 240;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// ------------------------------------------------------------
//  共通: 弾幕セットを生成して敵弾セットリストに繋ぐ(リンク処理は sample と同一)
// ------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc patternFunc,
    double x, double y, double muki, int kind, int alive)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;
    pEnemyShotSet->alive = alive; // 弾が全部画面外に出て消えるまで保証する

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// 自機方向を求める
static double AimPlayer(double x, double y)
{
    return atan2(player.y - y, player.x - x);
}

// ------------------------------------------------------------
//  基本パターンA: 恋符「マスタースパーク」(自機狙いの極太レーザー)
// ------------------------------------------------------------
static const int    SPARK_CHARGE_FRAMES = 40;    // 充填時間(回避予告)
static const int    SPARK_FIRE_FRAMES = 120;   // 転射し続けるフレーム数
static const int    SPARK_ROW_PITCH = 2;     // 列を追加する間隔(F)
static const double SPARK_SPEED = 5.0;   // 光粒の前進速度
static const double SPARK_PITCH_X = 20.0;  // 直交方向の敷き詰め間隔(=大玉直径)
static const double SPARK_HALF_FULL = 140.0; // 全幅時の片側幅(15個で300px幅)
static const double SPARK_HALF_EDGE = 80.0;  // 始端/終端の絞り幅(9個で180px幅)
static const double SPARK_CHARGE_R = 60.0;  // 充填演出の初期半径(画面内に収める)
static const int    SPARK_CHARGE_NUM = 12;    // 充填演出の弾数

static void ShotMasterSpark(sEnemyShotSet* pEnemyShotSet)
{
    int c = pEnemyShotSet->count;

    // ---- 充填開始: 予告音 + 中心へ吸い込む光粒 ----
    if (c == 0) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // GetRand(360) は 0〜360 の 361 種類を返す。
        // 開始位相のわずかな差は演出なので 361 通り出ても問題ない。
        double base = GetRand(360) / 180.0 * DX_PI;
        for (int i = 0; i < SPARK_CHARGE_NUM; i++) {
            double a = base + i * (DX_PI * 2.0 / SPARK_CHARGE_NUM);
            AddEnemyShot(pEnemyShotSet,
                pEnemyShotSet->x + SPARK_CHARGE_R * cos(a),
                pEnemyShotSet->y + SPARK_CHARGE_R * sin(a),
                a + DX_PI,                                    // 中心方向へ向く
                SPARK_CHARGE_R / SPARK_CHARGE_FRAMES,         // 速度1.5: 充填完了の瞬間に中心へ到達
                img_enemyShotSmallBall[6]);                   // 白の小玉
        }
    }

    // ---- 転射開始: この瞬間の自機位置へ照準を固定(自機狙い) ----
    if (c == SPARK_CHARGE_FRAMES) {
        pEnemyShotSet->muki = AimPlayer(pEnemyShotSet->x, pEnemyShotSet->y);

        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
    }

    // ---- 転射中: 大玉の横列を追加し続けて光柱を維持する ----
    if (c >= SPARK_CHARGE_FRAMES && c < SPARK_CHARGE_FRAMES + SPARK_FIRE_FRAMES) {
        int u = c - SPARK_CHARGE_FRAMES;
        if (u % SPARK_ROW_PITCH == 0) {
            // 列の進行間隔 = SPARK_SPEED x SPARK_ROW_PITCH = 10px。
            // 大玉直径20pxより狭いので列同士が重なり、継ぎ目の無い光柱になる。
            double half;
            if (u < 8 || u >= SPARK_FIRE_FRAMES - 8) half = SPARK_HALF_EDGE; // 放射の始端/終端は絞る
            else                                     half = SPARK_HALF_FULL; // 全幅300px > 画面半分240px

            double perp = pEnemyShotSet->muki + DX_PI / 2.0; // ビームの直交方向
            for (double t = -half; t <= half + 0.001; t += SPARK_PITCH_X) {
                double d = fabs(t);
                int col;
                if (d > 100.0) col = 8;   // 外周: 橙
                else if (d > 40.0) col = 1;   // 中層: 黄
                else                col = 6;   // 核心: 白熱
                // ビームが斜めのとき画面上にはみ出す端の光粒は
                // メインルーチンの画面外消去で自動的にクリップされる
                AddEnemyShot(pEnemyShotSet,
                    pEnemyShotSet->x + t * cos(perp),
                    pEnemyShotSet->y + t * sin(perp),
                    pEnemyShotSet->muki,
                    SPARK_SPEED,
                    img_enemyShotLargeBall[col]);
            }
        }
    }

    // ---- 移動(インクリメントと画面外消去はメインルーチン側) ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  基本パターンB: 遅めの中玉全方位弾
// ------------------------------------------------------------
static void ShotSlowRing(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        const int NUM = 20;   // 1波の弾数
        // kind には EnemyPat_MasterSpark_Zai で振る波番号が入る。
        // 前の波に対して半角度(=180/20=9度)ずつ回転させ、波ごとに渦を描かせる。
        double base = pEnemyShotSet->muki + pEnemyShotSet->kind * (DX_PI / NUM);
        for (int i = 0; i < NUM; i++) {
            double a = base + i * (DX_PI * 2.0 / NUM);
            AddEnemyShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y, a,
                1.7, img_enemyShotMediumBall[3]);   // シアン中玉
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  基本パターンC: 速めの中玉全方位弾
// ------------------------------------------------------------
static void ShotFastRing(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        const int NUM = 32;   // 1波の弾数(隙間の少ない円幕)
        double base = pEnemyShotSet->muki + pEnemyShotSet->kind * (DX_PI / NUM);
        for (int i = 0; i < NUM; i++) {
            double a = base + i * (DX_PI * 2.0 / NUM);
            AddEnemyShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y, a,
                4.5, img_enemyShotMediumBall[5]);   // マゼンタ中玉
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_MasterSpark_Zai()
{
    static int muki;       // 左右移動方向
    static int slowKind;   // B: 波ごとの位相カウンタ
    static int fastKind;   // C: 波ごとの位相カウンタ
    static int sparkBusy;  // 充填〜転射中の残りフレーム(ボス停止用)

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        slowKind = fastKind = 0;
        sparkBusy = 0;
    }
    else {
        // スパークの充填〜転射中はボスを停止させ、発射位置をブレさせない
        if (sparkBusy > 0) {
            sparkBusy--;
        }
        else {
            enemy.x += 0.75 * (double)muki;
            if (enemy.x > 340.0) { enemy.x = 340.0; muki = -1; }
            if (enemy.x < 140.0) { enemy.x = 140.0; muki = 1; }
        }
    }

    // ---- 基本パターンA: 極太レーザー / かなり長めの間隔(320F周期) ----
    if (count % 320 == 160) {
        CreateShotSet(ShotMasterSpark,
            enemy.x, enemy.y + 10.0,
            AimPlayer(enemy.x, enemy.y + 10.0),
            0,
            440);  // 充填40+転射120+充填演出の小玉(速度1.5)が画面外に
        // 出て消えきるまで 最大約425F を保証
        sparkBusy = SPARK_CHARGE_FRAMES + SPARK_FIRE_FRAMES + 10;
    }

    // ---- 基本パターンB: 遅めの全方位弾 / 短めの間隔(40F周期) ----
    if (count % 40 == 20) {
        CreateShotSet(ShotSlowRing,
            enemy.x, enemy.y + 10.0,
            AimPlayer(enemy.x, enemy.y + 10.0),
            slowKind++,
            360);  // 速度1.7の最遅弾が画面外に出るまで 最大約340F
    }

    // ---- 基本パターンC: 速めの全方位弾 / 長めの間隔(150F周期) ----
    if (count % 150 == 80) {
        CreateShotSet(ShotFastRing,
            enemy.x, enemy.y + 10.0,
            AimPlayer(enemy.x, enemy.y + 10.0),
            fastKind++,
            150);  // 速度4.5の弾が画面外に出るまで 最大約130F
    }
}