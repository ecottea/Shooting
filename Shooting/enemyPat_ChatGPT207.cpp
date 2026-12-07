// enemyPat_memoryEcho.cpp
// 弾幕：操作記憶弾
// プレイヤーの過去の移動差分を記録し、時間差で敵弾の進行方向に反映する。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// プレイヤーの移動履歴
// ============================================================
static const int PLAYER_HISTORY_SIZE = 1024;
static double playerHistoryX[PLAYER_HISTORY_SIZE];
static double playerHistoryY[PLAYER_HISTORY_SIZE];
static int playerHistoryFrame[PLAYER_HISTORY_SIZE];

static void RecordPlayerHistory()
{
    const int index = count % PLAYER_HISTORY_SIZE;
    playerHistoryX[index] = player.x;
    playerHistoryY[index] = player.y;
    playerHistoryFrame[index] = count;
}

// 指定フレームとその1フレーム前のプレイヤー移動量を取得する。
// 履歴が存在しない場合は false を返す。
static bool GetPlayerHistoryDelta(int frame, double* dx, double* dy)
{
    if (frame <= 1) return false;

    const int currentIndex = frame % PLAYER_HISTORY_SIZE;
    const int previousIndex = (frame - 1) % PLAYER_HISTORY_SIZE;

    if (playerHistoryFrame[currentIndex] != frame ||
        playerHistoryFrame[previousIndex] != frame - 1) {
        return false;
    }

    *dx = playerHistoryX[currentIndex] - playerHistoryX[previousIndex];
    *dy = playerHistoryY[currentIndex] - playerHistoryY[previousIndex];

    // ワープなどによる極端な座標差で弾道が飛ばないようにする。
    const double length = sqrt((*dx) * (*dx) + (*dy) * (*dy));
    if (length > 8.0) {
        *dx *= 8.0 / length;
        *dy *= 8.0 / length;
    }

    return true;
}

// ============================================================
// 操作記憶弾
// ============================================================
static void ShotMemoryEcho(sEnemyShotSet* pEnemyShotSet)
{
    // 発射時に、異なる過去の時間を参照する3本の記憶弾を生成する。
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        const int delays[3] = { 45, 90, 135 };
        const int colors[3] = { 3, 4, 5 }; // シアン、青、マゼンタ
        const double angleOffsets[3] = { -0.13, 0.0, 0.13 };

        for (int i = 0; i < 3; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            const double angle = pEnemyShotSet->muki + angleOffsets[i];
            const double baseSpeed = 1.45;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = angle;
            pEnemyShot->speed = baseSpeed;

            // count はメインルーチンが管理するため、発射時刻を別途保存する。
            pEnemyShot->param_i[0] = pEnemyShotSet->param_i[0];
            pEnemyShot->param_i[1] = delays[i];

            // プレイヤーが静止していても直線弾として進む基礎速度。
            pEnemyShot->param_d[0] = cos(angle) * baseSpeed;
            pEnemyShot->param_d[1] = sin(angle) * baseSpeed;

            // 過去の時間差を色で見分けられるようにする。
            pEnemyShot->kind = img_enemyShotSmallBall[colors[i]];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 各弾は「発射方向への基礎速度」＋「過去のプレイヤー移動量」で進む。
    // そのため、プレイヤーの移動軌跡を平行移動したような弾道が時間差で再現される。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const int launchFrame = pShot->param_i[0];
        const int delay = pShot->param_i[1];
        const int replayFrame = launchFrame - delay + pShot->count;

        double dx = 0.0;
        double dy = 0.0;
        GetPlayerHistoryDelta(replayFrame, &dx, &dy);

        const double replayScale = 0.85;
        double vx = pShot->param_d[0] + dx * replayScale;
        double vy = pShot->param_d[1] + dy * replayScale;

        // 基礎速度と履歴の差分が打ち消し合った場合も、弾が停止しないようにする。
        double speed = sqrt(vx * vx + vy * vy);
        if (speed < 0.45) {
            vx = pShot->param_d[0] * 0.45;
            vy = pShot->param_d[1] * 0.45;
            speed = sqrt(vx * vx + vy * vy);
        }

        pShot->speed = speed;
        pShot->muki = atan2(vy, vx);
        pShot->x += vx;
        pShot->y += vy;

        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_WorldsFirst_ChatGPT()
{
    static int direction;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200; // 変更しないこと
        direction = 1;

        for (int i = 0; i < PLAYER_HISTORY_SIZE; i++) {
            playerHistoryFrame[i] = -1;
        }
    }
    else {
        enemy.x += 0.82 * direction;
        if (enemy.x >= 400.0) direction = -1;
        if (enemy.x <= 80.0) direction = 1;
        enemy.y = 48.0 + 8.0 * sin(count * 0.012);
    }

    // 毎フレーム、プレイヤーの位置を記録する。
    RecordPlayerHistory();

    // 十分な履歴が蓄積してから、時間差のある記憶弾を発射する。
    if (count > 180-120 && count % 32 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMemoryEcho;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x);
        pEnemyShotSet->param_i[0] = count; // 発射時のグローバルフレーム

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
