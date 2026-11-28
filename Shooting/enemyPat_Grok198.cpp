// enemyPat_Tmp.cpp
// カード弾のみを使用した弾幕「回転トランプの花弁環」
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：回転する花弁環（カード弾専用）
static void ShotCardPetalRing(sEnemyShotSet* pEnemyShotSet)
{
    // 最初のフレームでパラメータ初期化
    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->param_d[0] = 0.0;          // 環全体の基準角度（公転）
        pEnemyShotSet->param_i[0] = 0;            // 発射した環の数
        pEnemyShotSet->alive = 600;               // 長めに生存させて複数環を重ねる
    }

    // 一定間隔で新しい環を発射（2〜3重になるように）
    if (pEnemyShotSet->count % 24 == 0 && pEnemyShotSet->param_i[0] < 12*999) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        const int num = 10*4;                       // 1環あたりのカード数
        double base_angle = pEnemyShotSet->param_d[0];
        int ring_index = pEnemyShotSet->param_i[0];

        for (int i = 0; i < num; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // 放射方向（飛行方向）
            double flight_muki = base_angle + (DX_PI * 2.0 * i) / num;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 飛行方向を param_d[0] に保存（muki は見た目の回転に使う）
            pEnemyShot->param_d[0] = flight_muki;

            // 初期向き：長辺を放射方向（外側）に向ける
            // （カード画像の向きに合わせて必要なら ±DX_PI/2 を加算）
            pEnemyShot->muki = flight_muki;

            // 初期速度は控えめ、後で加速
            pEnemyShot->speed = 0.7 + (ring_index % 3) * 0.15;

            // 個別の自転速度（交互に逆回転）
            pEnemyShot->param_d[1] = (i % 2 == 0) ? 0.055 : -0.055;

            // 加速度
            pEnemyShot->param_d[2] = 0.012;

            // 色は環ごとに少し変えつつ、カードらしい色を中心に
            // 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
            int color;
            switch (ring_index % 4) {
            case 0: color = 0; break;   // 赤
            case 1: color = 5; break;   // マゼンタ
            case 2: color = 8; break;   // 橙
            default: color = 6; break;  // 白
            }
            // 同一環内でわずかにバリエーション
            if (i % 3 == 0) color = (color + 1) % 9;
            pEnemyShot->kind = img_enemyShotCard[color];

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 次の環の基準角度を少し進める（全体がゆっくり公転）
        pEnemyShotSet->param_d[0] += 0.18;
        pEnemyShotSet->param_i[0]++;
    }

    // 全弾の更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 飛行方向は固定、見た目だけ自転
        double flight = pShot->param_d[0];

        // 加速（上限あり）
        pShot->speed += pShot->param_d[2];
        if (pShot->speed > 2.4) {
            pShot->speed = 2.4;
            // ある程度広がったらわずかに減速させて密度を保つ
            pShot->param_d[2] = -0.004;
        }
        if (pShot->speed < 0.9) {
            pShot->speed = 0.9;
            pShot->param_d[2] = 0.0;
        }

        pShot->x += pShot->speed * cos(flight);
        pShot->y += pShot->speed * sin(flight);

        // カードを自転させる
        pShot->muki += pShot->param_d[1];

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_CardOnly_Grok()
{
    static int muki;
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        // ゆるやかに左右に揺れる
        enemy.x += 0.65 * (double)muki;
        if (enemy.x > 320.0) muki = -1;
        if (enemy.x < 160.0) muki = 1;
    }

    // パターン開始（少し溜めてから）
    if (count == 30) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotCardPetalRing;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 8.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 敵が動いている間、既存の ShotSet の発射位置を追従させる（任意）
    // 必要ならここに追従処理を追加可能
}
