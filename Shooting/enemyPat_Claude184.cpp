#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  弾幕テトリス
//
//  ・盤面 10x20。ブロック・枠・NEXT・ゴースト・演出は全て敵弾で表現する。
//      ブロック   : 大玉(20.0x20.0)  … 1マス(20px)にぴったり収まる
//      枠 / NEXT枠: 中玉(7.0x7.0) 白 … 6px間隔で並べて線にする
//      ゴースト   : 中玉(7.0x7.0)    … 着地予測位置にミノと同じ色で表示
//      火花       : 小玉(2.5x2.5)    … ライン消去時に上方向へ散る
//  ・ミノの色は標準配色に合わせて 7色を使い分ける
//      I:シアン(3) O:黄(1) T:マゼンタ(5) S:緑(2) Z:赤(0) J:青(4) L:橙(8)
//  ・キー入力は自機の移動方向から取得する
//      左右 : ミノの左右移動(DAS/ARR付き)
//      上   : 時計回りに回転(壁蹴り付き)
//      下   : ソフトドロップ
//  ・nライン消しでボスに 100*n*(n+1)/2 ダメージ
// ============================================================

// 1 にすると、自機を毎フレーム固定位置に戻して「その1フレームの移動量」だけを入力として読む。
//   (画面端で押し続けても移動量が 0 にならないので、入力が途切れない。
//    また自機が盤面の弾に当たらないよう、盤面から離れた場所に置く)
// 0 にすると自機は自由に動くが、画面端では入力を検出できず、盤面の弾にも当たる。
#define TET_PIN_PLAYER 1

// ---------- 盤面・配置 ----------
static const int    TET_COLS = 10;      // 盤面の列数
static const int    TET_ROWS = 20;      // 盤面の行数
static const double TET_CELL = 20.0;    // 1マスの大きさ(大玉と同じ)
static const double TET_FIELD_X = 140.0;   // 盤面の左端 (盤面は x:140〜340)
static const double TET_FIELD_Y = 50.0;    // 盤面の上端 (盤面は y:50〜450)
static const double TET_NEXT_X = 410.0;   // NEXT表示の中心
static const double TET_NEXT_Y = 100.0;
static const double TET_PIN_X = 60.0;    // 自機の固定位置(盤面の左側の空き地)
static const double TET_PIN_Y = 400.0;

// ---------- タイミング(フレーム) ----------
static const int TET_DAS = 12;  // 左右押しっぱなしで連続移動を始めるまで
static const int TET_ARR = 3;   // 連続移動の間隔
static const int TET_SOFT_INTERVAL = 2;   // ソフトドロップ中の落下間隔
static const int TET_LOCK_DELAY = 30;  // 接地してから固定されるまで
static const int TET_LOCK_RESET_MAX = 15;  // 接地中の操作で固定タイマーを戻せる回数
static const int TET_CLEAR_WAIT = 24;  // ライン消去演出の待ち時間
static const int TET_OVER_WAIT = 120; // ゲームオーバー演出の待ち時間
static const int TET_INTERVAL_START = 40;  // 初期の落下間隔(フレーム/マス)
static const int TET_INTERVAL_MIN = 6;   // 最速の落下間隔

// ---------- 進行状態 ----------
static const int TET_PH_PLAY = 0;         // 操作中
static const int TET_PH_CLEAR = 1;         // ライン消去演出中
static const int TET_PH_OVER = 2;         // ゲームオーバー演出中

// ---------- 弾の挙動(param_i[0]) ----------
static const int TET_ST_NONE = 0;          // 通常(speed分だけ直進)
static const int TET_ST_SUCK = 1;          // 加速しながらボスへ飛ぶ
static const int TET_ST_FALL = 2;          // 重力で落ちていく

