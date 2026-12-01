// bowling.cpp
// ボウリング「ストライク・レーン」
// レーン奥のピン三角形に大玉ボールが直進して当たり、ピンが四方へ弾け飛ぶ

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 素材の選び方:
//  ボール: 大玉(20.0x20.0) 黒(7) … ボウリングボールらしい大きく重い玉
//  ピン: 中楕円弾(10.5x7.0) 白(6) … ピンの縦長で白いシルエット
//  回転表現: 小玉(2.5x2.5) 白(6) … ボールの周りを回る小さな光で回転を見せる
//  レーン端 / ガター: 鱗弾(4.0x3.0) シアン(3) … 細かく並べてレーンの両端のラインにする
//  弾の種類と半径一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)、カード弾(7.0x5.0)
//  弾の色一覧: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙

static void ShotBowling(sEnemyShotSet* pEnemyShotSet)
{
    const double PIN_DX = 18.0;
    const double PIN_DY = 16.0;
    const double PIN_BASE_Y = 170.0;
    const int HIT_FRAME = 95;
    const double BALL_SPEED = 1.8;
    const double BALL_START_Y = 10.0;

    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // --- ピン: 1 + 2 + 3 + 4 = 10本の三角形 ---
        for (int row = 0; row < 4; row++) {
            for (int col = 0; col <= row; col++) {
                sEnemyShot* pEnemyShot = new sEnemyShot;
                double px = pEnemyShotSet->x + (col - row * 0.5) * PIN_DX;
                double py = pEnemyShotSet->y + PIN_BASE_Y + row * PIN_DY;
                pEnemyShot->x = px;
                pEnemyShot->y = py;
                pEnemyShot->muki = 0.0;
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotMediumOval[6];

                // param_i[0]: 役割 0=ピン
                // param_i[1]: 行, param_i[2]: 列, param_i[3]: 拡散済みフラグ
                pEnemyShot->param_i[0] = 0;
                pEnemyShot->param_i[1] = row;
                pEnemyShot->param_i[2] = col;
                pEnemyShot->param_i[3] = 0;
                pEnemyShot->param_d[0] = px;
                pEnemyShot->param_d[1] = py;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        // --- ボール: 大玉1発 ---
        {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y + BALL_START_Y;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = BALL_SPEED;
            pEnemyShot->kind = img_enemyShotLargeBall[7];
            pEnemyShot->param_i[0] = 1; // 1=ボール

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- 回転表現: ボールの周りを回る小玉3つ ---
        for (int k = 0; k < 3; k++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y + BALL_START_Y;
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6];
            pEnemyShot->param_i[0] = 4; // 4=回転衛星
            pEnemyShot->param_d[2] = k * 2.094; // 角度オフセット (120度ずつ)
            pEnemyShot->param_d[3] = 22.0; // 軌道半径

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- レーン端: 左右に鱗弾を並べる ---
        for (int side = -1; side <= 1; side += 2) {
            for (int j = 0; j < 9; j++) {
                sEnemyShot* pEnemyShot = new sEnemyShot;
                double gx = pEnemyShotSet->x + side * 55.0;
                double gy = pEnemyShotSet->y + 20.0 + j * 18.0;
                pEnemyShot->x = gx;
                pEnemyShot->y = gy;
                pEnemyShot->muki = 0.0;
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotScale[3];
                pEnemyShot->param_i[0] = 2; // 2=レーン端
                pEnemyShot->param_i[1] = side; // -1=左, +1=右
                pEnemyShot->param_d[0] = gx;
                pEnemyShot->param_d[1] = gy;
                pEnemyShot->muki = DX_PI / 2;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // ピン: 当たるまでは静止、当たったら四方へ弾け飛ぶ
            if (pEnemyShotSet->count < HIT_FRAME) {
                pShot->x = pShot->param_d[0];
                pShot->y = pShot->param_d[1];
            }
            else {
                if (pShot->param_i[3] == 0) {
                    pShot->param_i[3] = 1;
                    double ballX = pEnemyShotSet->x;
                    double ballY = pEnemyShotSet->y + BALL_START_Y + BALL_SPEED * HIT_FRAME;
                    double baseMuki = atan2(pShot->y - ballY, pShot->x - ballX);
                    // GetRand(x) は 0 以上 x 以下の x+1 種類を返すので、-20〜+20 にするには GetRand(40)-20
                    pShot->muki = baseMuki + (GetRand(40) - 20) / 180.0 * DX_PI;
                    // GetRand(100) は 0〜100 なので 0.0〜1.0 のばらつきになる
                    pShot->speed = 1.2 + GetRand(100) / 100.0;
                }
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
                pShot->speed *= 0.99;
            }
        }
        else if (pShot->param_i[0] == 1) {
            // ボール: ピンを抜ける少し先まで直進して止まる
            if (pEnemyShotSet->count < HIT_FRAME + 40) {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }
        else if (pShot->param_i[0] == 4) {
            // 回転衛星: ボール中心の周りを回る。ボールが止まった後はその位置で回り続ける
            int ballCount = pEnemyShotSet->count;
            if (ballCount > HIT_FRAME + 40) ballCount = HIT_FRAME + 40;
            double cx = pEnemyShotSet->x;
            double cy = pEnemyShotSet->y + BALL_START_Y + BALL_SPEED * ballCount;
            double ang = pEnemyShotSet->count * 0.18 + pShot->param_d[2];
            pShot->x = cx + pShot->param_d[3] * cos(ang);
            pShot->y = cy + pShot->param_d[3] * sin(ang);
        }
        else if (pShot->param_i[0] == 2) {
            // レーン端: 途中から内側へ少し寄り、安全地帯を狭める
            if (pEnemyShotSet->count >= 60 && pEnemyShotSet->count < 120) {
                pShot->x += -pShot->param_i[1] * 0.12;
            }
            if (pEnemyShotSet->count >= 120)pShot->y+=1;
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Bowling_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 240フレームごとに1投分を撃つ。レーン中心を少しずつずらして変化をつける
    if (count % 240 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBowling;
        // shot_count % 3 は 0〜2、-1〜+1 にずらす
        double laneOffset = (double)((shot_count % 3) - 1) * 40.0;
        pEnemyShotSet->x = enemy.x + laneOffset;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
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