// enemyPat_Tmp.cpp
// ペンローズ・タイル（非周期菱形）をモチーフにした弾幕パターン
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 使える弾素材（抜粋）:
//   img_enemyShotDiamond[i]  : 菱形弾 (4.5x2.5) ← メインで使用
//   img_enemyShotSmallBall[i]: 小玉   (2.5x2.5) ← 細い菱形の補助
//   img_enemyShotMediumBall[i]: 中玉  (7.0x7.0) ← 太い菱形の強調
// 色: 0赤 1黄 2緑 3シアン 4青 5マゼンタ 6白 7黒 8橙

// ------------------------------------------------------------
// 弾幕パターン本体：非周期菱形カスケード
// ------------------------------------------------------------
static void ShotPenroseCascade(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 共通のリスト追加マクロ的処理を関数内で繰り返す
    auto AddShot = [&](double x, double y, double muki, double speed, int kind) {
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = x;
        pEnemyShot->y = y;
        pEnemyShot->muki = muki;
        pEnemyShot->speed = speed;
        pEnemyShot->kind = kind;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    };

    //----------------------------------------------------------
    // count == 0 : 第1波 太い菱形（72°系）5方向
    //----------------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 基準角度（プレイヤー方向 + わずかなランダム）
        double base = pEnemyShotSet->muki + (GetRand(20) - 10) / 180.0 * DX_PI;

        // 5回対称
        for (int dir = 0; dir < 5; dir++) {
            double main = base + dir * (72.0 / 180.0 * DX_PI);

            // 太い菱形を4頂点で近似（±36°と±12°で厚みを出す）
            const double thickOffset[4] = { -36.0, -12.0, 12.0, 36.0 };
            for (int i = 0; i < 4; i++) {
                double ang = main + thickOffset[i] / 180.0 * DX_PI;
                // 中玉で存在感を出し、菱形弾で形状を強調
                AddShot(pEnemyShotSet->x, pEnemyShotSet->y, ang, 1.65 + (dir % 2) * 0.15,
                    img_enemyShotMediumBall[5]);          // マゼンタ中玉
                AddShot(pEnemyShotSet->x, pEnemyShotSet->y, ang, 1.55 + (dir % 2) * 0.12,
                    img_enemyShotDiamond[5]);             // マゼンタ菱形弾
            }
        }
    }

    //----------------------------------------------------------
    // count == 12 : 第2波 細い菱形（36°系）を隙間に差し込む
    //----------------------------------------------------------
    if (pEnemyShotSet->count == 12) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        double base = pEnemyShotSet->muki + (GetRand(16) - 8) / 180.0 * DX_PI + 18.0 / 180.0 * DX_PI; // 半ステップずらす

        for (int dir = 0; dir < 5; dir++) {
            double main = base + dir * (72.0 / 180.0 * DX_PI);

            // 細い菱形：鋭角36°を意識した狭いオフセット
            const double thinOffset[4] = { -18.0, -6.0, 6.0, 18.0 };
            for (int i = 0; i < 4; i++) {
                double ang = main + thinOffset[i] / 180.0 * DX_PI;
                // 小玉 + 菱形弾で軽く鋭く
                AddShot(pEnemyShotSet->x, pEnemyShotSet->y, ang, 2.05 + (dir % 2) * 0.1,
                    img_enemyShotSmallBall[3]);           // シアン小玉
                AddShot(pEnemyShotSet->x, pEnemyShotSet->y, ang, 1.95 + (dir % 2) * 0.08,
                    img_enemyShotDiamond[3]);             // シアン菱形弾
            }
        }
    }

    //----------------------------------------------------------
    // count == 24 : 第3波 回転を加えた太い菱形（黄金比的タイミング）
    //----------------------------------------------------------
    if (pEnemyShotSet->count == 24) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // さらに18°回転 + わずかな揺らぎ
        double base = pEnemyShotSet->muki + 36.0 / 180.0 * DX_PI + (GetRand(12) - 6) / 180.0 * DX_PI;

        for (int dir = 0; dir < 5; dir++) {
            double main = base + dir * (72.0 / 180.0 * DX_PI);

            const double thickOffset[4] = { -40.0, -14.0, 14.0, 40.0 };
            for (int i = 0; i < 4; i++) {
                double ang = main + thickOffset[i] / 180.0 * DX_PI;
                AddShot(pEnemyShotSet->x, pEnemyShotSet->y, ang, 1.45 + (i % 2) * 0.2,
                    img_enemyShotDiamond[0]);             // 赤菱形弾
                // 中心付近を少し強調
                if (i == 1 || i == 2) {
                    AddShot(pEnemyShotSet->x, pEnemyShotSet->y, ang, 1.35,
                        img_enemyShotMediumBall[0]);      // 赤中玉
                }
            }
        }
    }

    //----------------------------------------------------------
    // count == 38 : 第4波 細い菱形の最終カスケード（隙間埋め）
    //----------------------------------------------------------
    if (pEnemyShotSet->count == 38) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        double base = pEnemyShotSet->muki + 54.0 / 180.0 * DX_PI + (GetRand(10) - 5) / 180.0 * DX_PI;

        for (int dir = 0; dir < 5; dir++) {
            double main = base + dir * (72.0 / 180.0 * DX_PI);

            // さらに細かいオフセットで密度を上げる
            const double thinOffset[6] = { -24.0, -12.0, -4.0, 4.0, 12.0, 24.0 };
            for (int i = 0; i < 6; i++) {
                double ang = main + thinOffset[i] / 180.0 * DX_PI;
                AddShot(pEnemyShotSet->x, pEnemyShotSet->y, ang, 2.25 + (dir % 3) * 0.08,
                    img_enemyShotDiamond[4]);             // 青菱形弾
            }
        }
    }

    //----------------------------------------------------------
    // 毎フレーム：全弾の移動
    //----------------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体パターン
// ------------------------------------------------------------
void EnemyPat_PenroseTile_Grok()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0+100;
        enemy.maxHp = enemy.hp = 200;   // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 左右にゆっくり往復
        enemy.x += 0.85 * (double)muki;
        if (count % 150 == 75) muki *= -1;

        // 画面端で折り返し
        if (enemy.x < 80.0) { enemy.x = 80.0;  muki = 1; }
        if (enemy.x > 400.0) { enemy.x = 400.0; muki = -1; }
    }

    // 一定間隔でカスケード弾幕セットを生成
    // 間隔を少し長めにして、1セットの4波がしっかり見えるようにする
    if (count % 45 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPenroseCascade;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        // プレイヤー方向を基準に（少し下方向補正）
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 90;   // 4波が終わるまで十分残す

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
