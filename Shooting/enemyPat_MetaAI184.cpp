#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================================
// 弾幕シューティング上で動くテトリス (全て敵弾で表現)
//  - 盤面: 10 x 20, 1マス 16px, 左上 (160, 80) -> 右下 (320, 400)
//  - 操作: 自機の座標の移動量からキー入力状態を復元
//          左へ移動: LEFT, 右へ移動: RIGHT, 下へ移動: DOWN(ソフトドロップ), 上へ移動: UP(右回転, 移動開始の瞬間のみ)
//  - nライン消しで 100*n*(n+1)/2 ダメージを enemy.hp に与える
//  - count / Set.count / Shot.count のインクリメント, 画面外の弾消去は
//    メインルーチン任せ。このファイルでは一切インクリメントしない。
//    弾は speed=0 で静止させ, 毎フレーム Set 内の弾を全消去→再生成で描画する。
//    (再生成は delete でプールに返すため枯渇しない)
// ============================================================================

namespace {

    // ---- 盤面定数 ----
    constexpr int BW = 10, BH = 20;
    constexpr double CELL = 16.0;
    constexpr double OX = 160.0; // 盤面左上 x
    constexpr double OY = 80.0;  // 盤面左上 y
    constexpr int DROP_INTERVAL = 30; // 30F毎に1段落下 (ソフトドロップ中は 3F)

    // ---- テトリミノ: [種][回転][ブロック4][x/y] ----
     // 7種: 0:I 1:O 2:T 3:S 4:Z 5:J 6:L, 4x4ボックスで定義
    constexpr int SHAPE[7][4][4][2] = {
        // I
        {{{0,1},{1,1},{2,1},{3,1}}, {{2,0},{2,1},{2,2},{2,3}}, {{0,2},{1,2},{2,2},{3,2}}, {{1,0},{1,1},{1,2},{1,3}}},
        // O (回転しても同じ)
        {{{1,1},{2,1},{1,2},{2,2}}, {{1,1},{2,1},{1,2},{2,2}}, {{1,1},{2,1},{1,2},{2,2}}, {{1,1},{2,1},{1,2},{2,2}}},
        // T
        {{{1,0},{0,1},{1,1},{2,1}}, {{1,0},{1,1},{2,1},{1,2}}, {{0,1},{1,1},{2,1},{1,2}}, {{1,0},{0,1},{1,1},{1,2}}},
        // S
        {{{1,0},{2,0},{0,1},{1,1}}, {{1,0},{1,1},{2,1},{2,2}}, {{1,1},{2,1},{0,2},{1,2}}, {{0,0},{0,1},{1,1},{1,2}}},
        // Z
        {{{0,0},{1,0},{1,1},{2,1}}, {{2,0},{1,1},{2,1},{1,2}}, {{0,1},{1,1},{1,2},{2,2}}, {{1,0},{0,1},{1,1},{0,2}}},
        // J
        {{{0,0},{0,1},{1,1},{2,1}}, {{1,0},{2,0},{1,1},{1,2}}, {{0,1},{1,1},{2,1},{2,2}}, {{1,0},{1,1},{0,2},{1,2}}},
        // L
        {{{2,0},{0,1},{1,1},{2,1}}, {{1,0},{1,1},{1,2},{2,2}}, {{0,1},{1,1},{2,1},{0,2}}, {{0,0},{1,0},{1,1},{1,2}}},
    };
    // 種ごとの色 (0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙)
    constexpr int SHAPE_COLOR[7] = { 3, 1, 5, 2, 0, 4, 8 };

    int board[BH][BW]{}; // 0:空, それ以外: 色+1
    int curKind = 0, curRot = 0, curX = 3, curY = 0; // curX/curY = 4x4ボックス左上
    int nextKind = 0;
    int dropTimer = 0, lockTimer = 0;
    int moveRepeat = 0; // 左右長押しリピート用
    bool gameOver = false;
    bool initialized = false;

    bool Hit(int kind, int rot, int bx, int by) {
        for (int i = 0; i < 4; i++) {
            int x = bx + SHAPE[kind][rot][i][0];
            int y = by + SHAPE[kind][rot][i][1];
            if (x < 0 || x >= BW || y >= BH) return true;
            if (y >= 0 && board[y][x] != 0) return true;
        }
        return false;
    }

