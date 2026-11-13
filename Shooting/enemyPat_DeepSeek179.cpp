#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// enemyPat_nue_snake_show.cpp
// 鵺符「鵺的スネークショー」実装
// enemyPat_sampleForAI.cpp の素材（img_enemyShotLaser 等）を利用

#include "gv.h"
#include <math.h>

// ============================================================
// へにょりレーザー（1本）を構成する弾の数
// ============================================================
static const int SNAKE_LASER_SEGMENTS = 10-7;

// ============================================================
// へにょりレーザー用の弾設定
// kind: img_enemyShotLaser のインデックス（色）
// param_i[0] : レーザーID（同じレーザーに属する弾を識別）
// param_i[1] : レーザー内の弾の順番（0 が先頭）
// param_i[2] : レーザーの種類（0: 直行, 1: 引き返し）
// param_d[0] : 目標角度（ラジアン）
// param_d[1] : 旋回速度（ラジアン/フレーム）
// param_d[2] : 停止フラグ（1.0 で停止中）
// param_d[3] : 停止後の経過フレーム
// ============================================================

// ============================================================
// 弾生成処理を ShotSnakeLaser に追加するため、
// 上記の ShotSnakeLaser を以下のように修正する。
// ============================================================
// ※ 実際には ShotSnakeLaser の冒頭に生成処理を入れる。
// 以下は修正版の ShotSnakeLaser（生成処理込み）。

static void ShotSnakeLaserWithSpawn(sEnemyShotSet* pEnemyShotSet)
{
    // ---- 弾の生成（初回のみ） ----
    if (pEnemyShotSet->count == 0) {
        // 効果音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        int laserId = pEnemyShotSet->param_i[0]; // 呼び出し側で設定したID
        // 32方向にレーザーを展開
        for (int dir = 0; dir < 32; dir++) {
            double baseAngle = dir * (2.0 * DX_PI / 32.0);

            // 2種類のレーザー（直行 / 引き返し）を、それぞれ位相をずらして発射
            for (int type = 0; type < 2; type++) {
                // 引き返しレーザーは少し角度をずらし、旋回方向も逆にする
                double angle = baseAngle;
                double turnSpeed = 0.02;
                if (type == 1) {
                    angle += 0.1; // 10度ずらす
                    turnSpeed = 0.015;
                }

                // レーザーを構成する弾を生成
                for (int seg = 0; seg < SNAKE_LASER_SEGMENTS; seg++) {
                    sEnemyShot* pShot = new sEnemyShot;
                    pShot->x = pEnemyShotSet->x;
                    pShot->y = pEnemyShotSet->y;
                    pShot->muki = angle;
                    pShot->speed = 2.0; // 初速
                    pShot->kind = img_enemyShotLaser[type == 0 ? 2 : 4]; // 緑系の色
                    pShot->margin = 100.0; // 画面外に出てもすぐ消えないように

                    pShot->param_i[0] = laserId;       // レーザーID
                    pShot->param_i[1] = seg;            // セグメント番号（0が先頭）
                    pShot->param_i[2] = type;           // 0:直行, 1:引き返し
                    pShot->param_d[0] = angle;          // 目標角度
                    pShot->param_d[1] = turnSpeed;      // 旋回速度
                    pShot->param_d[2] = 0.0;            // 停止フラグ
                    pShot->param_d[3] = 0.0;            // 停止後経過

                    // セグメント番号が大きいほど、発射位置を後ろにずらす
                    // （疑似的な追従を実現するため、少し後方に配置）
                    double offset = seg * 4.0;
                    pShot->x -= offset * cos(angle);
                    pShot->y -= offset * sin(angle);

                    // リストに追加
                    pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pShot->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                    pEnemyShotSet->pEnemyShotHead->prev = pShot;
                }
            }
        }
    }

    // ---- 弾の移動 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 全弾共通の旋回ロジック（先頭も後続も同様に動かす）
        double targetAngle = atan2(player.y - pShot->y, player.x - pShot->x);
        double diff = targetAngle - pShot->muki;
        while (diff > DX_PI)  diff -= 2.0 * DX_PI;
        while (diff < -DX_PI) diff += 2.0 * DX_PI;

        // 引き返しレーザーの停止・再加速処理
        if (pShot->param_i[2] == 1) {
            if (pShot->param_d[2] == 0.0) {
                pShot->speed *= 0.97;
                if (pShot->speed < 0.3) {
                    pShot->param_d[2] = 1.0;
                    pShot->speed = 0.0;
                }
            }
            else {
                pShot->param_d[3] += 1.0;
                if (pShot->param_d[3] > 30.0) {
                    pShot->speed += 0.05;
                    if (pShot->speed > 2.0) pShot->speed = 2.0;
                    pShot->muki += diff * 0.05;
                }
            }
        }
        else {
            // 直行レーザー
            pShot->muki += diff * pShot->param_d[1];
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_NueSnakeShow_DeepSeek()
{
    static int shotInterval;
    static int laserIdCounter;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 120.0;
        enemy.maxHp = enemy.hp = 200;
        shotInterval = 0;
        laserIdCounter = 0;
    }
    else {
        // ボスは左右にゆっくり移動
        enemy.x = 240.0 + 100.0 * sin(count * 0.02);
        enemy.y = 120.0 + 20.0 * sin(count * 0.05);
    }

    // 一定間隔でレーザーを発射
    if (count % 180 == 30) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotSnakeLaserWithSpawn;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0.0;
        pSet->kind = 0;
        pSet->alive = 600; // レーザーが消えるまでの保証フレーム
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // 発射された弾幕セットの初期化（弾の生成）
    // patternFunc 内で count == 0 のときに弾を生成する
    // ここでは EnemyPat_NueSnakeShow_DeepSeek 側で直接生成するのではなく、
    // ShotSnakeLaser 内で pEnemyShotSet->count == 0 をチェックして生成する。
    // （サンプルの ShotScatter と同様の構造）
}

