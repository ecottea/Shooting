// enemyPat_magicSquare.cpp
// 魔方陣「三方合一の盤」
// 3x3 の魔方陣を盤面 + 7セグ数字で表現し、成立する列を流れる弾でなぞる

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 共通
// ------------------------------------------------------------
// 盤面中心 (固定)
static const double BOARD_X = 240.0;
static const double BOARD_Y = 260.0;
// 盤面の回転速度 [rad/frame]。盤面・強調ラインで共通にする。
static const double BOARD_ROT_SPEED = 0.0015;
// マスの中心間隔
static const double CELL = 52.0;
// 盤面の半辺
static const double BOARD_HALF = 78.0;

// 色: 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
// 洛書の配置 (縦・横・斜めの和が等しい)
static const int MAGIC[3][3] = {
    { 4, 9, 2 },
    { 3, 5, 7 },
    { 8, 1, 6 }
};
// マスごとの数字色。中心だけマゼンタにして中心であることを示す。
static const int CELL_COLOR[3][3] = {
    { 0, 1, 2 },
    { 3, 5, 4 },
    { 8, 6, 1 }
};

// 7セグのビット: a=1 b=2 c=4 d=8 e=16 f=32 g=64
// a:上, b:右上, c:右下, d:下, e:左下, f:左上, g:中央
static const int SEG_MASK[10] = {
    63,  // 0: a b c d e f
    6,   // 1: b c
    91,  // 2: a b g e d
    79,  // 3: a b c d g
    102, // 4: f g b c
    109, // 5: a f g c d
    125, // 6: a f e d c g
    7,   // 7: a b c
    127, // 8: 全点灯
    111  // 9: a b c d f g
};

// セグの中心 (数字ローカル座標)。数字サイズは横約16・縦約28。
// 0:a 1:b 2:c 3:d 4:e 5:f 6:g
static const double SEG_X[7] = { 0.0, 8.0, 8.0, 0.0, -8.0, -8.0, 0.0 };
static const double SEG_Y[7] = { -14.0, -7.0, 7.0, 14.0, 7.0, -7.0, 0.0 };
static const int SEG_HORIZONTAL[7] = { 1, 0, 0, 1, 0, 0, 1 };

