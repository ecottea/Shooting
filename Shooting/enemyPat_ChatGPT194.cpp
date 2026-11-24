#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// オランダの涙「破滅の雫」
// 難易度調整は DutchTearTuning の定数を変更する。
// ============================================================
namespace DutchTearTuning {
    // 発射・進行
    constexpr int SET_SPAWN_INTERVAL = 78+300;       // 小さいほど涙滴が重なり、難しくなる
    constexpr int SET_ALIVE = 360;
    constexpr int CYCLE_LENGTH = 150;
    constexpr int FIRST_SHATTER_FRAME = 55;
    constexpr int FIRST_RETURN_FRAME = 90;
    constexpr int SECOND_SHATTER_FRAME = 205;
    constexpr int SECOND_RETURN_FRAME = 240;
    constexpr int FINAL_SHATTER_FRAME = 300;
    constexpr int RETURN_DURATION = 28;
    constexpr int FORM_MOVE_DURATION = 55;
    constexpr double FORM_MOVE_SPEED = 1.05*2;
    constexpr double FORM_ROTATION_AMOUNT = 0.16;

    // 涙滴本体の形状
    constexpr int HEAD_RING_COUNT = 16*2;
    constexpr double HEAD_CENTER_X = 10.0;
    constexpr double HEAD_RADIUS_X = 14.0*2;
    constexpr double HEAD_RADIUS_Y = 11.5*2;
    constexpr int INNER_BALL_COUNT = 8*2;
    constexpr double INNER_RADIUS = 5.5*2;
    constexpr int TAIL_CENTER_COUNT = 9*2;
    constexpr double TAIL_STEP_X = 4.5;
    constexpr int TAIL_EDGE_COUNT = 6*2;
    constexpr double TAIL_EDGE_SPACING = 4.5;

    // 先端からの狙い撃ち
    constexpr int TIP_SHOT_FRAMES[3] = { 18, 31, 44 };
    constexpr int TIP_FAN_COUNT = 5;
    constexpr double TIP_FAN_SPREAD = 0.38;
    constexpr double TIP_SHOT_SPEED = 3.15;

    // 破裂時の破片
    constexpr int RADIAL_BURST_COUNT = 22*2;
    constexpr double RADIAL_BURST_SPEED = 3.35;
    constexpr int AIMED_BURST_COUNT = 7*2;
    constexpr double AIMED_BURST_SPREAD = 0.62;
    constexpr double AIMED_BURST_SPEED = 4.15;
    constexpr int TAIL_BURST_COUNT = 5*2;
    constexpr double TAIL_BURST_SPREAD = 0.48;
    constexpr double TAIL_BURST_SPEED = 3.9;
    constexpr double FRAGMENT_SPEED_BASE = 3.0;
    constexpr double FRAGMENT_SPEED_STEP = 0.32;
    constexpr double AIMED_FRAGMENT_SPEED = 4.55;
    constexpr int AIMED_FRAGMENT_INTERVAL = 4; // 小さいほど狙い撃ちの破片が増える

    // 最終破裂
    constexpr int FINAL_RADIAL_BURST_COUNT = 30*2;
    constexpr int FINAL_AIMED_BURST_COUNT = 9*2;
    constexpr double FINAL_AIMED_BURST_SPREAD = 0.78;
    constexpr double FINAL_AIMED_BURST_SPEED = 4.5;

    // 敵本体の移動
    constexpr double ENEMY_MOVE_SPEED = 1.15;
    constexpr int ENEMY_TURN_INTERVAL = 100;
    constexpr int ENEMY_TURN_OFFSET = 50;

    constexpr double TWO_PI = 2.0 * DX_PI;
}

static void DutchTearLinkShot(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

static void DutchTearAddBodyShot(
    sEnemyShotSet* pSet,
    double localX,
    double localY,
    int shotKind,
    int role)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = pSet->x + localX * cos(pSet->muki) - localY * sin(pSet->muki);
    pShot->y = pSet->y + localX * sin(pSet->muki) + localY * cos(pSet->muki);
    pShot->muki = pSet->muki;
    pShot->speed = 0.0;
    pShot->kind = shotKind;
    pShot->margin = 240.0;
    pShot->param_i[0] = 0; // 0:本体、1:独立弾、2:破裂中、3:再集合中、4:最終飛散
    pShot->param_i[1] = role;
    pShot->param_i[2] = shotKind;
    pShot->param_d[0] = localX;
    pShot->param_d[1] = localY;
    DutchTearLinkShot(pSet, pShot);
}