// ---------- ミノの形状 ----------
// 回転0の形(箱内の x,y)。回転1〜3は TetInit で自動生成する。
static const int tetShapeSize[7] = { 4, 2, 3, 3, 3, 3, 3 };   // 箱の大きさ
static const int tetBaseShape[7][4][2] = {
    { {0,1}, {1,1}, {2,1}, {3,1} },   // I
    { {0,0}, {1,0}, {0,1}, {1,1} },   // O
    { {1,0}, {0,1}, {1,1}, {2,1} },   // T
    { {1,0}, {2,0}, {0,1}, {1,1} },   // S
    { {0,0}, {1,0}, {1,1}, {2,1} },   // Z
    { {0,0}, {0,1}, {1,1}, {2,1} },   // J
    { {2,0}, {0,1}, {1,1}, {2,1} },   // L
};
// 弾の色: 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
static const int tetColor[7] = { 3, 1, 5, 2, 0, 4, 8 };
static int tetShape[7][4][4][2];      // [種類][回転][ブロック][x,y]

// ---------- ゲーム状態 ----------
static int  tetPhase;
static int  tetPhaseTimer;
static int  tetTotalLines;

static sEnemyShot* tetCell[TET_ROWS][TET_COLS];   // 固定済みブロックの弾
static bool        tetFullRow[TET_ROWS];          // 消去中の行

static int  tetType, tetRot, tetX, tetY;          // 操作中ミノ(箱の左上のマス座標)
static int  tetFallTimer, tetLockTimer, tetLockResets;
static sEnemyShot* tetCur[4];                     // 操作中ミノの弾
static sEnemyShot* tetGhost[4];                   // ゴーストの弾
static sEnemyShot* tetNextShot[4];                // NEXT表示の弾
static int  tetNextType;
static int  tetBag[7];
static int  tetBagPos;

static int    tetHoldL, tetHoldR, tetHoldU, tetHoldD;  // 各方向を押している連続フレーム数
static double tetPrevPlayerX, tetPrevPlayerY;

// ============================================================
//  基本ヘルパー
// ============================================================
static void TetPlaySound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

static double TetCellX(int c) { return TET_FIELD_X + TET_CELL * c + TET_CELL / 2.0; }
static double TetCellY(int r) { return TET_FIELD_Y + TET_CELL * r + TET_CELL / 2.0; }

// 弾を1つ生成して ShotSet のリストの末尾に繋ぐ
static sEnemyShot* TetNewShot(sEnemyShotSet* pEnemyShotSet, double x, double y, int kind, double muki)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = 0.0;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// 自分で作った弾をリストから外して削除する(ゴースト専用。画面外の弾はメインルーチンが消す)
static void TetDeleteShot(sEnemyShot* pEnemyShot)
{
    pEnemyShot->prev->next = pEnemyShot->next;
    pEnemyShot->next->prev = pEnemyShot->prev;
    delete pEnemyShot;
}

// (x0,y0)-(x1,y1) を中玉(白)の点線で結ぶ。枠の描画用。
static void TetAddLine(sEnemyShotSet* pEnemyShotSet, double x0, double y0, double x1, double y1)
{
    double len = sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
    int n = (int)(len / 6.0) + 1;
    double muki = atan2(y1 - y0, x1 - x0);
    for (int i = 0; i <= n; i++) {
        double t = (double)i / n;
        TetNewShot(pEnemyShotSet, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, img_enemyShotMediumBall[6], muki);
    }
}

// ============================================================
//  ミノの判定・7-bag
// ============================================================
static bool TetCanPlace(int type, int rot, int bx, int by)
{
    for (int b = 0; b < 4; b++) {
        int c = bx + tetShape[type][rot][b][0];
        int r = by + tetShape[type][rot][b][1];
        if (c < 0 || c >= TET_COLS || r < 0 || r >= TET_ROWS) return false;
        if (tetCell[r][c]) return false;
    }
    return true;
}

static int TetBagNext()
{
    if (tetBagPos >= 7) {
        for (int i = 0; i < 7; i++) tetBag[i] = i;
        for (int i = 6; i > 0; i--) {
            int j = GetRand(i);   // 0〜i の i+1 通り(Fisher-Yates)
            int tmp = tetBag[i]; tetBag[i] = tetBag[j]; tetBag[j] = tmp;
        }
        tetBagPos = 0;
    }
    return tetBag[tetBagPos++];
}

