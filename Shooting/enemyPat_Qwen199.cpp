// enemyPat_Tmp.cpp
// 唐草模様をモチーフにした弾幕パターン『永遠の蔓』

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：唐草模様『永遠の蔓』
static void ShotKarakusa(sEnemyShotSet* pEnemyShotSet)
{
    // 蔓と葉の生成（3フレームごとの高密度発射で線に見せる）
    if (pEnemyShotSet->count % 3 == 0 && pEnemyShotSet->count <= 50) {
        double phase = pEnemyShotSet->param_d[0];
        // うねりの計算：周波数 0.15, 振幅 0.6
        double wave = sin(pEnemyShotSet->count * 0.15 + phase) * 0.6;
        double current_muki = pEnemyShotSet->muki + wave;

        // 1. 蔓の弾（小玉・緑色）
        sEnemyShot* pShotVine = new sEnemyShot;
        pShotVine->x = pEnemyShotSet->x;
        pShotVine->y = pEnemyShotSet->y;
        pShotVine->muki = current_muki;
        pShotVine->speed = 2.5;
        pShotVine->kind = img_enemyShotSmallBall[2]; // 2:緑

        pShotVine->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShotVine->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShotVine;
        pEnemyShotSet->pEnemyShotHead->prev = pShotVine;

        // 2. 葉の弾（鱗弾・シアン色）を左右に生成
        // 蔓の進行方向に対して垂直（-90度と+90度）に飛ばす
        sEnemyShot* pShotLeafL = new sEnemyShot;
        pShotLeafL->x = pEnemyShotSet->x;
        pShotLeafL->y = pEnemyShotSet->y;
        pShotLeafL->muki = current_muki - DX_PI / 2.0;
        pShotLeafL->speed = 1.2; // 蔓より遅くして、蔓から「はみ出す」広がりを表現
        pShotLeafL->kind = img_enemyShotScale[3]; // 3:シアン

        pShotLeafL->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShotLeafL->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShotLeafL;
        pEnemyShotSet->pEnemyShotHead->prev = pShotLeafL;

        sEnemyShot* pShotLeafR = new sEnemyShot;
        pShotLeafR->x = pEnemyShotSet->x;
        pShotLeafR->y = pEnemyShotSet->y;
        pShotLeafR->muki = current_muki + DX_PI / 2.0;
        pShotLeafR->speed = 1.2;
        pShotLeafR->kind = img_enemyShotScale[3]; // 3:シアン

        pShotLeafR->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShotLeafR->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShotLeafR;
        pEnemyShotSet->pEnemyShotHead->prev = pShotLeafR;
    }

    // 花の生成（うねりの頂点付近で、自機を狙って放つ）
    // sin の値が大きい（頂点に近い）ときのみ発動
    double phase = pEnemyShotSet->param_d[0];
    double wave = sin(pEnemyShotSet->count * 0.15 + phase) * 0.6;

    if (pEnemyShotSet->count % 60 == 0 && fabs(wave) > 0.5) {
        sEnemyShot* pShotFlower = new sEnemyShot;
        pShotFlower->x = pEnemyShotSet->x;
        pShotFlower->y = pEnemyShotSet->y;
        pShotFlower->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pShotFlower->speed = 1.8;
        pShotFlower->kind = img_enemyShotMediumBall[0]; // 0:赤

        pShotFlower->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShotFlower->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShotFlower;
        pEnemyShotSet->pEnemyShotHead->prev = pShotFlower;
    }

    // 弾の移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Karakusa_Qwen()
{
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0; // 蔓が画面全体に広がるように少し上寄りに配置
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        shot_count = 0;
    }
    else {
        // ボスがゆっくりと左右に揺れながら、蔓を降り注ぐような軌道を描く
        enemy.x = 240.0 + sin(count * 0.015) * 160.0;
        enemy.y = 80.0 + cos(count * 0.02) * 30.0;
    }

    // 12フレームごとに新しい「蔓」のセットを生成
    if (count % 24 == 1) {
        // 新しい蔓のグループが始まる際に予告音を鳴らす
        if (shot_count % 6 == 0) {
            StopAndPlaySoundMem(sound_enemyCharge);
        }

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKarakusa;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // 蔓の進行方向は下向きを基本とし、セットごとに角度をずらして絡み合いを表現
        // 7方向に広げる（中央を下向きとし、左右に振る）
        pEnemyShotSet->muki = DX_PI / 2.0 + (shot_count % 7 - 3) * 0.3;

        // うねりの位相をセットごとにずらす（0.8ラジアンずつ）
        // これにより、複数の蔓が干渉して美しい唐草模様を形成する
        pEnemyShotSet->param_d[0] = shot_count * 0.8;

        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 300; // 蔓が画面下端まで届くように生存時間を長めに設定

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}