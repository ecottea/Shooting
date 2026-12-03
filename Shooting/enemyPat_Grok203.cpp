// enemyPat_ChristmasTree.cpp
// クリスマスツリーをモチーフにした弾幕パターン
// 敵本体関数名: void EnemyPat_ChristmasTree_Grok()
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 雪の弾幕（小さな白い弾が上から降る）
// ------------------------------------------------------------
static void ShotSnow(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // 軽い発射音
        //StopAndPlaySoundMem(sound_enemyShot_light);

        // 一度に複数の雪を降らせる
        for (int i = 0; i < 6; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = (double)GetRand(480);
            pEnemyShot->y = -15.0 - (double)GetRand(30);
            pEnemyShot->muki = DX_PI / 2.0;                 // 真下
            pEnemyShot->speed = 0.7 + (double)GetRand(50) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6];   // 白・小玉
            pEnemyShot->param_i[0] = 0;                     // 種別: 雪

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 移動（少し左右に揺らす）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 風で揺れる表現
        pShot->x += sin((double)pShot->count * 0.07 + pShot->x * 0.01) * 0.35;
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// クリスマスツリー本体（星・葉・オーナメント・鉢）
// ------------------------------------------------------------
static void ShotTree(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // ツリー出現音
        StopAndPlaySoundMem(sound_enemyShot_medium);

        const double baseX = pEnemyShotSet->x;
        const double baseY = pEnemyShotSet->y;

        // ---- 頂点の星（大玉・黄） ----
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = baseX;
        pEnemyShot->y = baseY;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotLargeBall[1];   // 黄・大玉
        pEnemyShot->param_i[0] = 10;                    // 種別: 星
        pEnemyShot->param_d[0] = 0.0;                   // 予備

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // ---- 葉の段（緑の小玉・中玉で三角形を形成） ----
        const int layers = 5;
        for (int layer = 0; layer < layers; layer++) {
            const int num = 3 + layer * 3;              // 3,6,9,12,15
            const double layerY = baseY + 22.0 + layer * 26.0;
            const double halfWidth = 18.0 + layer * 20.0;

            for (int i = 0; i < num; i++) {
                pEnemyShot = new sEnemyShot;
                double t = (num <= 1) ? 0.0 : ((double)i / (double)(num - 1) - 0.5) * 2.0;
                pEnemyShot->x = baseX + t * halfWidth + (double)(GetRand(8) - 4);
                pEnemyShot->y = layerY + (double)(GetRand(8) - 4);
                pEnemyShot->muki = DX_PI / 2.0;         // 基本下向き
                pEnemyShot->speed = 0.12 + layer * 0.03;
                // 緑の小玉を基本に、たまに中玉
                if (GetRand(4) == 0) {
                    pEnemyShot->kind = img_enemyShotMediumBall[2];  // 緑・中玉
                }
                else {
                    pEnemyShot->kind = img_enemyShotSmallBall[2];    // 緑・小玉
                }
                pEnemyShot->param_i[0] = 1;             // 種別: 葉
                pEnemyShot->param_d[0] = t;             // 左右位置比率（後で外側へ広げる用）

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }

            // ---- オーナメント（カラフルな中玉） ----
            const int ornamentNum = 1 + layer / 2;
            for (int o = 0; o < ornamentNum; o++) {
                pEnemyShot = new sEnemyShot;
                double ox = (double)(GetRand(200) - 100) / 100.0 * halfWidth * 0.85;
                pEnemyShot->x = baseX + ox;
                pEnemyShot->y = layerY + (double)(GetRand(6) - 3);
                pEnemyShot->muki = 0.0;
                pEnemyShot->speed = 0.0;
                // 赤・黄・シアン・マゼンタ・橙など
                int col = GetRand(5);
                if (col == 2) col = 0;          // 緑は避ける
                if (col == 4) col = 5;          // 青→マゼンタ
                pEnemyShot->kind = img_enemyShotMediumBall[col];
                pEnemyShot->param_i[0] = 2;     // 種別: オーナメント
                pEnemyShot->param_d[0] = ox;    // 初期相対X

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        // ---- 鉢（橙の中玉を横に並べる） ----
        const double potY = baseY + 22.0 + layers * 26.0 + 18.0;
        for (int i = 0; i < 7; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = baseX + (double)(i - 3) * 13.0;
            pEnemyShot->y = potY + (double)(GetRand(4) - 2);
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 0.08;
            pEnemyShot->kind = img_enemyShotMediumBall[8];  // 橙・中玉
            pEnemyShot->param_i[0] = 3;                     // 種別: 鉢

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ---- 毎フレームの移動制御 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const int type = pShot->param_i[0];

        // 一定時間経過後に葉とオーナメントを外側へ広げながら落とす
        if (pEnemyShotSet->count > 100) {
            if (type == 1) {        // 葉
                // 外側へゆっくり広がる
                double outward = pShot->param_d[0] * 0.015;
                pShot->x += outward;
                pShot->speed += 0.008;
                pShot->muki = DX_PI / 2.0 + outward * 0.3;
            }
            else if (type == 2) {   // オーナメント
                // 少し遅れて落ち始める
                if (pEnemyShotSet->count > 120) {
                    pShot->speed += 0.012;
                    pShot->muki = DX_PI / 2.0 + (pShot->param_d[0] > 0 ? 0.15 : -0.15);
                }
            }
            else if (type == 10) {  // 星
                // 星は少し遅れて真下に落ちる
                if (pEnemyShotSet->count > 140) {
                    pShot->speed = 1.2;
                    pShot->muki = DX_PI / 2.0;
                }
            }
        }

        // 基本移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体パターン
// ------------------------------------------------------------
void EnemyPat_ChristmasTree_Grok()
{
    if (count == 1) {
        // 初期位置・HP（HPは変更禁止）
        enemy.x = 240.0;
        enemy.y = 70.0;
        enemy.maxHp = enemy.hp = 200;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x = 240.0 + sin((double)count * 0.018) * 45.0;
        // yはほぼ固定（少し上下しても良い）
        enemy.y = 70.0 + sin((double)count * 0.011) * 8.0;
    }

    // ---- 雪を継続的に降らせる ----
    if (count % 7 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnow;
        pEnemyShotSet->x = 240.0;
        pEnemyShotSet->y = -20.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 90;          // 少し長めに生存保証

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // ---- 定期的にツリーを出現させる ----
    if (count % 160 == 40) {
        // 出現予告音
        StopAndPlaySoundMem(sound_enemyCharge);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotTree;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 15.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 240;         // ツリーが展開しきるまで十分長く

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
