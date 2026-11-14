#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// テトリス弾幕
// 画面上の盤面・枠・ミノは、すべて敵弾として生成する。
// 操作入力は key[] の仮想キー番号を使わず、player.x / player.y
// の前フレームからの移動方向を調べて取得する。
// ============================================================

namespace {
    const int BOARD_COLS = 10;
    const int BOARD_ROWS = 20;
    const double CELL_SIZE = 18.0;
    const double BOARD_LEFT = 150.0;
    const double BOARD_TOP = 60.0;
    const double BOARD_RIGHT = BOARD_LEFT + BOARD_COLS * CELL_SIZE;
    const double BOARD_BOTTOM = BOARD_TOP + BOARD_ROWS * CELL_SIZE;

    // board[][] : 0 は空き、それ以外はミノ種別 + 1
    // boardShot[][] : 固定ブロックを表す敵弾へのポインタ
    int board[BOARD_ROWS][BOARD_COLS] = {};
    sEnemyShot* boardShot[BOARD_ROWS][BOARD_COLS] = {};
    sEnemyShot* activeShot[4] = {};

    sEnemyShotSet* tetrisShotSet = nullptr;

    int currentPiece = 0;
    int currentRotation = 0;
    int pieceX = 3;
    int pieceY = 0;

    int totalLines = 0;
    int gameOver = 0;
    int gravityTimer = 0;
    int groundedFrames = 0;

    // プレイヤーの移動差分から入力方向を読み取るための状態
    double previousPlayerX = 0.0;
    double previousPlayerY = 0.0;
    int previousVerticalDirection = 0;
    int horizontalHoldDirection = 0;
    int horizontalHoldFrames = 0;
    int softDropHoldFrames = 0;

    // ミノの色: 0赤、1黄、2緑、3シアン、4青、5マゼンタ、8橙
    // I, O, T, S, Z, J, L の順
    const int PIECE_COLOR[7] = { 3, 1, 5, 2, 0, 4, 8 };

    // 回転前の4ブロックの座標 (4x4 マス内)
    const int BASE_X[7][4] = {
        { 0, 1, 2, 3 }, // I
        { 1, 2, 1, 2 }, // O
        { 1, 0, 1, 2 }, // T
        { 1, 2, 0, 1 }, // S
        { 0, 1, 1, 2 }, // Z
        { 0, 0, 1, 2 }, // J
        { 2, 0, 1, 2 }  // L
    };
    const int BASE_Y[7][4] = {
        { 1, 1, 1, 1 }, // I
        { 0, 0, 1, 1 }, // O
        { 0, 1, 1, 1 }, // T
        { 0, 0, 1, 1 }, // S
        { 0, 0, 1, 1 }, // Z
        { 0, 1, 1, 1 }, // J
        { 0, 1, 1, 1 }  // L
    };

    // 描画専用の弾セット。移動処理は行わない。
    static void TetrisStationaryShots(sEnemyShotSet*)
    {
    }

    static sEnemyShot* AddTetrisShot(double x, double y, int imageKind)
    {
        if (tetrisShotSet == nullptr || tetrisShotSet->pEnemyShotHead == nullptr) {
            return nullptr;
        }

        sEnemyShot* shot = new sEnemyShot;
        shot->x = x;
        shot->y = y;
        shot->muki = 0.0;
        shot->speed = 0.0;
        shot->kind = imageKind;
        shot->margin = 1000.0;

        // pEnemyShot->count はメインルーチン側で管理する。
        shot->prev = tetrisShotSet->pEnemyShotHead->prev;
        shot->next = tetrisShotSet->pEnemyShotHead;
        tetrisShotSet->pEnemyShotHead->prev->next = shot;
        tetrisShotSet->pEnemyShotHead->prev = shot;
        return shot;
    }

    static void RemoveTetrisShot(sEnemyShot* shot)
    {
        if (shot == nullptr) return;

        if (shot->prev != nullptr && shot->next != nullptr) {
            shot->prev->next = shot->next;
            shot->next->prev = shot->prev;
        }
        shot->prev = nullptr;
        shot->next = nullptr;
        delete shot;
    }

