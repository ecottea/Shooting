#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 恋符「マスタースパーク」
// A: 極太レーザー 自機狙い、チャージ60F後に発射
// B: 遅い中玉全方位、30F間隔
// C: 速い中玉全方位、180F間隔
// A: 360F間隔
// ============================================================

// 弾セット生成の共通処理
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki, int kind, int alive)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;
    pEnemyShotSet->alive = alive;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    return pEnemyShotSet;
}

// 弾の移動の共通処理
static void MoveShots(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 基本パターンA: 極太レーザー
// 短レーザー(64.0 x 4.0)を敷き詰めて幅256のレーザーを作る
// 横: -128から128まで4間隔で65列
// 縦: 30から450まで60間隔で8列、合計520発
// ------------------------------------------------------------
static void ShotMasterSpark(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    // チャージ中はボスに追従させる。発射直前の位置で撃つため。
    if (pEnemyShotSet->count <= 60) {
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
    }

    if (pEnemyShotSet->count == 60) {
        // 発射直前に再狙撃する。チャージを見て避ける余地になる。
        //pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        double base = pEnemyShotSet->muki;
        double cosBase = cos(base);
        double sinBase = sin(base);
        double cosPerp = cos(base + DX_PI / 2.0);
        double sinPerp = sin(base + DX_PI / 2.0);

        for (int ai = -32; ai <= 32; ++ai) {
            double d = ai * 4.0;
            double ad = fabs(d);
            int color;
            if (ad <= 24.0) {
                color = 6; // 白、芯
            }
            else if (ad <= 80.0) {
                color = 3; // シアン、中層
            }
            else {
                color = 5; // マゼンタ、外縁
            }

            for (int si = 0; si < 8; ++si) {
                double s = 30.0 + si * 60.0;

                sEnemyShot* pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + cosBase * s + cosPerp * d;
                pEnemyShot->y = pEnemyShotSet->y + sinBase * s + sinPerp * d;
                pEnemyShot->muki = base;
                pEnemyShot->speed = 4.0;
                pEnemyShot->kind = img_enemyShotLaser[color];
                pEnemyShot->margin = 80;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    MoveShots(pEnemyShotSet);
}

// ------------------------------------------------------------
// 基本パターンB: 遅い中玉全方位
// ------------------------------------------------------------
static void ShotSlowOmni(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // GetRand(359)は0から359までの360種類。ラジアンに変換して全方位の基準角にする。
        double base = GetRand(359) * DX_PI / 180.0;
        const int N = 24;
        for (int i = 0; i < N; ++i) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = base + i * 2.0 * DX_PI / N;
            pEnemyShot->speed = 1.4;
            pEnemyShot->kind = img_enemyShotMediumBall[4]; // 青

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    MoveShots(pEnemyShotSet);
}

// ------------------------------------------------------------
// 基本パターンC: 速い中玉全方位
// ------------------------------------------------------------
static void ShotFastOmni(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // GetRand(359)は0から359までの360種類。
        double base = GetRand(359) * DX_PI / 180.0;
        const int N = 28;
        for (int i = 0; i < N; ++i) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = base + i * 2.0 * DX_PI / N;
            pEnemyShot->speed = 3.4;
            pEnemyShot->kind = img_enemyShotMediumBall[0]; // 赤

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    MoveShots(pEnemyShotSet);
}

// ------------------------------------------------------------
// 敵本体のパターン
// ------------------------------------------------------------
void EnemyPat_MasterSpark_MetaAI()
{
    static int muki;
    static int shot_count;
    static double mukiAim;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // B: 遅い全方位、短めの間隔 30F
    if (count % 30 == 1) {
        CreateShotSet(ShotSlowOmni, enemy.x, enemy.y + 10.0, 0.0, shot_count++, 400);
    }

    // C: 速い全方位、長めの間隔 180F
    if (count % 180 == 90) {
        CreateShotSet(ShotFastOmni, enemy.x, enemy.y + 10.0, 0.0, shot_count++, 200);
    }

    // A: マスタースパーク、かなり長めの間隔 360F    
    if (count % 360 == 210) {
        double mukiAim = atan2(player.y - (enemy.y + 10.0), player.x - enemy.x);
        // alive 300はチャージ60Fとレーザーが画面を抜けるまでの保証用
        CreateShotSet(ShotMasterSpark, enemy.x, enemy.y + 10.0, mukiAim, shot_count++, 300);
    }
}