#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  テトリス用定数・データ
// ============================================================
static const int FIELD_W = 10;
static const int FIELD_H = 20;
static const int CELL = 18;                 // 1マスのピクセルサイズ
static const double FIELD_LEFT = 240.0 - FIELD_W * CELL / 2.0;
static const double FIELD_TOP = 80.0;       // プレイフィールド上端
static const double FIELD_BOTTOM = FIELD_TOP + FIELD_H * CELL;

// テトロミノ定義 (type 0-6: I O T S Z J L)
// 各回転 0-3 について相対オフセット 4個
static const int PIECE_OFS[7][4][4][2] = {
    // I
    {
        {{0,1},{1,1},{2,1},{3,1}},
        {{2,0},{2,1},{2,2},{2,3}},
        {{0,2},{1,2},{2,2},{3,2}},
        {{1,0},{1,1},{1,2},{1,3}}
    },
    // O
    {
        {{1,0},{2,0},{1,1},{2,1}},
        {{1,0},{2,0},{1,1},{2,1}},
        {{1,0},{2,0},{1,1},{2,1}},
        {{1,0},{2,0},{1,1},{2,1}}
    },
    // T
    {
        {{1,0},{0,1},{1,1},{2,1}},
        {{1,0},{1,1},{2,1},{1,2}},
        {{0,1},{1,1},{2,1},{1,2}},
        {{1,0},{0,1},{1,1},{1,2}}
    },
    // S
    {
        {{1,0},{2,0},{0,1},{1,1}},
        {{1,0},{1,1},{2,1},{2,2}},
        {{1,1},{2,1},{0,2},{1,2}},
        {{0,0},{0,1},{1,1},{1,2}}
    },
    // Z
    {
        {{0,0},{1,0},{1,1},{2,1}},
        {{2,0},{1,1},{2,1},{1,2}},
        {{0,1},{1,1},{1,2},{2,2}},
        {{1,0},{0,1},{1,1},{0,2}}
    },
    // J
    {
        {{0,0},{0,1},{1,1},{2,1}},
        {{1,0},{2,0},{1,1},{1,2}},
        {{0,1},{1,1},{2,1},{2,2}},
        {{1,0},{1,1},{0,2},{1,2}}
    },
    // L
    {
        {{2,0},{0,1},{1,1},{2,1}},
        {{1,0},{1,1},{1,2},{2,2}},
        {{0,1},{1,1},{2,1},{0,2}},
        {{0,0},{1,0},{1,1},{1,2}}
    }
};

// 色 (img_enemyShot* の添字)
// 0赤 1黄 2緑 3シアン 4青 5マゼンタ 6白 7黒 8橙
static const int PIECE_COLOR[7] = { 3, 1, 5, 2, 0, 4, 8 }; // I O T S Z J L

// ============================================================
//  状態
// ============================================================
static int grid[FIELD_H + 2][FIELD_W + 2];          // 0=空, 1〜 = 色+1
static sEnemyShot* fieldShot[FIELD_H + 2][FIELD_W + 2]; // 対応する弾ポインタ

static int curType, curRot, curX, curY;
static int fallTimer;
static int moveCool;            // 左右・回転の連打抑制
static int softDropCool;
static bool gameOver;
static bool hasActive;
static sEnemyShotSet* pFieldSet;    // 壁＋固定ブロック用
static sEnemyShotSet* pActiveSet;   // 落下中ミノ用
static sEnemyShot* activeShots[4];

static double prevPlayerX, prevPlayerY;

// ============================================================
//  ユーティリティ
// ============================================================
static double CellToX(int gx) { return FIELD_LEFT + gx * CELL + CELL * 0.5; }
static double CellToY(int gy) { return FIELD_TOP + gy * CELL + CELL * 0.5; }

static bool Inside(int gx, int gy) {
    return gx >= 0 && gx < FIELD_W && gy >= 0 && gy < FIELD_H;
}

static bool Collide(int type, int rot, int x, int y) {
    for (int i = 0; i < 4; i++) {
        int gx = x + PIECE_OFS[type][rot][i][0];
        int gy = y + PIECE_OFS[type][rot][i][1];
        if (!Inside(gx, gy) || grid[gy][gx]) return true;
    }
    return false;
}

