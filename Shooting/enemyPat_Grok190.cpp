#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  恋符「マスタースパーク」風 弾幕実装
//  基本パターンA: 自機狙い極太レーザー（短レーザー密集で再現）
//  基本パターンB: 遅めの中玉全方位弾
//  基本パターンC: 速めの中玉全方位弾
// ============================================================

// ------------------------------------------------------------
// パターンA: 極太レーザー（画面幅の半分を超える太さ）
// 短レーザーを扇状に密集させて極太ビームを再現する
// ------------------------------------------------------------
static void ShotMasterLaser(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 発射フレーム（count==0）でビームを生成
    if (pEnemyShotSet->count <= 32 && pEnemyShotSet->count % 8 == 0) {
        // 予告音 + 発射音
        //if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        //PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
       
        // 自機方向を中心に、幅が画面半分（約240px）を超える極太ビームを形成
        // 短レーザー（長さ64）を角度幅で密集配置
        // 角度幅: 約 ±35度 程度で画面下部では十分太くなる
        const int LASER_NUM = 21;          // 本数（奇数推奨）
        const double HALF_ANGLE = 0.55;    // 半角（ラジアン）≈ 31.5度 → 全角約63度
        const double SPEED = 14.0;         // レーザー速度（速め）

        double baseMuki = pEnemyShotSet->muki; // 自機狙い角度

        for (int i = 0; i < LASER_NUM; i++) {
            double t = (double)i / (LASER_NUM - 1); // 0.0 ～ 1.0
            double offset = (t - 0.5) * 2.0 * HALF_ANGLE; // -HALF_ANGLE ～ +HALF_ANGLE

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = baseMuki + offset;
            pEnemyShot->speed = SPEED;

            // 色は中央ほど白・黄、外側を橙・赤にしてグラデーション風に
            int colorIdx;
            if (i >= 8 && i <= 12) {
                colorIdx = 6; // 白（コア）
            }
            else if (i >= 5 && i <= 15) {
                colorIdx = 1; // 黄
            }
            else if (i >= 2 && i <= 18) {
                colorIdx = 8; // 橙
            }
            else {
                colorIdx = 0; // 赤
            }
            pEnemyShot->kind = img_enemyShotLaser[colorIdx];

            // レーザーは少し長めに残す（marginを大きめに）
            pEnemyShot->margin = 80.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // さらに太さを稼ぐため、少しずらした位置からも追加で数本出す
        for (int k = 0; k < 2; k++) {
            double sideOffset = (k == 0) ? -8.0 : 8.0;
            for (int i = 3; i < LASER_NUM - 3; i++) {
                double t = (double)i / (LASER_NUM - 1);
                double offset = (t - 0.5) * 2.0 * HALF_ANGLE;

                pEnemyShot = new sEnemyShot;
                // 垂直方向に少しずらして厚みを出す
                pEnemyShot->x = pEnemyShotSet->x + sideOffset * cos(baseMuki + DX_PI / 2.0);
                pEnemyShot->y = pEnemyShotSet->y + sideOffset * sin(baseMuki + DX_PI / 2.0);
                pEnemyShot->muki = baseMuki + offset;
                pEnemyShot->speed = SPEED;
                pEnemyShot->kind = img_enemyShotLaser[(i % 2 == 0) ? 1 : 6]; // 黄/白交互
                pEnemyShot->margin = 80.0;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// パターンB: 遅めの中玉全方位弾
// ------------------------------------------------------------
static void ShotOmniMediumSlow(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // way数は原作を意識して 10～12 前後
        const int WAY = 12;
        const double SPEED = 1.6; // 遅め

        // ランダム回転オフセットで毎回少し角度を変える
        double rot = (GetRand(360) / 180.0) * DX_PI;

        for (int i = 0; i < WAY; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = rot + (DX_PI * 2.0 * i) / WAY;
            pEnemyShot->speed = SPEED;
            // 中玉・黄 or 白
            pEnemyShot->kind = img_enemyShotMediumBall[(i % 2 == 0) ? 1 : 6];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 移動
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// パターンC: 速めの中玉全方位弾
// ------------------------------------------------------------
static void ShotOmniMediumFast(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        const int WAY = 16;
        const double SPEED = 3.2; // 速め

        double rot = (GetRand(360) / 180.0) * DX_PI;

        for (int i = 0; i < WAY; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = rot + (DX_PI * 2.0 * i) / WAY;
            pEnemyShot->speed = SPEED;
            // 中玉・赤 or 橙
            pEnemyShot->kind = img_enemyShotMediumBall[(i % 2 == 0) ? 0 : 8];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 移動
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体パターン
// A: かなり長めの間隔 / B: 短めの間隔 / C: 長めの間隔
// ------------------------------------------------------------
void EnemyPat_MasterSpark_Grok()
{
    static int mukiDir; // 移動方向
    static double muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200; // 変更禁止
        mukiDir = 1;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x += 0.6 * (double)mukiDir;
        if (enemy.x < 120.0) mukiDir = 1;
        if (enemy.x > 360.0) mukiDir = -1;
    }

    // --------------------------------------------------------
    // パターンA: 極太レーザー（長めの間隔）
    // 約 180 フレームごと
    // --------------------------------------------------------
    if (count >= 90 && (count - 90) % 180 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMasterLaser;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        // 自機狙い
        pEnemyShotSet->muki = muki;// atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 90; // 少し長めに生存保証
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    if (count % 180 == 30) {
        muki = atan2(player.y - (enemy.y + 12.0), player.x - enemy.x);
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    // --------------------------------------------------------
    // パターンB: 遅め中玉全方位（短めの間隔）
    // 約 45 フレームごと
    // --------------------------------------------------------
    if (count >= 60 && (count - 60) % 45 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotOmniMediumSlow;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 1;
        pEnemyShotSet->alive = 60;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // --------------------------------------------------------
    // パターンC: 速め中玉全方位（長めの間隔）
    // 約 120 フレームごと
    // --------------------------------------------------------
    if (count >= 120 && (count - 120) % 120 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotOmniMediumFast;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 2;
        pEnemyShotSet->alive = 60;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
