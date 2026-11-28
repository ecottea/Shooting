// enemyPat_Tmp.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// カード弾リング「反転カード・ゲート」
// 18枚のカード弾を半径90の円周上に配置し、
// 0.8秒間リングを回転させた後、外向きに加速させる。
// 時計回り・反時計回りを0.7秒間隔で交互に重ねる。
static void ShotCardGate(sEnemyShotSet* pEnemyShotSet)
{
    const int    N = 18*2;
    const double R = 90.0;
    const int    ROT_FRAMES = 48; // 0.8秒（60fps想定）
    const double ROT_SPEED = (20.0 * DX_PI / 180.0) / 60.0; // 20°/s
    const double INIT_SPEED = 40.0 / 60.0;                   // 40px/s
    const double ACCEL = 120.0 / (60.0 * 60.0);         // 120px/s^2
    const double MAX_SPEED = 220.0 / 60.0;                  // 220px/s

    const int idx = pEnemyShotSet->kind;

    // 偶数リング：時計回り、奇数リング：反時計回り
    const int dir = (idx % 2 == 0) ? 1 : -1;

    // 2リング目以降は半ピッチ（10°）ずらす
    const double offset = (idx % 2 == 0) ? 0.0 : (DX_PI / N);

    // 進行方向ごとに色を分ける（青 / マゼンタ）
    const int color = (idx % 2 == 0) ? 4 : 5;

    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        for (int i = 0; i < N; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            const double angle = offset + (2.0 * DX_PI * i) / N;

            pEnemyShot->x = pEnemyShotSet->x + R * cos(angle);
            pEnemyShot->y = pEnemyShotSet->y + R * sin(angle);

            // カードの長辺が接線方向になるように向きを設定
            pEnemyShot->muki = angle + DX_PI / 2.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotCard[color];

            // 弾ごとの現在の半径方向角度
            pEnemyShot->param_d[0] = angle;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double angle = pShot->param_d[0];
        
        if (pShot->count < ROT_FRAMES) {
            // 出現直後：その場でリング全体を回転
            angle += dir * ROT_SPEED;
            pShot->param_d[0] = angle;

            pShot->x = pEnemyShotSet->x + R * cos(angle);
            pShot->y = pEnemyShotSet->y + R * sin(angle);
            pShot->muki = angle + DX_PI / 2.0;
            pShot->speed = 0.0;
        }
        else {
            angle += dir * ROT_SPEED*1.5;
            pShot->param_d[0] = angle;

            // 回転終了後：外向きに加速
            if (pShot->count == ROT_FRAMES) {
                pShot->speed = INIT_SPEED;
            }
            else {
                pShot->speed += ACCEL;
                if (pShot->speed > MAX_SPEED) {
                    pShot->speed = MAX_SPEED;
                }
            }

            pShot->x += pShot->speed * cos(angle);
            pShot->y += pShot->speed * sin(angle);

            // 移動中もカードの長辺が進行方向に対して垂直になるよう更新
            pShot->muki = angle + DX_PI / 2.0;
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_CardOnly_DeepSeek()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 120.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) {
            muki *= -1;
        }
    }

    // 0.7秒（42フレーム）間隔でリングを追加
    if (count % 21 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;

        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotCardGate;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 600;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}