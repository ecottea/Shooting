// enemyPat_Tmp.cpp
// 弾幕：唐草輪廻

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 調整用定数
// ============================================================
static constexpr int    ARABESQUE_WAVE_INTERVAL = 108; // 蔓を発生させる間隔
static constexpr int    VINE_BULLET_COUNT = 36;       // 1本の蔓を構成する弾数
static constexpr double VINE_U_SPACING = 0.155;       // 蔓上の弾の間隔
static constexpr double VINE_U_SPEED = 0.038;         // 蔓に沿って進む速度
static constexpr double VINE_X_WIDTH = 78.0*2;              // 蔓の左右への広がり
static constexpr double VINE_X_CURVE = 25.0;          // 蔓の巻き込み量
static constexpr double VINE_Y_SCALE = 56.0*2;          // 蔓の縦方向の広がり
static constexpr double LEAF_V_SPEED = 0.075;         // 葉・巻きひげの進行速度
static constexpr double LEAF_X_SCALE = 1.0;           // 葉・巻きひげの横方向の大きさ

// 弾を弾幕セットの末尾に追加する。
static sEnemyShot* AddArabesqueShot(sEnemyShotSet* pSet, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->kind = kind;
    pShot->speed = 0.0;
    pShot->margin = 240;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;

    return pShot;
}

// 蔓を構成する弾を追加する。
static void AddVineBullet(sEnemyShotSet* pSet, double u, double side,
    double centerX, double baseY, double phase, int kind)
{
    sEnemyShot* pShot = AddArabesqueShot(pSet, kind);
    pShot->param_i[0] = 0; // 0: 蔓
    pShot->param_d[0] = u;
    pShot->param_d[1] = side;
    pShot->param_d[2] = centerX;
    pShot->param_d[3] = baseY;
    pShot->param_d[4] = phase;
}

// 葉・巻きひげを構成する弾を追加する。
static void AddLeafBullet(sEnemyShotSet* pSet, double v, double side,
    double originX, double originY, double scale, double phase, int kind)
{
    sEnemyShot* pShot = AddArabesqueShot(pSet, kind);
    pShot->param_i[0] = 1; // 1: 葉・巻きひげ
    pShot->param_d[0] = v;
    pShot->param_d[1] = side;
    pShot->param_d[2] = originX;
    pShot->param_d[3] = originY;
    pShot->param_d[4] = scale;
    pShot->param_d[5] = phase;
}