static int TetGravityInterval()
{
    int v = TET_INTERVAL_START - tetTotalLines * 3;
    return (v < TET_INTERVAL_MIN) ? TET_INTERVAL_MIN : v;
}

// ============================================================
//  弾の位置・見た目の更新
// ============================================================
// 操作中ミノとゴーストの弾の位置を現在の状態に合わせる
static void TetSyncPiece()
{
    int gy = tetY;
    while (TetCanPlace(tetType, tetRot, tetX, gy + 1)) gy++;

    for (int b = 0; b < 4; b++) {
        int dx = tetShape[tetType][tetRot][b][0];
        int dy = tetShape[tetType][tetRot][b][1];
        tetCur[b]->x = TetCellX(tetX + dx);
        tetCur[b]->y = TetCellY(tetY + dy);
        tetGhost[b]->x = TetCellX(tetX + dx);
        tetGhost[b]->y = TetCellY(gy + dy);
    }
}

// NEXT表示を tetNextType に合わせる(形の外接矩形をNEXT枠の中心に置く)
static void TetUpdateNext()
{
    int t = tetNextType;
    int minX = 99, maxX = -99, minY = 99, maxY = -99;
    for (int b = 0; b < 4; b++) {
        int x = tetShape[t][0][b][0], y = tetShape[t][0][b][1];
        if (x < minX) minX = x;
        if (x > maxX) maxX = x;
        if (y < minY) minY = y;
        if (y > maxY) maxY = y;
    }
    for (int b = 0; b < 4; b++) {
        tetNextShot[b]->kind = img_enemyShotMediumBall[tetColor[t]];
        tetNextShot[b]->x = TET_NEXT_X + (tetShape[t][0][b][0] - (minX + maxX) / 2.0) * TET_CELL;
        tetNextShot[b]->y = TET_NEXT_Y + (tetShape[t][0][b][1] - (minY + maxY) / 2.0) * TET_CELL;
    }
}

// ============================================================
//  ライン消去・ゲームオーバー演出
// ============================================================
// ブロックの弾をボスへ向かって飛ばし、上向きの火花を散らす
static void TetBreakCell(sEnemyShotSet* pEnemyShotSet, int r, int c)
{
    sEnemyShot* pEnemyShot = tetCell[r][c];
    tetCell[r][c] = nullptr;
    int color = pEnemyShot->param_i[1];

    pEnemyShot->muki = atan2(enemy.y - pEnemyShot->y, enemy.x - pEnemyShot->x);
    pEnemyShot->speed = 2.0;
    pEnemyShot->param_i[0] = TET_ST_SUCK;

    // 火花: 左右へ水平に飛んで自機の待機位置に届かないよう、真上〜斜め上(30°〜150°)に限定する
    for (int i = 0; i < 6; i++) {
        double muki = -DX_PI * (30 + GetRand(120)) / 180.0;
        sEnemyShot* pSpark = TetNewShot(pEnemyShotSet, pEnemyShot->x, pEnemyShot->y,
            img_enemyShotSmallBall[color], muki);
        pSpark->speed = 2.0 + GetRand(300) / 100.0;
    }
}

// 弾を重力で落とす(ゲームオーバー演出)
static void TetMakeFall(sEnemyShot* pEnemyShot)
{
    pEnemyShot->muki = DX_PI / 2.0 + (GetRand(20) - 10) / 100.0;
    pEnemyShot->speed = 0.5;
    pEnemyShot->param_i[0] = TET_ST_FALL;
}

// 消えた行を詰めて、残ったブロックの弾を1段ずつ下げる
static void TetCollapse()
{
    int dst = TET_ROWS - 1;
    for (int r = TET_ROWS - 1; r >= 0; r--) {
        if (tetFullRow[r]) continue;
        if (dst != r) {
            for (int c = 0; c < TET_COLS; c++) {
                tetCell[dst][c] = tetCell[r][c];
                tetCell[r][c] = nullptr;
                if (tetCell[dst][c]) tetCell[dst][c]->y = TetCellY(dst);
            }
        }
        dst--;
    }
    for (int r = 0; r < TET_ROWS; r++) tetFullRow[r] = false;
}

