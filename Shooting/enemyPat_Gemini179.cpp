#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

#include "gv.h"
#include <cmath>

// 鵺符「鵺的スネークショー」の弾幕パターン
static void ShotSnakeShow(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // パターン開始時（count == 0）に全方位へスネークレーザーの構成弾を一括生成
    if (pEnemyShotSet->count == 0) {
        // 効果音の再生
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        int way = 20*2;       // 20WAYの放射
        int length = 16;    // 1つのスネークレーザーを構成する弾の数（数珠つなぎ）

        for (int w = 0; w < way; w++) {
            // 全方位に均等に角度を分散
            double base_angle = (2.0 * DX_PI / way) * w + pEnemyShotSet->muki;

            for (int l = 0; l < length; l++) {
                pEnemyShot = new sEnemyShot;

                // 初期位置は敵の発射位置
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;

                // 弾の種類と色を適切に設定
                // 中玉・小玉・鱗弾・菱形弾を組み合わせ、色は 0〜8（赤・黄・緑・シアン・青・マゼンタ・白・黒・橙）から循環
                int color_idx = (w + l) % 9;
                switch (l % 4) {
                case 0:
                    pEnemyShot->kind = img_enemyShotMediumBall[color_idx];
                    break;
                case 1:
                    pEnemyShot->kind = img_enemyShotSmallBall[color_idx];
                    break;
                case 2:
                    pEnemyShot->kind = img_enemyShotScale[color_idx];
                    break;
                case 3:
                    pEnemyShot->kind = img_enemyShotDiamond[color_idx];
                    break;
                }

                pEnemyShot->speed = 2.2;
                pEnemyShot->margin = 240;

                // パラメータの設定
                // param_d[0]: 基本放射角度
                // param_d[1]: 弾ごとの遅延フレーム（数珠つなぎの間隔）
                pEnemyShot->param_d[0] = base_angle;
                pEnemyShot->param_d[1] = (double)l * 2.5; // 2.5フレームずつ遅れて追従

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 各弾の移動・Uターン＆うねり軌道の更新処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 弾が発射されてからの実効時間（遅延を差し引く）
        double effective_time = (double)pShot->count - pShot->param_d[1];

        if (effective_time >= 0) {
            double base_angle = pShot->param_d[0];
            double speed = pShot->speed;

            // Uターン（旋回）ロジックの実装：
            // 発射後 35F 〜 115F の間、一定の角速度で約180度（π）方向転換する
            double turn_angle = 0.0;
            if (effective_time >= 35 && effective_time <= 115) {
                double t_turn = effective_time - 35;
                turn_angle = t_turn * 0.039; // 80F * 0.039 ≒ 3.12 (約180度)
            }
            else if (effective_time > 115) {
                turn_angle = 80.0 * 0.039; // Uターン完了後の角度を維持
            }

            // へにょりレーザー特有のうねり（サイン波）を合成
            double wave_amplitude = 0.35; // うねりの幅
            double wave_frequency = 0.1;  // うねりの周期
            double wave = wave_amplitude * sin(effective_time * wave_frequency);

            // 弾の進行方向の向き（muki）を正確に設定
            // 鱗弾や菱形弾などの向きがある弾が、綺麗に進行方向を向いて回転するようになります
            pShot->muki = base_angle + turn_angle + wave;

            // 座標の更新
            pShot->x += speed * cos(pShot->muki);
            pShot->y += speed * sin(pShot->muki);
        }
        else {
            // 発射遅延中の弾は発射位置（敵の位置）に待機させる
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = pEnemyShotSet->muki;
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_NueSnakeShow_Gemini()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 150.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // ぬえが画面上部を左右に移動
        enemy.x += 1.2 * (double)muki;
        if (enemy.x < 100.0 || enemy.x > 380.0) {
            muki *= -1;
        }
    }

    // 一定間隔でスネークショー弾幕セットを生成
    // GetRand(x) は 0 から x までの x+1 種類の整数を返す仕様に配慮
    if (count % 90 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnakeShow;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // プレイヤーの方向を基準にしつつ、ランダムなオフセットを加える（GetRand(20) は 0〜20 の21種類）
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x) + (double)(GetRand(20) - 10) / 40.0;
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