// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：スピン・カード・デス・ルーレット
static void ShotSpinCardRoulette(sEnemyShotSet* pEnemyShotSet)
{
    // 初回のみ弾を生成
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        int ring_id = pEnemyShotSet->param_i[0]; // 0:外側円環, 1:内側円環
        int num_cards = 36+10; // 36枚（10度ごと）
        double start_radius = (ring_id == 0) ? 220.0*1.5 : 160.0*1.5;
        double rotate_speed = (ring_id == 0) ? 0.04 : -0.05; // 外側は時計回り、内側は反時計回り
        int color = (ring_id == 0) ? 4 : 0; // 外側:青(4), 内側:赤(0)

        for (int i = 0; i < num_cards; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            double angle = (DX_PI * 2.0 / num_cards) * i;

            // 初期位置は円環上
            pEnemyShot->x = pEnemyShotSet->x + start_radius * cos(angle);
            pEnemyShot->y = pEnemyShotSet->y + start_radius * sin(angle);

            // カードの向き：円環の中心を向く角度(angle + PI)を基準とする
            // デフォルトのカード弾(幅10x高さ14)は、この向きだと長辺(10)が半径方向、短辺(14)が円周方向になり「厚み14の壁」状態となる
            pEnemyShot->muki = angle + DX_PI;
            pEnemyShot->speed = 0.0; // 移動は自前で計算するため0

            pEnemyShot->kind = img_enemyShotCard[color];
            pEnemyShot->margin = 240;

            // 各弾のパラメータに初期状態を保存
            pEnemyShot->param_d[0] = angle;          // 初期角度
            pEnemyShot->param_d[1] = rotate_speed;   // 回転速度
            pEnemyShot->param_d[2] = start_radius;   // 初期半径

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 弾の更新処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 半径を毎フレーム 0.6 ずつ縮小させる
        double current_radius = pShot->param_d[2] - pEnemyShotSet->count * 0.6;

        if (current_radius < 20.0) {
            // 中心に到達しすぎた弾は、画面外へ飛ばしてメインルーチンの消去処理に任せる
            pShot->x = -1000.0;
            pShot->y = -1000.0;
        }
        else {
            double angle = pShot->param_d[0];
            double rotate = pShot->param_d[1] * pEnemyShotSet->count;

            // 現在の半径と角度から座標を再計算
            pShot->x = pEnemyShotSet->x + current_radius * cos(angle);
            pShot->y = pEnemyShotSet->y + current_radius * sin(angle);

            // カードの向き：中心を向きつつ、指定速度で回転させる
            // 回転が PI/2 (90度) に近づくにつれ、短辺(14)が半径方向、長辺(10)が円周方向となり「厚み10の隙間」状態になる
            pShot->muki = angle + DX_PI + rotate;
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_CardOnly_Qwen() // AI が作成する場合、名前は void EnemyPat_CardOnly_Qwen() にすること。
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+190;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 300フレームごとに外側円環を展開
    if (count % 300 == 1) {
        sEnemyShotSet* pSet0 = new sEnemyShotSet;
        pSet0->count = 0;
        pSet0->patternFunc = ShotSpinCardRoulette;
        pSet0->x = enemy.x;
        pSet0->y = enemy.y + 10.0;
        pSet0->kind = shot_count++;
        pSet0->param_i[0] = 0; // ring_id = 0 (外側)

        pSet0->pEnemyShotHead = new sEnemyShot;
        pSet0->pEnemyShotHead->prev = pSet0->pEnemyShotHead;
        pSet0->pEnemyShotHead->next = pSet0->pEnemyShotHead;

        pSet0->prev = enemyShotSetHead.prev;
        pSet0->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet0;
        enemyShotSetHead.prev = pSet0;
    }

    // 150フレームずらして内側円環を展開（位相をずらすことで、隙間が重なるタイミングを複雑にする）
    if (count % 300 == 150) {
        sEnemyShotSet* pSet1 = new sEnemyShotSet;
        pSet1->count = 0;
        pSet1->patternFunc = ShotSpinCardRoulette;
        pSet1->x = enemy.x;
        pSet1->y = enemy.y + 10.0;
        pSet1->kind = shot_count++;
        pSet1->param_i[0] = 1; // ring_id = 1 (内側)

        pSet1->pEnemyShotHead = new sEnemyShot;
        pSet1->pEnemyShotHead->prev = pSet1->pEnemyShotHead;
        pSet1->pEnemyShotHead->next = pSet1->pEnemyShotHead;

        pSet1->prev = enemyShotSetHead.prev;
        pSet1->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet1;
        enemyShotSetHead.prev = pSet1;
    }
}