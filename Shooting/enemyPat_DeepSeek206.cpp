// enemyPat_Tmp.cpp
// 弾幕：魔方陣『方陣環』
// 3x3魔方陣を7セグ数字で描画し、行・列・対角線を順に起動して弾を撃つ。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------------
// 魔方陣（全行・列・対角線の和 = 15）
// ------------------------------------------------------------------
static const int MAGIC[9] = {
    8, 1, 6,
    3, 5, 7,
    4, 9, 2
};

// 8本のライン（行3・列3・対角2）
static const int LINES[8][3] = {
    {0,1,2}, {3,4,5}, {6,7,8},
    {0,3,6}, {1,4,7}, {2,5,8},
    {0,4,8}, {2,4,6}
};

// 7セグパターン (bit0=a,...,bit6=g)
static const int SEG_PAT[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

// 1セルの半幅・半高さ
#define CELL_HW    16.0
#define CELL_HH    20.0

// セル中心（魔方陣中心からの相対座標）
static const double CELL_OFF[9][2] = {
    {-52.0, -52.0}, {0.0, -52.0}, {52.0, -52.0},
    {-52.0,   0.0}, {0.0,   0.0}, {52.0,   0.0},
    {-52.0,  52.0}, {0.0,  52.0}, {52.0,  52.0}
};

#define FIRE_START      60
#define FIRE_INTERVAL    7
#define ACCEL_COUNT    120


static sEnemyShot* AddShot(sEnemyShotSet* set, double x, double y,
    double muki, double speed, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x; p->y = y;
    p->muki = muki; p->speed = speed;
    p->kind = kind;
    p->prev = set->pEnemyShotHead->prev;
    p->next = set->pEnemyShotHead;
    set->pEnemyShotHead->prev->next = p;
    set->pEnemyShotHead->prev = p;
    return p;
}

// ------------------------------------------------------------------
// 線分を弾で埋める（7セグの1セグメント分）
// 線分を SPACING 以下の間隔で均等に区切って弾を置く
// ------------------------------------------------------------------
static void AddSegment(sEnemyShotSet* set,
    double x1, double y1,
    double x2, double y2,
    int kind, int cell)
{
    double dx = x2 - x1, dy = y2 - y1;
    double len = sqrt(dx * dx + dy * dy);
    const double SPACING = 5.0;
    int gaps = (int)ceil(len / SPACING);
    if (gaps < 1) gaps = 1;
    for (int i = 0; i <= gaps; i++) {
        double t = (double)i / gaps;
        double px = x1 + dx * t;
        double py = y1 + dy * t;
        double muki = atan2(py - set->y, px - set->x);
        sEnemyShot* p = AddShot(set, px, py, muki, 0.0, kind);
        p->param_i[0] = 0;
        p->param_i[1] = cell;
    }
}

// ------------------------------------------------------------------
// 1セル分の7セグ数字を描く
//   TL---a---TR
//   |f       |b
//   ML---g---MR
//   |e       |c
//   BL---d---BR
// ------------------------------------------------------------------
static void DrawDigit(sEnemyShotSet* set, int cell, int digit, int kind)
{
    double cx = set->x + CELL_OFF[cell][0];
    double cy = set->y + CELL_OFF[cell][1];

    double TLx = cx - CELL_HW, TLy = cy - CELL_HH;
    double TRx = cx + CELL_HW, TRy = cy - CELL_HH;
    double MLx = cx - CELL_HW, MLy = cy;
    double MRx = cx + CELL_HW, MRy = cy;
    double BLx = cx - CELL_HW, BLy = cy + CELL_HH;
    double BRx = cx + CELL_HW, BRy = cy + CELL_HH;

    int pat = SEG_PAT[digit];
    if (pat & 0x01) AddSegment(set, TLx, TLy, TRx, TRy, kind, cell); // a
    if (pat & 0x02) AddSegment(set, TRx, TRy, MRx, MRy, kind, cell); // b
    if (pat & 0x04) AddSegment(set, MRx, MRy, BRx, BRy, kind, cell); // c
    if (pat & 0x08) AddSegment(set, BLx, BLy, BRx, BRy, kind, cell); // d
    if (pat & 0x10) AddSegment(set, BLx, BLy, MLx, MLy, kind, cell); // e
    if (pat & 0x20) AddSegment(set, MLx, MLy, TLx, TLy, kind, cell); // f
    if (pat & 0x40) AddSegment(set, MLx, MLy, MRx, MRy, kind, cell); // g
}

// ------------------------------------------------------------------
// 弾幕パターン
// ------------------------------------------------------------------
static void ShotMagicSquare(sEnemyShotSet* set)
{
    const double cx = set->x;
    const double cy = set->y;

    // 描画
    if (set->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);
        int digitKind = img_enemyShotSmallBall[3]; // 3=シアン
        for (int cell = 0; cell < 9; cell++) {
            DrawDigit(set, cell, MAGIC[cell], digitKind);
        }
    }

    // 各ライン起動
    if (set->count >= FIRE_START &&
        set->count < FIRE_START + 8 * FIRE_INTERVAL &&
        (set->count - FIRE_START) % FIRE_INTERVAL == 0)
    {
        int lineIdx = (set->count - FIRE_START) / FIRE_INTERVAL;
        StopAndPlaySoundMem(sound_enemyShot_light);

        for (int i = 0; i < 3; i++) {
            int cell = LINES[lineIdx][i];
            int val = MAGIC[cell];
            double cellX = cx + CELL_OFF[cell][0];
            double cellY = cy + CELL_OFF[cell][1];
            double baseMuki = atan2(cellY - cy, cellX - cx);
            double spread = 50.0 / 180.0 * DX_PI;

            // 数字の値だけ扇状に発射（ライン合計は必ず15）
            for (int b = 0; b < val; b++) {
                double t = (val > 1) ? ((double)b / (val - 1) - 0.5) : 0.0;
                double muki = baseMuki + t * spread;
                int colorIdx = (cell + b) % 9;
                sEnemyShot* p = AddShot(set, cellX, cellY, muki,
                    2.0 + (val % 3) * 0.3,
                    img_enemyShotSmallBall[colorIdx]);
                p->param_i[0] = 2;
            }
        }
    }

    // 表示弾を外周へ加速
    if (set->count == ACCEL_COUNT) {
        sEnemyShot* p = set->pEnemyShotHead->next;
        while (p != set->pEnemyShotHead) {
            if (p->param_i[0] == 0) p->speed = 3.0;
            p = p->next;
        }
    }

    // 移動
    sEnemyShot* p = set->pEnemyShotHead->next;
    while (p != set->pEnemyShotHead) {
        p->x += p->speed * cos(p->muki);
        p->y += p->speed * sin(p->muki);
        p = p->next;
    }
}

// ------------------------------------------------------------------
// 敵本体
// ------------------------------------------------------------------
void EnemyPat_MagicSquare_DeepSeek()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200;
    }
    enemy.x += (240.0 - enemy.x) * 0.05;
    enemy.y += (60.0 - enemy.y) * 0.05;

    if ((count - 1) % 240 == 0) {
        sEnemyShotSet* set = new sEnemyShotSet;
        set->count = 0;
        set->patternFunc = ShotMagicSquare;
        set->x = 240.0;
        set->y = 280.0;
        set->muki = 0.0;
        set->kind = 0;
        set->alive = 180;

        set->pEnemyShotHead = new sEnemyShot;
        set->pEnemyShotHead->prev = set->pEnemyShotHead;
        set->pEnemyShotHead->next = set->pEnemyShotHead;

        set->prev = enemyShotSetHead.prev;
        set->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = set;
        enemyShotSetHead.prev = set;
    }
}