    void Spawn() {
        curKind = nextKind;
        nextKind = GetRand(6); // GetRand(x)=0..x なので 0..6 の7種
        curRot = 0; curX = 3; curY = 0;
        dropTimer = 0; lockTimer = 0;
        if (Hit(curKind, curRot, curX, curY)) gameOver = true;
    }

    void LockAndClear() {
        for (int i = 0; i < 4; i++) {
            int x = curX + SHAPE[curKind][curRot][i][0];
            int y = curY + SHAPE[curKind][curRot][i][1];
            if (y >= 0 && y < BH && x >= 0 && x < BW)
                board[y][x] = SHAPE_COLOR[curKind] + 1;
        }
        // ライン判定・消去
        int lines = 0;
        for (int y = BH - 1; y >= 0; y--) {
            bool full = true;
            for (int x = 0; x < BW; x++) if (board[y][x] == 0) { full = false; break; }
            if (full) {
                lines++;
                for (int yy = y; yy > 0; yy--)
                    for (int x = 0; x < BW; x++) board[yy][x] = board[yy - 1][x];
                for (int x = 0; x < BW; x++) board[0][x] = 0;
                y++; // 詰めた行を再検査
            }
        }
        if (lines > 0) {
            // nライン消しで 100*n*(n+1)/2 ダメージ
            int dmg = 100 * lines * (lines + 1) / 2;
            enemy.hp -= dmg;
            if (enemy.hp < 0) enemy.hp = 0;
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
        }
        Spawn();
    }

    void ClearShots(sEnemyShotSet* s) {
        sEnemyShot* p = s->pEnemyShotHead->next;
        while (p != s->pEnemyShotHead) {
            sEnemyShot* nxt = p->next;
            p->prev->next = p->next; p->next->prev = p->prev;
            delete p;
            p = nxt;
        }
    }

    void PutShot(sEnemyShotSet* s, double x, double y, int imgKind) {
        sEnemyShot* p = new sEnemyShot;
        p->x = x; p->y = y; p->muki = 0.0; p->speed = 0.0;
        p->kind = imgKind;
        p->margin = 20.0;
        p->prev = s->pEnemyShotHead->prev; p->next = s->pEnemyShotHead;
        s->pEnemyShotHead->prev->next = p; s->pEnemyShotHead->prev = p;
    }

