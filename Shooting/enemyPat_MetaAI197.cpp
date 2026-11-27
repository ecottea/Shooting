// enemyPat_Tmp.cpp
// タンポポ：花 → 茎・葉 → 綿毛拡散のサイクル

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾の色: 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙

// 花びら：中心から放射状に広がる黄色の銃弾
static void ShotPetal(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        for (int i = 0; i < 16; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // 16方向に均等に広げる。少しずつ回転させるために Set の muki を足す
            pEnemyShot->muki = pEnemyShotSet->muki + i * DX_PI * 2.0 / 16.0;
            pEnemyShot->speed = 0.7;

            // 花びら = 黄色の銃弾 (5.0x2.0) 細長くて放射状に似合う
            pEnemyShot->kind = img_enemyShotBullet[1];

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
        // 徐々に減速して花の形で留まる
        pShot->speed *= 0.985;

        pShot = pShot->next;
    }
}

// 茎と葉：下に伸びる緑の小玉の列 + 左右に広がる緑の中楕円弾
static void ShotStemLeaf(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 茎：真下に小玉を並べる
        for (int i = 0; i < 7; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y + i * 14.0;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 0.25;

            // 茎 = 緑の小玉 (2.5x2.5)
            pEnemyShot->kind = img_enemyShotSmallBall[2];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 葉：茎の途中から左右斜めに交互に生やす
        for (int i = 0; i < 6; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y + 28.0 + i * 16.0;
            // 偶数で右、奇数で左に広げる
            if (i % 2 == 0) {
                pEnemyShot->muki = DX_PI / 2.0 + 0.9;
            }
            else {
                pEnemyShot->muki = DX_PI / 2.0 - 0.9;
            }
            pEnemyShot->speed = 0.55;

            // 葉 = 緑の中楕円弾 (10.5x7.0) 横に広がって葉らしく見える
            pEnemyShot->kind = img_enemyShotMediumOval[2];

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

// 綿毛：白い小玉と銃弾がふわりと蛇行しながら広がる
static void ShotFluff(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        for (int i = 0; i < 9; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // GetRand(360) は 0〜360 を返すので 0〜2π の角度になる
            pEnemyShot->muki = GetRand(360) / 180.0 * DX_PI;
            pEnemyShot->speed = 0.4 + GetRand(40) / 100.0;

            // 蛇行の位相を弾ごとにずらす。GetRand(628) は 0〜628 なので 0〜6.28 rad
            pEnemyShot->param_d[0] = GetRand(628) / 100.0;

            // 綿毛の核と毛羽立ちを混ぜる
            // GetRand(1) は 0 か 1 を返す
            if (GetRand(1) == 0) {
                // 核 = 白の小玉
                pEnemyShot->kind = img_enemyShotSmallBall[6];
            }
            else {
                // 毛羽立ち = 白の銃弾
                pEnemyShot->kind = img_enemyShotBullet[6];
            }

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 直進 + 正弦波の横揺れで風に流されるような漂いを作る
        pShot->x += pShot->speed * cos(pShot->muki) + sin(pShot->count * 0.06 + pShot->param_d[0]) * 0.35;
        pShot->y += pShot->speed * sin(pShot->muki) + cos(pShot->count * 0.05 + pShot->param_d[0]) * 0.20 - 0.05;

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Dandelion_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+100;
        enemy.maxHp = enemy.hp = 300; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 480フレームで1サイクル：花 → 茎・葉 → 綿毛拡散 → 小休止
    int phase = count % 480;

    // 花フェーズ：0〜119フレーム
    if (phase < 120 && count % 12 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPetal;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        // 少しずつ回転させて花びらの隙間を埋める
        pEnemyShotSet->muki = (shot_count % 8) * DX_PI / 16.0;
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 茎・葉フェーズ：120〜179フレーム
    if (phase >= 120 && phase < 180 && count % 10 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotStemLeaf;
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

    // 綿毛フェーズ：180〜419フレーム
    if (phase >= 180 && phase < 420 && count % 8 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotFluff;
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