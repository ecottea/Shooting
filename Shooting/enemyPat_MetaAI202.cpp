// enemyPat_penrose.cpp
// ペンローズ・タイル：非周期タイル迷宮

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ペンローズ・タイル1枚分
// param_i[0] : 0 = 太い菱形(72度), 1 = 細い菱形(36度)
// param_i[1] : 1 = 強調タイル(中心に中玉を置く)
// param_d[0] : タイルの回転角[rad]
// param_d[1] : 一辺の長さ
static void ShotPenroseTile(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        int tileType = pEnemyShotSet->param_i[0];
        int highlight = pEnemyShotSet->param_i[1];
        double rot = pEnemyShotSet->param_d[0];
        double L = pEnemyShotSet->param_d[1];

        double theta = (tileType == 0 ? 72.0 : 36.0) * DX_PI / 180.0;
        double d1 = 2.0 * L * cos(theta / 2.0);
        double d2 = 2.0 * L * sin(theta / 2.0);

        // 中心を原点とした4頂点(回転前)
        double base[4][2] = {
            { d1 / 2.0, 0.0 },
            { 0.0, d2 / 2.0 },
            { -d1 / 2.0, 0.0 },
            { 0.0, -d2 / 2.0 }
        };

        double vx[4], vy[4];
        for (int i = 0; i < 4; i++) {
            vx[i] = base[i][0] * cos(rot) - base[i][1] * sin(rot);
            vy[i] = base[i][0] * sin(rot) + base[i][1] * cos(rot);
        }

        // 辺：小玉で輪郭を描く
        int edgeColor = (tileType == 0 ? 3 : 5); // 太い=シアン, 細い=マゼンタ
        for (int e = 0; e < 4; e++) {
            int nxt = (e + 1) % 4;
            double dx = vx[nxt] - vx[e];
            double dy = vy[nxt] - vy[e];
            double edgeLen = sqrt(dx * dx + dy * dy);
            int n = (int)(edgeLen / 9.0);
            if (n < 2) n = 2;
            for (int k = 1; k < n; k++) {
                double t = (double)k / (double)n;
                sEnemyShot* pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + vx[e] + dx * t;
                pEnemyShot->y = pEnemyShotSet->y + vy[e] + dy * t;
                // 中心から外側へゆっくり広がる
                pEnemyShot->muki = atan2(pEnemyShot->y - pEnemyShotSet->y, pEnemyShot->x - pEnemyShotSet->x);
                pEnemyShot->speed = 0.22;
                pEnemyShot->kind = img_enemyShotSmallBall[edgeColor];

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        // 頂点：菱形弾で強調
        for (int i = 0; i < 4; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + vx[i];
            pEnemyShot->y = pEnemyShotSet->y + vy[i];
            pEnemyShot->muki = atan2(pEnemyShot->y - pEnemyShotSet->y, pEnemyShot->x - pEnemyShotSet->x);
            pEnemyShot->speed = 0.22;
            pEnemyShot->kind = img_enemyShotDiamond[6]; // 白

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 強調タイル：中心に中玉
        if (highlight == 1) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
            pEnemyShot->speed = 0.22;
            pEnemyShot->kind = img_enemyShotMediumBall[1]; // 黄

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

// 弾幕：タイルの頂点からの放射攻撃
// 5回対称で放ち、ペンローズ・タイルの5回対称性を再現する
static void ShotPenroseVertex(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        for (int k = 0; k < 5; k++) {
            double ang = pEnemyShotSet->muki + k * 72.0 * DX_PI / 180.0 + (GetRand(10) - 5) / 180.0 * DX_PI;
            for (int j = 0; j < 2; j++) {
                sEnemyShot* pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = ang;
                pEnemyShot->speed = (j == 0 ? 2.2 : 1.7);
                pEnemyShot->kind = img_enemyShotBullet[8]; // 橙の銃弾

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_PenroseTile_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0+100;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // タイル敷き詰め：黄金角ずつ回転させて非周期感を出す
    if (count % 45 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPenroseTile;
        // 敵の周りに少しばらして敷き詰める
        pEnemyShotSet->x = enemy.x + GetRand(160) - 80;
        pEnemyShotSet->y = enemy.y + 30 + GetRand(120);
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count;

        // 太い:細い = 約3:2 で、黄金比に近い比率にする
        int tileType = ((shot_count * 2) % 5 < 3 ? 0 : 1);
        pEnemyShotSet->param_i[0] = tileType;
        pEnemyShotSet->param_i[1] = (shot_count % 7 == 0 ? 1 : 0);
        // 黄金角 137.5度ずつずらす + 少量のランダム
        pEnemyShotSet->param_d[0] = (shot_count * 137.5 + (GetRand(20) - 10)) * DX_PI / 180.0;
        pEnemyShotSet->param_d[1] = (tileType == 0 ? 58.0 : 42.0);

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        shot_count++;
    }

    // 頂点攻撃：タイルの合間に5方向へ放つ
    if (count % 90 == 45) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPenroseVertex;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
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