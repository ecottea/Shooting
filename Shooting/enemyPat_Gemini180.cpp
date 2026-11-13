#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

#include "gv.h"

// 弾幕：凍符「スノー・アーキタイプ」（雪だるまモチーフ）
static void ShotSnowman(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        // 重みのある効果音で雪だるまの出現を演出
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 1. 胴体部（白の中玉でボリュームと下膨れのシルエットを表現）
        for (int i = 0; i < 16; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = i * (2.0 * DX_PI / 16.0);
            double r = 18.0 + (i % 2) * 6.0;
            pEnemyShot->x = pEnemyShotSet->x + r * cos(angle);
            pEnemyShot->y = pEnemyShotSet->y + 22.0 + r * sin(angle) * 0.75;
            pEnemyShot->speed = 0.0; // 最初は静止してシルエットを形成
            pEnemyShot->muki = 0.0;
            pEnemyShot->kind = img_enemyShotMediumBall[6]; // 6:白の中玉

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 2. 頭部（白の小玉で丸みを帯びた頭部を表現）
        for (int i = 0; i < 12; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = i * (2.0 * DX_PI / 12.0);
            double r = 13.0;
            pEnemyShot->x = pEnemyShotSet->x + r * cos(angle);
            pEnemyShot->y = pEnemyShotSet->y - 14.0 + r * sin(angle);
            pEnemyShot->speed = 0.0;
            pEnemyShot->muki = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 6:白の小玉

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 3. 帽子（黒の菱形弾でシルクハット風のアクセント）
        for (int i = -2; i <= 2; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + i * 5.0;
            pEnemyShot->y = pEnemyShotSet->y - 31.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->muki = 0.0;
            pEnemyShot->kind = img_enemyShotDiamond[7]; // 7:黒の菱形弾

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 一定時間（90フレーム）雪だるまの形を維持して静止したあと、一斉に拡散・崩壊
    if (pEnemyShotSet->count == 90) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            double dx = pShot->x - pEnemyShotSet->x;
            double dy = pShot->y - pEnemyShotSet->y;
            double base_angle = atan2(dy, dx);
            if (dx == 0 && dy == 0) {
                base_angle = (GetRand(360)) * DX_PI / 180.0;
            }

            pShot->muki = base_angle;
            pShot->speed = 2.2 + (GetRand(100) / 100.0); // 拡散スピード
            pShot = pShot->next;
        }
    }

    // 弾の移動処理（90フレーム以降に各方向へ散らばる）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pEnemyShotSet->count >= 90) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Snowman_Gemini()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.8 * (double)muki;
        if (enemy.x < 120.0 || enemy.x > 360.0) muki *= -1;
    }

    // 一定間隔で雪だるま弾幕セットを生成
    if (count % 30 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnowman;
        while (true) {
            pEnemyShotSet->x = 240 + (GetRand(400) - 200);
            pEnemyShotSet->y = 240 + (GetRand(400) - 200);
            if (hypot(pEnemyShotSet->x - player.x, pEnemyShotSet->y - player.y) > 100) break;
        }
        pEnemyShotSet->muki = 0.0;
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