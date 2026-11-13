#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  ナックルボール弾幕：無回転ナックル
//  考え方：
//    ・本体は大玉1発。最初はゆっくり素直に飛ぶ
//    ・周りに小玉＝空気の乱れ、中玉＝沈む直前の予兆を添える
//    ・途中で1回だけ唐突に真下へ沈む。ここがナックルボールらしさ
//  新しい弾種は使わず、既存の弾の組み合わせと動きだけで表現する
//  count のインクリメントや画面外の弾の消去はメインルーチン側で行うため、
//  ここでは行わない
// ============================================================
static void ShotKnuckle(sEnemyShotSet* pEnemyShotSet)
{
    // 弾の役割
    //  param_i[0] : 0 = 本体(大玉) / 1 = 乱れ(小玉) / 2 = 予兆(中玉)
    //  本体のみ使用
    //  param_i[1] : 沈むフレーム（生成時に決定）
    //  param_i[2] : 沈んだ後の横ブレ方向 (-1 = 左寄り / +1 = 右寄り)
    //  param_d[0] : 基準となる向き（ブレの中心）

    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // GetRand(x) は 0 以上 x 以下の x+1 種類の整数を返すので注意
        // 沈むタイミングは 55〜75フレーム後に1回だけ
        const int dropFrame = 55 + GetRand(20);

        // ---- 本体：大玉1発 ----
        {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki;
            pEnemyShot->speed = 1.7;

            // 弾の種類一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
            // 弾の色一覧:   0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
            // 本体は白の大玉。ボールらしく、画面でも一番目立つ色にする
            pEnemyShot->kind = img_enemyShotLargeBall[6];

            pEnemyShot->param_i[0] = 0;
            pEnemyShot->param_i[1] = dropFrame;
            pEnemyShot->param_i[2] = (GetRand(1) == 0) ? -1 : 1;
            pEnemyShot->param_d[0] = pEnemyShotSet->muki;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---- 乱れ：小玉4発 ----
        // 空気の乱れを表す添え弾。本体より速く、少しだけ向きをずらして飛ばす
        // 当てるための弾ではなく、本体の軌道が読みにくく見えるためのノイズ役
        for (int i = 0; i < 4*5; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // GetRand(80) は 0〜80 なので、-40〜+40 度の範囲でばらける
            pEnemyShot->muki = pEnemyShotSet->muki + (GetRand(80) - 40) / 180.0 * DX_PI;
            // GetRand(80) は 0〜80 なので、速度は 2.6〜3.4
            pEnemyShot->speed = 2.6 + GetRand(80) / 100.0;

            // シアンの小玉。空気の流れっぽく、本体と色で区別する
            pEnemyShot->kind = img_enemyShotSmallBall[3];

            pEnemyShot->param_i[0] = 1;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---- 予兆：中玉3発 ----
        // 本体より少し先を扇状に飛ぶ。沈む直前に「なんか来そう」という気配だけ残す
        // 本体そのものの予告にはせず、弱めの予兆に留める
        for (int i = -3; i <= 3; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // 中央・左・右へ扇状に広げる。i = 0,1,2 -> -0.18, 0, +0.18 rad
            pEnemyShot->muki = pEnemyShotSet->muki + i * 0.18/2;
            pEnemyShot->speed = 2.3;

            // 橙の中玉。予兆として少し目立たせる
            pEnemyShot->kind = img_enemyShotMediumBall[8];

            pEnemyShot->param_i[0] = 2;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ---- 毎フレームの移動 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 本体：大玉
            const int dropFrame = pShot->param_i[1];

            if (pShot->count < dropFrame) {
                // 沈む前：基準方向の周りで小さく揺れるだけ。素直に飛ぶように見せる
                pShot->muki = pShot->param_d[0] + sin(pShot->count * 0.18) * 0.05;
            }
            else if (pShot->count == dropFrame) {
                // 沈む瞬間：1回だけ唐突に真下方向へ向きを変え、加速する
                // 完全に真下ではなく、生成時に決めた方向へ少しだけ寄せる
                pShot->param_d[0] = DX_PI / 2.0 + pShot->param_i[2] * 0.22;
                pShot->speed = 3.4;
                pShot->muki = pShot->param_d[0];
            }
            else {
                // 沈んだ後：再び直進に戻るが、今度は少し大きめに揺れながら進む
                pShot->muki = pShot->param_d[0] + sin(pShot->count * 0.35) * 0.04;
            }
        }
        // 乱れ・予兆は直進のまま。向きを変えない

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_KnuckleBall_MetaAI()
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

    // 本体は遅く、画面に長く残るので、発射間隔はサンプルより広めに取る
    // 80フレーム間隔なら、画面上に大玉が2〜3発重なる程度になる
    if (count % 50 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKnuckle;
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