static void TetGameOver()
{
    for (int b = 0; b < 4; b++) {
        if (tetGhost[b]) { TetDeleteShot(tetGhost[b]); tetGhost[b] = nullptr; }
        if (tetCur[b]) { TetMakeFall(tetCur[b]);     tetCur[b] = nullptr; }
    }
    for (int r = 0; r < TET_ROWS; r++) {
        for (int c = 0; c < TET_COLS; c++) {
            if (tetCell[r][c]) { TetMakeFall(tetCell[r][c]); tetCell[r][c] = nullptr; }
        }
    }
    TetPlaySound(sound_enemyShot_heavy);
    tetPhase = TET_PH_OVER;
    tetPhaseTimer = TET_OVER_WAIT;
}

// ============================================================
//  ミノの出現・固定
// ============================================================
// 次のミノを出す。出せなければ false(= 積み上がり切った)
static bool TetSpawn(sEnemyShotSet* pEnemyShotSet)
{
    tetType = tetNextType;
    tetNextType = TetBagNext();
    tetRot = 0;
    tetX = (tetShapeSize[tetType] == 2) ? 4 : 3;
    tetY = 0;
    tetFallTimer = 0;
    tetLockTimer = 0;
    tetLockResets = 0;
    TetUpdateNext();

    // ゴーストを先に作る(リストの前=描画が後ろ側になり、ミノの下に隠れる)
    int color = tetColor[tetType];
    for (int b = 0; b < 4; b++) {
        tetGhost[b] = TetNewShot(pEnemyShotSet, 0.0, 0.0, img_enemyShotMediumBall[color], DX_PI / 2.0);
    }
    for (int b = 0; b < 4; b++) {
        tetCur[b] = TetNewShot(pEnemyShotSet, 0.0, 0.0, img_enemyShotMediumBall[color], DX_PI / 2.0);
        tetCur[b]->param_i[1] = color;
    }
    TetSyncPiece();
    return TetCanPlace(tetType, tetRot, tetX, tetY);
}

static void TetNextPiece(sEnemyShotSet* pEnemyShotSet)
{
    if (TetSpawn(pEnemyShotSet)) tetPhase = TET_PH_PLAY;
    else                         TetGameOver();
}

static void TetStartGame(sEnemyShotSet* pEnemyShotSet)
{
    tetTotalLines = 0;
    tetBagPos = 7;                 // 次の TetBagNext で袋を作り直す
    tetNextType = TetBagNext();
    TetNextPiece(pEnemyShotSet);
}

// 操作中ミノを盤面に固定し、ライン判定とボスへのダメージを行う
static void TetLock(sEnemyShotSet* pEnemyShotSet)
{
    for (int b = 0; b < 4; b++) {
        int c = tetX + tetShape[tetType][tetRot][b][0];
        int r = tetY + tetShape[tetType][tetRot][b][1];
        tetCell[r][c] = tetCur[b];
        tetCur[b] = nullptr;
        TetDeleteShot(tetGhost[b]);
        tetGhost[b] = nullptr;
    }
    TetPlaySound(sound_enemyShot_light);

    int n = 0;
    for (int r = 0; r < TET_ROWS; r++) {
        bool full = true;
        for (int c = 0; c < TET_COLS; c++) {
            if (!tetCell[r][c]) { full = false; break; }
        }
        tetFullRow[r] = full;
        if (full) n++;
    }
    if (n == 0) {
        TetNextPiece(pEnemyShotSet);
        return;
    }

    for (int r = 0; r < TET_ROWS; r++) {
        if (!tetFullRow[r]) continue;
        for (int c = 0; c < TET_COLS; c++) TetBreakCell(pEnemyShotSet, r, c);
    }
    tetTotalLines += n;

    // nライン消しで 100*n(n+1)/2 ダメージ (1:100 2:300 3:600 4:1000)
    enemy.hp -= 100 * n * (n + 1) / 2;
    if (enemy.hp < 0) enemy.hp = 0;

    if (n >= 4)      TetPlaySound(sound_enemyShot_extreme);
    else if (n == 3) TetPlaySound(sound_enemyShot_heavy);
    else             TetPlaySound(sound_enemyShot_medium);

    tetPhase = TET_PH_CLEAR;
    tetPhaseTimer = TET_CLEAR_WAIT;
}