static void CreateWallsAndFieldSet() {
    pFieldSet = new sEnemyShotSet;
    pFieldSet->count = 0;
    pFieldSet->patternFunc = [](sEnemyShotSet*) {}; // 何もしない
    pFieldSet->x = 240.0;
    pFieldSet->y = 240.0;
    pFieldSet->muki = 0.0;
    pFieldSet->kind = 0;
    pFieldSet->alive = 999999;
    pFieldSet->pEnemyShotHead = new sEnemyShot;
    pFieldSet->pEnemyShotHead->prev = pFieldSet->pEnemyShotHead;
    pFieldSet->pEnemyShotHead->next = pFieldSet->pEnemyShotHead;
    pFieldSet->prev = enemyShotSetHead.prev;
    pFieldSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pFieldSet;
    enemyShotSetHead.prev = pFieldSet;

    // 左右の壁と底の壁を中玉（黒）で表現
    auto addWall = [&](double wx, double wy) {
        sEnemyShot* p = new sEnemyShot;
        p->x = wx; p->y = wy;
        p->muki = 0.0;
        p->speed = 0.0;
        p->kind = img_enemyShotMediumBall[7]; // 黒
        p->margin = 9999.0; // 消えないように
        p->prev = pFieldSet->pEnemyShotHead->prev;
        p->next = pFieldSet->pEnemyShotHead;
        pFieldSet->pEnemyShotHead->prev->next = p;
        pFieldSet->pEnemyShotHead->prev = p;
    };

    // 左壁・右壁
    for (int y = -1; y <= FIELD_H; y++) {
        addWall(CellToX(-1), CellToY(y));
        addWall(CellToX(FIELD_W), CellToY(y));
    }
    // 底
    for (int x = 0; x < FIELD_W; x++) {
        addWall(CellToX(x), CellToY(FIELD_H));
    }
    // 上枠（薄く）
    for (int x = -1; x <= FIELD_W; x++) {
        addWall(CellToX(x), CellToY(-1));
    }
}

static void AddLockedBlock(int gx, int gy, int color) {
    if (!Inside(gx, gy)) return;
    if (fieldShot[gy][gx]) return;

    sEnemyShot* p = new sEnemyShot;
    p->x = CellToX(gx);
    p->y = CellToY(gy);
    p->muki = 0.0;
    p->speed = 0.0;
    p->kind = img_enemyShotMediumBall[color];
    p->margin = 9999.0;
    p->param_i[0] = gx;
    p->param_i[1] = gy;
    p->prev = pFieldSet->pEnemyShotHead->prev;
    p->next = pFieldSet->pEnemyShotHead;
    pFieldSet->pEnemyShotHead->prev->next = p;
    pFieldSet->pEnemyShotHead->prev = p;

    fieldShot[gy][gx] = p;
    grid[gy][gx] = color + 1;
}

static void RemoveShot(sEnemyShot* p) {
    if (!p) return;
    p->prev->next = p->next;
    p->next->prev = p->prev;
    delete p;
}

static void ClearLinesAndDamage() {
    int cleared = 0;
    int writeY = FIELD_H - 1;

    // 下から走査して消す行を集める
    for (int y = FIELD_H - 1; y >= 0; y--) {
        bool full = true;
        for (int x = 0; x < FIELD_W; x++) {
            if (!grid[y][x]) { full = false; break; }
        }
        if (full) {
            // この行の弾を消す
            for (int x = 0; x < FIELD_W; x++) {
                if (fieldShot[y][x]) {
                    RemoveShot(fieldShot[y][x]);
                    fieldShot[y][x] = nullptr;
                }
                grid[y][x] = 0;
            }
            cleared++;
        }
        else {
            if (writeY != y) {
                // 行を下へ落とす
                for (int x = 0; x < FIELD_W; x++) {
                    grid[writeY][x] = grid[y][x];
                    fieldShot[writeY][x] = fieldShot[y][x];
                    if (fieldShot[writeY][x]) {
                        fieldShot[writeY][x]->y = CellToY(writeY);
                        fieldShot[writeY][x]->param_i[1] = writeY;
                    }
                    grid[y][x] = 0;
                    fieldShot[y][x] = nullptr;
                }
            }
            writeY--;
        }
    }
    // 上部を空に
    for (int y = writeY; y >= 0; y--) {
        for (int x = 0; x < FIELD_W; x++) {
            grid[y][x] = 0;
            if (fieldShot[y][x]) {
                RemoveShot(fieldShot[y][x]);
                fieldShot[y][x] = nullptr;
            }
        }
    }

    if (cleared > 0) {
        // 三角数ダメージ
        int dmg = 100 * cleared * (cleared + 1) / 2;
        enemy.hp -= dmg;
        if (enemy.hp < 0) enemy.hp = 0;

        // 効果音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
    }
}

