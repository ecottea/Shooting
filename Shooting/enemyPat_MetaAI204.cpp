// enemyPat_Tmp_ScarletOppressiveNightmare.cpp
// 夢符「緋色の圧迫悪夢」
// 調査に基づく再現：上から迫る緋色の弾の壁と、少しずつずれる隙間が軸。
// 隙間を追って移動させられる圧迫感に、左右からの圧迫を時折重ねる。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：下向きの壁
// 1セットで横一列の壁を作る。隙間だけ弾を出さない。
// 弾は時間とともに加速し、上からの圧迫感を出す。
static void ShotWallDown(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        StopAndPlaySoundMem(sound_enemyShot_medium);

        double gapCenter = pEnemyShotSet->param_d[0];
        double gapHalf = pEnemyShotSet->param_d[1]*0.8;

        for (int x = 12-12; x <= 468+12; x += 24/2) {
            // 隙間の中は弾を出さない
            if (fabs((double)x - gapCenter) < gapHalf) continue;

            pEnemyShot = new sEnemyShot;

            // GetRand(x) は 0 から x までの x+1 種類の整数をランダムに返す関数なので注意！
            pEnemyShot->x = (double)x + GetRand(6) - 3;
            pEnemyShot->y = pEnemyShotSet->y + GetRand(8) - 4;
            pEnemyShot->muki = DX_PI / 2.0 + (GetRand(20) - 10) / 180.0 * DX_PI;
            pEnemyShot->speed = 1.1 + GetRand(40) / 100.0;
            pEnemyShot->param_d[0] = 0.012; // 下方向への加速量

            // 弾の種類と半径一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)、カード弾(7.0x5.0)
            // 弾の色一覧:   0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
            // 緋色の壁は密度が要るので小玉・赤で統一する。
            pEnemyShot->kind = img_enemyShotSmallBall[0];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 隙間の両端だけ中玉・赤を置き、開口部が読み取れるようにする。
        for (int side = 0; side < 2; side++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = gapCenter + (side == 0 ? -gapHalf : gapHalf);
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 1.3;
            pEnemyShot->param_d[0] = 0.012;
            pEnemyShot->kind = img_enemyShotMediumBall[0];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->speed += pShot->param_d[0];
        if (pShot->speed > 3.2) pShot->speed = 3.2;
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 弾幕：左右からの圧迫
// 左右の画面端から中玉を横に放ち、上下の行動範囲を狭める。
// 生成時の自機の高さ付近だけ隙間を空け、理不尽な即死にならないようにする。
static void ShotSidePress(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        double gapY = pEnemyShotSet->param_d[0];

        for (int y = 60-60; y <= 440+60; y += 28/2) {
            if (fabs((double)y - gapY) < 48.0*0.8) continue;

            // 左端から右向き
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 8.0 + GetRand(4) - 2;
            pEnemyShot->y = (double)y + GetRand(6) - 3;
            pEnemyShot->muki = 0.0 + (GetRand(10) - 5) / 180.0 * DX_PI;
            pEnemyShot->speed = 1.0 + GetRand(30) / 100.0;
            pEnemyShot->param_d[0] = 0.008;
            // 壁の小玉と区別し、重みを出すために中玉・赤にする。
            pEnemyShot->kind = img_enemyShotMediumBall[0];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

            // 右端から左向き
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 472.0 + GetRand(4) - 2;
            pEnemyShot->y = (double)y + GetRand(6) - 3;
            pEnemyShot->muki = DX_PI + (GetRand(10) - 5) / 180.0 * DX_PI;
            pEnemyShot->speed = 1.0 + GetRand(30) / 100.0;
            pEnemyShot->param_d[0] = 0.008;
            pEnemyShot->kind = img_enemyShotMediumBall[0];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->speed += pShot->param_d[0];
        if (pShot->speed > 2.6) pShot->speed = 2.6;
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_AppakuAkumu_MetaAI()
{
    static double gapCenter;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 56.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        gapCenter = 240.0;
        shot_count = 0;
    }
    else {
        // 上部でゆっくり左右に揺れ、壁の発生位置を少しずつ変える。
        // 壁自体の隙間は gapCenter で制御するので、敵の揺れは大きくしない。
        enemy.x = 240.0 + 70.0 * sin(count * 0.012);
        enemy.y = 56.0;
    }

    // 下向きの壁を繰り返し生成する。隙間は毎回少しずつずれる。
    if (count % 78 == 1) {
        gapCenter += GetRand(120) - 60;
        if (gapCenter < 90.0) gapCenter = 90.0;
        if (gapCenter > 390.0) gapCenter = 390.0;

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotWallDown;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->param_d[0] = gapCenter;
        pEnemyShotSet->param_d[1] = 46.0; // 隙間の半幅

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 左右からの圧迫は壁より間隔を空け、時折重ねる。
    if (count % 210 == 105) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSidePress;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = player.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->param_d[0] = player.y; // 隙間の中心

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}