// enemyPat_ChristmasTree.cpp
// 弾幕：聖夜の樹冠（ツリー・イルミネーション）

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 双方向循環リストへ弾を追加するヘルパー
static sEnemyShot* AddEnemyShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// ------------------------------------------------------------
// 弾幕1：クリスマスツリー本体（樹冠・星・鉢・オーナメント＋散開）
// ------------------------------------------------------------
static void ShotChristmasTree(sEnemyShotSet* pEnemyShotSet)
{
    int c = pEnemyShotSet->count;
    double cx = pEnemyShotSet->x;
    double topY = pEnemyShotSet->y;

    // 役割定数 (param_i[0])
    // 0: 頂点の星（大玉）
    // 1: 星の輝き（菱形）
    // 2: 樹冠（緑鱗弾・緑菱形弾）
    // 3: 鉢・台座（橙カード弾）
    // 4: オーナメント（色変化する中玉）
    // 5: 派生攻撃弾（直射弾）

    if (c == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);

        // 1. 頂点の星（黄色大玉）
        {
            sEnemyShot* p = AddEnemyShot(pEnemyShotSet, cx, topY, DX_PI / 2.0, 0.0, img_enemyShotLargeBall[1]);
            p->param_i[0] = 0;
            p->param_d[0] = cx;
            p->param_d[1] = topY;
        }

        // 星の周りの輝き（黄色菱形弾 x 5）
        for (int i = 0; i < 5; i++) {
            double ang = -DX_PI / 2.0 + (2.0 * DX_PI * i) / 5.0;
            double tx = cx + 18.0 * cos(ang);
            double ty = topY + 18.0 * sin(ang);
            sEnemyShot* p = AddEnemyShot(pEnemyShotSet, cx, topY, ang, 0.0, img_enemyShotDiamond[1]);
            p->param_i[0] = 1;
            p->param_i[1] = i;
            p->param_d[0] = tx;
            p->param_d[1] = ty;
        }

        // 2. 樹冠（5段の三角錐シルエット：緑鱗弾と緑菱形弾）
        const int tiers = 5;
        for (int t = 0; t < tiers; t++) {
            double tierY = topY + 26.0 + t * 34.0;
            double halfW = 24.0 + t * 26.0;
            int numInRow = 5 + t * 2;

            for (int j = 0; j < numInRow; j++) {
                double ratio = (numInRow == 1) ? 0.0 : (-1.0 + 2.0 * j / (numInRow - 1));
                double tx = cx + ratio * halfW;
                // 枝先が少し垂れ下がるカーブを付与
                double ty = tierY + fabs(ratio) * 9.0;

                int shotKind = ((t + j) % 2 == 0) ? img_enemyShotScale[2] : img_enemyShotDiamond[2];
                sEnemyShot* p = AddEnemyShot(pEnemyShotSet, cx, topY, DX_PI / 2.0, 0.0, shotKind);
                p->param_i[0] = 2;
                p->param_i[1] = t;      // 段番号
                p->param_i[2] = j;      // 列インデックス
                p->param_d[0] = tx;     // 目標X
                p->param_d[1] = ty;     // 目標Y
            }
        }

        // 3. 鉢・台座（橙カード弾で台形ブロックを形成）
        double potTopY = topY + 26.0 + tiers * 34.0 + 4.0;
        for (int row = 0; row < 2; row++) {
            int cols = 5 - row;
            double py = potTopY + row * 14.0;
            for (int col = 0; col < cols; col++) {
                double px = cx + (col - (cols - 1) / 2.0) * 14.0;
                sEnemyShot* p = AddEnemyShot(pEnemyShotSet, cx, topY, DX_PI / 2.0, 0.0, img_enemyShotCard[8]);
                p->param_i[0] = 3;
                p->param_d[0] = px;
                p->param_d[1] = py;
            }
        }

        // 4. オーナメント（電飾：赤・黄・シアン・マゼンタ・白の中玉を内部に配置）
        const int ornColors[5] = { 0, 1, 3, 5, 6 };
        int ornIdx = 0;
        for (int t = 1; t < tiers; t++) {
            double tierY = topY + 26.0 + t * 34.0 - 11.0;
            double halfW = 14.0 + (t - 1) * 23.0;
            int countOrn = t + 1;
            for (int k = 0; k < countOrn; k++) {
                double ratio = (countOrn == 1) ? 0.0 : (-1.0 + 2.0 * k / (countOrn - 1));
                double ox = cx + ratio * halfW;
                double oy = tierY + fabs(ratio) * 4.0;

                int colIdx = ornColors[ornIdx % 5];
                sEnemyShot* p = AddEnemyShot(pEnemyShotSet, cx, topY, DX_PI / 2.0, 0.0, img_enemyShotMediumBall[colIdx]);
                p->param_i[0] = 4;
                p->param_i[1] = ornIdx;
                p->param_d[0] = ox;
                p->param_d[1] = oy;
                ornIdx++;
            }
        }
    }

    // イルミネーション点灯タイミングでの追加弾発射（フェーズ2：c = 90 〜 300）
    if (c >= 90 && c <= 300 && c % 70 == 20) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        int phaseStep = (c - 90) / 70;
        const int ornColors[5] = { 0, 1, 3, 5, 6 };

        sEnemyShot* pScan = pEnemyShotSet->pEnemyShotHead->next;
        while (pScan != pEnemyShotSet->pEnemyShotHead) {
            if (pScan->param_i[0] == 4) {
                // 一部のオーナメントから自機狙い＋左右の3way小玉を派生
                if ((pScan->param_i[1] + phaseStep) % 3 == 0) {
                    double baseAng = atan2(player.y - pScan->y, player.x - pScan->x);
                    int bulletColor = ornColors[(pScan->param_i[1] + phaseStep) % 5];
                    for (int w = -1; w <= 1; w++) {
                        sEnemyShot* pSub = AddEnemyShot(
                            pEnemyShotSet,
                            pScan->x,
                            pScan->y,
                            baseAng + w * 0.22,
                            1.85 + phaseStep * 0.2,
                            img_enemyShotSmallBall[bulletColor]
                        );
                        pSub->param_i[0] = 5;
                    }
                }
            }
            pScan = pScan->next;
        }
    }

    // 頂点の星からの放射攻撃（c = 160, 260）
    if (c == 160 || c == 260) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        int ways = 16;
        double offset = (c == 260) ? (DX_PI / ways) : 0.0;
        for (int i = 0; i < ways; i++) {
            double ang = offset + (2.0 * DX_PI * i) / ways;
            sEnemyShot* pStarShot = AddEnemyShot(
                pEnemyShotSet,
                cx,
                topY,
                ang,
                2.1,
                img_enemyShotDiamond[1]
            );
            pStarShot->param_i[0] = 5;
        }
    }

    // ツリー崩壊・散開の開始フレーム（c == 340）
    if (c == 340) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    // 全弾の更新ループ
    const int ornColors[5] = { 0, 1, 3, 5, 6 };
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int role = pShot->param_i[0];

        if (role == 5) {
            // 派生した攻撃弾は通常の等速直線運動
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else if (c < 70) {
            // フェーズ1：頂点から目標位置へ滑らかに展開（イージング）
            pShot->x += (pShot->param_d[0] - pShot->x) * 0.11;
            pShot->y += (pShot->param_d[1] - pShot->y) * 0.11;
            if (role == 1) {
                pShot->muki = atan2(pShot->y - topY, pShot->x - cx);
            }
            else if (role == 2) {
                // 葉の弾は外向きに少し傾ける
                pShot->muki = DX_PI / 2.0 + (pShot->param_d[0] - cx) * 0.004;
            }
            else {
                pShot->muki = DX_PI / 2.0;
            }
        }
        else if (c < 340) {
            // フェーズ2：ツリー形状を維持しつつイルミネーション演出
            if (role == 0) {
                // 頂点の星：ゆっくり自転
                pShot->x = pShot->param_d[0];
                pShot->y = pShot->param_d[1];
                pShot->muki += 0.04;
            }
            else if (role == 1) {
                // 星の輝き：頂点の周囲を公転
                double ang = -DX_PI / 2.0 + (2.0 * DX_PI * pShot->param_i[1]) / 5.0 + (c - 70) * 0.03;
                double r = 18.0 + 3.0 * sin((c - 70) * 0.12);
                pShot->x = cx + r * cos(ang);
                pShot->y = topY + r * sin(ang);
                pShot->muki = ang;
            }
            else if (role == 2) {
                // 樹冠：わずかに呼吸するように横揺れ
                double sway = sin((c - 70) * 0.05 + pShot->param_i[1] * 0.5) * 2.0;
                pShot->x = pShot->param_d[0] + sway;
                pShot->y = pShot->param_d[1];
            }
            else if (role == 3) {
                // 鉢・台座：固定
                pShot->x = pShot->param_d[0];
                pShot->y = pShot->param_d[1];
            }
            else if (role == 4) {
                // オーナメント：25フレームごとに電飾の色を切り替えて点滅表現
                pShot->x = pShot->param_d[0];
                pShot->y = pShot->param_d[1];
                int colorStep = ((c - 70) / 25 + pShot->param_i[1]) % 5;
                pShot->kind = img_enemyShotMediumBall[ornColors[colorStep]];
            }
        }
        else {
            // フェーズ3：ツリー崩壊・散開攻撃
            if (c == 340) {
                double dx = pShot->x - cx;
                double dy = pShot->y - (topY + 95.0);
                if (role == 0) {
                    // 頂点の星は自機方向へゆっくり迫る大弾に変化
                    pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->speed = 1.6;
                }
                else if (role == 3) {
                    // 鉢は真下〜扇状に落下
                    pShot->muki = DX_PI / 2.0 + dx * 0.012;
                    pShot->speed = 1.9;
                }
                else if (role == 4) {
                    // オーナメントは放射状に速めに散開
                    pShot->muki = atan2(dy, dx);
                    pShot->speed = 2.3;
                }
                else {
                    // 樹冠と星の輝きは外側・下方へほどけるように散開
                    double baseAng = atan2(dy, dx);
                    pShot->muki = baseAng + sin(pShot->param_i[1] * 0.7) * 0.18;
                    pShot->speed = 1.4 + (pShot->param_i[1] % 3) * 0.25;
                }
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 弾幕2：降雪演出（画面上部からゆらめきながら降り注ぐ白小玉）
// ------------------------------------------------------------
static void ShotSnowfall(sEnemyShotSet* pEnemyShotSet)
{
    int c = pEnemyShotSet->count;

    // 1サイクルの間、一定間隔で画面上部に雪を生成
    if (c < 420 && c % 4 == 0) {
        double sx = 12.0 + GetRand(456); // 画面幅480内のランダム位置
        double sy = -8.0;
        double spd = 0.95 + GetRand(75) / 100.0; // 0.95 ～ 1.70

        sEnemyShot* pSnow = AddEnemyShot(pEnemyShotSet, sx, sy, DX_PI / 2.0, spd, img_enemyShotSmallBall[6]);
        pSnow->param_d[0] = (GetRand(628) / 100.0); // ゆらぎの初期位相
        pSnow->param_d[1] = 0.35 + (GetRand(40) / 100.0); // 横揺れ振幅
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // サイン波で左右にゆらめきながら落下
        double vx = sin(pShot->count * 0.045 + pShot->param_d[0]) * pShot->param_d[1];
        double vy = pShot->speed;
        pShot->x += vx;
        pShot->y += vy;
        pShot->muki = atan2(vy, vx);

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体のパターン
// ------------------------------------------------------------
void EnemyPat_ChristmasTree_Gemini()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200; // 200固定
        muki = 1;
    }
    else {
        // ツリーの頂点付近で左右に小さく揺れながら待機
        enemy.x += 0.35 * (double)muki;
        if (enemy.x > 265.0) muki = -1;
        if (enemy.x < 215.0) muki = 1;
    }

    // 480フレーム周期でクリスマスツリー弾幕と降雪を展開
    if (count % 480 == 1) {
        // 1. ツリー本体セット生成
        sEnemyShotSet* pTreeSet = new sEnemyShotSet;
        pTreeSet->count = 0;
        pTreeSet->patternFunc = ShotChristmasTree;
        pTreeSet->x = enemy.x;
        pTreeSet->y = enemy.y + 16.0;
        pTreeSet->muki = DX_PI / 2.0;
        pTreeSet->kind = 0;
        pTreeSet->alive = 420; // ツリー全弾が画面外へ出るまでセット生存を保証

        pTreeSet->pEnemyShotHead = new sEnemyShot;
        pTreeSet->pEnemyShotHead->prev = pTreeSet->pEnemyShotHead;
        pTreeSet->pEnemyShotHead->next = pTreeSet->pEnemyShotHead;

        pTreeSet->prev = enemyShotSetHead.prev;
        pTreeSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pTreeSet;
        enemyShotSetHead.prev = pTreeSet;

        // 2. 降雪セット生成
        sEnemyShotSet* pSnowSet = new sEnemyShotSet;
        pSnowSet->count = 0;
        pSnowSet->patternFunc = ShotSnowfall;
        pSnowSet->x = 240.0;
        pSnowSet->y = 0.0;
        pSnowSet->muki = DX_PI / 2.0;
        pSnowSet->kind = 0;
        pSnowSet->alive = 460;

        pSnowSet->pEnemyShotHead = new sEnemyShot;
        pSnowSet->pEnemyShotHead->prev = pSnowSet->pEnemyShotHead;
        pSnowSet->pEnemyShotHead->next = pSnowSet->pEnemyShotHead;

        pSnowSet->prev = enemyShotSetHead.prev;
        pSnowSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSnowSet;
        enemyShotSetHead.prev = pSnowSet;
    }
}