static void DestroyActiveShots() {
    if (!pActiveSet) return;
    for (int i = 0; i < 4; i++) {
        if (activeShots[i]) {
            RemoveShot(activeShots[i]);
            activeShots[i] = nullptr;
        }
    }
    // shotset 自体は残して再利用
}

static void SpawnActiveShots() {
    if (!pActiveSet) {
        pActiveSet = new sEnemyShotSet;
        pActiveSet->count = 0;
        pActiveSet->patternFunc = [](sEnemyShotSet* pSet) {
            // 毎フレーム位置を同期（後で更新）
            if (!hasActive) return;
            for (int i = 0; i < 4; i++) {
                if (activeShots[i]) {
                    int gx = curX + PIECE_OFS[curType][curRot][i][0];
                    int gy = curY + PIECE_OFS[curType][curRot][i][1];
                    activeShots[i]->x = CellToX(gx);
                    activeShots[i]->y = CellToY(gy);
                    activeShots[i]->speed = 0.0;
                }
            }
        };
        pActiveSet->x = 240.0;
        pActiveSet->y = 100.0;
        pActiveSet->muki = 0.0;
        pActiveSet->kind = 0;
        pActiveSet->alive = 999999;
        pActiveSet->pEnemyShotHead = new sEnemyShot;
        pActiveSet->pEnemyShotHead->prev = pActiveSet->pEnemyShotHead;
        pActiveSet->pEnemyShotHead->next = pActiveSet->pEnemyShotHead;
        pActiveSet->prev = enemyShotSetHead.prev;
        pActiveSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pActiveSet;
        enemyShotSetHead.prev = pActiveSet;
    }

    DestroyActiveShots();

    int col = PIECE_COLOR[curType];
    for (int i = 0; i < 4; i++) {
        sEnemyShot* p = new sEnemyShot;
        int gx = curX + PIECE_OFS[curType][curRot][i][0];
        int gy = curY + PIECE_OFS[curType][curRot][i][1];
        p->x = CellToX(gx);
        p->y = CellToY(gy);
        p->muki = 0.0;
        p->speed = 0.0;
        p->kind = img_enemyShotMediumBall[col];
        p->margin = 9999.0;
        p->prev = pActiveSet->pEnemyShotHead->prev;
        p->next = pActiveSet->pEnemyShotHead;
        pActiveSet->pEnemyShotHead->prev->next = p;
        pActiveSet->pEnemyShotHead->prev = p;
        activeShots[i] = p;
    }
}

static void NewPiece() {
    curType = GetRand(6);           // 0〜6
    curRot = 0;
    curX = 3;
    curY = 0;
    fallTimer = 0;
    if (Collide(curType, curRot, curX, curY)) {
        gameOver = true;
        hasActive = false;
        DestroyActiveShots();
        // ゲームオーバー演出として弾をばら撒く
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        return;
    }
    hasActive = true;
    SpawnActiveShots();
}

static void LockPiece() {
    for (int i = 0; i < 4; i++) {
        int gx = curX + PIECE_OFS[curType][curRot][i][0];
        int gy = curY + PIECE_OFS[curType][curRot][i][1];
        AddLockedBlock(gx, gy, PIECE_COLOR[curType]);
    }
    DestroyActiveShots();
    hasActive = false;
    ClearLinesAndDamage();
    NewPiece();
}

