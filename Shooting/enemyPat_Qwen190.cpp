#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 基本パターンA：恋符「マスタースパーク」 (極太レーザー再現)
// ============================================================
static void ShotMasterSpark(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count <= 30 && pEnemyShotSet->count % 6 == 0) {
        // 発射音
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        double muki = pEnemyShotSet->muki;

        // 画面の半分(240)を超える幅260を再現するため、-130から130まで4ピクセル刻みで並べる
        for (int w = -130; w <= 130; w += 4) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // ボスの位置から、自機狙い方向(muki)に対して垂直方向に w だけずらした位置を起点とする
            pEnemyShot->x = pEnemyShotSet->x + cos(muki + DX_PI / 2.0) * w;
            pEnemyShot->y = pEnemyShotSet->y + sin(muki + DX_PI / 2.0) * w;

            // 進行方向は自機狙い方向に一直線
            pEnemyShot->muki = muki;
            pEnemyShot->speed = 15.0; // レーザーらしく高速で直進させる

            // 中心部は白(6)、外側は橙(8) でマスタースパークを再現
            int color = (abs(w) < 40) ? 6 : 8;
            pEnemyShot->kind = img_enemyShotLaser[color];
            pEnemyShot->margin = 80;

            // 弾をリストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 弾の移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// 基本パターンB：遅めの中玉全方位弾
// ============================================================
static void ShotSlowOmni(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        int num = 16; // 16方向
        for (int i = 0; i < num; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = (2.0 * DX_PI * i) / num;
            pEnemyShot->speed = 1.5; // 遅め

            // 色は緑(2)
            pEnemyShot->kind = img_enemyShotMediumBall[2];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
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
// 基本パターンC：速めの中玉全方位弾
// ============================================================
static void ShotFastOmni(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        int num = 12; // 12方向
        for (int i = 0; i < num; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // パターンBと完全に重ならないように半ステップずらす
            pEnemyShot->muki = (2.0 * DX_PI * i) / num + (DX_PI / num);
            pEnemyShot->speed = 4.0; // 速め

            // 色は赤(0)
            pEnemyShot->kind = img_enemyShotMediumBall[0];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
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
// 敵本体のパターン制御
// ============================================================
void EnemyPat_MasterSpark_Qwen()
{
    static int muki_dir = 1;
    static int charge_timer = 0;
    static double muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki_dir = 1;
        charge_timer = 0;
    }
    else {
        // ボスの左右移動
        enemy.x += 0.98 * (double)muki_dir;
        if (count % 120 == 60) muki_dir *= -1;
    }

    // 360フレーム(約6秒)を1つの基本サイクルとする
    int cycle = count % 360;

    // --------------------------------------------------------
    // 基本パターンA：マスタースパーク (かなり長めの間隔)
    // --------------------------------------------------------
    if (cycle == 1) {
        // 溜め開始予告
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        charge_timer = 60; // 60フレーム(約1秒)溜める
        muki = atan2(player.y - (enemy.y + 10.0), player.x - enemy.x);
    }

    if (charge_timer > 0) {
        charge_timer--;
        if (charge_timer == 0) {
            // 溜め終了、発射
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotMasterSpark;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 10.0;
            // 発射瞬間の自機狙い角度を計算
            pEnemyShotSet->muki = muki;// atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
            pEnemyShotSet->kind = 0;

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
    }

    // --------------------------------------------------------
    // 基本パターンB：遅めの中玉全方位弾 (短めの間隔)
    // --------------------------------------------------------
    // マスタースパーク発射後(120フレーム目以降)に、20フレームごとに発射
    if (cycle >= 120 && cycle % 10 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSlowOmni;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0; // 全方位なので基準角度は0
        pEnemyShotSet->kind = 1;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // --------------------------------------------------------
    // 基本パターンC：速めの中玉全方位弾 (長めの間隔)
    // --------------------------------------------------------
    // マスタースパーク発射後(150フレーム目以降)に、60フレームごとに発射
    if (cycle >= 150 && cycle % 30 == 15) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotFastOmni;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 2;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}