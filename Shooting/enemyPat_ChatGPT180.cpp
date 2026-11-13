#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：雪だるま「スノーマン・パレード」
// 既存の敵弾素材だけで雪だるま・降雪・雪玉を表現する。

// 雪だるまの部品。param_i[0] == 0 の間は雪だるまに付属し、
// param_d[0], param_d[1] に保存した相対位置で配置する。
static sEnemyShot* SnowmanAddPart(sEnemyShotSet* pEnemyShotSet,
    int kind, double offsetX, double offsetY)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = pEnemyShotSet->x + offsetX;
    pEnemyShot->y = pEnemyShotSet->y + offsetY;
    pEnemyShot->speed = 0.0;
    pEnemyShot->muki = 0.0;
    pEnemyShot->kind = kind;
    pEnemyShot->param_i[0] = 0; // 雪だるまに付属
    pEnemyShot->param_i[1] = pEnemyShotSet->param_i[1]++;
    pEnemyShot->param_d[0] = offsetX;
    pEnemyShot->param_d[1] = offsetY;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// 雪の粒。白い小玉を使い、上から斜めに舞い落ちるようにする。
static void SnowmanSpawnSnow(sEnemyShotSet* pEnemyShotSet)
{
    for (int i = 0; i < 3; i++) {
        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x + GetRand(90) - 45;
        pEnemyShot->y = pEnemyShotSet->y - 24 + GetRand(12) - 6;
        pEnemyShot->muki = DX_PI / 2.0 + (GetRand(100) - 50) / 100.0 * 0.8;
        pEnemyShot->speed = 1.0 + GetRand(100) / 100.0;
        pEnemyShot->kind = img_enemyShotSmallBall[6]; // 白
        pEnemyShot->param_i[0] = 1; // 降る雪

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }
}

// 雪だるまが崩れた後に転がってくる雪玉。
static void SnowmanSpawnSnowballs(sEnemyShotSet* pEnemyShotSet)
{
    for (int i = 0; i < 5; i++) {
        const double offsetX = (i - 2) * 16.0;
        const double x = pEnemyShotSet->x + offsetX;
        const double y = pEnemyShotSet->y + 12.0 + (i % 2) * 3.0;
        const double aim = atan2(player.y - y, player.x - x);

        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = x;
        pEnemyShot->y = y;
        pEnemyShot->muki = aim + (i - 2) * 0.055;
        pEnemyShot->speed = 2.4 + GetRand(10) / 10.0;
        pEnemyShot->kind = (i % 2 == 0)
            ? img_enemyShotLargeBall[6]
            : img_enemyShotMediumBall[6]; // 白い大玉・中玉
        pEnemyShot->param_i[0] = 2; // 飛んでいく雪玉

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }
}

// 効果音の再生。
static void SnowmanPlaySound(int sound)
{
    if (CheckSoundMem(sound)) StopSoundMem(sound);
    PlaySoundMem(sound, DX_PLAYTYPE_BACK);
}