static void DutchTearAddFlyingShot(
    sEnemyShotSet* pSet,
    double x,
    double y,
    double angle,
    double speed,
    int shotKind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = angle;
    pShot->speed = speed;
    pShot->kind = shotKind;
    pShot->param_i[0] = 1;
    DutchTearLinkShot(pSet, pShot);
}

static void DutchTearWorldPosition(
    const sEnemyShotSet* pSet,
    double localX,
    double localY,
    double* worldX,
    double* worldY)
{
    const double c = cos(pSet->muki);
    const double s = sin(pSet->muki);
    *worldX = pSet->x + localX * c - localY * s;
    *worldY = pSet->y + localX * s + localY * c;
}

static int DutchTearDiamondKind(int index)
{
    switch (index % 3) {
    case 0: return img_enemyShotDiamond[5]; // マゼンタ
    case 1: return img_enemyShotDiamond[3]; // シアン
    default: return img_enemyShotDiamond[4]; // 青
    }
}

// 涙滴の丸い頭部と細長い尾部を既存の敵弾だけで組み立てる。
static void DutchTearCreateBody(sEnemyShotSet* pSet)
{
    int role = 0;

    DutchTearAddBodyShot(
        pSet, DutchTearTuning::HEAD_CENTER_X, 0.0,
        img_enemyShotLargeBall[4], role++);

    for (int i = 0; i < DutchTearTuning::HEAD_RING_COUNT; i++) {
        const double angle = DutchTearTuning::TWO_PI * i / DutchTearTuning::HEAD_RING_COUNT;
        const double x = DutchTearTuning::HEAD_CENTER_X + DutchTearTuning::HEAD_RADIUS_X * cos(angle);
        const double y = DutchTearTuning::HEAD_RADIUS_Y * sin(angle);
        const int color = (i % 3 == 0) ? 5 : ((i % 3 == 1) ? 3 : 4);
        DutchTearAddBodyShot(pSet, x, y, img_enemyShotMediumOval[color], role++);
    }

    for (int i = 0; i < DutchTearTuning::INNER_BALL_COUNT; i++) {
        const double angle = DutchTearTuning::TWO_PI * i / DutchTearTuning::INNER_BALL_COUNT;
        const double x = DutchTearTuning::HEAD_CENTER_X + DutchTearTuning::INNER_RADIUS * cos(angle);
        const double y = DutchTearTuning::INNER_RADIUS * sin(angle);
        DutchTearAddBodyShot(pSet, x, y, img_enemyShotSmallBall[4], role++);
    }

    // 白い鱗弾で尾部の中心線を作る。
    for (int i = 0; i < DutchTearTuning::TAIL_CENTER_COUNT; i++) {
        const double x = 2.0 - DutchTearTuning::TAIL_STEP_X * i;
        DutchTearAddBodyShot(pSet, x, 0.0, img_enemyShotScale[6], role++);
    }

    // 尾部の縁は後方ほど細くする。
    for (int i = 0; i < DutchTearTuning::TAIL_EDGE_COUNT; i++) {
        const double x = -1.0 - DutchTearTuning::TAIL_EDGE_SPACING * i;
        const double y = 3.2 - 0.38 * i;
        DutchTearAddBodyShot(pSet, x, y, img_enemyShotScale[3], role++);
        DutchTearAddBodyShot(pSet, x, -y, img_enemyShotScale[3], role++);
    }

    DutchTearAddBodyShot(pSet, 17.0, -6.0, img_enemyShotSmallBall[6], role++);
}

static void DutchTearPlayBurstSound(void)
{
    if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
    PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
}

