// enemyPat_Bowling.cpp
// ボウリングモチーフ弾幕（スプリット＆ピンアクション）

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    // param_i[0] : 弾の役割
    //   0 = レーン境界ガイド（小玉・白）
    //   1 = ピン（中楕円弾・白 / 通常）
    //   2 = ピン（中楕円弾・白 / スプリット残し）
    //   3 = 第1投ボール（大玉・黒 / フック軌道）
    //   4 = 弾き飛ばされたピン（中楕円弾・白 / 飛散中）
    //   5 = 第2投スペアボール（大玉・青 / 狙い撃ち）
    //   6 = スペア連鎖・跳ね返り弾（菱形弾・黄）
    //
    // param_i[1] : 状態フラグ・タイマー
    // param_d[0] : 角速度・カーブ変化量など

    constexpr int ROLE_GUTTER = 0;
    constexpr int ROLE_PIN_NORMAL = 1;
    constexpr int ROLE_PIN_SPLIT = 2;
    constexpr int ROLE_BALL_FIRST = 3;
    constexpr int ROLE_PIN_FLYING = 4;
    constexpr int ROLE_BALL_SPARE = 5;
    constexpr int ROLE_SPARE_SHARD = 6;

    static void AddShot(
        sEnemyShotSet* set,
        double x,
        double y,
        double muki,
        double speed,
        int kind,
        int role,
        int state = 0,
        double paramD0 = 0.0
    ) {
        sEnemyShot* shot = new sEnemyShot;
        shot->x = x;
        shot->y = y;
        shot->muki = muki;
        shot->speed = speed;
        shot->kind = kind;
        shot->param_i[0] = role;
        shot->param_i[1] = state;
        shot->param_d[0] = paramD0;

        shot->prev = set->pEnemyShotHead->prev;
        shot->next = set->pEnemyShotHead;
        set->pEnemyShotHead->prev->next = shot;
        set->pEnemyShotHead->prev = shot;
    }

    static void UnlinkAndDeleteShot(sEnemyShot* shot) {
        shot->prev->next = shot->next;
        shot->next->prev = shot->prev;
        delete shot;
    }

    static double DistanceSq(double x1, double y1, double x2, double y2) {
        const double dx = x2 - x1;
        const double dy = y2 - y1;
        return dx * dx + dy * dy;
    }
}