// ============================================================
//  入力(自機の移動方向から取得)
// ============================================================
static void TetReadInput()
{
    double dx, dy;
#if TET_PIN_PLAYER
    dx = player.x - TET_PIN_X;
    dy = player.y - TET_PIN_Y;
    player.x = TET_PIN_X;
    player.y = TET_PIN_Y;
#else
    dx = player.x - tetPrevPlayerX;
    dy = player.y - tetPrevPlayerY;
    tetPrevPlayerX = player.x;
    tetPrevPlayerY = player.y;
#endif
    tetHoldL = (dx < -0.01) ? tetHoldL + 1 : 0;
    tetHoldR = (dx > 0.01) ? tetHoldR + 1 : 0;
    tetHoldU = (dy < -0.01) ? tetHoldU + 1 : 0;   // 画面上方向は y が減る
    tetHoldD = (dy > 0.01) ? tetHoldD + 1 : 0;
}

// 接地中に操作したら固定タイマーを戻す(無限に粘れないよう回数制限あり)
static void TetOnMoved()
{
    if (!TetCanPlace(tetType, tetRot, tetX, tetY + 1)) {
        if (tetLockResets < TET_LOCK_RESET_MAX) {
            tetLockTimer = 0;
            tetLockResets++;
        }
    }
}

static void TetTryMove(int dir)
{
    if (TetCanPlace(tetType, tetRot, tetX + dir, tetY)) {
        tetX += dir;
        TetOnMoved();
    }
}

static void TetTryRotate()
{
    static const int kick[5] = { 0, -1, 1, -2, 2 };   // 壁蹴り(横方向のみ)
    int newRot = (tetRot + 1) & 3;
    for (int i = 0; i < 5; i++) {
        if (TetCanPlace(tetType, newRot, tetX + kick[i], tetY)) {
            tetRot = newRot;
            tetX += kick[i];
            TetOnMoved();
            return;
        }
    }
}

// 操作中の1フレーム分
static void TetUpdatePlay(sEnemyShotSet* pEnemyShotSet)
{
    // 左右移動: 押した瞬間に1マス、DAS後はARR間隔で連続移動
    if (tetHoldL == 1 || (tetHoldL > TET_DAS && (tetHoldL - TET_DAS) % TET_ARR == 0)) TetTryMove(-1);
    if (tetHoldR == 1 || (tetHoldR > TET_DAS && (tetHoldR - TET_DAS) % TET_ARR == 0)) TetTryMove(1);

    // 回転: 押した瞬間のみ
    if (tetHoldU == 1) TetTryRotate();

    // 落下
    int interval = TetGravityInterval();
    if (tetHoldD > 0 && interval > TET_SOFT_INTERVAL) interval = TET_SOFT_INTERVAL;
    if (++tetFallTimer >= interval) {
        tetFallTimer = 0;
        if (TetCanPlace(tetType, tetRot, tetX, tetY + 1)) {
            tetY++;
            tetLockTimer = 0;
            tetLockResets = 0;
        }
    }

    // 接地判定(下を押していると早く固定される)
    if (TetCanPlace(tetType, tetRot, tetX, tetY + 1)) {
        tetLockTimer = 0;
    }
    else {
        tetLockTimer += (tetHoldD > 0) ? 4 : 1;
        if (tetLockTimer >= TET_LOCK_DELAY) {
            TetSyncPiece();
            TetLock(pEnemyShotSet);
            return;
        }
    }
    TetSyncPiece();
}