// 指定位置からプレイヤー狙いの扇状弾を発射する。
static void DutchTearAddAimedFan(
    sEnemyShotSet* pSet,
    double x,
    double y,
    int count,
    double spread,
    double speed,
    int colorOffset)
{
    const double aim = atan2(player.y - y, player.x - x);
    for (int i = 0; i < count; i++) {
        const double ratio = (count <= 1) ? 0.0 : (double)i / (count - 1) - 0.5;
        const double angle = aim + ratio * spread;
        DutchTearAddFlyingShot(
            pSet, x, y, angle, speed,
            img_enemyShotSmallBall[(colorOffset + i) % 6]);
    }
}

// 破裂の瞬間、頭部を中心とした全周弾と、頭部・尾部からの狙い撃ちを重ねる。
static void DutchTearAddBurstLayers(sEnemyShotSet* pSet, bool isFinal)
{
    double centerX, centerY;
    DutchTearWorldPosition(
        pSet, DutchTearTuning::HEAD_CENTER_X, 0.0, &centerX, &centerY);

    const int radialCount = isFinal
        ? DutchTearTuning::FINAL_RADIAL_BURST_COUNT
        : DutchTearTuning::RADIAL_BURST_COUNT;
    const double radialSpeed = isFinal
        ? DutchTearTuning::RADIAL_BURST_SPEED + 0.45
        : DutchTearTuning::RADIAL_BURST_SPEED;

    // 均等な全周弾。破裂ごとに位相をずらし、重なったときの隙間を減らす。
    const double phaseOffset = isFinal ? 0.11 : (pSet->count == DutchTearTuning::FIRST_SHATTER_FRAME ? 0.0 : 0.14);
    for (int i = 0; i < radialCount; i++) {
        const double angle = pSet->muki + phaseOffset
            + DutchTearTuning::TWO_PI * i / radialCount;
        const double x = centerX + 5.0 * cos(angle);
        const double y = centerY + 5.0 * sin(angle);
        DutchTearAddFlyingShot(
            pSet, x, y, angle, radialSpeed + (i % 3) * 0.18,
            DutchTearDiamondKind(i));
    }

    const int aimedCount = isFinal
        ? DutchTearTuning::FINAL_AIMED_BURST_COUNT
        : DutchTearTuning::AIMED_BURST_COUNT;
    const double aimedSpread = isFinal
        ? DutchTearTuning::FINAL_AIMED_BURST_SPREAD
        : DutchTearTuning::AIMED_BURST_SPREAD;
    const double aimedSpeed = isFinal
        ? DutchTearTuning::FINAL_AIMED_BURST_SPEED
        : DutchTearTuning::AIMED_BURST_SPEED;
    DutchTearAddAimedFan(pSet, centerX, centerY, aimedCount,
        aimedSpread, aimedSpeed, 1);

    // 尾部からも別方向の扇を放ち、頭部の全周弾と交差させる。
    double tailX, tailY;
    DutchTearWorldPosition(pSet, -22.0, 0.0, &tailX, &tailY);
    DutchTearAddAimedFan(pSet, tailX, tailY,
        isFinal ? DutchTearTuning::TAIL_BURST_COUNT + 2 : DutchTearTuning::TAIL_BURST_COUNT,
        isFinal ? DutchTearTuning::TAIL_BURST_SPREAD + 0.12 : DutchTearTuning::TAIL_BURST_SPREAD,
        isFinal ? DutchTearTuning::TAIL_BURST_SPEED + 0.35 : DutchTearTuning::TAIL_BURST_SPEED,
        3);
}