    static double CellCenterX(int column)
    {
        return BOARD_LEFT + (column + 0.5) * CELL_SIZE;
    }

    static double CellCenterY(int row)
    {
        return BOARD_TOP + (row + 0.5) * CELL_SIZE;
    }

    // 回転後のブロック座標を求める。各回転状態の左上を (0, 0) に正規化する。
    static void GetPieceCell(int piece, int rotation, int index, int* outX, int* outY)
    {
        int xs[4];
        int ys[4];
        int minX = 100;
        int minY = 100;

        for (int i = 0; i < 4; ++i) {
            int x = BASE_X[piece][i];
            int y = BASE_Y[piece][i];

            for (int r = 0; r < (rotation & 3); ++r) {
                int nextX = -y;
                int nextY = x;
                x = nextX;
                y = nextY;
            }

            xs[i] = x;
            ys[i] = y;
            if (x < minX) minX = x;
            if (y < minY) minY = y;
        }

        *outX = xs[index] - minX;
        *outY = ys[index] - minY;
    }

    static int CanPlace(int piece, int rotation, int x, int y)
    {
        for (int i = 0; i < 4; ++i) {
            int dx, dy;
            GetPieceCell(piece, rotation, i, &dx, &dy);

            int bx = x + dx;
            int by = y + dy;
            if (bx < 0 || bx >= BOARD_COLS || by < 0 || by >= BOARD_ROWS) {
                return 0;
            }
            if (board[by][bx] != 0) {
                return 0;
            }
        }
        return 1;
    }

    static void SyncActiveShots()
    {
        if (gameOver) return;

        for (int i = 0; i < 4; ++i) {
            int dx, dy;
            GetPieceCell(currentPiece, currentRotation, i, &dx, &dy);

            if (activeShot[i] == nullptr) {
                activeShot[i] = AddTetrisShot(
                    CellCenterX(pieceX + dx),
                    CellCenterY(pieceY + dy),
                    img_enemyShotMediumBall[PIECE_COLOR[currentPiece]]
                );
            }
            else {
                activeShot[i]->x = CellCenterX(pieceX + dx);
                activeShot[i]->y = CellCenterY(pieceY + dy);
                activeShot[i]->kind = img_enemyShotMediumBall[PIECE_COLOR[currentPiece]];
            }
        }
    }

    static void UpdateBoardShotPositions()
    {
        for (int y = 0; y < BOARD_ROWS; ++y) {
            for (int x = 0; x < BOARD_COLS; ++x) {
                if (boardShot[y][x] != nullptr) {
                    boardShot[y][x]->x = CellCenterX(x);
                    boardShot[y][x]->y = CellCenterY(y);
                }
            }
        }
    }

    static void CreateBoardFrame()
    {
        // 中玉を並べ、盤面の四辺を敵弾で表現する。
        const double spacing = 9.0;
        const int frameKind = img_enemyShotSmallBall[6];

        for (double x = BOARD_LEFT; x <= BOARD_RIGHT + 0.1; x += spacing) {
            AddTetrisShot(x, BOARD_TOP, frameKind);
            AddTetrisShot(x, BOARD_BOTTOM, frameKind);
        }
        for (double y = BOARD_TOP + spacing; y < BOARD_BOTTOM; y += spacing) {
            AddTetrisShot(BOARD_LEFT, y, frameKind);
            AddTetrisShot(BOARD_RIGHT, y, frameKind);
        }
    }

    static void SpawnPiece()
    {
        currentPiece = GetRand(6); // 0～6 の7種類
        currentRotation = 0;
        pieceX = 3;
        pieceY = 0;
        gravityTimer = 0;
        groundedFrames = 0;

        if (!CanPlace(currentPiece, currentRotation, pieceX, pieceY)) {
            gameOver = 1;
            for (int i = 0; i < 4; ++i) {
                RemoveTetrisShot(activeShot[i]);
                activeShot[i] = nullptr;
            }
            return;
        }

        SyncActiveShots();
    }

    static void TryMoveHorizontal(int direction)
    {
        if (CanPlace(currentPiece, currentRotation, pieceX + direction, pieceY)) {
            pieceX += direction;
            groundedFrames = 0;
        }
    }

