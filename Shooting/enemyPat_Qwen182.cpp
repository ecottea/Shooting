#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <cmath>

// 弾幕：インペリシャブルシューティング
static void ShotImperishableShooting(sEnemyShotSet* pEnemyShotSet)
{
    int c = pEnemyShotSet->count;

    // フェーズごとのフレーム数定義 (60FPS想定)
    const int T0 = 40; // 展開 (半径Rまで減速して停止)
    const int T1 = 60; // 待機 (1秒)
    const int T2 = 120; // 拡張 (R+f(i)まで、2秒)
    const int T3 = 120; // 収縮 (Rまで、2秒)
    const int T4 = 30; // 待機 (0.5秒)

    if (c == 0) {
        // 効果音再生
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        double base_angle = pEnemyShotSet->param_d[1];
        int color_idx = pEnemyShotSet->kind % 8; // 弾の色

        for (int i = 0; i < 160; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = base_angle + i * (2.0 * DX_PI / 160.0);
            pEnemyShot->margin = 240.0; // 画面外判定で消えないよう大きめに設定

            // f(i) := 25 * abs(i % 16 - 8)
            double fi = 25.0 * abs((i % 16) - 8);

            // 各弾にパラメータを保持させる
            pEnemyShot->param_d[0] = pEnemyShotSet->param_d[0]; // 目標半径 R
            pEnemyShot->param_d[1] = fi;                         // 拡張量 f(i)

            // 菱形弾をセット
            pEnemyShot->kind = img_enemyShotDiamond[color_idx];

            // リストへ追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double R = pShot->param_d[0];
        double fi = pShot->param_d[1];

        // メインルーチンで x += speed * cos(muki) が行われるため、
        // 速度の総和が移動距離になるようにフレームごとの速度を厳密に計算する
        if (c < T0) {
            // Phase 0: 高速で飛び出し、減速して半径Rで停止する
            double Vmax = 2.0 * R / (T0 + 1);
            pShot->speed = Vmax * (1.0 - (double)c / T0);
        }
        else if (c < T0 + T1) {
            // Phase 1: 1秒待機
            pShot->speed = 0.0;
        }
        else if (c < T0 + T1 + T2) {
            // Phase 2: 2秒かけて半径をR+f(i)にする (0から徐々に加速)
            int t = c - (T0 + T1);
            double A = 2.0 * fi / (120.0 * 119.0);
            pShot->speed = A * t;
        }
        else if (c < T0 + T1 + T2 + T3) {
            // Phase 3: 2秒かけて半径をRに戻す (0から徐々に加速)
            int t = c - (T0 + T1 + T2);
            double A = 2.0 * fi / (120.0 * 119.0);
            pShot->speed = -A * t;
        }
        else if (c < T0 + T1 + T2 + T3 + T4) {
            // Phase 4: 0.5秒待機
            pShot->speed = 0.0;
        }
        else {
            // Phase 5: 全ての弾の弾速を高速にする
            pShot->speed = 6.0;
        }

        pShot = pShot->next;
    }

    {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_ImperishableShooting_Qwen()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
    }

    // 敵の移動：ランダム性を排除した滑らかな8の字軌道
    double t = count * 0.008;
    enemy.x = 240.0 + 140.0 * sin(t);
    enemy.y = 150.0 + 70.0 * sin(t * 2.0);

    // 弾幕発生トリガー：480フレーム(約8秒)ごとの固定間隔
    // 弾幕の全フェーズ(370フレーム)が完全に終了し、弾が散りきるのを待ってから次を撃つことで詰みを防ぐ
    if (count % 250 == 30) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotImperishableShooting;

        // 敵の現在位置を中心に
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;

        // 半径Rと基準角度を位相(count)に基づいてスムーズに変化させる
        pEnemyShotSet->param_d[0] = 120.0 + 40.0 * sin(t * 0.5);
        pEnemyShotSet->param_d[1] = t * 0.3;
        pEnemyShotSet->kind = (count / 480) % 8; // 色を巡回

        // リストへの追加処理
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}