static void DutchTearBeginShatter(sEnemyShotSet* pSet)
{
    for (sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        pShot != pSet->pEnemyShotHead;
        pShot = pShot->next) {
        if (pShot->param_i[0] != 0) continue;

        const int role = pShot->param_i[1];
        const double localX = pShot->param_d[0] - DutchTearTuning::HEAD_CENTER_X;
        const double localY = pShot->param_d[1];
        double angle = pSet->muki + atan2(localY, localX);

        // 一定間隔の破片はプレイヤー狙いにし、残りは外向きに飛ばす。
        if (role % DutchTearTuning::AIMED_FRAGMENT_INTERVAL == 0) {
            const double aim = atan2(player.y - pShot->y, player.x - pShot->x);
            const double offset = ((role % 3) - 1) * 0.075;
            angle = aim + offset;
            pShot->speed = DutchTearTuning::AIMED_FRAGMENT_SPEED;
        }
        else {
            pShot->speed = DutchTearTuning::FRAGMENT_SPEED_BASE
                + (role % 5) * DutchTearTuning::FRAGMENT_SPEED_STEP;
        }

        pShot->muki = angle;
        pShot->kind = DutchTearDiamondKind(role);
        pShot->param_i[0] = 2;
    }

    DutchTearAddBurstLayers(pSet, false);
    DutchTearPlayBurstSound();
}

static void DutchTearBeginReturn(sEnemyShotSet* pSet)
{
    for (sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        pShot != pSet->pEnemyShotHead;
        pShot = pShot->next) {
        if (pShot->param_i[0] != 2) continue;
        pShot->param_d[6] = pShot->x;
        pShot->param_d[7] = pShot->y;
        pShot->speed = 0.0;
        pShot->param_i[0] = 3;
    }
}

static void DutchTearBeginFinalShatter(sEnemyShotSet* pSet)
{
    for (sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        pShot != pSet->pEnemyShotHead;
        pShot = pShot->next) {
        if (pShot->param_i[0] != 0 && pShot->param_i[0] != 3) continue;

        const int role = pShot->param_i[1];
        const double localX = pShot->param_d[0] - DutchTearTuning::HEAD_CENTER_X;
        const double localY = pShot->param_d[1];
        double angle = pSet->muki + atan2(localY, localX);

        if (role % 3 == 0) {
            const double aim = atan2(player.y - pShot->y, player.x - pShot->x);
            angle = aim + ((role % 5) - 2) * 0.065;
            pShot->speed = DutchTearTuning::AIMED_FRAGMENT_SPEED + 0.35;
        }
        else {
            pShot->speed = DutchTearTuning::FRAGMENT_SPEED_BASE + 0.75
                + (role % 5) * DutchTearTuning::FRAGMENT_SPEED_STEP;
        }

        pShot->muki = angle;
        pShot->kind = DutchTearDiamondKind(role + 1);
        pShot->margin = 20.0;
        pShot->param_i[0] = 4;
    }

    DutchTearAddBurstLayers(pSet, true);
    DutchTearPlayBurstSound();
}

// 先端から複数方向へ鋭いガラス片を撃ち出す。
static void DutchTearFireTipFan(sEnemyShotSet* pSet, int phase)
{
    double tipX, tipY;
    DutchTearWorldPosition(pSet, 29.0, 0.0, &tipX, &tipY);
    const double aim = atan2(player.y - tipY, player.x - tipX);

    for (int i = 0; i < DutchTearTuning::TIP_FAN_COUNT; i++) {
        const double ratio = (double)i / (DutchTearTuning::TIP_FAN_COUNT - 1) - 0.5;
        const double angle = aim + ratio * DutchTearTuning::TIP_FAN_SPREAD;
        const int color = (phase / 10 + i) % 6;
        DutchTearAddFlyingShot(
            pSet, tipX, tipY, angle,
            DutchTearTuning::TIP_SHOT_SPEED + (i % 2) * 0.25,
            img_enemyShotSmallBall[color]);
    }
}

