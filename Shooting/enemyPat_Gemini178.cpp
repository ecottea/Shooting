#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：カレイドスコープ・ヘキサゴン（万華鏡風6回対称弾幕）
static void ShotKaleidoscopeHexagon(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        // 予告音・発射音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 6回対称（6-way）のベース角度
        double base_angle = pEnemyShotSet->muki;
        int pattern_type = pEnemyShotSet->kind % 3; // バリエーション切り替え用

        // --- 1. 外枠フレーム（鏡の境界を表現する中玉・青） ---
        for (int i = 0; i < 6; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = base_angle + i * (2.0 * DX_PI / 6.0);

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // 外枠は少しゆっくり回転しながら広がる
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 1.6;

            // 弾の色一覧: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
            // img_enemyShotMediumBall[4] は青の中玉
            pEnemyShot->kind = img_enemyShotMediumBall[4];

            // パラメータに初期角度や角速度を保存（後続の軌道計算で使用）
            pEnemyShot->param_d[0] = angle; // 基準角度
            pEnemyShot->param_d[1] = 0.015; // 角速度（回転しながら広がる）

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- 2. 内側の色ガラス片（小玉・複数色による乱反射表現） ---
        // GetRand(x) は 0 から x までの x+1 種類の整数を返す
        int color_indices[] = { 0, 1, 3, 5, 6 }; // 赤、黄、シアン、マゼンタ、白

        for (int i = 0; i < 6; i++) {
            for (int j = 0; j < 3; j++) {
                pEnemyShot = new sEnemyShot;
                double angle = base_angle + i * (2.0 * DX_PI / 6.0) + (j * 0.15);

                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = angle;
                pEnemyShot->speed = 2.2 + j * 0.6 + GetRand(50) / 100.0;

                // 多彩な色ガラス片を表現するため、色を変えて配置
                int color_idx = color_indices[(i + j + GetRand(2)) % 5];
                pEnemyShot->kind = img_enemyShotSmallBall[color_idx];

                // 揺らぎ用のパラメータ
                pEnemyShot->param_d[0] = angle;
                pEnemyShot->param_d[1] = (j % 2 == 0) ? 1.0 : -1.0; // 偶奇で左右の揺らぎを反転

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 毎フレームの軌道更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 万華鏡特有の対称的な歪み・回転運動を極座標ベースの計算で演出
        int t = pEnemyShotSet->count;

        // 外枠と内側で異なる挙動をさせる（パラメータで判別）
        if (pShot->param_d[1] == 0.015) {
            // 外枠フレーム：緩やかに弧を描きながら広がる
            pShot->param_d[0] += 0.01;
            pShot->x += pShot->speed * cos(pShot->param_d[0]);
            pShot->y += pShot->speed * sin(pShot->param_d[0]);
        }
        else {
            // 内側の色ガラス片：サイン波の揺らぎを加えてカチカチと組み換わるような軌道に
            double base_ang = pShot->param_d[0];
            double dir = pShot->param_d[1];

            // 時間経過とともに角度が対称的にうねる
            double current_muki = base_ang + dir * sin(t * 0.05) * 0.3;
            pShot->x += pShot->speed * cos(current_muki);
            pShot->y += pShot->speed * sin(current_muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Kaleidoscope_Gemini()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 170.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 画面上部を優雅に移動
        enemy.x += 0.8 * (double)muki;
        if (count % 160 == 80) muki *= -1;
    }

    // 一定間隔で万華鏡弾幕セットを生成
    if (count % 35 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKaleidoscopeHexagon;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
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