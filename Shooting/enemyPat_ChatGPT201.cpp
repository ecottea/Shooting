// enemyPat_bowling.cpp
// ボウリングをモチーフにした弾幕

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {
    constexpr double PI = DX_PI;

    // 弾の役割（sEnemyShot::param_i[0] に格納）
    constexpr int SHOT_PIN = 1;
    constexpr int SHOT_BOWLING_BALL = 2;
    constexpr int SHOT_IMPACT_RING = 3;
    constexpr int SHOT_STRIKE_FAN = 4;

    // 難易度・演出調整用定数
    constexpr int BOWLING_INTERVAL = 300/2;       // 次の投球までの間隔
    constexpr int BALL_LAUNCH_FRAME = 18;       // 投球開始
    constexpr int PIN_IMPACT_FRAME = 43;        // ピンへの衝突
    constexpr int PIN_LAUNCH_INTERVAL = 4;      // ピンを射出する間隔
    constexpr int STRIKE_FIRST_FRAME = 96;      // ストライク弾幕開始
    constexpr int STRIKE_VOLLEY_INTERVAL = 9;   // ストライク弾幕の連射間隔
    constexpr int STRIKE_VOLLEY_COUNT = 3;      // ストライク弾幕の発射回数
    constexpr int STRIKE_BULLET_COUNT = 31;     // 1回あたりの弾数

    constexpr double PIN_SPEED = 4.6;
    constexpr double BALL_SPEED = 5.3;
    constexpr double STRIKE_MIN_SPEED = 3.7;
    constexpr double STRIKE_SPEED_STEP = 0.30;
    constexpr double STRIKE_CURVE = 0.0010;

    // ピンの配置。先頭から奥側へ向かって三角形に並べる。
    const double PIN_X[10] = {
        240.0,
        228.0, 252.0,
        216.0, 240.0, 264.0,
        204.0, 228.0, 252.0, 276.0
    };
    const double PIN_Y[10] = {
        166.0,
        184.0, 184.0,
        202.0, 202.0, 202.0,
        220.0, 220.0, 220.0, 220.0
    };

    // 弾を弾幕セットの末尾へ追加する。countやリストの削除処理はメイン側に任せる。
    static sEnemyShot* AddBowlingShot(
        sEnemyShotSet* set,
        double x, double y,
        double muki, double speed,
        int imageKind,
        int role,
        int index = 0)
    {
        sEnemyShot* shot = new sEnemyShot;
        shot->x = x;
        shot->y = y;
        shot->muki = muki;
        shot->speed = speed;
        shot->kind = imageKind;
        shot->param_i[0] = role;
        shot->param_i[1] = index;

        shot->prev = set->pEnemyShotHead->prev;
        shot->next = set->pEnemyShotHead;
        set->pEnemyShotHead->prev->next = shot;
        set->pEnemyShotHead->prev = shot;
        return shot;
    }

    // 1本のピンを白い胴体・白い頭・赤い帯の3発で表現する。
    static void AddPin(sEnemyShotSet* set, int index)
    {
        const double x = PIN_X[index];
        const double y = PIN_Y[index];

        sEnemyShot* body = AddBowlingShot(
            set, x, y, PI * 0.5, 0.0,
            img_enemyShotMediumOval[6], SHOT_PIN, index);
        body->param_d[0] = x; // ピンの中心位置を全パーツで共有
        body->param_d[1] = y;
        body->param_i[3] = 0;

        sEnemyShot* head = AddBowlingShot(
            set, x, y - 7.0, 0.0, 0.0,
            img_enemyShotSmallBall[6], SHOT_PIN, index);
        head->param_d[0] = x;
        head->param_d[1] = y;
        head->param_i[3] = 1;

        sEnemyShot* stripe = AddBowlingShot(
            set, x, y - 1.0, 0.0, 0.0,
            img_enemyShotSmallBall[0], SHOT_PIN, index);
        stripe->param_d[0] = x;
        stripe->param_d[1] = y;
        stripe->param_i[3] = 2;
    }

    // 投球の衝撃を、ピンの位置から広がる橙色の菱形弾で表現する。
    static void AddImpactRing(sEnemyShotSet* set)
    {
        constexpr int BULLET_COUNT = 20;
        for (int i = 0; i < BULLET_COUNT; ++i) for(int j=0;j<3;j++){
            const double angle = 2.0 * PI * i / BULLET_COUNT;
            const double speed = 3.2 + (i % 3) * 0.35+j;
            AddBowlingShot(
                set, 240.0, 190.0, angle, speed,
                img_enemyShotDiamond[8], SHOT_IMPACT_RING, i);
        }
    }

    // ストライク成立を表す、画面下方へ広がる高密度の扇状弾幕。
    static void AddStrikeVolley(sEnemyShotSet* set, int volleyIndex)
    {
        const double originX = 240.0 + (volleyIndex - 1) * 24.0;
        const double originY = 196.0;
        const double volleyOffset = (volleyIndex - 1) * 0.018;

        for (int i = 0; i < STRIKE_BULLET_COUNT; ++i) {
            const double t = static_cast<double>(i) / (STRIKE_BULLET_COUNT - 1);
            const double degrees = 24.0 + 132.0 * t;
            const double angle = degrees * PI / 180.0 + volleyOffset;
            const double speed = STRIKE_MIN_SPEED + (i % 5) * STRIKE_SPEED_STEP
                + volleyIndex * 0.12;

            int imageKind;
            if ((i + volleyIndex) % 3 == 0) {
                imageKind = img_enemyShotScale[1];       // 黄色
            }
            else if ((i + volleyIndex) % 3 == 1) {
                imageKind = img_enemyShotDiamond[8];     // 橙色
            }
            else {
                imageKind = img_enemyShotSmallBall[1];  // 黄色
            }

            sEnemyShot* shot = AddBowlingShot(
                set, originX, originY, angle, speed,
                imageKind, SHOT_STRIKE_FAN, i);

            // 左右の弾を少しずつ中央へ曲げ、直線的な扇だけにならないようにする。
            shot->param_d[0] = (i < STRIKE_BULLET_COUNT / 2) ? 1.0 : -1.0;
        }
    }

    static void ShotBowling(sEnemyShotSet* set)
    {
        if (set->count == 0) {
            StopAndPlaySoundMem(sound_enemyCharge);

            for (int i = 0; i < 10; ++i) {
                AddPin(set, i);
            }
        }

        if (set->count == BALL_LAUNCH_FRAME) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);

            // 敵の位置からピンの先頭へ向かって投球する。
            const double targetX = 240.0;
            const double targetY = 166.0;
            const double angle = atan2(targetY - set->y, targetX - set->x);
            AddBowlingShot(
                set, set->x, set->y, angle, BALL_SPEED,
                img_enemyShotLargeBall[4], SHOT_BOWLING_BALL);
        }

        if (set->count == PIN_IMPACT_FRAME) {
            StopAndPlaySoundMem(sound_enemyShot_extreme);
            AddImpactRing(set);
        }

        for (int volley = 0; volley < STRIKE_VOLLEY_COUNT; ++volley) {
            if (set->count == STRIKE_FIRST_FRAME + volley * STRIKE_VOLLEY_INTERVAL) {
                if (volley == 0) {
                    StopAndPlaySoundMem(sound_enemyShot_extreme);
                }
                AddStrikeVolley(set, volley);
            }
        }

        sEnemyShot* shot = set->pEnemyShotHead->next;
        while (shot != set->pEnemyShotHead) {
            const int role = shot->param_i[0];

            if (role == SHOT_PIN) {
                const int pinIndex = shot->param_i[1];
                const int launchFrame = PIN_IMPACT_FRAME + pinIndex * PIN_LAUNCH_INTERVAL;

                // ピンは衝突後、手前側から順番にプレイヤー狙いで飛び出す。
                if (shot->param_i[2] == 0 && set->count >= launchFrame) {
                    const double centerX = shot->param_d[0];
                    const double centerY = shot->param_d[1];
                    const double spread = ((pinIndex % 3) - 1) * 0.045;
                    shot->muki = atan2(player.y - centerY, player.x - centerX) + spread;
                    shot->speed = PIN_SPEED + (pinIndex % 3) * 0.35;
                    shot->param_i[2] = 1;
                }

                if (shot->param_i[2] != 0) {
                    shot->x += shot->speed * cos(shot->muki);
                    shot->y += shot->speed * sin(shot->muki);
                }
            }
            else if (role == SHOT_STRIKE_FAN) {
                if (shot->count < 48) {
                    shot->muki += shot->param_d[0] * STRIKE_CURVE;
                }
                shot->x += shot->speed * cos(shot->muki);
                shot->y += shot->speed * sin(shot->muki);
            }
            else {
                // ボウリング球と衝撃リングは、設定された方向へ直進する。
                shot->x += shot->speed * cos(shot->muki);
                shot->y += shot->speed * sin(shot->muki);
            }

            shot = shot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_Bowling_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        enemy.x = 240.0 + 82.0 * sin(count * 0.006);
        enemy.y = 40.0 + 4.0 * sin(count * 0.013);
    }

    if (count % BOWLING_INTERVAL == 1) {
        sEnemyShotSet* set = new sEnemyShotSet;
        set->count = 0;
        set->patternFunc = ShotBowling;
        set->x = enemy.x;
        set->y = enemy.y + 16.0;
        set->muki = atan2(166.0 - set->y, 240.0 - set->x);

        set->pEnemyShotHead = new sEnemyShot;
        set->pEnemyShotHead->prev = set->pEnemyShotHead;
        set->pEnemyShotHead->next = set->pEnemyShotHead;

        set->prev = enemyShotSetHead.prev;
        set->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = set;
        enemyShotSetHead.prev = set;
    }
}