// 1つの涙滴弾幕セットを更新する。
static void DutchTearPattern(sEnemyShotSet* pSet)
{
    const int age = pSet->count;
    const int phase = age % DutchTearTuning::CYCLE_LENGTH;

    if (age == 0) {
        DutchTearCreateBody(pSet);
    }

    // 形成中はプレイヤー方向へ前進し、わずかに首を振る。
    if (age < DutchTearTuning::FINAL_SHATTER_FRAME
        && phase < DutchTearTuning::FORM_MOVE_DURATION) {
        const double heading = pSet->param_d[0];
        pSet->x += DutchTearTuning::FORM_MOVE_SPEED * cos(heading);
        pSet->y += DutchTearTuning::FORM_MOVE_SPEED * sin(heading);
        pSet->muki = heading
            + DutchTearTuning::FORM_ROTATION_AMOUNT * sin(phase * 0.055);
    }

    // 先端からの連続扇状弾。発射間隔は定数配列で調整できる。
    if (age < DutchTearTuning::FINAL_SHATTER_FRAME) {
        for (int i = 0; i < 3; i++) {
            if (phase == DutchTearTuning::TIP_SHOT_FRAMES[i]) {
                DutchTearFireTipFan(pSet, phase);
            }
        }
    }

    if (age == DutchTearTuning::FIRST_SHATTER_FRAME
        || age == DutchTearTuning::SECOND_SHATTER_FRAME) {
        DutchTearBeginShatter(pSet);
    }
    if (age == DutchTearTuning::FIRST_RETURN_FRAME
        || age == DutchTearTuning::SECOND_RETURN_FRAME) {
        DutchTearBeginReturn(pSet);
    }

    // 2回目の再集合後、最後は全破片を解放する。
    if (age == DutchTearTuning::FINAL_SHATTER_FRAME) {
        DutchTearBeginFinalShatter(pSet);
    }

    // 2回目の形成開始時に、本体弾を元の素材へ戻す。
    if (age == DutchTearTuning::CYCLE_LENGTH) {
        for (sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            pShot != pSet->pEnemyShotHead;
            pShot = pShot->next) {
            if (pShot->param_i[0] == 3) {
                pShot->param_i[0] = 0;
                pShot->kind = pShot->param_i[2];
                pShot->speed = 0.0;
                pShot->margin = 240.0;
            }
        }
    }

    // 各弾の移動。本体はセットに追従し、破片は独立して飛び、
    // 再集合中の破片は元の涙滴形状へ戻る。
    for (sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        pShot != pSet->pEnemyShotHead;
        pShot = pShot->next) {
        switch (pShot->param_i[0]) {
        case 0: {
            const double localX = pShot->param_d[0];
            const double localY = pShot->param_d[1];
            const double c = cos(pSet->muki);
            const double s = sin(pSet->muki);
            pShot->x = pSet->x + localX * c - localY * s;
            pShot->y = pSet->y + localX * s + localY * c;
            pShot->muki = pSet->muki;
            break;
        }
        case 1:
        case 2:
        case 4:
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            break;
        case 3: {
            double t = (phase - DutchTearTuning::FIRST_RETURN_FRAME)
                / (double)DutchTearTuning::RETURN_DURATION;
            if (phase >= DutchTearTuning::FIRST_RETURN_FRAME + DutchTearTuning::RETURN_DURATION
                || age >= DutchTearTuning::SECOND_RETURN_FRAME + DutchTearTuning::RETURN_DURATION) {
                t = 1.0;
            }
            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;

            const double localX = pShot->param_d[0];
            const double localY = pShot->param_d[1];
            const double c = cos(pSet->muki);
            const double s = sin(pSet->muki);
            const double targetX = pSet->x + localX * c - localY * s;
            const double targetY = pSet->y + localX * s + localY * c;
            pShot->x = pShot->param_d[6] + (targetX - pShot->param_d[6]) * t;
            pShot->y = pShot->param_d[7] + (targetY - pShot->param_d[7]) * t;
            pShot->muki = pSet->muki;
            break;
        }
        }
    }
}

// 敵本体のパターン
void EnemyPat_PrinceRupertsDrop_ChatGPT()
{
    static int muki;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += DutchTearTuning::ENEMY_MOVE_SPEED * (double)muki;
        if (count % DutchTearTuning::ENEMY_TURN_INTERVAL == DutchTearTuning::ENEMY_TURN_OFFSET) {
            muki *= -1;
        }
    }

    // 涙滴を短い間隔で連続発射し、複数の形成・破裂を重ねる。
    if (count % DutchTearTuning::SET_SPAWN_INTERVAL == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = DutchTearPattern;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        pEnemyShotSet->muki = atan2(
            player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x);
        pEnemyShotSet->param_d[0] = pEnemyShotSet->muki;
        pEnemyShotSet->alive = DutchTearTuning::SET_ALIVE;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }
}