    static void TryRotateClockwise()
    {
        if (currentPiece == 1) return; // O ミノは回転しても形が変わらない

        int nextRotation = (currentRotation + 1) & 3;

        // 簡易的な壁蹴り。通常位置で失敗した場合、左右に1マスずらして試す。
        if (CanPlace(currentPiece, nextRotation, pieceX, pieceY)) {
            currentRotation = nextRotation;
            groundedFrames = 0;
        }
        else if (CanPlace(currentPiece, nextRotation, pieceX - 1, pieceY)) {
            currentRotation = nextRotation;
            --pieceX;
            groundedFrames = 0;
        }
        else if (CanPlace(currentPiece, nextRotation, pieceX + 1, pieceY)) {
            currentRotation = nextRotation;
            ++pieceX;
            groundedFrames = 0;
        }
    }

    static int ClearFullLines()
    {
        int cleared = 0;

        // 下から調べ、消去後に同じ行をもう一度確認する。
        for (int row = BOARD_ROWS - 1; row >= 0; --row) {
            int full = 1;
            for (int x = 0; x < BOARD_COLS; ++x) {
                if (board[row][x] == 0) {
                    full = 0;
                    break;
                }
            }

            if (!full) continue;

            // 消去行の敵弾をリストから取り除く。
            for (int x = 0; x < BOARD_COLS; ++x) {
                RemoveTetrisShot(boardShot[row][x]);
                boardShot[row][x] = nullptr;
                board[row][x] = 0;
            }

            // 上の行を1段ずつ落とす。
            for (int y = row; y > 0; --y) {
                for (int x = 0; x < BOARD_COLS; ++x) {
                    board[y][x] = board[y - 1][x];
                    boardShot[y][x] = boardShot[y - 1][x];
                }
            }
            for (int x = 0; x < BOARD_COLS; ++x) {
                board[0][x] = 0;
                boardShot[0][x] = nullptr;
            }

            ++cleared;
            ++row; // 落ちてきた行を再確認
        }

        if (cleared > 0) {
            totalLines += cleared;
            UpdateBoardShotPositions();
        }
        return cleared;
    }

    static void LockCurrentPiece()
    {
        // 操作中ミノの4発を固定ブロックとして盤面に残す。
        for (int i = 0; i < 4; ++i) {
            int dx, dy;
            GetPieceCell(currentPiece, currentRotation, i, &dx, &dy);
            int bx = pieceX + dx;
            int by = pieceY + dy;

            if (bx < 0 || bx >= BOARD_COLS || by < 0 || by >= BOARD_ROWS) {
                continue;
            }

            board[by][bx] = currentPiece + 1;
            boardShot[by][bx] = activeShot[i];
            if (boardShot[by][bx] != nullptr) {
                boardShot[by][bx]->x = CellCenterX(bx);
                boardShot[by][bx]->y = CellCenterY(by);
                boardShot[by][bx]->kind = img_enemyShotMediumBall[PIECE_COLOR[currentPiece]];
            }
            activeShot[i] = nullptr;
        }

        int cleared = ClearFullLines();
        if (cleared > 0) {
            // nライン消しのダメージ: 100 * n(n+1) / 2
            int damage = 100 * cleared * (cleared + 1) / 2;
            enemy.hp -= damage;
            if (enemy.hp < 0) enemy.hp = 0;
        }

        SpawnPiece();
    }