// 雪だるま本体と、その後の降雪・崩壊・雪玉攻撃を管理する。
static void SnowmanPattern(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->param_d[0] = pEnemyShotSet->x;
        pEnemyShotSet->param_d[1] = pEnemyShotSet->y;
        pEnemyShotSet->param_i[1] = 0;
        pEnemyShotSet->alive = 230;

        // 胴体：白い中玉を重ねて、丸い大きな雪玉に見せる。
        SnowmanAddPart(pEnemyShotSet, img_enemyShotMediumBall[6], 0.0, 12.0);
        for (int i = 0; i < 8; i++) {
            const double angle = DX_PI * 2.0 * i / 8.0;
            SnowmanAddPart(pEnemyShotSet, img_enemyShotMediumBall[6],
                cos(angle) * 7.0, 12.0 + sin(angle) * 7.0);
        }
        for (int i = 0; i < 12; i++) {
            const double angle = DX_PI * 2.0 * i / 12.0;
            SnowmanAddPart(pEnemyShotSet, img_enemyShotMediumBall[6],
                cos(angle) * 14.0, 12.0 + sin(angle) * 14.0);
        }

        // 頭：胴体より小さな白い玉を組み合わせる。
        SnowmanAddPart(pEnemyShotSet, img_enemyShotMediumBall[6], 0.0, -11.0);
        for (int i = 0; i < 6; i++) {
            const double angle = DX_PI * 2.0 * i / 6.0;
            SnowmanAddPart(pEnemyShotSet, img_enemyShotMediumBall[6],
                cos(angle) * 5.5, -11.0 + sin(angle) * 5.5);
        }

        // 顔：黒い小玉を目と帽子、黄色い小玉を鼻に使う。
        SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[7], -3.0, -13.0);
        SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[7], 3.0, -13.0);
        SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[1], 7.0, -10.0);
        for (int i = 0; i < 5; i++) {
            SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[7],
                (i - 2) * 4.0, -21.0);
        }
        for (int i = 0; i < 3; i++) {
            SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[7],
                (i - 1) * 4.0, -26.0);
        }

        // 胴体のボタンと、橙色の小玉で作る短い腕。
        SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[7], 0.0, 3.0);
        SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[7], 0.0, 12.0);
        SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[7], 0.0, 21.0);
        for (int i = 0; i < 4; i++) {
            SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[8],
                -17.0 - i * 4.0, 5.0 - i * 2.0);
            SnowmanAddPart(pEnemyShotSet, img_enemyShotSmallBall[8],
                17.0 + i * 4.0, 5.0 - i * 2.0);
        }

        SnowmanPlaySound(sound_enemyShot_medium);
    }

    // 雪だるま全体がゆっくり揺れながら漂う。
    pEnemyShotSet->x = pEnemyShotSet->param_d[0]
        + 13.0 * sin(pEnemyShotSet->count * 0.022);
    pEnemyShotSet->y = pEnemyShotSet->param_d[1]
        + 3.0 * sin(pEnemyShotSet->count * 0.045);

    // 雪だるまの周囲から雪が舞い落ちる。
    if (pEnemyShotSet->count >= 18 && pEnemyShotSet->count <= 96
        && pEnemyShotSet->count % 6 == 0) {
        if (pEnemyShotSet->count == 18) {
            SnowmanPlaySound(sound_enemyShot_light);
        }
        SnowmanSpawnSnow(pEnemyShotSet);
    }

    // 雪だるまが崩れ、構成していた雪玉がプレイヤー方向へ飛び出す。
    if (pEnemyShotSet->count == 105) {
        SnowmanPlaySound(sound_enemyShot_extreme);
    }

    // 崩壊後も、周囲から大きな雪玉がまとまって転がってくる。
    if (pEnemyShotSet->count >= 120 && pEnemyShotSet->count <= 174
        && pEnemyShotSet->count % 18 == 0) {
        SnowmanSpawnSnowballs(pEnemyShotSet);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 組み立て中の雪だるまの部品は、セットの移動に追従する。
            pShot->x = pEnemyShotSet->x + pShot->param_d[0];
            pShot->y = pEnemyShotSet->y + pShot->param_d[1];

            if (pEnemyShotSet->count >= 105) {
                // 崩壊した部品は白い中玉に変わり、狙いをつけて飛び出す。
                const int index = pShot->param_i[1];
                const double aim = atan2(player.y - pShot->y, player.x - pShot->x);
                pShot->kind = img_enemyShotMediumBall[6];
                pShot->muki = aim + ((index % 13) - 6) * 0.035;
                pShot->speed = 2.0 + (index % 4) * 0.25;
                pShot->param_i[0] = 2;
            }
        }
        else if (pShot->param_i[0] == 1 || pShot->param_i[0] == 2) {
            // 降る雪と、飛んでいく雪玉。
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Snowman_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 52.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // 左右へゆっくり移動し、雪だるまの出現位置も少しずつ変える。
        enemy.x = 240.0 + 105.0 * sin(count * 0.009);
        enemy.y = 52.0 + 5.0 * sin(count * 0.017);
    }

    // 雪だるまを一定間隔で登場させる。
    if (count % 300 == 1) for (int i = -1; i <= 1; i++) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = SnowmanPattern;
        pEnemyShotSet->x = enemy.x + 150 * i;
        pEnemyShotSet->y = enemy.y + 82.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
