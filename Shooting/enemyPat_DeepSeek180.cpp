#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  雪だるま弾幕『ころころスノウメイカー』
//  敵本体関数: void EnemyPat_Snowman_DeepSeek()
// ============================================================

// 弾をセットに追加するヘルパー
static void AddEnemyShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind,
    int param_i0 = 0, double param_d0 = 0.0, double param_d1 = 0.0)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->param_i[0] = param_i0;
    pShot->param_d[0] = param_d0;
    pShot->param_d[1] = param_d1;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// ------------------------------------------------------------
// 雪だるま本体（大玉＋中玉＋小玉の組み合わせ）
// ------------------------------------------------------------
static void PatternSnowman(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 色: 6=白, 7=黒
        // 胴体: 大玉（白）
        AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotLargeBall[6], 0, 0, 0);

        // 頭: 中玉（白）
        AddEnemyShot(pEnemyShotSet, 0, -15, 0, 0, img_enemyShotMediumBall[6], 1, 0, -15);

        // 腕: 左右それぞれ小玉3個（白）
        const double armOffsets[3][2] = { {-12, -2}, {-15, -6}, {-18, -10} };
        for (int i = 0; i < 3; i++) {
            AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotSmallBall[6], 2,
                armOffsets[i][0], armOffsets[i][1]);
            AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotSmallBall[6], 2,
                -armOffsets[i][0], armOffsets[i][1]);
        }

        // ボタン: 胴体前面に小玉3個（白）
        AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotSmallBall[6], 3, 0, 5);
        AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotSmallBall[6], 3, 0, 10);
        AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotSmallBall[6], 3, 0, 15);

        // 目: 頭に小玉2個（黒）
        AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotSmallBall[7], 4, -2, -17);
        AddEnemyShot(pEnemyShotSet, 0, 0, 0, 0, img_enemyShotSmallBall[7], 4, 2, -17);

        pEnemyShotSet->alive = 600; // 約10秒間存在
    }

    // 敵の位置を基準に雪だるま全体を移動（転がり表現）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double dx = pShot->param_d[0];
        double dy = pShot->param_d[1];

        // 頭と目は上下に小さく揺らす（転がる雪だるまの頭の動き）
        if (pShot->param_i[0] == 1 || pShot->param_i[0] == 4) {
            dy += sin(pEnemyShotSet->count * 0.1) * 2.0;
        }

        pShot->x = enemy.x + dx;
        pShot->y = enemy.y + dy;

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 降る雪（画面上端から小玉が低速で落下）
// ------------------------------------------------------------
static void PatternFallingSnow(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        for (int i = 0; i < 6; i++) {
            double x = (double)GetRand(480);
            double y = -10.0;
            // 下向き（90度）に微小な横揺れを加える
            double muki = DX_PI / 2 + (GetRand(20) - 10) / 180.0 * DX_PI;
            double speed = 1.0 + GetRand(100) / 100.0;

            AddEnemyShot(pEnemyShotSet, x, y, muki, speed, img_enemyShotSmallBall[6]);
        }
        pEnemyShotSet->alive = 120;
    }

    // 弾の移動
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 雪合戦（中玉の雪玉を投擲し、一定時間後に分裂）
// ------------------------------------------------------------
static void PatternSnowballThrow(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        for (int i = -2; i <= 2; i++) {
            double muki = pEnemyShotSet->muki + i * 0.2;
            // param_i[0] = 1 は「分裂予定」フラグ
            AddEnemyShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                muki, 3.0, img_enemyShotLargeBall[6], 1);
        }
        pEnemyShotSet->alive = 180;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 60フレーム経過した雪玉を分裂させる
        if (pShot->param_i[0] == 1 && pShot->count == 60) {
            if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
            PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

            for (int j = 0; j < 6*2; j++) {
                double muki = pShot->muki + j * DX_PI / 3.0/2;
                AddEnemyShot(pEnemyShotSet, pShot->x, pShot->y,
                    muki, 2.0, img_enemyShotMediumBall[6]);
            }

            // 分裂元の中玉を画面外へ飛ばして消滅させる
            pShot->x = -1000.0;
            pShot->y = -1000.0;
            pShot->param_i[0] = 0; // 再分裂防止
        }

        // 画面外に飛ばした弾は移動させない
        if (pShot->x > -500.0) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体パターン
// ------------------------------------------------------------
void EnemyPat_Snowman_DeepSeek()
{
    static int muki;
    static int shot_count;
    static bool snowmanCreated;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 100.0; // 雪だるまが見やすい位置
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
        snowmanCreated = false;
    }
    else {
        // 雪だるまの転がり（左右移動）
        enemy.x += 0.5 * (double)muki;
        if (count % 180 == 90) muki *= -1;
    }

    // 雪だるま本体セットを1回だけ生成
    if (count == 1 && !snowmanCreated) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = PatternSnowman;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->alive = 600;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;

        snowmanCreated = true;
    }

    // 降る雪を10フレームごとに生成
    if (count % 20 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = PatternFallingSnow;
        pSet->x = 0;
        pSet->y = 0;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->alive = 120;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // 雪合戦（雪玉投擲）を120フレームごとに生成
    if (count % 120 == 60) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = PatternSnowballThrow;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 10.0;
        pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
        pSet->kind = shot_count++;
        pSet->alive = 180;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}