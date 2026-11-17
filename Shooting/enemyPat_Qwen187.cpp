#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// バスガス爆発モチーフ弾幕：下請けパターン関数群
// ============================================================

// フェーズ1: ガスの噴出・溜め
static void ShotGasLeak(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        for (int i = 0; i < 3; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x + GetRand(60) - 30;
            pShot->y = pEnemyShotSet->y + 10.0;

            // 自機狙い＋ばらつき
            double base_muki = atan2(player.y - pShot->y, player.x - pShot->x);
            pShot->muki = base_muki + (GetRand(60) - 30) / 180.0 * DX_PI;
            pShot->speed = 1.0 + GetRand(100) / 100.0; // 遅い速度

            // 中楕円弾でガスを表現（緑:2 または マゼンタ:5）
            int color = (GetRand(1) == 0) ? 2 : 5;
            pShot->kind = img_enemyShotMediumOval[color];

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// フェーズ2: 着火・中心の爆発
static void ShotIgnition(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        // 中玉（橙:8）で火の玉を自機狙い＋螺旋
        for (int i = 0; i < 5; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            double base_muki = atan2(player.y - pShot->y, player.x - pShot->x);
            pShot->muki = base_muki + (i - 2) * 0.2; // 発射角度を少しずらす
            pShot->speed = 2.5;
            pShot->kind = img_enemyShotMediumBall[8]; // 橙

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }

        // 短レーザー（白:6, 黄:1）で閃光を放射状に
        for (int i = 0; i < 16; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = (i * 2 * DX_PI) / 16.0;
            pShot->speed = 6.0; // 速く飛ばして閃光のように見せる
            pShot->kind = img_enemyShotLaser[(i % 2 == 0) ? 6 : 1];

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 火の玉を螺旋状に回転させる
        if (pShot->kind == img_enemyShotMediumBall[8]) {
            pShot->muki += 0.03;
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// フェーズ3: 衝撃波の拡散
static void ShotShockwave(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 大玉（白:6, シアン:3）で衝撃波の壁を表現
        int num = 24;
        for (int i = 0; i < num; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = (i * 2 * DX_PI) / (double)num;
            pShot->speed = 4.5; // 速く広げる
            pShot->kind = img_enemyShotLargeBall[(i % 2 == 0) ? 6 : 3];

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// フェーズ4: 破片と火花の飛散
static void ShotDebris(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 菱形弾（橙:8, 黄:1）、鱗弾（赤:0）で破片・火花を表現
        int num = 12;
        for (int i = 0; i < num; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x + GetRand(40) - 20;
            pShot->y = pEnemyShotSet->y + GetRand(40) - 20;

            // 基本はランダム方向だが、少し自機寄りになるように
            double base_muki = atan2(player.y - pShot->y, player.x - pShot->x);
            pShot->muki = base_muki + (GetRand(120) - 60) / 180.0 * DX_PI;

            pShot->speed = 5.0 + GetRand(300) / 100.0; // 高速

            int kind_rand = GetRand(2);
            if (kind_rand == 0)      pShot->kind = img_enemyShotDiamond[8]; // 菱形 橙
            else if (kind_rand == 1) pShot->kind = img_enemyShotDiamond[1]; // 菱形 黄
            else                     pShot->kind = img_enemyShotScale[0];    // 鱗弾 赤

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// フェーズ5: 燃えカス・煙の残留
static void ShotSmoke(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 小玉（黒:7, 白:6）で煙を表現
        for (int i = 0; i < 4; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = -DX_PI / 2.0 + (GetRand(40) - 20) / 180.0 * DX_PI; // 上向き＋ばらつき
            pShot->speed = 0.5 + GetRand(50) / 100.0; // とても遅い

            pShot->kind = img_enemyShotSmallBall[(GetRand(1) == 0) ? 7 : 6];

            // ゆらゆら動かすためのパラメータを保存
            pShot->param_d[0] = pShot->x;          // 初期X座標
            pShot->param_d[1] = (double)GetRand(360); // ランダム位相

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // ゆらゆらと上昇させる
        pShot->y -= pShot->speed;
        pShot->x = pShot->param_d[0] + sin((pEnemyShotSet->count + pShot->param_d[1]) * 0.05) * 1.5;
        pShot = pShot->next;
    }
}


// ============================================================
// 敵本体のパターン：バスガス爆発
// ============================================================
void EnemyPat_BasuGasuBakuhatsu_Qwen()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+50;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    const int T = 300;
    int countT = count % T;

    // フェーズ1: ガスの噴出・溜め (count 30 ~ 110)
    if (countT >= 30 && countT <= 110 && countT % 5 == 0) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotGasLeak;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 10.0;
        pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
        pSet->kind = 0;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // フェーズ2: 着火・中心の爆発 (count 120)
    if (countT == 120) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotIgnition;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 10.0;
        pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
        pSet->kind = 0;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // フェーズ3: 衝撃波の拡散 (count 130)
    if (countT == 130) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotShockwave;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 10.0;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // フェーズ4: 破片と火花の飛散 (count 140 ~ 160)
    if (countT >= 140 && countT <= 160 && countT % 4 == 0) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotDebris;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 10.0;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // フェーズ5: 燃えカス・煙の残留 (count 150 ~ 250)
    if (countT >= 150 && countT <= 250 && countT % 6 == 0) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotSmoke;
        pSet->x = enemy.x + GetRand(40) - 20;
        pSet->y = enemy.y + 20.0 + GetRand(40);
        pSet->muki = -DX_PI / 2.0; // 上向き
        pSet->kind = 0;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}