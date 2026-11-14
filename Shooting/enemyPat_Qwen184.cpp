#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  テトリス用定数定義
// ============================================================
#define FIELD_W 12
#define FIELD_H 22
#define BLOCK_SIZE 14.0  // 中玉の直径 (半径7.0 x 2)
#define OFFSET_X 170.0   // 画面中央に寄せるためのXオフセット
#define OFFSET_Y 60.0    // 画面中央に寄せるためのYオフセット

#define PLAY_X_MIN 1
#define PLAY_X_MAX 10
#define PLAY_Y_MIN 1
#define PLAY_Y_MAX 20

// ミノの定義 (7種類 * 4回転)
// 各ブロックは {x, y} の相対座標 (4x4グリッド内)
// 色インデックス: 0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙
const int MINO_BLOCKS[7][4][4][2] = {
    // I (シアン: 3)
    { {{0,1}, {1,1}, {2,1}, {3,1}}, {{2,0}, {2,1}, {2,2}, {2,3}}, {{0,2}, {1,2}, {2,2}, {3,2}}, {{1,0}, {1,1}, {1,2}, {1,3}} },
    // O (黄: 1)
    { {{1,0}, {2,0}, {1,1}, {2,1}}, {{1,0}, {2,0}, {1,1}, {2,1}}, {{1,0}, {2,0}, {1,1}, {2,1}}, {{1,0}, {2,0}, {1,1}, {2,1}} },
    // T (マゼンタ: 5)
    { {{1,0}, {0,1}, {1,1}, {2,1}}, {{1,0}, {1,1}, {2,1}, {1,2}}, {{0,1}, {1,1}, {2,1}, {1,2}}, {{1,0}, {0,1}, {1,1}, {1,2}} },
    // S (緑: 2)
    { {{1,0}, {2,0}, {0,1}, {1,1}}, {{1,0}, {1,1}, {2,1}, {2,2}}, {{1,1}, {2,1}, {0,2}, {1,2}}, {{0,0}, {0,1}, {1,1}, {1,2}} },
    // Z (赤: 0)
    { {{0,0}, {1,0}, {1,1}, {2,1}}, {{2,0}, {1,1}, {2,1}, {1,2}}, {{0,1}, {1,1}, {1,2}, {2,2}}, {{1,0}, {0,1}, {1,1}, {0,2}} },
    // J (青: 4)
    { {{0,0}, {0,1}, {1,1}, {2,1}}, {{1,0}, {2,0}, {1,1}, {1,2}}, {{0,1}, {1,1}, {2,1}, {2,2}}, {{1,0}, {1,1}, {0,2}, {1,2}} },
    // L (橙: 8)
    { {{2,0}, {0,1}, {1,1}, {2,1}}, {{1,0}, {1,1}, {1,2}, {2,2}}, {{0,1}, {1,1}, {2,1}, {0,2}}, {{0,0}, {1,0}, {1,1}, {1,2}} }
};
const int MINO_COLORS[7] = { 3, 1, 5, 2, 0, 4, 8 };

// ============================================================
//  テトリス用弾セットパターン関数
// ============================================================
static void TetrisPattern(sEnemyShotSet* pEnemyShotSet)
{
    // テトリスの弾は EnemyPat_Tetris_Qwen 側で座標を直接制御しているため、
    // ここでは特に移動処理は行わない（speed=0.0 を設定済み）。
}