    void TetrisPattern(sEnemyShotSet* s) {
        if (!initialized) return;

        // ---- 入力: 自機の座標の移動量からキー入力状態を復元 ----
        // key[] は使わない。前フレームからの player 座標の差分 (dx, dy) の符号で
        // 押されている方向キーを復元する。斜め移動は縦横の両方が立った扱いになる。
        // 壁に当たって座標が動かないフレームは dx=0 / dy=0 になり入力なし扱いになる点に注意。
        static double prevPx = 0.0, prevPy = 0.0;
        static bool hasPrevPos = false;
        static int prevUp = 0;
        double dxPos = 0.0, dyPos = 0.0;
        if (!hasPrevPos) {
            prevPx = player.x; prevPy = player.y; hasPrevPos = true;
        }
        else {
            dxPos = player.x - prevPx;
            dyPos = player.y - prevPy;
        }
        prevPx = player.x; prevPy = player.y;
        const double EPS = 0.5; // 座標の微小な誤差を無視する閾値
        int left = (dxPos < -EPS) ? 1 : 0;
        int right = (dxPos > EPS) ? 1 : 0;
        int down = (dyPos > EPS) ? 1 : 0;
        int up = (dyPos < -EPS) ? 1 : 0; // 回転は下でエッジ検出する

        if (!gameOver) {
            // 左右移動: 初回即移動, 長押しは 10F間隔でリピート
            int dx = 0;
            if (left && !right) dx = -1; else if (right && !left) dx = 1;
            if (dx != 0) {
                if (moveRepeat == 0 || moveRepeat >= 10) {
                    if (!Hit(curKind, curRot, curX + dx, curY)) curX += dx;
                    if (moveRepeat == 0) moveRepeat = 1; else moveRepeat = 1; // 次回まで10F待つため1にリセット
                    // リピート間隔を作る: ここでは moveRepeat を 1 に戻し下で+1する
                    moveRepeat = 1;
                }
            }
            else moveRepeat = 0;
            if (dx != 0) moveRepeat++;

            // 回転 (UP押した瞬間のみ, 右回転, 壁キック: 左右に1マスずらして試す)
            if (up && !prevUp) {
                int nr = (curRot + 1) % 4;
                if (!Hit(curKind, nr, curX, curY)) curRot = nr;
                else if (!Hit(curKind, nr, curX - 1, curY)) { curX -= 1; curRot = nr; }
                else if (!Hit(curKind, nr, curX + 1, curY)) { curX += 1; curRot = nr; }
            }
            prevUp = up;

            // 落下
            dropTimer++;
            int interval = down ? 3 : DROP_INTERVAL;
            if (dropTimer >= interval) {
                dropTimer = 0;
                if (!Hit(curKind, curRot, curX, curY + 1)) { curY++; lockTimer = 0; }
                else {
                    // 接地: 30Fそのままなら固定 (下キー中は即固定に近づける)
                    lockTimer += down ? 10 : 1;
                    if (lockTimer >= 30) LockAndClear();
                }
            }
        }

        // ---- 描画: 全消去→再生成 (全て敵弾) ----
        ClearShots(s);
        auto cellX = [](int bx) { return OX + bx * CELL + CELL / 2.0; };
        auto cellY = [](int by) { return OY + by * CELL + CELL / 2.0; };

        // 枠: 白の中玉で外周を囲む (左・右・下, 上はガイドのみ)
        for (int x = -1; x <= BW; x++) {
            PutShot(s, cellX(x), OY - CELL / 2.0, img_enemyShotMediumBall[6]); // 上枠
            PutShot(s, cellX(x), OY + BH * CELL + CELL / 2.0, img_enemyShotMediumBall[6]); // 下枠
        }
        for (int y = 0; y < BH; y++) {
            PutShot(s, OX - CELL / 2.0, cellY(y), img_enemyShotMediumBall[6]);
            PutShot(s, OX + BW * CELL + CELL / 2.0, cellY(y), img_enemyShotMediumBall[6]);
        }
        // 固定ブロック: 大玉 (色=種の色)
        for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) if (board[y][x] != 0) {
            PutShot(s, cellX(x), cellY(y), img_enemyShotMediumBall[board[y][x] - 1]);
        }
        // 落下中ミノ: 大玉 + 中心に小玉で目立たせる
        if (!gameOver) {
            for (int i = 0; i < 4; i++) {
                int x = curX + SHAPE[curKind][curRot][i][0];
                int y = curY + SHAPE[curKind][curRot][i][1];
                if (y < 0) continue;
                PutShot(s, cellX(x), cellY(y), img_enemyShotMediumBall[SHAPE_COLOR[curKind]]);
                PutShot(s, cellX(x), cellY(y), img_enemyShotSmallBall[6]);
            }
            // NEXT表示 (盤面右側): 中玉で4マス
            for (int i = 0; i < 4; i++) {
                int x = SHAPE[nextKind][0][i][0], y = SHAPE[nextKind][0][i][1];
                PutShot(s, 360.0 + x * CELL, 120.0 + y * CELL, img_enemyShotMediumBall[SHAPE_COLOR[nextKind]]);
            }
        }
        // ゲームオーバー時: 黒の大玉で盤面を埋める合図 (盤面はそのまま残す)
    }

} // namespace

void EnemyPat_Tetris_MetaAI() {
    static bool setCreated = false;
    if (count == 1) {
        enemy.x = 240.0; enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 1000;
        for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) board[y][x] = 0;
        nextKind = GetRand(6);
        gameOver = false; initialized = true;
        setCreated = false;
        Spawn();
    }
    if (!initialized) return;

    // テトリス用 ShotSet を1つだけ作る (2回目以降は作らない)
    if (!setCreated) {
        setCreated = true;
        sEnemyShotSet* p = new sEnemyShotSet;
        p->count = 0; p->patternFunc = TetrisPattern;
        p->x = enemy.x; p->y = enemy.y + 10.0; p->muki = 0.0; p->kind = 0;
        p->pEnemyShotHead = new sEnemyShot;
        p->pEnemyShotHead->prev = p->pEnemyShotHead; p->pEnemyShotHead->next = p->pEnemyShotHead;
        p->prev = enemyShotSetHead.prev; p->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = p; enemyShotSetHead.prev = p;
    }
    // 敵本体は盤面上部で待機 (テトリスが本体の攻撃)
    enemy.x = 240.0; enemy.y = 40.0;
}