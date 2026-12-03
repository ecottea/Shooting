// enemyPat_christmas.cpp
// 弾幕パターン：聖夜樹「オーナメント・スノーフォール」

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 雪の弾幕（白大玉がsin波で揺れながら降る）
static void ShotSnow(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->speed = 1.5 + GetRand(7) / 10.0;
        pEnemyShot->kind = img_enemyShotLargeBall[6]; // 白
        pEnemyShot->param_d[0] = 0.4 + GetRand(60) / 100.0; // 揺れ幅
        pEnemyShot->param_d[1] = GetRand(628) / 100.0;      // 位相
        pEnemyShot->param_i[0] = (GetRand(1) == 0) ? 1 : -1;

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->y += pShot->speed;
        pShot->x += sin(pShot->count * 0.05 + pShot->param_d[1]) * pShot->param_d[0] * pShot->param_i[0];
        pShot = pShot->next;
    }
}

// クリスマスツリー本体の弾幕
static void ShotChristmasTree(sEnemyShotSet* pEnemyShotSet)
{
    const double centerX = pEnemyShotSet->x;

    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 葉（緑）・赤飾り・黄飾り（小弾を三角形状に配置）
        for (int r = 0; r < 6; r++) {
            int ballCount = 2 * r + 1;
            double y = 100.0 + r * 25.0;
            for (int j = 0; j < ballCount; j++) {
                double x = centerX + (j - r) * 15.0;
                int h = (r * 7 + j * 13) % 10;

                sEnemyShot* p = new sEnemyShot;
                p->x = x;
                p->y = y;
                p->speed = 0.0;
                p->muki = 0.0;
                p->param_i[2] = (r * 31 + j * 17) % 15; // 発射タイミングのずれ

                if (h < 2) {
                    p->kind = img_enemyShotSmallBall[0]; // 赤の飾り
                    p->param_i[0] = 2;
                }
                else if (h < 4) {
                    p->kind = img_enemyShotSmallBall[1]; // 黄の飾り
                    p->param_i[0] = 3;
                }
                else {
                    p->kind = img_enemyShotSmallBall[2]; // 緑の葉
                    p->param_i[0] = 1;
                }

                p->prev = pEnemyShotSet->pEnemyShotHead->prev;
                p->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = p;
                pEnemyShotSet->pEnemyShotHead->prev = p;
            }
        }

        // 幹（茶の代用として橙の中弾）
        for (int i = 0; i < 4; i++) {
            sEnemyShot* p = new sEnemyShot;
            p->x = centerX + (i % 2 == 0 ? -8.0 : 8.0);
            p->y = 240.0 + (i / 2) * 15.0;
            p->speed = 0.0;
            p->muki = 0.0;
            p->kind = img_enemyShotMediumBall[8]; // 橙
            p->param_i[0] = 4;
            p->prev = pEnemyShotSet->pEnemyShotHead->prev;
            p->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = p;
            pEnemyShotSet->pEnemyShotHead->prev = p;
        }

        // 鉢（青の中弾で台形状に配置）
        for (int i = 0; i < 3; i++) {
            sEnemyShot* p = new sEnemyShot;
            p->x = centerX + (i - 1) * 18.0;
            p->y = 272.0;
            p->speed = 0.0;
            p->muki = 0.0;
            p->kind = img_enemyShotMediumBall[4]; // 青
            p->param_i[0] = 5;
            p->prev = pEnemyShotSet->pEnemyShotHead->prev;
            p->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = p;
            pEnemyShotSet->pEnemyShotHead->prev = p;
        }
        for (int i = 0; i < 5; i++) {
            sEnemyShot* p = new sEnemyShot;
            p->x = centerX + (i - 2) * 14.0;
            p->y = 285.0;
            p->speed = 0.0;
            p->muki = 0.0;
            p->kind = img_enemyShotMediumBall[4]; // 青
            p->param_i[0] = 5;
            p->prev = pEnemyShotSet->pEnemyShotHead->prev;
            p->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = p;
            pEnemyShotSet->pEnemyShotHead->prev = p;
        }

        // 星（黄色の菱形弾）
        {
            sEnemyShot* p = new sEnemyShot;
            p->x = centerX;
            p->y = 85.0;
            p->speed = 0.0;
            p->muki = 0.0;
            p->kind = img_enemyShotDiamond[1]; // 黄
            p->param_i[0] = 6;
            p->prev = pEnemyShotSet->pEnemyShotHead->prev;
            p->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = p;
            pEnemyShotSet->pEnemyShotHead->prev = p;
        }
    }

    // 点灯開始の合図
    if (pEnemyShotSet->count == 90) {
        StopAndPlaySoundMem(sound_enemyShot_light);
    }

    int gc = pEnemyShotSet->count;
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next; // 発射で弾が追加されても安全なように
        int type = pShot->param_i[0];

        if (type == 1) {
            // 緑の葉：しばらく静止 → 後半に外側へ飛散
            if (gc > 270) {
                if (pShot->param_i[3] == 0) {
                    double dx = pShot->x - centerX;
                    double dy = pShot->y - 180.0;
                    if (dx == 0.0 && dy == 0.0) {
                        dx = (double)(GetRand(200) - 100);
                        dy = (double)(GetRand(200) - 100);
                    }
                    pShot->muki = atan2(dy, dx);
                    pShot->speed = 0.5;
                    pShot->param_i[3] = 1;
                }
                if (gc > 330) pShot->speed = 2.5;
                pShot->x += cos(pShot->muki) * pShot->speed;
                pShot->y += sin(pShot->muki) * pShot->speed;
            }
        }
        else if (type == 2) {
            // 赤の飾り：点滅発射（下方向へ扇状）
            int offset = pShot->param_i[2];
            if (gc >= 90 + offset && gc < 270 && (gc - 90 - offset) % 15 == 0) {
                sEnemyShot* pb = new sEnemyShot;
                pb->x = pShot->x;
                pb->y = pShot->y;
                pb->muki = DX_PI * 0.5 - (pShot->x - centerX) / 200.0;
                pb->speed = 1.5;
                pb->kind = img_enemyShotBullet[0]; // 赤
                pb->param_i[0] = 10;
                pb->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pb->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pb;
                pEnemyShotSet->pEnemyShotHead->prev = pb;
            }
        }
        else if (type == 3) {
            // 黄の飾り：点滅発射（赤より少し遅らせる）
            int offset = pShot->param_i[2];
            if (gc >= 105 + offset && gc < 270 && (gc - 105 - offset) % 15 == 0) {
                sEnemyShot* pb = new sEnemyShot;
                pb->x = pShot->x;
                pb->y = pShot->y;
                pb->muki = DX_PI * 0.5 - (pShot->x - centerX) / 200.0;
                pb->speed = 1.5;
                pb->kind = img_enemyShotBullet[1]; // 黄
                pb->param_i[0] = 10;
                pb->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pb->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pb;
                pEnemyShotSet->pEnemyShotHead->prev = pb;
            }
        }
        else if (type == 4 || type == 5) {
            // 幹・鉢：後半に落下
            if (gc > 330) {
                double spd = (gc > 400) ? 3.0 : 0.5;
                pShot->y += spd;
            }
        }
        else if (type == 6) {
            // 星：終盤に上へ退避
            if (gc > 450) {
                pShot->y -= 2.0;
            }
        }
        else if (type == 10) {
            // 発射された弾：直進
            pShot->x += cos(pShot->muki) * pShot->speed;
            pShot->y += sin(pShot->muki) * pShot->speed;
        }

        pShot = pNext;
    }
}

// 敵本体のパターン
void EnemyPat_ChristmasTree_DeepSeek()
{
    static int muki;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
    }
    else {
        enemy.x += 0.4 * muki;
        if (enemy.x <= 200.0) muki = 1;
        if (enemy.x >= 280.0) muki = -1;
    }

    // 雪を継続的に降らせる
    if (count % 8 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotSnow;
        pSet->x = 20.0 + GetRand(440);
        pSet->y = -20.0;
        pSet->alive = 350;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // ツリー生成の予告音
    if (count % 560 == 1) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // ツリーを周期的に生成
    if (count % 560 == 61) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotChristmasTree;
        pSet->x = 240.0;
        pSet->y = 50.0;
        pSet->alive = 500;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}