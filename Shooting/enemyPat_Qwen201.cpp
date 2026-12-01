// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <vector> // 座標の一時退避用に追加

// 弾幕：ボウリングモチーフ『10ピン・クラッシュ・パレード』
static void ShotBowling(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge); // 予告音

        // 状態初期化
        pSet->param_i[0] = 1; // state: 1=Setup, 2=Throw, 3=Crash, 4=Gutter
        pSet->param_i[1] = 0; // timer

        // レーンの壁 (左右) を生成
        for (int i = 0; i < 2; ++i) {
            sEnemyShot* pWall = new sEnemyShot;
            pWall->x = (i == 0) ? 60.0 : 420.0;
            pWall->y = 240.0;
            pWall->muki = DX_PI / 2.0; // 下向き
            pWall->speed = 1.5;
            pWall->kind = img_enemyShotLaser[3]; // シアン
            pWall->param_i[0] = 3; // isWall フラグ

            pWall->prev = pSet->pEnemyShotHead->prev;
            pWall->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pWall;
            pSet->pEnemyShotHead->prev = pWall;
        }

        // ピン10個の生成 (三角形フォーメーション)
        int pinPos[10][2] = {
            {0, 0},
            {-12, 14}, {12, 14},
            {-24, 28}, {0, 28}, {24, 28},
            {-36, 42}, {-12, 42}, {12, 42}, {36, 42}
        };
        for (int i = 0; i < 10; ++i) {
            sEnemyShot* pPin = new sEnemyShot;
            pPin->x = pSet->x + pinPos[i][0];
            pPin->y = pSet->y + pinPos[i][1];
            pPin->muki = DX_PI / 2.0;
            pPin->speed = 0.8; // ゆっくり降下
            pPin->kind = img_enemyShotSmallBall[6]; // 白
            pPin->param_i[0] = 1; // isPin フラグ

            pPin->prev = pSet->pEnemyShotHead->prev;
            pPin->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pPin;
            pSet->pEnemyShotHead->prev = pPin;
        }
    }

    int state = pSet->param_i[0];

    if (state == 1) {
        // セットアップ完了後、ボールを投球
        if (pSet->count > 60) {
            pSet->param_i[0] = 2; // Throw状態へ
            pSet->param_i[1] = 0; // timerリセット

            sEnemyShot* pBall = new sEnemyShot;
            pBall->x = 100.0;
            pBall->y = 460.0;
            pBall->kind = img_enemyShotLargeBall[4]; // 青
            pBall->param_i[0] = 2; // isBall フラグ
            pBall->param_d[0] = pBall->x; // startX
            pBall->param_d[1] = pBall->y; // startY
            pBall->param_d[2] = pSet->x;  // targetX
            pBall->param_d[3] = pSet->y;  // targetY
            pBall->param_d[4] = 90.0;     // 移動にかかるフレーム数
            pBall->param_d[5] = (GetRand(1) == 0) ? 1.0 : -1.0; // カーブ方向 (1:右, -1:左)

            pBall->prev = pSet->pEnemyShotHead->prev;
            pBall->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pBall;
            pSet->pEnemyShotHead->prev = pBall;
        }
    }
    else if (state == 2) {
        bool ballHit = false;
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;

        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 2) { // ボールの処理
                pShot->param_i[1]++;
                double t = (double)pShot->param_i[1] / pShot->param_d[4];
                if (t > 1.0) t = 1.0;

                // サインカーブ軌道で移動
                double amp = 30.0 * pShot->param_d[5];
                pShot->x = pShot->param_d[0] + (pShot->param_d[2] - pShot->param_d[0]) * t + amp * sin(t * DX_PI);
                pShot->y = pShot->param_d[1] + (pShot->param_d[3] - pShot->param_d[1]) * t;

                // ピンとの当たり判定
                sEnemyShot* pTarget = pSet->pEnemyShotHead->next;
                while (pTarget != pSet->pEnemyShotHead) {
                    if (pTarget->param_i[0] == 1) { // ピンであれば
                        double dx = pShot->x - pTarget->x;
                        double dy = pShot->y - pTarget->y;
                        if (dx * dx + dy * dy < 256.0) { // 距離16以内でヒット
                            ballHit = true;
                            pTarget->param_i[0] = 0; // ピン無効化フラグ
                        }
                    }
                    pTarget = pTarget->next;
                }

                // 画面端到達、またはヒットしたらボールの処理を終了
                if (t >= 1.0 || ballHit) {
                    pShot->param_i[0] = 0;
                    pShot->x = -1000.0; // メインルーチンによる画面外消去へ委ねる

                    if (ballHit) {
                        pSet->param_i[0] = 3; // Crash状態へ
                        pSet->param_i[1] = 0;
                        StopAndPlaySoundMem(sound_enemyShot_extreme);
                    }
                    else {
                        pSet->param_i[0] = 4; // Gutter状態へ
                        StopAndPlaySoundMem(sound_enemyShot_medium);
                    }
                }
            }
            pShot = pShot->next;
        }
    }
    else if (state == 3) {
        // クラッシュ処理
        if (pSet->param_i[1] == 0) {
            // ★修正点: 走査中にノードを追加すると無限ループになるため、座標を vector に一時退避させる
            std::vector<std::pair<double, double>> pinPositions;

            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                if (pShot->param_i[0] == 1) { // 生存していたピン
                    pinPositions.push_back({ pShot->x, pShot->y });
                    pShot->param_i[0] = 0;
                    pShot->x = -1000.0; // 元のピンは画面外へ飛ばして無効化
                }
                pShot = pShot->next;
            }

            // 退避させた座標を使って新しい弾を生成
            for (const auto& pos : pinPositions) {
                for (int i = 0; i < 6*3; ++i) {
                    sEnemyShot* pDebris = new sEnemyShot;
                    pDebris->x = pos.first;
                    pDebris->y = pos.second;
                    pDebris->muki = (DX_PI * 2.0 / 6.0/3) * i + GetRand(30) / 100.0;
                    pDebris->speed = 2.0 + GetRand(150) / 100.0;
                    pDebris->kind = img_enemyShotMediumBall[0]; // 赤
                    pDebris->param_i[0] = 0;

                    pDebris->prev = pSet->pEnemyShotHead->prev;
                    pDebris->next = pSet->pEnemyShotHead;
                    pSet->pEnemyShotHead->prev->next = pDebris;
                    pSet->pEnemyShotHead->prev = pDebris;
                }
            }

            // ドミノ倒し演出として、遅れて白の極小弾が波のように広がる
            for (int i = 0; i < 3; ++i) {
                sEnemyShot* pWave = new sEnemyShot;
                pWave->x = pSet->x;
                pWave->y = pSet->y;
                pWave->muki = GetRand(360) / 180.0 * DX_PI;
                pWave->speed = 1.0 + i * 0.5;
                pWave->kind = img_enemyShotSmallBall[6]; // 白
                pWave->param_i[0] = 0;

                pWave->prev = pSet->pEnemyShotHead->prev;
                pWave->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = pWave;
                pSet->pEnemyShotHead->prev = pWave;
            }
        }
        pSet->param_i[1]++;
    }
    else if (state == 4) {
        // ガター処理: 壁のレーザーをプレイヤーに向かって跳ね返らせる
        if (pSet->param_i[1] == 0) {
            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                if (pShot->param_i[0] == 3) { // Wall
                    pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->speed = 3.5*3; // 速くして脅威にする
                }
                pShot = pShot->next;
            }
        }
        pSet->param_i[1]++;
    }

    // 通常の移動処理 (ボールは既に特殊移動処理済みなので除外)
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] != 2) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン (AI作成用テンプレート名)
void EnemyPat_Bowling_Qwen()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // 敵は左右にゆっくりと正弦波移動
        enemy.x += 0.5 * sin(count / 60.0 * DX_PI);
    }

    // 発動タイミング
    if (count % 250 == 60) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotBowling;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 60.0; // ピンを出現させる基準位置
        pSet->kind = 0;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}