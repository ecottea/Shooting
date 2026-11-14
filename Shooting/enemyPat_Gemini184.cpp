#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// テトリス用の弾動関数
static void ShotTetris(sEnemyShotSet* pEnemyShotSet)
{
    // 位置の更新は敵本体側で毎フレーム再構築するため、ここでは何もしません
}

// 敵本体のパターン関数
void EnemyPat_Tetris_Gemini()
{
    // ゲーム画面は 480x480
    static int board[20][10];
    static int current_type = 0;
    static int current_x = 3, current_y = 0;
    static int current_rot = 0;
    static int drop_timer = 0;
    static int input_cool_x = 0;
    static int input_cool_y = 0;
    static int rot_cool = 0;
    static double prev_player_x = 240.0;
    static double prev_player_y = 240.0;
    static int game_over = 0;
    static sEnemyShotSet* persistentShotSet = nullptr;

    // 7種のミノの形状定義 (7種 × 4回転 × 4 × 4)
    static const int tetris_minos[7][4][4][4] = {
        // Iミノ (0)
        {
            {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}},
            {{0,0,1,0},{0,0,1,0},{0,0,1,0},{0,0,1,0}},
            {{0,0,0,0},{0,0,0,0},{1,1,1,1},{0,0,0,0}},
            {{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}}
        },
        // Oミノ (1)
        {
            {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
            {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
            {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
            {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}
        },
        // Tミノ (2)
        {
            {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
            {{0,1,0,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}},
            {{0,0,0,0},{1,1,1,0},{0,1,0,0},{0,0,0,0}},
            {{0,1,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}}
        },
        // Sミノ (3)
        {
            {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
            {{0,1,0,0},{0,1,1,0},{0,0,1,0},{0,0,0,0}},
            {{0,0,0,0},{0,1,1,0},{1,1,0,0},{0,0,0,0}},
            {{1,0,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}}
        },
        // Zミノ (4)
        {
            {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
            {{0,0,1,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}},
            {{0,0,0,0},{1,1,0,0},{0,1,1,0},{0,0,0,0}},
            {{0,1,0,0},{1,1,0,0},{1,0,0,0},{0,0,0,0}}
        },
        // Jミノ (5)
        {
            {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
            {{0,1,1,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}},
            {{0,0,0,0},{1,1,1,0},{0,0,1,0},{0,0,0,0}},
            {{0,1,0,0},{0,1,0,0},{1,1,0,0},{0,0,0,0}}
        },
        // Lミノ (6)
        {
            {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
            {{0,1,0,0},{0,1,0,0},{0,1,1,0},{0,0,0,0}},
            {{0,0,0,0},{1,1,1,0},{1,0,0,0},{0,0,0,0}},
            {{1,1,0,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}}
        }
    };

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 1000; // 1000から変更しない

        for (int i = 0; i < 20; i++) {
            for (int j = 0; j < 10; j++) {
                board[i][j] = 0;
            }
        }
        current_type = GetRand(6);
        current_x = 3;
        current_y = 0;
        current_rot = 0;
        drop_timer = 0;
        game_over = 0;
        prev_player_x = player.x;
        prev_player_y = player.y;

        // 弾セットを1つだけ生成して永続化し、メモリ枯渇を防止
        persistentShotSet = new sEnemyShotSet;
        persistentShotSet->count = 0;
        persistentShotSet->patternFunc = ShotTetris;
        persistentShotSet->x = enemy.x;
        persistentShotSet->y = enemy.y;
        persistentShotSet->muki = 0.0;
        persistentShotSet->kind = 0;

        persistentShotSet->pEnemyShotHead = new sEnemyShot;
        persistentShotSet->pEnemyShotHead->prev = persistentShotSet->pEnemyShotHead;
        persistentShotSet->pEnemyShotHead->next = persistentShotSet->pEnemyShotHead;

        persistentShotSet->prev = enemyShotSetHead.prev;
        persistentShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = persistentShotSet;
        enemyShotSetHead.prev = persistentShotSet;
    }

    // ゲームオーバーでない場合のみロジックを進行
    if (!game_over) {
        double move_x = player.x - prev_player_x;
        double move_y = player.y - prev_player_y;
        prev_player_x = player.x;
        prev_player_y = player.y;

        if (input_cool_x > 0) input_cool_x--;
        if (input_cool_y > 0) input_cool_y--;
        if (rot_cool > 0) rot_cool--;

        auto check_collision = [&](int bx, int by, int br) {
            for (int r = 0; r < 4; r++) {
                for (int c = 0; c < 4; c++) {
                    if (tetris_minos[current_type][br][r][c]) {
                        int nx = bx + c;
                        int ny = by + r;
                        if (nx < 0 || nx >= 10 || ny >= 20) return true;
                        if (ny >= 0 && board[ny][nx] != 0) return true;
                    }
                }
            }
            return false;
        };

        // 左右移動
        if (input_cool_x == 0) {
            if (move_x < -0.3) {
                if (!check_collision(current_x - 1, current_y, current_rot)) {
                    current_x--;
                    if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
                    PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
                }
                input_cool_x = 10;
            }
            else if (move_x > 0.3) {
                if (!check_collision(current_x + 1, current_y, current_rot)) {
                    current_x++;
                    if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
                    PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
                }
                input_cool_x = 10;
            }
        }

        // 回転
        if (rot_cool == 0 && move_y < -0.3) {
            int next_rot = (current_rot + 1) % 4;
            if (!check_collision(current_x, current_y, next_rot)) {
                current_rot = next_rot;
                if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
                PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
            }
            rot_cool = 15;
        }

        // ソフトドロップ
        int drop_interval = (move_y > 0.3) ? 5 : 30;
        drop_timer++;

        if (drop_timer >= drop_interval) {
            drop_timer = 0;
            if (!check_collision(current_x, current_y + 1, current_rot)) {
                current_y++;
            }
            else {
                for (int r = 0; r < 4; r++) {
                    for (int c = 0; c < 4; c++) {
                        if (tetris_minos[current_type][current_rot][r][c]) {
                            int nx = current_x + c;
                            int ny = current_y + r;
                            if (ny >= 0 && ny < 20 && nx >= 0 && nx < 10) {
                                board[ny][nx] = current_type + 1;
                            }
                        }
                    }
                }

                int cleared_lines = 0;
                for (int r = 19; r >= 0; r--) {
                    bool full = true;
                    for (int c = 0; c < 10; c++) {
                        if (board[r][c] == 0) {
                            full = false;
                            break;
                        }
                    }
                    if (full) {
                        cleared_lines++;
                        for (int tr = r; tr > 0; tr--) {
                            for (int tc = 0; tc < 10; tc++) {
                                board[tr][tc] = board[tr - 1][tc];
                            }
                        }
                        for (int tc = 0; tc < 10; tc++) {
                            board[0][tc] = 0;
                        }
                        r++;
                    }
                }

                if (cleared_lines > 0) {
                    int damage = 100 * cleared_lines * (cleared_lines + 1) / 2;
                    enemy.hp -= damage;
                    if (enemy.hp < 0) enemy.hp = 0;
                    PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
                }
                else {
                    PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
                }

                current_type = GetRand(6);
                current_x = 3;
                current_y = 0;
                current_rot = 0;

                if (check_collision(current_x, current_y, current_rot)) {
                    game_over = 1;
                    PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
                }
            }
        }
    }

    // ------------------------------------------------------------
    // 既存の弾を全て解放してメモリ枯渇を防ぐ
    // ------------------------------------------------------------
    if (persistentShotSet && persistentShotSet->pEnemyShotHead) {
        sEnemyShot* pShot = persistentShotSet->pEnemyShotHead->next;
        while (pShot != persistentShotSet->pEnemyShotHead) {
            sEnemyShot* nextShot = pShot->next;
            delete pShot;
            pShot = nextShot;
        }
        persistentShotSet->pEnemyShotHead->next = persistentShotSet->pEnemyShotHead;
        persistentShotSet->pEnemyShotHead->prev = persistentShotSet->pEnemyShotHead;
    }

    // ------------------------------------------------------------
    // 適切なサイズ（中玉: 7.0x7.0）を使ったテトリス盤面の描画構築
    // ------------------------------------------------------------
    double board_start_x = 160.0;
    double board_start_y = 60.0;
    double block_size = 14.0; // 中玉のサイズ感に合わせて適切に調整

    // 枠（壁・底面）の表現：白の中玉 (img_enemyShotMediumBall[6]) を使用
    for (int r = 0; r <= 20; r++) {
        // 左壁
        {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = board_start_x - block_size / 2.0;
            pShot->y = board_start_y + r * block_size;
            pShot->speed = 0.0;
            pShot->kind = img_enemyShotMediumBall[6];
            pShot->prev = persistentShotSet->pEnemyShotHead->prev;
            pShot->next = persistentShotSet->pEnemyShotHead;
            persistentShotSet->pEnemyShotHead->prev->next = pShot;
            persistentShotSet->pEnemyShotHead->prev = pShot;
        }
        // 右壁
        {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = board_start_x + 10 * block_size + block_size / 2.0;
            pShot->y = board_start_y + r * block_size;
            pShot->speed = 0.0;
            pShot->kind = img_enemyShotMediumBall[6];
            pShot->prev = persistentShotSet->pEnemyShotHead->prev;
            pShot->next = persistentShotSet->pEnemyShotHead;
            persistentShotSet->pEnemyShotHead->prev->next = pShot;
            persistentShotSet->pEnemyShotHead->prev = pShot;
        }
    }
    for (int c = 0; c < 10; c++) {
        // 底面
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = board_start_x + c * block_size + block_size / 2.0;
        pShot->y = board_start_y + 20 * block_size + block_size / 2.0;
        pShot->speed = 0.0;
        pShot->kind = img_enemyShotMediumBall[6];
        pShot->prev = persistentShotSet->pEnemyShotHead->prev;
        pShot->next = persistentShotSet->pEnemyShotHead;
        persistentShotSet->pEnemyShotHead->prev->next = pShot;
        persistentShotSet->pEnemyShotHead->prev = pShot;
    }

    // 固定ブロックの表現
    for (int r = 0; r < 20; r++) {
        for (int c = 0; c < 10; c++) {
            if (board[r][c] != 0) {
                int color_idx = (board[r][c] - 1) % 9;
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = board_start_x + c * block_size + block_size / 2.0;
                pShot->y = board_start_y + r * block_size + block_size / 2.0;
                pShot->speed = 0.0;
                pShot->kind = img_enemyShotMediumBall[color_idx];
                pShot->prev = persistentShotSet->pEnemyShotHead->prev;
                pShot->next = persistentShotSet->pEnemyShotHead;
                persistentShotSet->pEnemyShotHead->prev->next = pShot;
                persistentShotSet->pEnemyShotHead->prev = pShot;
            }
        }
    }

    // 落下中ブロックの表現
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (tetris_minos[current_type][current_rot][r][c]) {
                int bx = current_x + c;
                int by = current_y + r;
                if (by >= 0 && by < 20 && bx >= 0 && bx < 10) {
                    int color_idx = current_type % 9;
                    sEnemyShot* pShot = new sEnemyShot;
                    pShot->x = board_start_x + bx * block_size + block_size / 2.0;
                    pShot->y = board_start_y + by * block_size + block_size / 2.0;
                    pShot->speed = 0.0;
                    pShot->kind = img_enemyShotMediumBall[color_idx];
                    pShot->prev = persistentShotSet->pEnemyShotHead->prev;
                    pShot->next = persistentShotSet->pEnemyShotHead;
                    persistentShotSet->pEnemyShotHead->prev->next = pShot;
                    persistentShotSet->pEnemyShotHead->prev = pShot;
                }
            }
        }
    }
}