static void ShotBowlingSplit(sEnemyShotSet* pEnemyShotSet) {
    const int t = pEnemyShotSet->count;

    // 1. セットアップ：1-2-3-4 の正三角形（10本）ピン配置＆左右レーンガイド
    if (t == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        const double centerX = 240.0;
        const double topY = 125.0;
        const double pitchX = 34.0;
        const double pitchY = 26.0;

        // スプリットとして残すピンの行・列（例: 4段目の両端＝7番・10番ピン相当）
        const int splitRow = 3;

        for (int row = 0; row < 4; ++row) {
            const int pinsInRow = row + 1;
            const double startX = centerX - (pinsInRow - 1) * 0.5 * pitchX;
            const double py = topY + row * pitchY;

            for (int col = 0; col < pinsInRow; ++col) {
                const double px = startX + col * pitchX;
                const bool isSplitPin = (row == splitRow && (col == 0 || col == pinsInRow - 1));
                const int role = isSplitPin ? ROLE_PIN_SPLIT : ROLE_PIN_NORMAL;

                // ピンは待機中ほぼ静止（下方向へごくわずかに流れつつ待機）
                AddShot(
                    pEnemyShotSet,
                    px,
                    py,
                    DX_PI / 2.0,
                    0.12,
                    img_enemyShotMediumOval[6], // 白の中楕円弾
                    role,
                    0,
                    px // param_d[0] に基準X座標を保持
                );
            }
        }

        // 左右レーンの境界ガイド（小玉・白）
        for (int i = 0; i < 8; ++i) {
            const double gy = 60.0 + i * 52.0;
            AddShot(pEnemyShotSet, 32.0, gy, DX_PI / 2.0, 1.4, img_enemyShotSmallBall[6], ROLE_GUTTER, 0, 0.0);
            AddShot(pEnemyShotSet, 448.0, gy, DX_PI / 2.0, 1.4, img_enemyShotSmallBall[6], ROLE_GUTTER, 0, 0.0);
        }
    }

    // 2. 第1投の予告音とフックボール投球
    if (t == 28) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    if (t == 45) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // ボス位置からやや外側へ膨らみ、後半でピン中央〜やや右へフックする軌道
        const double startX = pEnemyShotSet->x;
        const double startY = pEnemyShotSet->y + 12.0;
        const double aimX = (player.x < 240.0) ? 215.0 : 265.0;
        const double aimY = 175.0;
        const double baseAngle = std::atan2(aimY - startY, aimX - startX);

        // 最初は外側へ開き、その後内側に曲がる初期角
        const double hookSign = (aimX >= startX) ? 1.0 : -1.0;
        const double initAngle = baseAngle - hookSign * 0.28;
        const double hookTurnPerFrame = hookSign * 0.0085;

        AddShot(
            pEnemyShotSet,
            startX,
            startY,
            initAngle,
            4.2,
            img_enemyShotLargeBall[7], // 黒の大玉（ボウリングボール）
            ROLE_BALL_FIRST,
            0,
            hookTurnPerFrame
        );
    }

    // 3. 第2投（スプリット狙い）の予告音とスペアボール投球
    if (t == 112) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    if (t == 128) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);

        // 残っているスプリットピンのうち1つを狙って高速スペアボールを発射
        double targetX = 190.0;
        double targetY = 200.0;
        bool foundSplit = false;

        sEnemyShot* cur = pEnemyShotSet->pEnemyShotHead->next;
        while (cur != pEnemyShotSet->pEnemyShotHead) {
            if (cur->param_i[0] == ROLE_PIN_SPLIT) {
                targetX = cur->x;
                targetY = cur->y;
                foundSplit = true;
                break;
            }
            cur = cur->next;
        }
        if (!foundSplit) {
            targetX = player.x;
            targetY = player.y;
        }

        const double startX = pEnemyShotSet->x;
        const double startY = pEnemyShotSet->y + 10.0;
        const double angle = std::atan2(targetY - startY, targetX - startX);

        AddShot(
            pEnemyShotSet,
            startX,
            startY,
            angle,
            6.2,
            img_enemyShotLargeBall[4], // 青の大玉（第2投ボール）
            ROLE_BALL_SPARE,
            0,
            0.0
        );
    }

    // 弾の更新と衝突・飛散処理
    sEnemyShot* firstBall = nullptr;
    sEnemyShot* shot = pEnemyShotSet->pEnemyShotHead->next;
    while (shot != pEnemyShotSet->pEnemyShotHead) {
        if (shot->param_i[0] == ROLE_BALL_FIRST) {
            firstBall = shot;
        }
        shot = shot->next;
    }

    shot = pEnemyShotSet->pEnemyShotHead->next;
    while (shot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* nextShot = shot->next;
        const int role = shot->param_i[0];

        if (role == ROLE_GUTTER) {
            // 画面下端付近で上へループさせてレーン線を維持
            shot->y += shot->speed;
            if (shot->y > 465.0) {
                shot->y = 35.0;
            }
        }
        else if (role == ROLE_PIN_NORMAL || role == ROLE_PIN_SPLIT) {
            // 待機中のピンはわずかに横揺れしつつゆっくり前進
            shot->x = shot->param_d[0] + std::sin(shot->count * 0.12) * 2.0;
            shot->y += shot->speed;

            // 第1投ボールとの接触判定（大玉半径20 + 中楕円弾半径約8.5 ≒ 28.5）
            bool hitFirstBall = false;
            if (firstBall != nullptr) {
                const double rSum = 27.0;
                if (DistanceSq(shot->x, shot->y, firstBall->x, firstBall->y) <= rSum * rSum) {
                    hitFirstBall = true;
                }
            }

            // 通常ピンはボール接触時、または第2投タイミング前に一斉に弾け飛ぶ
            if (role == ROLE_PIN_NORMAL && (hitFirstBall || t == 72)) {
                const double toPlayer = std::atan2(player.y - shot->y, player.x - shot->x);
                const double scatterOffset = ((GetRand(180) - 90) / 180.0) * DX_PI;
                shot->param_i[0] = ROLE_PIN_FLYING;
                shot->muki = toPlayer + scatterOffset;
                shot->speed = 2.2 + GetRand(220) / 100.0; // 2.2 ～ 4.4
                shot->param_d[0] = (GetRand(1) == 0 ? 1.0 : -1.0) * (0.18 + GetRand(15) / 100.0);
            }
            // スプリットピンは第1投では残し、第2投スペアボールが当たったら連鎖弾化
            else if (role == ROLE_PIN_SPLIT) {
                sEnemyShot* scan = pEnemyShotSet->pEnemyShotHead->next;
                while (scan != pEnemyShotSet->pEnemyShotHead) {
                    if (scan->param_i[0] == ROLE_BALL_SPARE) {
                        const double rSum = 27.0;
                        if (DistanceSq(shot->x, shot->y, scan->x, scan->y) <= rSum * rSum) {
                            StopAndPlaySoundMem(sound_enemyShot_medium);

                            // 反対側へ弾き飛ばす方向＋自機狙い寄りの菱形弾（黄）を展開
                            const double crossDir = (shot->x < 240.0) ? 0.15 : (DX_PI - 0.15);
                            const double aimDir = std::atan2(player.y - shot->y, player.x - shot->x);

                            AddShot(pEnemyShotSet, shot->x, shot->y, crossDir, 4.8, img_enemyShotDiamond[1], ROLE_SPARE_SHARD, 0, 0.0);
                            AddShot(pEnemyShotSet, shot->x, shot->y, aimDir - 0.18, 3.6, img_enemyShotDiamond[1], ROLE_SPARE_SHARD, 0, 0.0);
                            AddShot(pEnemyShotSet, shot->x, shot->y, aimDir + 0.18, 3.6, img_enemyShotDiamond[1], ROLE_SPARE_SHARD, 0, 0.0);

                            // ヒットしたピン自身も高速で弾き飛ばす
                            shot->param_i[0] = ROLE_PIN_FLYING;
                            shot->muki = crossDir;
                            shot->speed = 5.2;
                            shot->param_d[0] = 0.25;
                            break;
                        }
                    }
                    scan = scan->next;
                }
            }

            if (shot->param_i[0] != ROLE_PIN_FLYING) {
                shot->x += shot->speed * std::cos(shot->muki);
                shot->y += shot->speed * std::sin(shot->muki);
            }
            else {
                shot->x += shot->speed * std::cos(shot->muki);
                shot->y += shot->speed * std::sin(shot->muki);
                shot->muki += shot->param_d[0];
            }
        }
        else if (role == ROLE_PIN_FLYING) {
            // ピンが回転しながら吹っ飛ぶ
            shot->x += shot->speed * std::cos(shot->muki);
            shot->y += shot->speed * std::sin(shot->muki)+1;
            shot->muki += shot->param_d[0];
        }
        else if (role == ROLE_BALL_FIRST) {
            // フックボール：カーブしながら進む
            shot->muki += shot->param_d[0];
            shot->x += shot->speed * std::cos(shot->muki);
            shot->y += shot->speed * std::sin(shot->muki);
        }
        else if (role == ROLE_BALL_SPARE || role == ROLE_SPARE_SHARD) {
            shot->x += shot->speed * std::cos(shot->muki);
            shot->y += shot->speed * std::sin(shot->muki);
        }

        shot = nextShot;
    }

    // 1サイクル終了後、次のフレーム投球へつなぐため存在保証を適宜更新
    if (t > 190) {
        pEnemyShotSet->alive = 0;
    }
}

void EnemyPat_Bowling_Gemini() {
    static int moveDir;
    static int cycleTimer;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200;
        moveDir = 1;
        cycleTimer = 0;
    }
    else {
        // ボス本体はレーン幅内でゆっくり左右移動
        enemy.x += 1.05 * static_cast<double>(moveDir);
        if (enemy.x < 130.0) {
            enemy.x = 130.0;
            moveDir = 1;
        }
        else if (enemy.x > 350.0) {
            enemy.x = 350.0;
            moveDir = -1;
        }
        ++cycleTimer;
    }

    // 約210フレーム（約3.5秒）ごとに1フレーム分のボウリング弾幕セットを生成
    if (count == 1 || cycleTimer >= 210) {
        cycleTimer = 0;

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBowlingSplit;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        pEnemyShotSet->muki = std::atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 210;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}