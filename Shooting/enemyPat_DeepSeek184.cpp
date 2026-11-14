// enemyPat_Tmp.cpp
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <cstring>

// ============================================================
// テトリス設定
// ============================================================
static const int COLS = 10;
static const int ROWS = 20;
static const int CELL = 20;

static const int X0 = 140;
static const int Y0 = 40;

static const int TETROMINO[7][4][4] = {
    { // I
        {0,0,0,0},
        {1,1,1,1},
        {0,0,0,0},
        {0,0,0,0}
    },
    { // O
        {0,0,0,0},
        {0,1,1,0},
        {0,1,1,0},
        {0,0,0,0}
    },
    { // T
        {0,0,0,0},
        {0,1,0,0},
        {1,1,1,0},
        {0,0,0,0}
    },
    { // S
        {0,0,0,0},
        {0,1,1,0},
        {1,1,0,0},
        {0,0,0,0}
    },
    { // Z
        {0,0,0,0},
        {1,1,0,0},
        {0,1,1,0},
        {0,0,0,0}
    },
    { // J
        {0,0,0,0},
        {1,0,0,0},
        {1,1,1,0},
        {0,0,0,0}
    },
    { // L
        {0,0,0,0},
        {0,0,1,0},
        {1,1,1,0},
        {0,0,0,0}
    }
};

struct TetrisState {
    int board[ROWS][COLS];
    int curShape[4][4];
    int curType;
    int curX;
    int curY;
    int tick;

    int prevLeft;
    int prevRight;
    int prevUp;
};

static TetrisState gTetris;

// ============================================================
// テトリス本体
// ============================================================
static bool TetrisCollide(const int shape[4][4], int px, int py)
{
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (!shape[r][c]) continue;

            int bx = px + c;
            int by = py + r;

            if (bx < 0 || bx >= COLS) return true;
            if (by >= ROWS) return true;

            if (by >= 0 && gTetris.board[by][bx] != 0) return true;
        }
    }
    return false;
}

static void TetrisSpawn()
{
    gTetris.curType = GetRand(6);
    memcpy(gTetris.curShape, TETROMINO[gTetris.curType], sizeof(gTetris.curShape));

    gTetris.curX = 3;
    gTetris.curY = 0;

    if (TetrisCollide(gTetris.curShape, gTetris.curX, gTetris.curY)) {
        memset(gTetris.board, 0, sizeof(gTetris.board));
    }
}

static int TetrisClearLines()
{
    int lines = 0;

    for (int r = ROWS - 1; r >= 0; ) {
        bool full = true;

        for (int c = 0; c < COLS; ++c) {
            if (gTetris.board[r][c] == 0) {
                full = false;
                break;
            }
        }

        if (full) {
            for (int rr = r; rr > 0; --rr) {
                for (int c = 0; c < COLS; ++c) {
                    gTetris.board[rr][c] = gTetris.board[rr - 1][c];
                }
            }

            for (int c = 0; c < COLS; ++c) {
                gTetris.board[0][c] = 0;
            }

            ++lines;
        }
        else {
            --r;
        }
    }

    return lines;
}

static void TetrisLock()
{
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (!gTetris.curShape[r][c]) continue;

            int bx = gTetris.curX + c;
            int by = gTetris.curY + r;

            if (bx >= 0 && bx < COLS && by >= 0 && by < ROWS) {
                gTetris.board[by][bx] = gTetris.curType + 1;
            }
        }
    }

    int lines = TetrisClearLines();

    if (lines > 0) {
        // nライン消しで 100 * n(n+1)/2 ダメージ
        int damage = 100 * lines * (lines + 1) / 2;
        enemy.hp -= damage;
        if (enemy.hp < 0) enemy.hp = 0;
    }

    TetrisSpawn();
}

static bool TetrisMove(int dx, int dy)
{
    if (!TetrisCollide(gTetris.curShape, gTetris.curX + dx, gTetris.curY + dy)) {
        gTetris.curX += dx;
        gTetris.curY += dy;
        return true;
    }
    return false;
}

static void TetrisRotate()
{
    int tmp[4][4];

    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            tmp[r][c] = gTetris.curShape[3 - c][r];
        }
    }

    const int offset[5] = { 0, -1, 1, -2, 2 };

    for (int i = 0; i < 5; ++i) {
        int nx = gTetris.curX + offset[i];

        if (!TetrisCollide(tmp, nx, gTetris.curY)) {
            memcpy(gTetris.curShape, tmp, sizeof(gTetris.curShape));
            gTetris.curX = nx;
            return;
        }
    }
}