// ============================================================
//  入力（自機の移動方向から取得）
// ============================================================
static void ProcessInput() {
    if (gameOver || !hasActive) return;

    double dx = player.x - prevPlayerX;
    double dy = player.y - prevPlayerY;

    // 移動方向を離散化（閾値で判定）
    bool left = dx < -0.5;
    bool right = dx > 0.5;
    bool up = dy < -0.5;
    bool down = dy > 0.5;

    // 連打抑制
    if (moveCool > 0) moveCool--;
    if (softDropCool > 0) softDropCool--;

    if (left && moveCool == 0) {
        if (!Collide(curType, curRot, curX - 1, curY)) {
            curX--;
            moveCool = 6;
        }
    }
    if (right && moveCool == 0) {
        if (!Collide(curType, curRot, curX + 1, curY)) {
            curX++;
            moveCool = 6;
        }
    }
    if (up && moveCool == 0) {
        int nrot = (curRot + 1) % 4;
        if (!Collide(curType, nrot, curX, curY)) {
            curRot = nrot;
            moveCool = 10;
        }
        else if (!Collide(curType, nrot, curX - 1, curY)) {
            curX--; curRot = nrot; moveCool = 10;
        }
        else if (!Collide(curType, nrot, curX + 1, curY)) {
            curX++; curRot = nrot; moveCool = 10;
        }
    }
    if (down) {
        // ソフトドロップ
        if (softDropCool == 0) {
            if (!Collide(curType, curRot, curX, curY + 1)) {
                curY++;
                fallTimer = 0;
                softDropCool = 3;
            }
            else {
                LockPiece();
            }
        }
    }

    // 位置同期（patternFuncでもやるが即時反映のため）
    for (int i = 0; i < 4; i++) {
        if (activeShots[i]) {
            int gx = curX + PIECE_OFS[curType][curRot][i][0];
            int gy = curY + PIECE_OFS[curType][curRot][i][1];
            activeShots[i]->x = CellToX(gx);
            activeShots[i]->y = CellToY(gy);
        }
    }
}

// ============================================================
//  敵本体パターン
// ============================================================
void EnemyPat_Tetris_Grok()
{
    if (count == 1) {
        // 初期化
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 1000;

        for (int y = 0; y < FIELD_H + 2; y++)
            for (int x = 0; x < FIELD_W + 2; x++) {
                grid[y][x] = 0;
                fieldShot[y][x] = nullptr;
            }

        pFieldSet = nullptr;
        pActiveSet = nullptr;
        for (int i = 0; i < 4; i++) activeShots[i] = nullptr;

        gameOver = false;
        hasActive = false;
        fallTimer = 0;
        moveCool = 0;
        softDropCool = 0;
        prevPlayerX = player.x;
        prevPlayerY = player.y;

        CreateWallsAndFieldSet();
        NewPiece();
        return;
    }

    // ボスはほぼ静止（少しだけ揺れる）
    enemy.x = 240.0 + 8.0 * sin(count * 0.03);
    enemy.y = 40.0;

    if (gameOver) {
        // ゲームオーバー後は何もしない（ボスは残る）
        return;
    }

    // 入力処理（自機の移動方向から）
    ProcessInput();
    prevPlayerX = player.x;
    prevPlayerY = player.y;

    // 自然落下
    if (hasActive) {
        fallTimer++;
        int interval = 40; // 約2/3秒に1マス（60fps想定）
        if (fallTimer >= interval) {
            fallTimer = 0;
            if (!Collide(curType, curRot, curX, curY + 1)) {
                curY++;
            }
            else {
                LockPiece();
            }
        }
        // 位置再同期
        for (int i = 0; i < 4; i++) {
            if (activeShots[i]) {
                int gx = curX + PIECE_OFS[curType][curRot][i][0];
                int gy = curY + PIECE_OFS[curType][curRot][i][1];
                activeShots[i]->x = CellToX(gx);
                activeShots[i]->y = CellToY(gy);
            }
        }
    }
}
