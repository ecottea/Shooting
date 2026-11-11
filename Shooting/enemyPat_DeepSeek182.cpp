#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

static const int IMP_DECEL_END = 60;
static const int IMP_WAIT1_END = 120;
static const int IMP_EXPAND_END = 240;
static const int IMP_RETURN_END = 360;
static const int IMP_WAIT2_END = 390;
static const double IMP_FINAL_SPEED = 12.0;

static const int CYCLE_FRAMES = 1200/2;

// 弾幕：インペリシャブルシューティング風の基本パターン
static void ShotImperishable(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) {
            StopSoundMem(sound_enemyShot_heavy);
        }
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        const double baseAngle = pEnemyShotSet->param_d[1];

        for (int i = 0; i < 160; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            const double ang = baseAngle + 2.0 * DX_PI * i / 160.0;
            const int m = i % 16;
            const int f = 25 * (m > 8 ? m - 8 : 8 - m);

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotDiamond[6];
            pEnemyShot->margin = 240.0;

            pEnemyShot->param_i[0] = i;
            pEnemyShot->param_d[0] = ang;
            pEnemyShot->param_d[1] = (double)f;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    const int t = pEnemyShotSet->count;
    const double R = pEnemyShotSet->param_d[0];

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const double ang = pShot->param_d[0];
        const double f = pShot->param_d[1];

        double radial = R;

        if (t <= IMP_DECEL_END) {
            const double u = t / (double)IMP_DECEL_END;
            const double v = 1.0 - u;
            radial = R * (1.0 - v * v * v);
            pShot->speed = 0.0;
        }
        else if (t < IMP_WAIT1_END) {
            radial = R;
            pShot->speed = 0.0;
        }
        else if (t < IMP_EXPAND_END) {
            const double u = (t - IMP_WAIT1_END) / (double)(IMP_EXPAND_END - IMP_WAIT1_END);
            radial = R + f * u * u;
            pShot->speed = 0.0;
        }
        else if (t < IMP_RETURN_END) {
            const double u = (t - IMP_EXPAND_END) / (double)(IMP_RETURN_END - IMP_EXPAND_END);
            radial = R + f * (1.0 - u * u);
            pShot->speed = 0.0;
        }
        else if (t < IMP_WAIT2_END) {
            radial = R;
            pShot->speed = 0.0;
        }
        else {
            if (pShot->speed == 0.0) {
                pShot->x = pEnemyShotSet->x + R * cos(ang);
                pShot->y = pEnemyShotSet->y + R * sin(ang);
                pShot->muki = ang;
                pShot->speed = IMP_FINAL_SPEED;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
            continue;
        }

        pShot->x = pEnemyShotSet->x + radial * cos(ang);
        pShot->y = pEnemyShotSet->y + radial * sin(ang);

        pShot = pShot->next;
    }
}

void EnemyPat_ImperishableShooting_DeepSeek()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 70.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    const int phase = (count - 1) % CYCLE_FRAMES;

    int fireIndex = -1;
    if (phase == 0)   fireIndex = 0;
    if (phase == 300/2) fireIndex = 1;
    if (phase == 600/2) fireIndex = 2;
    if (phase == 900/2) fireIndex = 3;

    if (fireIndex >= 0) {
        // 固定された発射位置・半径・基準角度（ランダム性なし）
        static const double centerX[4] = { 240.0, 100.0, 380.0, 240.0 };
        static const double centerY[4] = { 70.0, 250.0, 250.0, 420.0 };
        static const int    radius[4] = { 140,   110,   110,   140 };
        static const double angles[4] = { 0.0, DX_PI / 4.0, 3.0 * DX_PI / 4.0, DX_PI / 2.0 };

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotImperishable;
        pEnemyShotSet->x = centerX[fireIndex];
        pEnemyShotSet->y = centerY[fireIndex];
        pEnemyShotSet->muki = angles[fireIndex];
        pEnemyShotSet->kind = fireIndex;
        pEnemyShotSet->alive = 720;
        pEnemyShotSet->param_d[0] = (double)radius[fireIndex];
        pEnemyShotSet->param_d[1] = angles[fireIndex];

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}