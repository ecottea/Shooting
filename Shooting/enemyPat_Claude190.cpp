#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  恋符「マスタースパーク」（東方永夜抄）
//
//  基本パターンA : 自機狙いの極太レーザー（大玉の行を高速で連続発射して再現）
//  基本パターンB : 遅めの中玉全方位弾（短い間隔）
//  基本パターンC : 速めの中玉全方位弾（長めの間隔）
// ============================================================

// ---------- 全体の発射タイミング ----------
static constexpr int MS_INTERVAL_A = 300;   // A: かなり長い間隔
static constexpr int MS_PHASE_A = 90;    //    最初の発射フレーム（count % INTERVAL == PHASE）
static constexpr int MS_INTERVAL_B = 20;    // B: 短い間隔
static constexpr int MS_INTERVAL_C = 90;    // C: 長めの間隔
static constexpr int MS_PHASE_C = 31;

// ---------- A: 極太レーザー ----------
static constexpr int    MS_BEAM_CHARGE = 60;    // 予告音から発射までのフレーム数
static constexpr int    MS_BEAM_FIRE = 80;    // 発射し続けるフレーム数
static constexpr int    MS_BEAM_ROW_STEP = 2;     // 何フレームごとに1行（横一列の弾）を出すか
static constexpr double MS_BEAM_SPEED = 16.0;  // レーザーの進む速さ（行間隔 = 16*2 = 32 < 大玉の直径40 なので隙間なし）
static constexpr int    MS_BEAM_COLS = 11;    // 1行あたりの弾数
static constexpr double MS_BEAM_SPACING = 28.0;  // 列の間隔。幅 = 28*10 + 40(大玉直径) = 320 > 画面の半分(240)

// レーザーの色（左端→右端）：外側ほど青→シアン→黄、芯は白
static const int MS_BEAM_COLOR[MS_BEAM_COLS] = { 4, 3, 1, 6, 6, 6, 6, 6, 1, 3, 4 };

// ---------- B: 遅い全方位 ----------
static constexpr int    MS_RING_SLOW_NUM = 32;
static constexpr double MS_RING_SLOW_SPEED = 1.6;
static constexpr int    MS_RING_SLOW_COLOR = 5;   // マゼンタ

// ---------- C: 速い全方位 ----------
static constexpr int    MS_RING_FAST_NUM = 48;
static constexpr double MS_RING_FAST_SPEED = 3.8;
static constexpr int    MS_RING_FAST_COLOR = 8;   // 橙

// ============================================================
//  共通ヘルパー
// ============================================================

// 効果音を頭から鳴らし直す
static void MsPlaySound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// ShotSet を生成して enemyShotSetHead のリストに繋ぐ
static sEnemyShotSet* MsCreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    return pEnemyShotSet;
}

// ShotSet に弾を1つ追加する（muki は進行方向）
static void MsAddShot(sEnemyShotSet* pEnemyShotSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// ShotSet 内の全弾を muki / speed の向きに進める
static void MsMoveShots(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 全方位弾を1周分撃つ共通処理
static void MsFireRing(sEnemyShotSet* pEnemyShotSet, int num, double speed, int kind)
{
    for (int i = 0; i < num; i++) {
        double muki = pEnemyShotSet->muki + 2.0 * DX_PI * i / num;
        MsAddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y, muki, speed, kind);
    }
}

// ============================================================
//  基本パターンA：自機狙いの極太レーザー
//    pEnemyShotSet->muki : レーザーの向き（生成時に自機狙いで確定）
//    count 0                          : 予告音
//    count MS_BEAM_CHARGE 〜 +FIRE    : 大玉を横一列ずつ連続発射
// ============================================================
static void ShotMasterSparkBeam(sEnemyShotSet* pEnemyShotSet)
{
    const int c = pEnemyShotSet->count;

    if (c == 0) {
        MsPlaySound(sound_enemyCharge);
    }
    if (c == MS_BEAM_CHARGE) {
        MsPlaySound(sound_enemyShot_extreme);
    }

    if (c >= MS_BEAM_CHARGE && c < MS_BEAM_CHARGE + MS_BEAM_FIRE && (c - MS_BEAM_CHARGE) % MS_BEAM_ROW_STEP == 0) {
        // レーザーの進行方向に垂直な向きに弾を一列に並べる
        const double nx = -sin(pEnemyShotSet->muki);
        const double ny = cos(pEnemyShotSet->muki);

        for (int j = 0; j < MS_BEAM_COLS; j++) {
            double offset = (j - (MS_BEAM_COLS - 1) / 2.0) * MS_BEAM_SPACING;
            MsAddShot(pEnemyShotSet,
                pEnemyShotSet->x + nx * offset,
                pEnemyShotSet->y + ny * offset,
                pEnemyShotSet->muki,
                MS_BEAM_SPEED,
                img_enemyShotLargeBall[MS_BEAM_COLOR[j]]);
        }
    }

    MsMoveShots(pEnemyShotSet);
}

// ============================================================
//  基本パターンB：遅めの中玉全方位弾
//    pEnemyShotSet->muki : 1周の最初の弾の向き
// ============================================================
static void ShotMasterSparkRingSlow(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        MsPlaySound(sound_enemyShot_light);
        MsFireRing(pEnemyShotSet, MS_RING_SLOW_NUM, MS_RING_SLOW_SPEED,
            img_enemyShotMediumBall[MS_RING_SLOW_COLOR]);
    }
    MsMoveShots(pEnemyShotSet);
}

// ============================================================
//  基本パターンC：速めの中玉全方位弾
//    pEnemyShotSet->muki : 1周の最初の弾の向き
// ============================================================
static void ShotMasterSparkRingFast(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        MsPlaySound(sound_enemyShot_heavy);
        MsFireRing(pEnemyShotSet, MS_RING_FAST_NUM, MS_RING_FAST_SPEED,
            img_enemyShotMediumBall[MS_RING_FAST_COLOR]);
    }
    MsMoveShots(pEnemyShotSet);
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_MasterSpark_Claude()
{
    static int ringSlowCount;   // Bを撃った回数（回転オフセット用）

    if (count == 1) {
        // ゲーム画面は 480x480。ボスは画面上部中央で静止する
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        ringSlowCount = 0;
    }

    // --- A: 極太レーザー（自機狙い。向きは生成時に確定） ---
    if (count % MS_INTERVAL_A == MS_PHASE_A) {
        double sx = enemy.x;
        double sy = enemy.y + 10.0;
        double muki = atan2(player.y - sy, player.x - sx);

        sEnemyShotSet* pEnemyShotSet = MsCreateShotSet(ShotMasterSparkBeam, sx, sy, muki);
        // 予告→発射の間は弾が0個なので、その間に誤って消されないよう発射完了まで存在を保証する
        pEnemyShotSet->alive = MS_BEAM_CHARGE + MS_BEAM_FIRE + 2;
    }

    // --- B: 遅い全方位（短い間隔。毎回少しずつ回転させて螺旋状にずらす） ---
    if (count % MS_INTERVAL_B == 1) {
        double muki = ringSlowCount * 0.13;
        ringSlowCount++;
        MsCreateShotSet(ShotMasterSparkRingSlow, enemy.x, enemy.y + 10.0, muki);
    }

    // --- C: 速い全方位（長めの間隔。開始角度はランダム＝リプレイ再現可能） ---
    if (count % MS_INTERVAL_C == MS_PHASE_C) {
        double muki = GetRand(359) / 180.0 * DX_PI;
        MsCreateShotSet(ShotMasterSparkRingFast, enemy.x, enemy.y + 10.0, muki);
    }
}