// リストへ弾を繋ぐヘルパー
static void LinkShot(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// 回転する盤面用の弾。param_d[0]=dx, param_d[1]=dy (盤面ローカル座標)
// 毎フレーム、盤面中心を軸に回転させた位置へ置き直す。
static void AddBoardShot(sEnemyShotSet* pSet, double dx, double dy, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = pSet->x + dx;
    pShot->y = pSet->y + dy;
    pShot->muki = 0.0;
    pShot->speed = 0.0;
    pShot->kind = kind;
    pShot->param_d[0] = dx;
    pShot->param_d[1] = dy;
    LinkShot(pSet, pShot);
}

// ------------------------------------------------------------
// 盤面 + 7セグ数字
// ------------------------------------------------------------
static void ShotMagicBoard(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // --- 格子線 ---
        // 縦線・横線 x = -78,-26,26,78 / y = -78,-26,26,78
        // 線は白の小玉(2.5x2.5)を等間隔に並べて描く。
        // 交点は白の中玉(7.0x7.0)で結び目を強調する。
        const double gridPos[4] = { -BOARD_HALF, -26.0, 26.0, BOARD_HALF };
        for (int li = 0; li < 4; li++) {
            for (double t = -BOARD_HALF; t <= BOARD_HALF + 0.1; t += 8.0) {
                // 縦線 (x = gridPos[li], y = t)
                bool isCrossV = false;
                for (int k = 0; k < 4; k++) {
                    if (fabs(t - gridPos[k]) < 0.1) { isCrossV = true; break; }
                }
                if (isCrossV) {
                    AddBoardShot(pSet, gridPos[li], t, img_enemyShotMediumBall[6]);
                }
                else {
                    AddBoardShot(pSet, gridPos[li], t, img_enemyShotSmallBall[6]);
                }
                // 横線 (x = t, y = gridPos[li])
                bool isCrossH = false;
                for (int k = 0; k < 4; k++) {
                    if (fabs(t - gridPos[k]) < 0.1) { isCrossH = true; break; }
                }
                // 交点は縦線側で既に置いたので横線側では重複させない
                if (!isCrossH) {
                    AddBoardShot(pSet, t, gridPos[li], img_enemyShotSmallBall[6]);
                }
            }
        }

        // --- 7セグ数字 ---
        // 各マスに洛書の数字を置く。各セグは小玉3個で1本の線にする。
        // 点灯セグだけ弾を置き、消灯セグは空白にする。
        for (int row = 0; row < 3; row++) {
            for (int col = 0; col < 3; col++) {
                int digit = MAGIC[row][col];
                int color = CELL_COLOR[row][col];
                int mask = SEG_MASK[digit];
                double cellX = (col - 1) * CELL;
                double cellY = (row - 1) * CELL;
                for (int seg = 0; seg < 7; seg++) {
                    if ((mask & (1 << seg)) == 0) continue;
                    for (int k = -1; k <= 1; k++) {
                        double dx = cellX + SEG_X[seg];
                        double dy = cellY + SEG_Y[seg];
                        if (SEG_HORIZONTAL[seg]) {
                            dx += k * 5.0;
                        }
                        else {
                            dy += k * 4.0;
                        }
                        AddBoardShot(pSet, dx, dy, img_enemyShotSmallBall[color]);
                    }
                }
            }
        }
    }

    // 回転更新。中心を軸にゆっくり回す。
    double ang = pSet->count * BOARD_ROT_SPEED;
    double c = cos(ang);
    double s = sin(ang);
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        double dx = pShot->param_d[0];
        double dy = pShot->param_d[1];
        pShot->x = pSet->x + dx * c - dy * s;
        pShot->y = pSet->y + dx * s + dy * c;
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 成立する列の強調 (流れる弾)
// param_i[0] = lineIdx (0-2:行, 3-5:列, 6:主対角, 7:副対角)
// param_d[0] = 生成時の盤面回転角, param_d[1] = 回転速度
// 弾ごと: param_d[0]=baseX, [1]=baseY, [2]=dirX, [3]=dirY, [4]=初期t
// ------------------------------------------------------------
static void ShotHighlightLine(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        int lineIdx = pSet->param_i[0];
        double baseX = 0.0, baseY = 0.0, dirX = 1.0, dirY = 0.0;
        double tMin = -BOARD_HALF, tMax = BOARD_HALF;
        if (lineIdx <= 2) {
            // 行: y = (lineIdx-1)*CELL, 方向 +x
            baseY = (lineIdx - 1) * CELL;
            dirX = 1.0; dirY = 0.0;
        }
        else if (lineIdx <= 5) {
            // 列: x = (lineIdx-4)*CELL, 方向 +y
            baseX = (lineIdx - 4) * CELL;
            dirX = 0.0; dirY = 1.0;
        }
        else if (lineIdx == 6) {
            // 主対角: 方向 (1,1)/sqrt2
            const double inv = 1.0 / sqrt(2.0);
            dirX = inv; dirY = inv;
            tMin = -110.0; tMax = 110.0;
        }
        else {
            // 副対角: 方向 (1,-1)/sqrt2
            const double inv = 1.0 / sqrt(2.0);
            dirX = inv; dirY = -inv;
            tMin = -110.0; tMax = 110.0;
        }
        // 列に沿って銃弾(5.0x2.0・黄)を並べ、列方向へ流す。
        int n = 14;
        for (int i = 0; i < n; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double t0 = tMin + (tMax - tMin) * i / (n - 1);
            pShot->x = pSet->x + baseX + dirX * t0;
            pShot->y = pSet->y + baseY + dirY * t0;
            pShot->muki = atan2(dirY, dirX);
            pShot->speed = 1.2;
            pShot->kind = img_enemyShotBullet[1];
            pShot->param_d[0] = baseX;
            pShot->param_d[1] = baseY;
            pShot->param_d[2] = dirX;
            pShot->param_d[3] = dirY;
            pShot->param_d[4] = t0;
            LinkShot(pSet, pShot);
        }
    }

    // 盤面と同じ回転に乗りながら、列方向へ進む。
    double ang = pSet->param_d[0] + pSet->count * pSet->param_d[1];
    double c = cos(ang);
    double s = sin(ang);
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        double t = pShot->param_d[4] + pSet->count * 1.2;
        double lx = pShot->param_d[0] + pShot->param_d[2] * t;
        double ly = pShot->param_d[1] + pShot->param_d[3] * t;
        pShot->x = pSet->x + lx * c - ly * s;
        pShot->y = pSet->y + lx * s + ly * c;
        pShot->muki = atan2(pShot->param_d[3], pShot->param_d[2]) + ang;
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 完成時の結界リング (外周へ広がる中玉)
// ------------------------------------------------------------
static void ShotRing(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        // 円周上にシアンの中玉(7.0x7.0)を32個置き、外側へ広げる。
        const int n = 32;
        for (int i = 0; i < n; i++) {
            double a = 2.0 * DX_PI * i / n;
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pSet->x + 100.0 * cos(a);
            pShot->y = pSet->y + 100.0 * sin(a);
            pShot->muki = a;
            pShot->speed = 0.6;
            pShot->kind = img_enemyShotMediumBall[3];
            LinkShot(pSet, pShot);
        }
    }
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 弾セット生成ヘルパー
// ------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(void (*func)(sEnemyShotSet*), double x, double y, double muki, int kind, int alive)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = muki;
    pSet->kind = kind;
    pSet->alive = alive;
    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// ------------------------------------------------------------
// 敵本体
// ------------------------------------------------------------
void EnemyPat_MagicSquare_MetaAI()
{
    static int muki;
    static int highlightIdx;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        highlightIdx = 0;
    }
    else {
        // 上部でゆるやかに左右移動。盤面中心は固定してぶらさない。
        enemy.x += 0.4 * (double)muki;
        if (count % 180 == 90) muki *= -1;
    }

    // 盤面を一度だけ生成し、回転し続ける。
    if (count == 30) {
        CreateShotSet(ShotMagicBoard, BOARD_X, BOARD_Y, 0.0, 0, 100000);
    }

    // 成立する列を順に強調。行→列→斜めの8列を循環する。
    if (count >= 30 && count % 20 == 0) {
        sEnemyShotSet* pSet = CreateShotSet(ShotHighlightLine, BOARD_X, BOARD_Y, 0.0, 0, 300);
        pSet->param_i[0] = highlightIdx;
        // 盤面の現在の回転角を渡して、盤面と強調ラインのずれを防ぐ。
        // 盤面は count==60 生成なので、経過 = count - 60
        pSet->param_d[0] = (count - 60) * BOARD_ROT_SPEED;
        pSet->param_d[1] = BOARD_ROT_SPEED;
        highlightIdx = (highlightIdx + 1) % 8;
    }

    // 全列をなぞり終えるごとに結界リングを広げる。
    if (count >= 30 && count % 160 == 20) {
        CreateShotSet(ShotRing, BOARD_X, BOARD_Y, 0.0, 0, 300);
    }
}