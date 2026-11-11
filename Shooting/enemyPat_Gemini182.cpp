#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <cstdlib>
#include <algorithm>

// 弾幕：インペリシャブルシューティング（基本パターン）
static void ShotImperishableShooting(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    int c = pEnemyShotSet->count;

    // パラメータの取得（中心座標、半径R、基準角度）
    double cx = pEnemyShotSet->param_d[0];
    double cy = pEnemyShotSet->param_d[1];
    double R = pEnemyShotSet->param_d[2];
    double base_angle = pEnemyShotSet->param_d[3];

    if (c == 0) {
        // 効果音の再生
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 1. 高速な菱形の160way全方位弾を生成
        for (int i = 0; i < 160; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->margin = 240.0; // 画面外判定で消えないように設定
            pEnemyShot->kind = img_enemyShotDiamond[i % 9]; // 菱形弾の色を循環使用

            double angle = base_angle + (double)i * (2.0 * DX_PI / 160.0);
            pEnemyShot->muki = angle;
            pEnemyShot->param_i[0] = i;     // インデックスiを保持
            pEnemyShot->param_d[0] = 0.0;   // 現在の半径

            // 初期位置は中心
            pEnemyShot->x = cx;
            pEnemyShot->y = cy;

            // リストへ追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 各弾の状態・位置更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int i = pShot->param_i[0];
        double angle = pShot->muki;
        double r = 0.0;

        if (c < 60) {
            // 1. 高速な全方位弾を撃って、減速させ、半径Rで停止する (0〜59フレーム / 約1秒)
            double t = (double)c / 60.0;
            r = R * (1.0 - (1.0 - t) * (1.0 - t));
            pShot->param_d[0] = r;
        }
        else if (c < 120) {
            // 2. 1秒待機 (60〜119フレーム)
            r = R;
            pShot->param_d[0] = r;
        }
        else if (c < 240) {
            // 4. 2秒かけて、i番目の弾の半径を R + f(i) にする (120〜239フレーム)
            // f(i) := 25 * abs(i % 16 - 8)
            double t = (double)(c - 120) / 120.0;
            double ease = t * t;
            double f_i = 25.0 * (double)abs((i % 16) - 8);
            double target_r = R + f_i;
            r = R + (target_r - R) * ease;
            pShot->param_d[0] = r;
        }
        else if (c < 360) {
            // 5. 2秒かけて、全ての弾の半径を R に戻す (240〜359フレーム)
            double t = (double)(c - 240) / 120.0;
            double ease = t * t;
            double f_i = 25.0 * (double)abs((i % 16) - 8);
            double start_r = R + f_i;
            r = start_r + (R - start_r) * ease;
            pShot->param_d[0] = r;
        }
        else if (c < 390) {
            // 6. 0.5秒待機する (360〜389フレーム)
            r = R;
            pShot->param_d[0] = r;
        }
        else {
            // 7. 全ての弾の弾速を高速にする (c >= 390)
            if (c == 390) {
                pShot->speed = 2.0;
            }
            pShot->speed += 0.15;
            if (pShot->speed > 6.5) pShot->speed = 6.5;

            pShot->x += pShot->speed * cos(angle);
            pShot->y += pShot->speed * sin(angle);

            pShot = pShot->next;
            continue;
        }

        pShot->x = cx + r * cos(angle);
        pShot->y = cy + r * sin(angle);

        pShot = pShot->next;
    }
}

// 敵本体のパターン（ランダムを排除し、規則的で確実に避けられる設計）
void EnemyPat_ImperishableShooting_Gemini()
{
    static int next_shot_count;
    static int pattern_index;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 90.0;
        enemy.maxHp = enemy.hp = 200; // HPは200から変更しないこと
        next_shot_count = 0;
        pattern_index = 0;
    }

    // 一定の間隔（240フレーム＝4秒）で規則正しく基本パターンを生成し、画面上に弾が溢れて詰まるのを防ぐ
    if (count >= next_shot_count) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotImperishableShooting;

        // ランダムを使わず、pattern_indexに応じて位置を中央・左・右へ綺麗にローテーション
        double cx = 240.0;
        double cy = 90.0+100;
        int pos_type = pattern_index % 3;
        if (pos_type == 1) {
            cx = 160.0; // 左側
        }
        else if (pos_type == 2) {
            cx = 320.0; // 右側
        }

        pEnemyShotSet->x = cx;
        pEnemyShotSet->y = cy;

        // 半径Rも固定値（90.0）にして挙動を完全に見切れるようにする
        double R = 90.0;

        // 基準角度も規則的に一定量（0.25ラジアン）ずつ回転させる
        double base_angle = (double)pattern_index * 0.25;

        // パラメータの設定
        pEnemyShotSet->param_d[0] = cx;
        pEnemyShotSet->param_d[1] = cy;
        pEnemyShotSet->param_d[2] = R;
        pEnemyShotSet->param_d[3] = base_angle;
        pEnemyShotSet->muki = base_angle;
        pEnemyShotSet->kind = pattern_index;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        // 次の発射までの間隔を固定（240フレーム）にして、安全に避けられる猶予を確保
        next_shot_count = count + 240-20;
        pattern_index++;
    }

    // 敵本体は滑らかに左右に移動
    enemy.x = 240.0 + 80.0 * sin((double)count * 0.02);
    enemy.y = 90.0;
}