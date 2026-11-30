// enemyPat_Tmp.cpp
// 山彦「アンプリファイエコー」の実装

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：山彦「アンプリファイエコー」
static void ShotAmplifyEcho(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // --- 1. 原音の発射 (カウント 0) ---
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 基準となる自機狙い角度を計算し、パラメータに保存しておく
        pEnemyShotSet->param_d[0] = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        // 3Way弾として発射
        for (int i = -15; i <= 15; i++) {
            pEnemyShot = new sEnemyShot;

            // 角度オフセット: -15度, 0度, +15度
            double angleOffset = (i) * (15.0 / 180.0 * DX_PI)/3;
            pEnemyShot->muki = pEnemyShotSet->param_d[0] + angleOffset;
            pEnemyShot->speed = 1.5; // 原音は比較的ゆっくり
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 中玉のシアン色 (インデックス 3)
            pEnemyShot->kind = img_enemyShotMediumBall[3];

            // 双方向リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }
    // --- 2. 第1エコー (カウント 20) ---
    else if (pEnemyShotSet->count == 20) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        for (int i = -15; i <= 15; i++) {
            pEnemyShot = new sEnemyShot;

            // 反響として、角度をわずかに広げる (-20度, 0度, +20度)
            double angleOffset = (i) * (20.0 / 180.0 * DX_PI)/3;
            pEnemyShot->muki = pEnemyShotSet->param_d[0] + angleOffset;
            pEnemyShot->speed = 2.5; // 速度が増幅
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 中玉の青色 (インデックス 4)
            pEnemyShot->kind = img_enemyShotMediumBall[4];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }
    // --- 3. 第2エコー (カウント 40) ---
    else if (pEnemyShotSet->count == 40) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        for (int i = -15; i <= 15; i++) {
            pEnemyShot = new sEnemyShot;

            // さらに増幅して角度を広げる (-25度, 0度, +25度)
            double angleOffset = (i) * (25.0 / 180.0 * DX_PI)/3;
            pEnemyShot->muki = pEnemyShotSet->param_d[0] + angleOffset;
            pEnemyShot->speed = 3.5; // さらに速度が増幅
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 大玉のマゼンタ色 (インデックス 5)
            pEnemyShot->kind = img_enemyShotLargeBall[5];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // --- 4. 弾の移動処理 (毎フレーム実行) ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }

    // --- 5. セットの終了処理 ---
    // 第2エコー発射後、十分な時間が経過したらフラグを下ろす
    // (メインルーチンで alive や count を見て削除処理が行われる前提)
    if (pEnemyShotSet->count > 80) {
        pEnemyShotSet->alive = 0;
    }
}

// 敵本体のパターン
void EnemyPat_AmplifyEcho_Qwen() // AI が作成する場合、名前は void EnemyPat_AmplifyEcho_Qwen() にすること。
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 敵の移動: 左右をゆっくり往復
        enemy.x += 0.8 * (double)muki;
        if (enemy.x >= 400.0 || enemy.x <= 80.0) {
            muki *= -1;
        }
    }

    // 弾幕発射タイミング (約1.5秒ごと)
    if (count % 90 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotAmplifyEcho;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 120; // 存在保証フレーム

        // 弾リストのヘッダ初期化
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // セットリストに追加
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}