// 唐草模様の弾幕本体。
static void ShotArabesque(sEnemyShotSet* pEnemyShotSet)
{
    // セット生成時に、蔓・葉・交差点から伸びる巻きひげをまとめて配置する。
    if (pEnemyShotSet->count == 0) {
        const double centerX = pEnemyShotSet->x;
        const double baseY = pEnemyShotSet->y;
        const double wavePhase = (pEnemyShotSet->kind % 5) * 0.13;

        // 左右対称に伸び、中央で交差する2本の主蔓。
        for (int sideIndex = 0; sideIndex < 2; sideIndex++) {
            const double side = (sideIndex == 0) ? -1.0 : 1.0;
            const int vineKind = (sideIndex == 0)
                ? img_enemyShotScale[2]  // 緑の鱗弾
                : img_enemyShotScale[3]; // シアンの鱗弾

            for (int i = 0; i < VINE_BULLET_COUNT; i++) {
                const double u = i * VINE_U_SPACING;
                AddVineBullet(pEnemyShotSet, u, side, centerX, baseY,
                    wavePhase, vineKind);
            }

            // 主蔓の節から左右に葉状の巻きひげを伸ばす。
            for (int node = 0; node < 5; node++) {
                const double u = 0.70 + node * 0.92;
                const double nodeX = centerX + side * (
                    VINE_X_WIDTH * sin(u) + VINE_X_CURVE * sin(2.0 * u + wavePhase));
                const double nodeY = baseY + u * VINE_Y_SCALE;
                const double leafPhase = (node % 2 == 0) ? 0.0 : DX_PI / 3.0;
                const int leafKind = (node % 2 == 0)
                    ? img_enemyShotDiamond[1] // 黄色の菱形弾
                    : img_enemyShotDiamond[8]; // 橙色の菱形弾

                for (int branch = 0; branch < 2; branch++) {
                    const double leafSide = (branch == 0) ? side : -side;
                    for (int i = 0; i < 5; i++) {
                        AddLeafBullet(pEnemyShotSet, i * 0.22, leafSide,
                            nodeX, nodeY, LEAF_X_SCALE, leafPhase, leafKind);
                    }
                }
            }
        }

        // 主蔓が交差する中央の結び目から、マゼンタの巻きひげを追加する。
        // 葉より大きく広がる軌跡にして、模様の節目を目立たせる。
        const double crossingU = DX_PI;
        const double crossingY = baseY + crossingU * VINE_Y_SCALE;
        for (int sideIndex = 0; sideIndex < 2; sideIndex++) {
            const double side = (sideIndex == 0) ? -1.0 : 1.0;
            for (int i = 0; i < 7; i++) {
                AddLeafBullet(pEnemyShotSet, i * 0.19, side,
                    centerX, crossingY, 1.35, DX_PI / 5.0,
                    img_enemyShotSmallBall[5]); // マゼンタの小玉
            }
        }

        if (pEnemyShotSet->kind % 3 == 2) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);
        }
        else {
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }
    }

    // 既存弾の位置と向きを、蔓や巻きひげの曲線に沿って更新する。
    // count の加算および画面外の弾の消去はメインルーチン側に任せる。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 主蔓：縦に進みながら左右に大きく巻き込む。
            const double u = pShot->param_d[0] + pShot->count * VINE_U_SPEED;
            const double side = pShot->param_d[1];
            const double centerX = pShot->param_d[2];
            const double baseY = pShot->param_d[3];
            const double phase = pShot->param_d[4];

            pShot->x = centerX + side * (
                VINE_X_WIDTH * sin(u) + VINE_X_CURVE * sin(2.0 * u + phase));
            pShot->y = baseY + u * VINE_Y_SCALE;

            const double dx = side * (
                VINE_X_WIDTH * cos(u) + 2.0 * VINE_X_CURVE * cos(2.0 * u + phase));
            pShot->muki = atan2(VINE_Y_SCALE, dx);
        }
        else {
            // 葉・巻きひげ：節から弧を描きながら伸び、先端が巻き込む。
            const double v = pShot->param_d[0] + pShot->count * LEAF_V_SPEED;
            const double side = pShot->param_d[1];
            const double originX = pShot->param_d[2];
            const double originY = pShot->param_d[3];
            const double scale = pShot->param_d[4];
            const double phase = pShot->param_d[5];

            pShot->x = originX + side * scale * (
                31.0 * sin(v) + 12.0 * sin(2.0 * v + phase));
            pShot->y = originY + 23.0 * v + 8.0 * (1.0 - cos(v));

            const double dx = side * scale * (
                31.0 * cos(v) + 24.0 * cos(2.0 * v + phase));
            const double dy = 23.0 + 8.0 * sin(v);
            pShot->muki = atan2(dy, dx);
        }

        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_Karakusa_ChatGPT()
{
    static int waveNo;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200; // 変更しないこと
        waveNo = 0;

        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else {
        // 敵をゆっくり左右に動かし、発生する唐草模様の中心を少しずつずらす。
        enemy.x = 240.0 + 58.0 * sin(count * 0.006);
        enemy.y = 48.0 + 9.0 * sin(count * 0.017);
    }

    // 一定間隔で新しい蔓の束を発生させる。
    if (count % ARABESQUE_WAVE_INTERVAL == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotArabesque;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0-150;
        pEnemyShotSet->kind = waveNo++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

    }
}
