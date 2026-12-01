// enemyPat_Bowling.cpp
// ボウリングをモチーフにした弾幕パターン（ストライク・レーン）
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ボウリング（ボール＋ピン＋レーン）
static void ShotBowling(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 初期化（1回だけ）
    if (pEnemyShotSet->count == 0) {
        // 予告音
        StopAndPlaySoundMem(sound_enemyCharge);

        //--------------------------------------------------
        // 1. レーン（左右のガイド：菱形弾を縦に並べて静止）
        //--------------------------------------------------
        for (int side = 0; side < 2; side++) {
            double laneX = (side == 0) ? 155.0 : 325.0;
            for (int i = 0; i < 6; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = laneX;
                pEnemyShot->y = 80.0 + i * 55.0;
                pEnemyShot->muki = DX_PI / 2.0;
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotDiamond[3]; // シアン
                pEnemyShot->param_i[0] = 2; // 種別：レーン
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        //--------------------------------------------------
        // 2. ピン（小玉を10本の三角形に配置）
        //--------------------------------------------------
        const double pinBaseX = 240.0;
        const double pinBaseY = 295.0;
        const double sp = 17.0; // ピン間隔

        // ボウリングの標準配置（1が先頭）
        // 行：  1
        //      2 3
        //     4 5 6
        //    7 8 9 10
        double pinPos[10][2] = {
            { 0.0,       0.0 },           // 1
            {-sp,        sp }, { sp,  sp }, // 2 3
            {-2 * sp,    2 * sp }, { 0.0, 2 * sp }, { 2 * sp, 2 * sp }, // 4 5 6
            {-3 * sp,    3 * sp }, {-sp, 3 * sp }, { sp, 3 * sp }, { 3 * sp, 3 * sp } // 7 8 9 10
        };

        for (int i = 0; i < 10; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pinBaseX + pinPos[i][0];
            pEnemyShot->y = pinBaseY + pinPos[i][1];
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 白
            pEnemyShot->param_i[0] = 0; // 種別：ピン
            pEnemyShot->param_i[1] = i;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        //--------------------------------------------------
        // 3. ボール（中玉を密集させて円形に固める）
        //--------------------------------------------------
        const int ballNum = 14*2;
        for (int i = 0; i < ballNum; i++) {
            double angle = (double)i / ballNum * 2.0 * DX_PI;
            double r = 10.0 + (GetRand(10)); // 少しばらけさせる
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 240.0 + r * cos(angle);
            pEnemyShot->y = 55.0 + r * sin(angle) * 0.6; // 少し縦に潰してボール感
            pEnemyShot->muki = DX_PI / 2.0; // 真下
            pEnemyShot->speed = 1.75;
            pEnemyShot->kind = img_enemyShotMediumBall[0]; // 赤
            pEnemyShot->param_i[0] = 1; // 種別：ボール
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 発射音
        StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    //--------------------------------------------------
    // 毎フレームの更新
    //--------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {

        // ストライク発生タイミング（ボールがピンに到達する頃）
        // ボール初期y≈55、速度1.75 → 約140フレームでy≈300付近
        if (pEnemyShotSet->count == 138) {
            if (pShot->param_i[0] == 0) { // ピン
                // 中心から外側へ放射状に飛ばす
                double dx = pShot->x - 240.0;
                double dy = pShot->y - 295.0;
                double ang = atan2(dy, dx);
                // ランダムなブレを加える
                ang += (GetRand(70) - 35) / 180.0 * DX_PI;
                pShot->muki = ang;
                pShot->speed = 2.8 + GetRand(120) / 100.0;
                pShot->kind = img_enemyShotSmallBall[1]; // 黄に変化（倒れた感）
            }
            else if (pShot->param_i[0] == 1) { // ボール
                // ボールも少し崩れて広がる
                pShot->muki += (GetRand(90) - 45) / 180.0 * DX_PI;
                pShot->speed = 1.4 + GetRand(80) / 100.0;
            }
            else if (pShot->param_i[0] == 2) { // レーン
                // レーンも下へ流して消す
                pShot->speed = 3.5;
                pShot->muki = DX_PI / 2.0;
            }
        }

        // 移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }

    // ストライク音
    if (pEnemyShotSet->count == 138) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);
    }
}

// 敵本体のパターン
void EnemyPat_Bowling_Grok()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // わずかに左右に揺れる
        enemy.x = 240.0 + 18.0 * sin(count / 70.0);
    }

    // 一定間隔でボウリングパターンを発動
    if (count % 220 == 30) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBowling;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 420; // パターンが完了するまで十分長く生存させる

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}