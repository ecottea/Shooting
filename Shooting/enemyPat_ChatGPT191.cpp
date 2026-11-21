#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ブーメラン弾幕：鱗弾をV字に並べ、中楕円弾を先端に配置する。
// 発射後は左右反対向きの大きな弧を描いてボス付近へ戻り、
// 最後にプレイヤー方向へ旋回して飛んでいく。

static const int BOOMERANG_LOOP_FRAMES = 88;
static const int BOOMERANG_TURN_FRAMES = 34;
static const double BOOMERANG_FORWARD = 175.0;
static const double BOOMERANG_SIDE = 42.0;
static const double BOOMERANG_RETURN_SPEED = 4.1;
static const double BOOMERANG_TURN_RATE = 0.08;

static double NormalizeAngle(double angle)
{
    while (angle > DX_PI) angle -= DX_PI * 2.0;
    while (angle < -DX_PI) angle += DX_PI * 2.0;
    return angle;
}

static void AddBoomerangPart(
    sEnemyShotSet* pEnemyShotSet,
    double localX,
    double localY,
    double localAngle,
    int wing,
    bool isTip)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;

    pEnemyShot->x = pEnemyShotSet->x;
    pEnemyShot->y = pEnemyShotSet->y;
    pEnemyShot->speed = 0.0;
    pEnemyShot->param_d[0] = localX;
    pEnemyShot->param_d[1] = localY;
    pEnemyShot->param_d[2] = localAngle;

    // 2回ごとに配色を変え、翼の両側を見分けやすくする。
    if (isTip) {
        pEnemyShot->kind = (pEnemyShotSet->kind == 0)
            ? img_enemyShotMediumOval[8]
            : img_enemyShotMediumOval[3];
    }
    else if (pEnemyShotSet->kind == 0) {
        pEnemyShot->kind = (wing > 0)
            ? img_enemyShotScale[1]
            : img_enemyShotScale[8];
    }
    else {
        pEnemyShot->kind = (wing > 0)
            ? img_enemyShotScale[3]
            : img_enemyShotScale[4];
    }

    pEnemyShot->muki = pEnemyShotSet->muki + localAngle;
    pEnemyShot->margin = 240;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

static void CreateBoomerangParts(sEnemyShotSet* pEnemyShotSet)
{
    // 左右の翼をそれぞれ5発で構成する。先端に中楕円弾を置く。
    for (int wing = -1; wing <= 1; wing += 2) {
        for (int i = -5; i < 5; i++) {
            const double t = i / 5.0;
            const double localX = -26.0 + 46.0 * t;
            const double localY = wing * 22.0 * (1.0 - t);
            const double localAngle = atan2(-wing * 22.0, 46.0);

            AddBoomerangPart(
                pEnemyShotSet,
                localX,
                localY,
                localAngle,
                wing,
                false);
        }
    }

    AddBoomerangPart(pEnemyShotSet, 24.0, 0.0, 0.0, 0, true);
}

