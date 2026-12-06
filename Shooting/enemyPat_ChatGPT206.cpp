// enemyPat_magicSquare.cpp
// 弾幕：九宮魔方陣

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

static const double MAGIC_PI = 3.14159265358979323846;
static const double MAGIC_CX = 240.0;
static const double MAGIC_CY = 270.0;

// 弾を弾幕セットのリストへ追加する。
// role: 0 = 数字、1 = 縦格子、2 = 横格子
static void AddMagicBullet(sEnemyShotSet* pSet, double x, double y, int kind, int role, double launchDir, double phase)
{
    sEnemyShot* pShot = new sEnemyShot;

    pShot->x = x;
    pShot->y = y;
    pShot->muki = 0.0;
    pShot->speed = 0.0;
    pShot->kind = kind;

    pShot->param_i[0] = role;
    pShot->param_i[1] = 0; // 放出済みフラグ
    pShot->param_d[0] = x; // 回転前のX座標
    pShot->param_d[1] = y; // 回転前のY座標
    pShot->param_d[2] = launchDir;
    pShot->param_d[3] = phase;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// 7セグメント数字の指定セグメントを小弾で描く。
// セグメント番号: 0=上、1=右上、2=右下、3=下、4=左下、5=左上、6=中央
static void AddDigitSegment(sEnemyShotSet* pSet, double cx, double cy, int segment, int digit, int row, int col)
{
    static const int segmentMask[10] = {
        0x3F, // 0: ABCDEF
        0x06, // 1: BC
        0x5B, // 2: ABDEG
        0x4F, // 3: ABCDG
        0x66, // 4: BCFG
        0x6D, // 5: ACDFG
        0x7D, // 6: ACDEFG
        0x07, // 7: ABC
        0x7F, // 8: 全セグメント
        0x6F  // 9: ABCDFG
    };

    if ((segmentMask[digit] & (1 << segment)) == 0) return;

    for (int i = 0; i < 4; i++) {
        double x = cx;
        double y = cy;

        switch (segment) {
        case 0: // 上
            x = cx - 15.0 + 10.0 * i;
            y = cy - 23.0;
            break;
        case 1: // 右上
            x = cx + 18.0;
            y = cy - 18.0 + 5.3 * i;
            break;
        case 2: // 右下
            x = cx + 18.0;
            y = cy + 2.0 + 5.3 * i;
            break;
        case 3: // 下
            x = cx - 15.0 + 10.0 * i;
            y = cy + 23.0;
            break;
        case 4: // 左下
            x = cx - 18.0;
            y = cy + 2.0 + 5.3 * i;
            break;
        case 5: // 左上
            x = cx - 18.0;
            y = cy - 18.0 + 5.3 * i;
            break;
        case 6: // 中央
            x = cx - 15.0 + 10.0 * i;
            y = cy;
            break;
        }

        // 数字ごとに少し異なる位相を与え、放出時の渦に変化を付ける。
        double phase = digit * 0.37*2 + row * 0.81*2 + col * 0.53*2;
        AddMagicBullet(pSet, x, y, img_enemyShotSmallBall[1], 0, 0.0, phase);
    }
}

// 1～9の数字を7セグメント表示で描く。
static void AddMagicDigit(sEnemyShotSet* pSet, double cx, double cy, int digit, int row, int col)
{
    for (int segment = 0; segment < 7; segment++) {
        AddDigitSegment(pSet, cx, cy, segment, digit, row, col);
    }
}

// 魔方陣の数字と格子を一度に生成する。
static void CreateMagicSquare(sEnemyShotSet* pSet)
{
    // どの縦・横・斜めも合計15になる3×3の魔方陣。
    static const int square[3][3] = {
        { 8, 1, 6 },
        { 3, 5, 7 },
        { 4, 9, 2 }
    };

    const double left = 120.0;
    const double top = 150.0;
    const double cell = 80.0;

    // 先に格子を描く。数字より細く見えるシアンの小弾を使う。
    for (int line = 0; line < 4; line++) {
        double x = left + cell * line;
        for (int i = 0; i <= 12; i++) {
            double y = top + 20.0 * i;
            double dir = (y < MAGIC_CY) ? -MAGIC_PI / 2.0 : MAGIC_PI / 2.0;
            AddMagicBullet(pSet, x, y, img_enemyShotSmallBall[3], 1, dir, 0.0);
        }
    }

    for (int line = 0; line < 4; line++) {
        double y = top + cell * line;
        for (int i = 0; i <= 12; i++) {
            double x = left + 20.0 * i;
            double dir = (x < MAGIC_CX) ? MAGIC_PI : 0.0;
            AddMagicBullet(pSet, x, y, img_enemyShotSmallBall[3], 2, dir, 0.0);
        }
    }

    // 各マスの中央に7セグメント数字を配置する。
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            double cx = left + cell * (col + 0.5);
            double cy = top + cell * (row + 0.5);
            AddMagicDigit(pSet, cx, cy, square[row][col], row, col);
        }
    }
}

// 弾幕セットの更新関数。
static void MagicSquarePattern(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);
        CreateMagicSquare(pSet);
    }

    if (pSet->count == 120) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
    }
    if (pSet->count == 180) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);
    }

    // 120フレーム目から、魔方陣全体を90度回転させる。
    double rotation = 0.0;
    if (pSet->count >= 120 && pSet->count < 180) {
        rotation = (pSet->count - 120) / 60.0 * (MAGIC_PI / 2.0);
    }
    else if (pSet->count >= 180) {
        rotation = MAGIC_PI / 2.0;
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pSet->count < 180) {
            double dx = pShot->param_d[0] - MAGIC_CX;
            double dy = pShot->param_d[1] - MAGIC_CY;
            double c = cos(rotation);
            double s = sin(rotation);

            pShot->x = MAGIC_CX + dx * c - dy * s;
            pShot->y = MAGIC_CY + dx * s + dy * c;
        }
        else {
            // 魔方陣が完成・回転した後、格子は縦横へ、数字は渦を描く方向へ放出。
            if (pShot->param_i[1] == 0) {
                // 回転の最終フレームに合わせて、正確に90度回転した位置へ置く。
                double baseDx = pShot->param_d[0] - MAGIC_CX;
                double baseDy = pShot->param_d[1] - MAGIC_CY;
                pShot->x = MAGIC_CX - baseDy;
                pShot->y = MAGIC_CY + baseDx;

                if (pShot->param_i[0] == 1 || pShot->param_i[0] == 2) {
                    // 格子の放出方向も魔方陣と同じだけ回転させる。
                    pShot->muki = pShot->param_d[2] + MAGIC_PI / 2.0;
                    pShot->speed = 2.15;
                }
                else {
                    double dx = pShot->x - MAGIC_CX;
                    double dy = pShot->y - MAGIC_CY;
                    double radial = atan2(dy, dx);
                    double phase = pShot->param_d[3];

                    pShot->muki = radial + 0.68 * sin(radial * 3.0 + phase);
                    pShot->speed = 1.45 + 0.55 * (0.5 + 0.5 * cos(radial * 2.0 + phase));
                }
                pShot->param_i[1] = 1;
            }

            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_MagicSquare_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 45.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        enemy.x = 240.0 + 65.0 * sin(count * 0.008);
        enemy.y = 45.0 + 8.0 * sin(count * 0.016);
    }

    // 魔方陣の完成・回転・放出を繰り返す。
    if (count % 240 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = MagicSquarePattern;
        pEnemyShotSet->x = MAGIC_CX;
        pEnemyShotSet->y = MAGIC_CY;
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
}
