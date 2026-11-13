#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：六花の鏡界（万華鏡モチーフ）
static void ShotKaleidoscope(sEnemyShotSet* pEnemyShotSet)
{
    // 5フレームごとに新しい弾のリングを生成し、連続した模様の流れを作る
    if (pEnemyShotSet->count % 5 == 0 && pEnemyShotSet->count <= 180) {
        // 初回のみ効果音を再生
        if (pEnemyShotSet->count == 0) {
            if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
            PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        }

        const int SYMMETRY = 6;
        const double ANGLE_STEP = DX_PI * 2.0 / SYMMETRY;

        // 【色彩の撹拌】
        // グローバルな count を使い、60フレーム(約1秒)ごとに色テーマを一斉に変更する
        // 0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ
        int color_cycle = (count / 60) % 6;
        int color_main = color_cycle;
        int color_sub = (color_cycle + 3) % 6; // 対照色を組み合わせて視認性を高める

        // 1. 鏡の枠（境界線）の表現
        // 高速で外側へ飛ぶ短レーザーを6方向に放出し続けることで、中心から伸びる「線」としての視覚効果を作る
        for (int i = 0; i < SYMMETRY; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = pEnemyShotSet->muki + i * ANGLE_STEP;
            pShot->speed = 8.0; // 高速で画面外へ
            pShot->kind = img_enemyShotLaser[color_main];
            pShot->margin = 100.0; // 画面外消去マージン

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }

        // 2. 中の破片（回転しながら広がる花弁）の表現
        // 角度を時間とともに少しずつずらす(rotation_offset)ことで、全体が螺旋状に回転しているように見せる
        double rotation_offset = pEnemyShotSet->count * 0.03; // 回転速度

        for (int i = 0; i < SYMMETRY; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;

            // 基本角度 + 回転オフセット + 対称角度
            pShot->muki = pEnemyShotSet->muki + rotation_offset + i * ANGLE_STEP;

            // 速度は遅めに設定し、レーザーの枠の内側でゆったりと広がる動きにする
            pShot->speed = 2.0;

            // 弾の種類：菱形弾と鱗弾を交互に使い、幾何学的な装飾性を高める
            if ((pEnemyShotSet->count / 5) % 2 == 0) {
                pShot->kind = img_enemyShotDiamond[color_sub];
            }
            else {
                pShot->kind = img_enemyShotScale[color_sub];
            }
            pShot->margin = 100.0;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // 弾の移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン（AI作成用）
void EnemyPat_Kaleidoscope_Qwen()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0; // やや中央寄りに配置
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        // 左右のゆっくりした移動（ホバリング感）
        enemy.x += 0.5 * (double)muki;
        if (enemy.x > 400.0 || enemy.x < 80.0) {
            muki *= -1;
        }
    }

    // 60フレーム(約1秒)ごとに万華鏡の1セットを展開
    // 1セットが内部で5フレーム刻みで弾を生成し続ける
    if (count % 60 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKaleidoscope;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // 万華鏡の中心軸をプレイヤー方向に向けることで、プレイヤーを巻き込むような対称性を作る
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        // kindには現在のcountを渡す（ShotKaleidoscope内での色変化の起点として利用可能）
        pEnemyShotSet->kind = count;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}