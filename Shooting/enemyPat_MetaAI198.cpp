// EnemyPat_CardOnly_MetaAI.cpp
// カード弾のみで構成する配札弾幕
//  - 配札: 自機方向を中心に扇状に配り、途中で向きを変えてゆっくり落下させる
//  - 扇束: 自機狙いで角度を少しずつずらしたカードの重なりを撃つ

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕: 配札
// カード弾(7.0x5.0)のみ使用。色はセットごとにずらして手札らしくする。
static void ShotDeal(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        for (int i = 0; i < 15; i++) {
            pEnemyShot = new sEnemyShot;

            double offset = (i - 7) * DX_PI / 36.0; // 5度ずつ、合計70度程度の扇
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki + offset;
            pEnemyShot->speed = 1.6 + GetRand(20) / 100.0;

            // カード弾のみ。色は i でずらしてバラバラの手札に見せる。
            pEnemyShot->kind = img_enemyShotCard[(pEnemyShotSet->kind + i) % 9];

            // 回転後の落下方向を決めるための元のずれを保存する。
            pEnemyShot->param_d[0] = offset;
            pEnemyShot->param_i[0] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 一度だけ向きを変える: 放射方向から下方向へ。
        // 長辺が進行方向を向いた姿勢から、短辺が進行方向を向く横向き姿勢への回転に見せる。
        if (pShot->count == 45 && pShot->param_i[0] == 0) {
            pShot->muki = DX_PI / 2.0 + pShot->param_d[0] * 0.3;
            pShot->speed = 0.55;
            pShot->param_i[0] = 1;
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 弾幕: 扇束
// カード弾のみ。角度を少しずつずらして重ね、扇状の帯として撃つ。
static void ShotFanBundle(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        for (int i = 0; i < 9; i++) {
            pEnemyShot = new sEnemyShot;

            double offset = (i - 4) * DX_PI / 72.0; // 2.5度ずつ重ねる
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki + offset;
            pEnemyShot->speed = 2.4;

            // カード弾のみ。束は同色でまとめて一枚の扇に見せる。
            pEnemyShot->kind = img_enemyShotCard[pEnemyShotSet->kind % 9];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_CardOnly_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 配札と扇束を交互に撃つ
    bool isDeal = (count % 91 == 1);
    bool isBundle = (count % 51 == 2);
    if (isDeal || isBundle) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = isDeal ? ShotDeal : ShotFanBundle;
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