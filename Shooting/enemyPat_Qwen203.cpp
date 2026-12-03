// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕パターン：クリスマスツリー
// ============================================================
static void ShotChristmasTree(sEnemyShotSet* pEnemyShotSet)
{
    int c = pEnemyShotSet->count;

    // 1. 雪 (常に画面上部から降らせる)
    if (c % 2 == 0) {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = (double)GetRand(480);
        pShot->y = -10.0;
        pShot->muki = DX_PI / 2.0; // 下向き
        pShot->speed = 1.0 + GetRand(100) / 100.0;
        pShot->kind = img_enemyShotSmallBall[6]; // 小玉・白
        pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
        pEnemyShotSet->pEnemyShotHead->prev = pShot;
    }

    // 2. 鉢と幹 (count 60 で配置)
    if (c == 60) {
        // 鉢 (中楕円弾・橙=茶色 で表現)
        for (int i = 0; i < 7; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double angle = DX_PI + (DX_PI / 6.0) * i; // 下半円の弧
            pShot->x = pEnemyShotSet->x + cos(angle) * 40.0;
            pShot->y = pEnemyShotSet->y + 50.0 + sin(angle) * 20.0;
            pShot->muki = 0;
            pShot->speed = 0; // 滞空
            pShot->kind = img_enemyShotMediumOval[8]; // 中楕円弾・橙
            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
        // 幹 (短レーザー・緑 で縦に表現)
        for (int i = 0; i < 4; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y + 20.0 + i * 15.0;
            pShot->muki = DX_PI / 2.0; // 下向きにすることで縦の幹に見せる
            pShot->speed = 0;
            pShot->kind = img_enemyShotLaser[2]; // 短レーザー・緑
            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // 3. 葉 (count 100, 150, 200 で3段に扇状発射)
    if (c == 100 || c == 150 || c == 200) {
        int stage = (c - 100) / 50; // 0, 1, 2
        int num_shots = 7 + stage * 2; // 7, 9, 11本
        double start_angle = DX_PI * 0.25 + stage * 0.1;
        double end_angle = DX_PI * 0.75 - stage * 0.1;

        for (int i = 0; i < num_shots; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y + 10.0 + stage * 30.0;
            double angle = start_angle + (end_angle - start_angle) * i / (num_shots - 1);
            pShot->muki = angle;
            pShot->speed = 1.5;
            pShot->kind = img_enemyShotMediumBall[2]; // 中玉・緑
            pShot->param_d[0] = 0.0; // 移動距離記録用
            pShot->param_d[1] = 60.0 + stage * 20.0; // 移動上限距離
            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // 4. オーナメント (count 250 で配置)
    if (c == 250) {
        int colors[] = { 0, 4, 1 }; // 赤, 青, 黄
        for (int i = 0; i < 6; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x + (double)GetRand(160) - 80.0;
            pShot->y = pEnemyShotSet->y + 30.0 + (double)GetRand(120);
            pShot->muki = 0;
            pShot->speed = 0;
            pShot->kind = img_enemyShotLargeBall[colors[i % 3]]; // 大玉・赤青黄
            pShot->param_i[0] = 1; // オーナメントフラグ
            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // 5. 電飾 (count 260 から 350 までジグザグに生成)
    if (c >= 260 && c <= 350 && c % 8 == 0) {
        for (int i = 0; i < 2; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x + (double)((c % 16 == 0) ? -1 : 1) * (30.0 + (c - 260) * 0.5);
            pShot->y = pEnemyShotSet->y + 40.0 + (c - 260) * 0.8;
            pShot->muki = DX_PI / 2.0;
            pShot->speed = 0.8;
            pShot->kind = img_enemyShotSmallBall[(c / 8) % 2 == 0 ? 1 : 6]; // 小玉・黄(金)と白(銀)
            pShot->param_i[1] = 1; // 電飾フラグ
            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // 6. 頂点の星と放射レーザー (count 400 で配置)
    if (c >= 400 && c % 80 == 0) {
        // 星 (菱形弾・黄 で代用)
        sEnemyShot* pStar = new sEnemyShot;
        pStar->x = pEnemyShotSet->x;
        pStar->y = pEnemyShotSet->y - 20.0;
        pStar->muki = 0;
        pStar->speed = 0;
        pStar->kind = img_enemyShotDiamond[1]; // 菱形弾・黄
        pStar->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pStar->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pStar;
        pEnemyShotSet->pEnemyShotHead->prev = pStar;

        // 放射状レーザー (短レーザー・黄)
        for (int i = 0; i < 8; i++) {
            sEnemyShot* pLaser = new sEnemyShot;
            pLaser->x = pEnemyShotSet->x;
            pLaser->y = pEnemyShotSet->y - 20.0;
            pLaser->muki = (DX_PI * 2.0 / 8.0) * i;
            pLaser->speed = 2.0;
            pLaser->kind = img_enemyShotLaser[1]; // 短レーザー・黄
            pLaser->margin = 80;
            pLaser->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pLaser->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pLaser;
            pEnemyShotSet->pEnemyShotHead->prev = pLaser;
        }
    }

    // ============================================================
    // 全弾の移動処理
    // ============================================================
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->speed > 0) {
            // 葉の弾は一定距離進んだら止めてシルエットを維持する
            if (pShot->param_d[1] > 0) {
                double dist = pShot->speed;
                pShot->x += dist * cos(pShot->muki);
                pShot->y += dist * sin(pShot->muki);
                pShot->param_d[0] += dist;
                if (pShot->param_d[0] >= pShot->param_d[1]) {
                    pShot->speed = 0;
                }
            }
            // 電飾は進行方向に進みつつ、sin波でジグザグに揺らす
            else if (pShot->param_i[1] == 1) {
                pShot->x += pShot->speed * cos(pShot->muki) + sin(c * 0.3) * 1.5;
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            // 通常の移動 (雪や放射レーザーなど)
            else {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }

        // オーナメントは速度0だが、ゆっくり上下に揺らす
        if (pShot->param_i[0] == 1) {
            pShot->y += sin(c * 0.05 + pShot->x * 0.1) * 0.3;
        }

        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン (AI作成用エントリポイント)
// ============================================================
void EnemyPat_ChristmasTree_Qwen()
{
    static bool isInitialized = false;
    static sEnemyShotSet* pTreeShotSet = nullptr;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 100.0; // ツリーの頂点が画面内に入るようにやや下げる
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと

        // ツリー弾幕セットの初期化
        pTreeShotSet = new sEnemyShotSet;
        pTreeShotSet->count = 0;
        pTreeShotSet->patternFunc = ShotChristmasTree;
        pTreeShotSet->x = enemy.x;
        pTreeShotSet->y = enemy.y;
        pTreeShotSet->muki = 0;
        pTreeShotSet->kind = 0;

        pTreeShotSet->pEnemyShotHead = new sEnemyShot;
        pTreeShotSet->pEnemyShotHead->prev = pTreeShotSet->pEnemyShotHead;
        pTreeShotSet->pEnemyShotHead->next = pTreeShotSet->pEnemyShotHead;

        pTreeShotSet->prev = enemyShotSetHead.prev;
        pTreeShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pTreeShotSet;
        enemyShotSetHead.prev = pTreeShotSet;

        isInitialized = true;
    }

    if (isInitialized && pTreeShotSet) {
        // 敵本体のゆらゆら移動 (左右にゆっくり)
        enemy.x = 240.0 + sin(count / 180.0 * DX_PI) * 80.0;

        // 弾幕生成基準点も敵に追従させる
        //pTreeShotSet->x = enemy.x;
        //pTreeShotSet->y = enemy.y;
    }
}