// ============================================================
//  敵パターン関数：テトリス
// ============================================================
void EnemyPat_Tetris_Qwen()
{
    static int field[FIELD_W][FIELD_H];
    static sEnemyShot* fieldShot[FIELD_W][FIELD_H];
    static sEnemyShot* currentShots[4];

    static int currentMinoType;
    static int currentMinoRot;
    static int currentMinoX;
    static int currentMinoY;
    static int dropTimer;

    // 自機の移動方向復元用
    static double prev_px = -1.0;
    static double prev_py = -1.0;
    static int move_lock = 0;

    // テトリス専用の弾セット（描画リストに登録するために必要）
    static sEnemyShotSet* tetrisShotSet = nullptr;

    // 衝突判定ヘルパー
    auto isValid = [&](int mx, int my, int rot, int type) {
        for (int i = 0; i < 4; i++) {
            int bx = mx + MINO_BLOCKS[type][rot][i][0];
            int by = my + MINO_BLOCKS[type][rot][i][1];
            if (bx < 0 || bx >= FIELD_W || by < 0 || by >= FIELD_H) return false;
            if (field[bx][by] != 0) return false;
        }
        return true;
    };

    // 弾をテトリス用のリストに追加するヘルパー
    auto addShotToList = [&](sEnemyShot* shot) {
        shot->prev = tetrisShotSet->pEnemyShotHead->prev;
        shot->next = tetrisShotSet->pEnemyShotHead;
        tetrisShotSet->pEnemyShotHead->prev->next = shot;
        tetrisShotSet->pEnemyShotHead->prev = shot;
    };

    // 弾をリストから削除するヘルパー
    auto removeShotFromList = [&](sEnemyShot* shot) {
        shot->prev->next = shot->next;
        shot->next->prev = shot->prev;
    };

    // 現在のミノの描画座標を更新するヘルパー
    auto updateCurrentShots = [&]() {
        for (int i = 0; i < 4; i++) {
            int bx = currentMinoX + MINO_BLOCKS[currentMinoType][currentMinoRot][i][0];
            int by = currentMinoY + MINO_BLOCKS[currentMinoType][currentMinoRot][i][1];
            currentShots[i]->x = OFFSET_X + bx * BLOCK_SIZE;
            currentShots[i]->y = OFFSET_Y + by * BLOCK_SIZE;
        }
    };

    // 新しいミノを生成するヘルパー
    auto spawnMino = [&]() {
        currentMinoType = GetRand(6); // 0以上6以下 (7種類)
        currentMinoRot = 0;
        currentMinoX = 4;
        currentMinoY = 0;

        for (int i = 0; i < 4; i++) {
            if (!currentShots[i]) {
                currentShots[i] = new sEnemyShot;
                currentShots[i]->speed = 0.0;
                currentShots[i]->muki = 0.0;
                addShotToList(currentShots[i]); // リストに登録
            }
            currentShots[i]->kind = img_enemyShotMediumBall[MINO_COLORS[currentMinoType]];
        }
        updateCurrentShots();
    };

    if (count == 1) {
        // 敵本体は画面外上部に隠す
        enemy.x = 240.0;
        enemy.y = -100.0;
        enemy.maxHp = enemy.hp = 1000;

        // 状態初期化
        prev_px = -1.0;
        prev_py = -1.0;
        move_lock = 0;

        // フィールド初期化
        for (int y = 0; y < FIELD_H; y++) {
            for (int x = 0; x < FIELD_W; x++) {
                field[x][y] = 0;
                fieldShot[x][y] = nullptr;
            }
        }

        // テトリス専用の弾セットを作成し、メインのリストに接続
        tetrisShotSet = new sEnemyShotSet;
        tetrisShotSet->count = 0;
        tetrisShotSet->patternFunc = TetrisPattern; // 関数ポインタを正しく代入

        tetrisShotSet->pEnemyShotHead = new sEnemyShot;
        tetrisShotSet->pEnemyShotHead->prev = tetrisShotSet->pEnemyShotHead;
        tetrisShotSet->pEnemyShotHead->next = tetrisShotSet->pEnemyShotHead;

        tetrisShotSet->prev = enemyShotSetHead.prev;
        tetrisShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = tetrisShotSet;
        enemyShotSetHead.prev = tetrisShotSet;

        // 壁と床の生成 (種類:8 は壁としてマーク)
        auto createWallShot = [&](int x, int y) {
            sEnemyShot* shot = new sEnemyShot;
            shot->x = OFFSET_X + x * BLOCK_SIZE;
            shot->y = OFFSET_Y + y * BLOCK_SIZE;
            shot->kind = img_enemyShotMediumBall[6]; // 白
            shot->muki = 0.0;
            shot->speed = 0.0;
            addShotToList(shot); // リストに登録

            fieldShot[x][y] = shot;
            field[x][y] = 8;
        };

        for (int y = 0; y < FIELD_H; y++) {
            createWallShot(0, y);   // 左壁
            createWallShot(11, y);  // 右壁
        }
        for (int x = 0; x < FIELD_W; x++) {
            createWallShot(x, 21);  // 床
        }

        // 初期ミノ生成
        for (int i = 0; i < 4; i++) currentShots[i] = nullptr;
        spawnMino();
        dropTimer = 0;
    }
    else {
        // 自機の移動量からキーの入力状態を復元
        if (prev_px < 0.0) {
            prev_px = player.x;
            prev_py = player.y;
        }

        double dx = player.x - prev_px;
        double dy = player.y - prev_py;

        if (move_lock > 0) {
            move_lock--;
        }

        // 自機が一定以上移動した場合に操作として検知
        if (move_lock == 0 && (fabs(dx) > 1.0 || fabs(dy) > 1.0)) {
            if (fabs(dx) > fabs(dy)) {
                if (dx < 0) {
                    // 左移動
                    if (isValid(currentMinoX - 1, currentMinoY, currentMinoRot, currentMinoType)) {
                        currentMinoX--;
                        updateCurrentShots();
                    }
                    move_lock = 8; // クールダウン
                }
                else {
                    // 右移動
                    if (isValid(currentMinoX + 1, currentMinoY, currentMinoRot, currentMinoType)) {
                        currentMinoX++;
                        updateCurrentShots();
                    }
                    move_lock = 8;
                }
            }
            else {
                if (dy > 0) {
                    // 下移動
                    if (isValid(currentMinoX, currentMinoY + 1, currentMinoRot, currentMinoType)) {
                        currentMinoY++;
                        updateCurrentShots();
                    }
                    move_lock = 8;
                }
                else {
                    // 上移動 (回転)
                    int nextRot = (currentMinoRot + 1) % 4;
                    if (isValid(currentMinoX, currentMinoY, nextRot, currentMinoType)) {
                        currentMinoRot = nextRot;
                        updateCurrentShots();
                    }
                    move_lock = 12;
                }
            }
        }

        prev_px = player.x;
        prev_py = player.y;

        // 自然落下処理
        dropTimer++;
        if (dropTimer > 30) { // 30フレーム(約0.5秒)で1マス落下
            dropTimer = 0;
            if (isValid(currentMinoX, currentMinoY + 1, currentMinoRot, currentMinoType)) {
                currentMinoY++;
                updateCurrentShots();
            }
            else {
                // 移動できなくなったらフィールドに固定
                for (int i = 0; i < 4; i++) {
                    int bx = currentMinoX + MINO_BLOCKS[currentMinoType][currentMinoRot][i][0];
                    int by = currentMinoY + MINO_BLOCKS[currentMinoType][currentMinoRot][i][1];
                    if (bx >= 0 && bx < FIELD_W && by >= 0 && by < FIELD_H) {
                        field[bx][by] = currentMinoType + 1;
                        fieldShot[bx][by] = currentShots[i];
                        currentShots[i] = nullptr; // リストからは外さない（盤面の一部として残る）
                    }
                }

                // ライン消去チェック
                int cleared_lines = 0;
                for (int y = PLAY_Y_MAX; y >= PLAY_Y_MIN; y--) {
                    bool isFull = true;
                    for (int x = PLAY_X_MIN; x <= PLAY_X_MAX; x++) {
                        if (field[x][y] == 0) {
                            isFull = false;
                            break;
                        }
                    }

                    if (isFull) {
                        cleared_lines++;

                        // 行の消去
                        for (int x = PLAY_X_MIN; x <= PLAY_X_MAX; x++) {
                            if (fieldShot[x][y]) {
                                removeShotFromList(fieldShot[x][y]); // リストから削除
                                delete fieldShot[x][y];              // プールに返却
                                fieldShot[x][y] = nullptr;
                            }
                            field[x][y] = 0;
                        }

                        // 上の行を1つ落とす
                        for (int yy = y; yy > PLAY_Y_MIN; yy--) {
                            for (int x = PLAY_X_MIN; x <= PLAY_X_MAX; x++) {
                                field[x][yy] = field[x][yy - 1];
                                fieldShot[x][yy] = fieldShot[x][yy - 1];
                                if (fieldShot[x][yy]) {
                                    fieldShot[x][yy]->y += BLOCK_SIZE; // 描画座標も更新
                                }
                            }
                        }

                        // 最上段をクリア
                        for (int x = PLAY_X_MIN; x <= PLAY_X_MAX; x++) {
                            field[x][PLAY_Y_MIN] = 0;
                            fieldShot[x][PLAY_Y_MIN] = nullptr;
                        }

                        y++; // 落ちてきた行がさらに揃っている可能性があるので再チェック
                    }
                }

                // ボスへのダメージ計算: 100 * n * (n + 1) / 2
                if (cleared_lines > 0) {
                    int damage = 100 * cleared_lines * (cleared_lines + 1) / 2;
                    enemy.hp -= damage;
                    if (enemy.hp < 0) enemy.hp = 0;
                }

                // 新しいミノを生成
                spawnMino();

                // 生成直後に衝突する場合はゲームオーバー（ここではフィールドをリセットして続行）
                if (!isValid(currentMinoX, currentMinoY, currentMinoRot, currentMinoType)) {
                    for (int y = PLAY_Y_MIN; y <= PLAY_Y_MAX; y++) {
                        for (int x = PLAY_X_MIN; x <= PLAY_X_MAX; x++) {
                            if (fieldShot[x][y]) {
                                removeShotFromList(fieldShot[x][y]);
                                delete fieldShot[x][y];
                                fieldShot[x][y] = nullptr;
                            }
                            field[x][y] = 0;
                        }
                    }
                    spawnMino();
                }
            }
        }
    }
}