static void ShotBoomerang(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        CreateBoomerangParts(pEnemyShotSet);
    }

    const double originX = pEnemyShotSet->param_d[0];
    const double originY = pEnemyShotSet->param_d[1];
    const double launchAngle = pEnemyShotSet->param_d[2];
    const double side = pEnemyShotSet->param_d[3];
    const double forwardX = cos(launchAngle);
    const double forwardY = sin(launchAngle);
    const double normalX = -forwardY;
    const double normalY = forwardX;

    double centerX;
    double centerY;
    double heading;

    if (pEnemyShotSet->count <= BOOMERANG_LOOP_FRAMES) {
        // 前半は外側へ膨らみ、後半はボス付近へ戻る左右対称の弧を描く。
        const double t = pEnemyShotSet->count / (double)BOOMERANG_LOOP_FRAMES;
        const double phase1 = DX_PI * t;
        const double phase2 = DX_PI * 2.0 * t;

        centerX = originX
            + BOOMERANG_FORWARD * sin(phase1) * forwardX
            + side * BOOMERANG_SIDE * sin(phase2) * normalX;
        centerY = originY
            + BOOMERANG_FORWARD * sin(phase1) * forwardY
            + side * BOOMERANG_SIDE * sin(phase2) * normalY;

        // 軌道の接線に合わせて、V字のブーメラン全体を回転させる。
        const double velocityX = BOOMERANG_FORWARD * DX_PI * cos(phase1) * forwardX
            + side * BOOMERANG_SIDE * DX_PI * 2.0 * cos(phase2) * normalX;
        const double velocityY = BOOMERANG_FORWARD * DX_PI * cos(phase1) * forwardY
            + side * BOOMERANG_SIDE * DX_PI * 2.0 * cos(phase2) * normalY;
        heading = atan2(velocityY, velocityX);

        if (pEnemyShotSet->count == BOOMERANG_LOOP_FRAMES) {
            pEnemyShotSet->param_d[4] = centerX;
            pEnemyShotSet->param_d[5] = centerY;
            pEnemyShotSet->param_d[6] = heading;
        }
    }
    else {
        // ボス付近まで戻ったら、現在のプレイヤー位置へ向かうように旋回する。
        centerX = pEnemyShotSet->param_d[4];
        centerY = pEnemyShotSet->param_d[5];
        heading = pEnemyShotSet->param_d[6];

        const int turnCount = pEnemyShotSet->count - BOOMERANG_LOOP_FRAMES;
        if (turnCount <= BOOMERANG_TURN_FRAMES) {
            const double targetAngle = atan2(player.y - centerY, player.x - centerX);
            const double difference = NormalizeAngle(targetAngle - heading);
            if (difference > BOOMERANG_TURN_RATE) {
                heading += BOOMERANG_TURN_RATE;
            }
            else if (difference < -BOOMERANG_TURN_RATE) {
                heading -= BOOMERANG_TURN_RATE;
            }
            else {
                heading = targetAngle;
            }
        }

        centerX += BOOMERANG_RETURN_SPEED * cos(heading);
        centerY += BOOMERANG_RETURN_SPEED * sin(heading);

        pEnemyShotSet->param_d[4] = centerX;
        pEnemyShotSet->param_d[5] = centerY;
        pEnemyShotSet->param_d[6] = heading;
    }

    const double c = cos(heading);
    const double s = sin(heading);

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const double localX = pShot->param_d[0];
        const double localY = pShot->param_d[1];

        // ブーメランの形を保ったまま、軌道の接線方向へ向きを変える。
        pShot->x = centerX + localX * c - localY * s;
        pShot->y = centerY + localX * s + localY * c;
        pShot->muki = heading + pShot->param_d[2];

        pShot = pShot->next;
    }
}

static void SpawnBoomerang(int side, int palette)
{
    for (int i = -1; i <= 1; i++) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBoomerang;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        pEnemyShotSet->kind = palette;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x)
            + side * 0.16 + i * 0.55;

        pEnemyShotSet->param_d[0] = pEnemyShotSet->x;
        pEnemyShotSet->param_d[1] = pEnemyShotSet->y;
        pEnemyShotSet->param_d[2] = pEnemyShotSet->muki;
        pEnemyShotSet->param_d[3] = (double)side;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}

// 敵本体の弾幕パターン
void EnemyPat_Boomerang_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 55.0+100;
        enemy.maxHp = enemy.hp = 200;
    }
    else {
        enemy.x = 240.0 + 78.0 * sin(count * 0.009);
        enemy.y = 55.0+100 + 10.0 * sin(count * 0.013);
    }

    // 左右一対のブーメランを時間差で繰り返し発射する。
    if (count % 64 == 1) {
        const int palette = ((count / 64) % 2 == 0) ? 0 : 1;

        if (CheckSoundMem(sound_enemyShot_medium)) {
            StopSoundMem(sound_enemyShot_medium);
        }
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        SpawnBoomerang(-1, palette);
        SpawnBoomerang(1, palette);
    }
}
