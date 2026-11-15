#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾をセットへ追加
static void AddEnemyShot(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pEnemyShot)
{
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// 弾セットを追加
static void AddEnemyShotSet(
    sEnemyShotSet::PatternFunc func,
    double x, double y, double muki,
    int kind, int alive,
    int param0, int param1)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;
    pEnemyShotSet->alive = alive;
    pEnemyShotSet->param_i[0] = param0;
    pEnemyShotSet->param_i[1] = param1;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

static void PlayShotSound(int sound)
{
    if (CheckSoundMem(sound)) StopSoundMem(sound);
    PlaySoundMem(sound, DX_PLAYTYPE_BACK);
}

// 砂撒き：小弾を扇状に撒く
static void ShotSandScatter(sEnemyShotSet* pEnemyShotSet)
{
    // 4回に分けて砂を撒く
    if (pEnemyShotSet->count == 0 ||
        pEnemyShotSet->count == 45 ||
        pEnemyShotSet->count == 90 ||
        pEnemyShotSet->count == 135)
    {
        if (pEnemyShotSet->count == 0) {
            PlayShotSound(sound_enemyShot_light);
        }

        int n = 24*2 + GetRand(6); // 24～30発
        double spread = 120.0 * DX_PI / 180.0;

        for (int i = 0; i < n; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            double angle =
                pEnemyShotSet->muki
                - spread * 0.5
                + spread * (double)i / (double)(n - 1)
                + (GetRand(10) - 5) * DX_PI / 180.0;

            pEnemyShot->x = pEnemyShotSet->x + (GetRand(20) - 10);
            pEnemyShot->y = pEnemyShotSet->y + (GetRand(20) - 10);
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 2.0 + GetRand(150) / 100.0;

            // 小玉を砂粒に見立てる。黄と橙を混ぜる
            pEnemyShot->kind = img_enemyShotSmallBall[(i % 4 == 0) ? 8 : 1];

            AddEnemyShot(pEnemyShotSet, pEnemyShot);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 砂塊：中弾を減速させ、その後横へ流す
static void ShotSandClump(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlayShotSound(sound_enemyShot_medium);

        int n = 8*2 + GetRand(5); // 8～12発
        int wind = (pEnemyShotSet->param_i[0] >= 0) ? 1 : -1;

        for (int i = 0; i < n; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki =
                pEnemyShotSet->muki
                + (i - (n - 1) * 0.5) * (10.0 * DX_PI / 180.0);
            pEnemyShot->speed = 1.2 + GetRand(40) / 100.0;

            // 中玉を砂塊に見立てる
            pEnemyShot->kind = img_enemyShotMediumBall[(i % 3 == 0) ? 8 : 1];

            pEnemyShot->param_i[0] = wind;
            pEnemyShot->param_d[0] = pEnemyShot->speed;

            AddEnemyShot(pEnemyShotSet, pEnemyShot);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->count < 60) {
            // 徐々に減速
            pShot->speed *= 0.985;
            if (pShot->speed < 0.4) pShot->speed = 0.4;
        }
        else {
            // 風に流されて横方向へ
            pShot->muki = (pShot->param_i[0] > 0) ? 0.0 : DX_PI;
            pShot->speed = 0.9;
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 大きな砂の塊：動かない軸として大弾を置く
static void ShotSandLarge(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlayShotSound(sound_enemyShot_heavy);

        for (int i = 0; i < 3; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = 120.0 + i * 120.0;
            pEnemyShot->y = (i % 2 == 0) ? 80.0 : 400.0;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 0.0;

            // 大玉を大きな砂塊に見立てる
            pEnemyShot->kind = img_enemyShotLargeBall[8];

            AddEnemyShot(pEnemyShotSet, pEnemyShot);
        }
    }

    // speed 0 なので移動しない
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->y += 0.1;
        pShot = pShot->next;
    }
}

// 砂嵐：鱗弾を横一列に流し、上下に揺らす
static void ShotSandStorm(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlayShotSound(sound_enemyShot_light);

        int wind = (pEnemyShotSet->param_i[0] >= 0) ? 1 : -1;

        for (int row = 0; row < 4+2; row++) {
            double baseY = 80.0-60 + row * 100.0*0.9;

            for (int j = 0; j < 12*2; j++) {
                sEnemyShot* pEnemyShot = new sEnemyShot;

                if (wind > 0) {
                    pEnemyShot->x = -30.0 - j * 18.0;
                    pEnemyShot->muki = 0.0;
                }
                else {
                    pEnemyShot->x = 510.0 + j * 18.0;
                    pEnemyShot->muki = DX_PI;
                }

                pEnemyShot->y = baseY;
                pEnemyShot->speed = 1.4 + GetRand(30) / 100.0;

                // 鱗弾を風に舞う砂の筋に見立てる
                pEnemyShot->kind = img_enemyShotScale[((row + j) % 2 == 0) ? 1 : 8];
                pEnemyShot->margin = 480;

                pEnemyShot->param_i[0] = (int)baseY;
                pEnemyShot->param_i[1] = GetRand(360);
                pEnemyShot->param_i[2] = wind;

                AddEnemyShot(pEnemyShotSet, pEnemyShot);
            }
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y =
            (double)pShot->param_i[0]
            + sin((pShot->count + pShot->param_i[1]) * 0.08) * 10.0;

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_SunakakeBaBa_DeepSeek()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;

        muki = 1;
    }
    else {
        enemy.x += 0.9 * (double)muki;

        if (enemy.x < 100.0) muki = 1;
        if (enemy.x > 380.0) muki = -1;
    }

    // 300フレーム周期で「風塵簸」を構成
    int cycle = (count - 1) % 300;
    int wind = (((count - 1) / 300) % 2 == 0) ? 1 : -1;

    double aim = atan2(
        player.y - (enemy.y + 10.0),
        player.x - enemy.x);

    // 1. 砂撒き
    if (cycle == 0) {
        AddEnemyShotSet(
            ShotSandScatter,
            enemy.x, enemy.y + 10.0,
            aim,
            0, 220,
            0, 0);
    }

    // 2. 砂塊と風
    if (cycle == 100) {
        AddEnemyShotSet(
            ShotSandClump,
            enemy.x, enemy.y + 10.0,
            aim,
            0, 220,
            wind, 0);
    }

    // 3. 大きな砂の塊
    if (cycle == 160) {
        AddEnemyShotSet(
            ShotSandLarge,
            240.0, 40.0,
            DX_PI / 2.0,
            0, 220,
            0, 0);
    }

    // 4. 砂嵐
    if (cycle == 200) {
        AddEnemyShotSet(
            ShotSandStorm,
            240.0, 240.0,
            0.0,
            0, 220,
            wind, 0);
    }
}