    static void ProcessPlayerMovement()
    {
        double dx = player.x - previousPlayerX;
        double dy = player.y - previousPlayerY;

        // 自機の座標差分を移動方向として扱う。
        // 自機が左/右へ動けば左右移動、下へ動けばソフトドロップ、上へ動けば回転。
        const double inputThreshold = 0.01;
        int horizontalDirection = 0;
        int verticalDirection = 0;

        if (dx < -inputThreshold) horizontalDirection = -1;
        else if (dx > inputThreshold) horizontalDirection = 1;

        if (dy < -inputThreshold) verticalDirection = -1;
        else if (dy > inputThreshold) verticalDirection = 1;

        // 左右: 最初は即時移動、その後は長押しリピート。
        if (horizontalDirection != 0) {
            if (horizontalDirection != horizontalHoldDirection) {
                TryMoveHorizontal(horizontalDirection);
                horizontalHoldDirection = horizontalDirection;
                horizontalHoldFrames = 0;
            }
            else {
                ++horizontalHoldFrames;
                if (horizontalHoldFrames >= 8 && (horizontalHoldFrames - 8) % 3 == 0) {
                    TryMoveHorizontal(horizontalDirection);
                }
            }
        }
        else {
            horizontalHoldDirection = 0;
            horizontalHoldFrames = 0;
        }

        // 上: 押し始めの移動を回転として扱う。連続回転には一度下方向へ戻す。
        if (verticalDirection < 0 && previousVerticalDirection >= 0) {
            TryRotateClockwise();
        }

        // 下: 押した瞬間に1段、その後は3フレームごとにソフトドロップ。
        if (verticalDirection > 0) {
            ++softDropHoldFrames;
            if (softDropHoldFrames == 1 || softDropHoldFrames % 3 == 0) {
                if (CanPlace(currentPiece, currentRotation, pieceX, pieceY + 1)) {
                    ++pieceY;
                    gravityTimer = 0;
                    groundedFrames = 0;
                }
            }
        }
        else {
            softDropHoldFrames = 0;
        }

        previousVerticalDirection = verticalDirection;
        previousPlayerX = player.x;
        previousPlayerY = player.y;
    }

    static void InitializeTetris()
    {
        enemy.x = 240.0;
        enemy.y = 28.0;
        enemy.maxHp = enemy.hp = 1000; // サンプルの規定値

        for (int y = 0; y < BOARD_ROWS; ++y) {
            for (int x = 0; x < BOARD_COLS; ++x) {
                board[y][x] = 0;
                boardShot[y][x] = nullptr;
            }
        }
        for (int i = 0; i < 4; ++i) activeShot[i] = nullptr;

        totalLines = 0;
        gameOver = 0;
        gravityTimer = 0;
        groundedFrames = 0;
        horizontalHoldDirection = 0;
        horizontalHoldFrames = 0;
        softDropHoldFrames = 0;
        previousVerticalDirection = 0;
        previousPlayerX = player.x;
        previousPlayerY = player.y;

        // 専用素材がないため、枠もブロックも敵弾画像で描画する。
        tetrisShotSet = new sEnemyShotSet;
        tetrisShotSet->count = 0;
        tetrisShotSet->patternFunc = TetrisStationaryShots;
        tetrisShotSet->x = 240.0;
        tetrisShotSet->y = 240.0;
        tetrisShotSet->alive = 999999;

        tetrisShotSet->pEnemyShotHead = new sEnemyShot;
        tetrisShotSet->pEnemyShotHead->prev = tetrisShotSet->pEnemyShotHead;
        tetrisShotSet->pEnemyShotHead->next = tetrisShotSet->pEnemyShotHead;

        tetrisShotSet->prev = enemyShotSetHead.prev;
        tetrisShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = tetrisShotSet;
        enemyShotSetHead.prev = tetrisShotSet;

        CreateBoardFrame();
        SpawnPiece();
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_Tetris_ChatGPT()
{
    if (count == 1) {
        InitializeTetris();
        return;
    }

    // ボスは盤面上部に固定する。
    enemy.x = 240.0;
    enemy.y = 28.0;

    if (tetrisShotSet == nullptr || gameOver) {
        return;
    }

    ProcessPlayerMovement();

    // レベルが上がるほど自然落下を速くする。
    int gravityInterval = 30 - (totalLines / 10) * 2;
    if (gravityInterval < 5) gravityInterval = 5;

    ++gravityTimer;
    if (gravityTimer >= gravityInterval) {
        gravityTimer = 0;
        if (CanPlace(currentPiece, currentRotation, pieceX, pieceY + 1)) {
            ++pieceY;
            groundedFrames = 0;
        }
    }

    // 接地中は少し猶予を与えてから固定する。
    if (CanPlace(currentPiece, currentRotation, pieceX, pieceY + 1)) {
        groundedFrames = 0;
    }
    else {
        ++groundedFrames;
        if (groundedFrames >= 20) {
            LockCurrentPiece();
        }
    }

    SyncActiveShots();
}