static void TetrisReset()
{
    memset(&gTetris, 0, sizeof(gTetris));
    TetrisSpawn();
}

static void TetrisUpdate()
{
    // 自機の移動量から入力を取得
    static double prevPlayerX = 0.0;
    static double prevPlayerY = 0.0;
    static bool first = true;

    if (first) {
        prevPlayerX = player.x;
        prevPlayerY = player.y;
        first = false;
    }

    double dx = player.x - prevPlayerX;
    double dy = player.y - prevPlayerY;

    prevPlayerX = player.x;
    prevPlayerY = player.y;

    const double EPS = 0.01;

    int left = (dx < -EPS);
    int right = (dx > EPS);
    int up = (dy < -EPS);
    int down = (dy > EPS);

    // 左右移動：移動を始めた瞬間のみ
    if (left && !gTetris.prevLeft) {
        TetrisMove(-1, 0);
    }
    if (right && !gTetris.prevRight) {
        TetrisMove(1, 0);
    }

    // 回転：上方向へ移動を始めた瞬間
    if (up && !gTetris.prevUp) {
        TetrisRotate();
    }

    gTetris.prevLeft = left;
    gTetris.prevRight = right;
    gTetris.prevUp = up;

    ++gTetris.tick;

    // 下方向へ移動中は軟落下、未移動時は一定間隔で自動落下
    if (down) {
        if (gTetris.tick % 4 == 0) {
            if (!TetrisMove(0, 1)) {
                TetrisLock();
            }
        }
    }
    else {
        if (gTetris.tick % 30 == 0) {
            if (!TetrisMove(0, 1)) {
                TetrisLock();
            }
        }
    }
}

// ============================================================
// 敵弾による描画
// ============================================================
static void ClearShots(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;

    while (p != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* next = p->next;
        delete p;
        p = next;
    }

    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
}

static void AddShot(sEnemyShotSet* pEnemyShotSet, double x, double y, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;

    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = 0.0;
    pEnemyShot->speed = 0.0;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

static void TetrisRebuildVisual(sEnemyShotSet* pEnemyShotSet)
{
    ClearShots(pEnemyShotSet);

    // 固定ブロック：大玉
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            int v = gTetris.board[r][c];
            if (v == 0) continue;

            int color = (v - 1) % 7;
            double x = X0 + c * CELL + CELL / 2.0;
            double y = Y0 + r * CELL + CELL / 2.0;

            AddShot(pEnemyShotSet, x, y, img_enemyShotMediumBall[color]);
        }
    }

    // 落下中ブロック：大玉（橙）
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (!gTetris.curShape[r][c]) continue;

            int bx = gTetris.curX + c;
            int by = gTetris.curY + r;

            if (bx < 0 || bx >= COLS || by < 0 || by >= ROWS) continue;

            double x = X0 + bx * CELL + CELL / 2.0;
            double y = Y0 + by * CELL + CELL / 2.0;

            AddShot(pEnemyShotSet, x, y, img_enemyShotMediumBall[8]);
        }
    }

    // 枠：中玉（白）
    for (int c = 0; c <= COLS; ++c) {
        double x = X0 + c * CELL;

        AddShot(pEnemyShotSet, x, Y0, img_enemyShotSmallBall[6]);
        AddShot(pEnemyShotSet, x, Y0 + ROWS * CELL, img_enemyShotSmallBall[6]);
    }

    for (int r = 0; r <= ROWS; ++r) {
        double y = Y0 + r * CELL;

        AddShot(pEnemyShotSet, X0, y, img_enemyShotSmallBall[6]);
        AddShot(pEnemyShotSet, X0 + COLS * CELL, y, img_enemyShotSmallBall[6]);
    }
}

static void TetrisPattern(sEnemyShotSet* pEnemyShotSet)
{
    pEnemyShotSet->alive = 1000000;

    TetrisUpdate();
    TetrisRebuildVisual(pEnemyShotSet);
}

// ============================================================
// 敵本体
// ============================================================
void EnemyPat_Tetris_DeepSeek()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 1000;

        TetrisReset();

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;

        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = TetrisPattern;
        pEnemyShotSet->x = 240.0;
        pEnemyShotSet->y = 240.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 1000000;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}