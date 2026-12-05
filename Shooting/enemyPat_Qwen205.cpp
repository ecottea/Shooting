// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 魔法陣弾幕：術式・星陣回転
// ============================================================
static void ShotMagicCircle(sEnemyShotSet* pSet)
{
    int c = pSet->count;
    double cx = pSet->x;
    double cy = pSet->y;

    // --------------------------------------------------------
    // フェーズ1: 円環の展開 (c == 0)
    // --------------------------------------------------------
    if (c == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);

        // 外周に36発の小玉・青を配置
        for (int i = 0; i < 36; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double angle = (2.0 * DX_PI * i) / 36.0;
            double r = 150.0;
            pShot->x = cx + r * cos(angle);
            pShot->y = cy + r * sin(angle);
            pShot->kind = img_enemyShotSmallBall[4]; // 小玉・青
            pShot->param_d[0] = angle; // 初期角度
            pShot->param_d[1] = 0.015; // 回転速度

            pShot->prev = pSet->pEnemyShotHead->prev;
            pShot->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pShot;
            pSet->pEnemyShotHead->prev = pShot;
        }
    }

    // --------------------------------------------------------
    // フェーズ2: 星紋の描画 (c == 60)
    // --------------------------------------------------------
    if (c == 60) {
        for (int i = 0; i < 5; i++) {
            double angle = -DX_PI / 2.0 + (2.0 * DX_PI * i) / 5.0;

            // 頂点 (中玉・赤)
            sEnemyShot* pV = new sEnemyShot;
            pV->x = cx + 120.0 * cos(angle);
            pV->y = cy + 120.0 * sin(angle);
            pV->kind = img_enemyShotMediumBall[0]; // 中玉・赤
            pV->param_d[0] = angle; // 現在の角度
            pV->param_d[1] = 0.03;  // 回転速度

            pV->prev = pSet->pEnemyShotHead->prev;
            pV->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pV;
            pSet->pEnemyShotHead->prev = pV;

            // 辺 (短レーザー・白) : 頂点i から 頂点(i+2)%5 へ結ぶ
            int j = (i + 2) % 5;
            double angle2 = -DX_PI / 2.0 + (2.0 * DX_PI * j) / 5.0;
            sEnemyShot* pL = new sEnemyShot;
            pL->kind = img_enemyShotLaser[6]; // 短レーザー・白
            pL->param_d[0] = angle;  // 頂点Aの角度
            pL->param_d[1] = angle2; // 頂点Bの角度

            pL->prev = pSet->pEnemyShotHead->prev;
            pL->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pL;
            pSet->pEnemyShotHead->prev = pL;
        }
    }

    // --------------------------------------------------------
    // 全弾の更新処理 (毎フレーム実行)
    // --------------------------------------------------------
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {

        // 1. 円環の弾 (小玉・青)
        if (pShot->kind == img_enemyShotSmallBall[4]) {
            pShot->param_d[0] += pShot->param_d[1];
            double r = 150.0;
            // フェーズ4: 収束開始時は半径を縮める
            if (c >= 300) {
                r = 150.0 - (c - 300) * 1.5;
                if (r < 0) r = 0;
            }
            pShot->x = cx + r * cos(pShot->param_d[0]);
            pShot->y = cy + r * sin(pShot->param_d[0]);
        }
        // 2. 五芒星の頂点 (中玉・赤)
        else if (pShot->kind == img_enemyShotMediumBall[0]) {
            pShot->param_d[0] += pShot->param_d[1];
            double r = 120.0;
            if (c >= 300) {
                r = 120.0 - (c - 300) * 1.2;
                if (r < 0) r = 0;
            }
            pShot->x = cx + r * cos(pShot->param_d[0]);
            pShot->y = cy + r * sin(pShot->param_d[0]);

            // フェーズ3: 頂点からの自機狙い攻撃 (c >= 120 && c < 300)
            if (c >= 120 && c < 300 && c % 2 == 0) {
                sEnemyShot* pSub = new sEnemyShot;
                pSub->x = pShot->x;
                pSub->y = pShot->y;
                // 自機狙い + ばらつき
                pSub->muki = atan2(player.y - pSub->y, player.x - pSub->x) + (GetRand(20) - 10) / 10.0 * DX_PI;
                pSub->speed = 2.5;
                pSub->kind = img_enemyShotSmallBall[0]; // 小玉・赤

                pSub->prev = pSet->pEnemyShotHead->prev;
                pSub->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = pSub;
                pSet->pEnemyShotHead->prev = pSub;
            }
        }
        // 3. 五芒星の辺 (短レーザー・白)
        else if (pShot->kind == img_enemyShotLaser[6]) {
            double angleA = pShot->param_d[0];
            double angleB = pShot->param_d[1];
            double r = 120.0;
            if (c >= 300) {
                r = 120.0 - (c - 300) * 1.2;
                if (r < 0) r = 0;
            }

            // 回転する頂点座標を再計算
            double xA = cx + r * cos(angleA);
            double yA = cy + r * sin(angleA);
            double xB = cx + r * cos(angleB);
            double yB = cy + r * sin(angleB);

            // レーザーの中心座標と向きを更新
            pShot->x = (xA + xB) / 2.0;
            pShot->y = (yA + yB) / 2.0;
            pShot->muki = atan2(yB - yA, xB - xA);

            // フェーズ3: 辺を伝う電流のような小弾 (c >= 120 && c < 300)
            if (c >= 120 && c < 300 && c % 4 == 0) {
                sEnemyShot* pSub = new sEnemyShot;
                // レーザー上を 0.0 ~ 1.0 の割合で移動させる
                double t = fmod((c - 120) * 0.04, 1.0);
                pSub->x = xA + (xB - xA) * t;
                pSub->y = yA + (yB - yA) * t;
                pSub->speed = 0.0; // 辺上に留まる（見た目の流れはtの増加で表現）
                pSub->kind = img_enemyShotSmallBall[6]; // 小玉・白

                pSub->prev = pSet->pEnemyShotHead->prev;
                pSub->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = pSub;
                pSet->pEnemyShotHead->prev = pSub;
            }
        }
        // 4. その他の弾（爆発の大玉など）のデフォルト移動処理
        else {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }

    // --------------------------------------------------------
    // フェーズ4: 収束・爆発 (c == 350)
    // --------------------------------------------------------
    if (c == 350) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);

        // 中心から全方向へ大玉・黄を放射
        for (int i = 0; i < 36; i++) {
            sEnemyShot* pExp = new sEnemyShot;
            pExp->x = cx;
            pExp->y = cy;
            pExp->muki = (2.0 * DX_PI * i) / 36.0;
            // GetRand(20) は 0~20 の整数を返すので、/10.0 で 0.0~2.0 のばらつき
            pExp->speed = 3.0 + GetRand(20) / 10.0;
            pExp->kind = img_enemyShotLargeBall[1]; // 大玉・黄

            pExp->prev = pSet->pEnemyShotHead->prev;
            pExp->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pExp;
            pSet->pEnemyShotHead->prev = pExp;
        }

        // 魔法陣マネージャー自体の生存を終了
        pSet->alive = 0;
    }
}

// ============================================================
// 敵本体のパターン (AI作成用テンポラリ関数)
// ============================================================
void EnemyPat_MagicCircle_Qwen()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 150.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // 敵本体はゆっくりと左右に揺れる
        enemy.x = 240.0 + 80.0 * sin(count * 0.015);
    }

    // パターンを反復させる (360フレーム周期で発動)
    if (count % 360 == 60) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMagicCircle;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 400; // 爆発まで十分な生存フレームを保証

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}