// ============================================================
//  初期化
// ============================================================
static void TetInit(sEnemyShotSet* pEnemyShotSet)
{
    // 形状テーブル(回転1〜3は 時計回り (x,y)->(n-1-y, x) で生成)
    for (int t = 0; t < 7; t++) {
        int n = tetShapeSize[t];
        for (int b = 0; b < 4; b++) {
            tetShape[t][0][b][0] = tetBaseShape[t][b][0];
            tetShape[t][0][b][1] = tetBaseShape[t][b][1];
        }
        for (int rot = 1; rot < 4; rot++) {
            for (int b = 0; b < 4; b++) {
                int x = tetShape[t][rot - 1][b][0];
                int y = tetShape[t][rot - 1][b][1];
                tetShape[t][rot][b][0] = n - 1 - y;
                tetShape[t][rot][b][1] = x;
            }
        }
    }

    for (int r = 0; r < TET_ROWS; r++) {
        tetFullRow[r] = false;
        for (int c = 0; c < TET_COLS; c++) tetCell[r][c] = nullptr;
    }
    for (int b = 0; b < 4; b++) {
        tetCur[b] = nullptr;
        tetGhost[b] = nullptr;
        tetNextShot[b] = nullptr;
    }
    tetHoldL = tetHoldR = tetHoldU = tetHoldD = 0;
    tetPhase = TET_PH_PLAY;
    tetPhaseTimer = 0;

#if TET_PIN_PLAYER
    player.x = TET_PIN_X;
    player.y = TET_PIN_Y;
#else
    tetPrevPlayerX = player.x;
    tetPrevPlayerY = player.y;
#endif

    // 盤面の枠(左壁・右壁・床。上は開けておく)
    double left = TET_FIELD_X - 6.0;
    double right = TET_FIELD_X + TET_CELL * TET_COLS + 6.0;
    double bottom = TET_FIELD_Y + TET_CELL * TET_ROWS + 6.0;
    TetAddLine(pEnemyShotSet, left, TET_FIELD_Y, left, bottom);
    TetAddLine(pEnemyShotSet, right, TET_FIELD_Y, right, bottom);
    TetAddLine(pEnemyShotSet, left, bottom, right, bottom);

    // NEXT枠
    double nl = TET_NEXT_X - 50.0, nr = TET_NEXT_X + 50.0;
    double nt = TET_NEXT_Y - 30.0, nb = TET_NEXT_Y + 30.0;
    TetAddLine(pEnemyShotSet, nl, nt, nr, nt);
    TetAddLine(pEnemyShotSet, nr, nt, nr, nb);
    TetAddLine(pEnemyShotSet, nr, nb, nl, nb);
    TetAddLine(pEnemyShotSet, nl, nb, nl, nt);

    // NEXT表示用の弾(位置と色は TetUpdateNext で毎回更新)
    for (int b = 0; b < 4; b++) {
        tetNextShot[b] = TetNewShot(pEnemyShotSet, TET_NEXT_X, TET_NEXT_Y, img_enemyShotMediumBall[6], DX_PI / 2.0);
    }

    TetStartGame(pEnemyShotSet);
}

// ============================================================
//  弾幕：テトリス本体（1つの ShotSet が全ての弾を管理する）
// ============================================================
static void ShotTetris(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        TetInit(pEnemyShotSet);
    }

    TetReadInput();

    if (tetPhase == TET_PH_PLAY) {
        TetUpdatePlay(pEnemyShotSet);
    }
    else if (tetPhase == TET_PH_CLEAR) {
        if (--tetPhaseTimer <= 0) {
            TetCollapse();
            TetNextPiece(pEnemyShotSet);
        }
    }
    else {
        if (--tetPhaseTimer <= 0) {
            TetStartGame(pEnemyShotSet);
        }
    }

    // 動く弾(吸い込み弾・火花・崩れ落ちる弾)を動かす。固定ブロックは speed=0 なので動かない。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == TET_ST_SUCK) {
            if (pShot->speed < 10.0) pShot->speed += 0.3;
        }
        else if (pShot->param_i[0] == TET_ST_FALL) {
            pShot->speed += 0.2;
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Tetris_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 25.0;
        enemy.maxHp = enemy.hp = 1000; // 1000から変更しないこと

        // テトリス全体を管理する ShotSet を1つだけ作る(ボスが生きている間ずっと存在させる)
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotTetris;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999999;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}