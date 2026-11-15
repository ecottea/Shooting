#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  砂符「目潰しの砂かけ」（砂かけ婆モチーフ）
//
//  使用素材:
//    小玉(黄・橙) ... 砂の粒
//    中玉(白)     ... 砂煙
//    大玉(橙)     ... 握り込んだ砂の塊
//    菱形弾(白)   ... 砂のきらめき
//
//  1サイクル300フレーム:
//    t=  0       予告（手元に砂をすくい上げる）
//    t= 30,80,130 砂かけ（右手→左手→右手）
//    t=170       予告
//    t=200〜256  握りこぶし（左右交互に5発、飛行中に砂をこぼし、炸裂して砂が広がる）
//
//  弾のパラメータ（砂系の弾で共通）:
//    param_i[0] : フェーズ (SUNA_PHASE_*)
//    param_i[1] : 滞留フレーム数 / 大玉は炸裂するフレーム数
//    param_d[0] : 空気抵抗（毎フレームの速度倍率）
//    param_d[1] : 落下フェーズの重力加速度
//    param_d[2] : 落下フェーズの終端速度
//    param_d[3] : x方向速度 vx
//    param_d[4] : y方向速度 vy
//  muki は毎フレーム、速度ベクトルの向きに合わせて更新する。
// ============================================================

// 弾の色: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
static const int SUNA_COL_YELLOW = 1;
static const int SUNA_COL_WHITE = 6;
static const int SUNA_COL_ORANGE = 8;

enum {
    SUNA_PHASE_DECEL = 0,   // 減速しながら飛ぶ
    SUNA_PHASE_LINGER,      // 空中に滞留
    SUNA_PHASE_FALL,        // 重力で落下
    SUNA_PHASE_STRAIGHT,    // 等速直進（菱形弾）
    SUNA_PHASE_FIST         // 握りこぶし（大玉）
};

static const int    SUNA_CYCLE = 300+60;                      // 1サイクルのフレーム数
static const double SUNA_FAN_HALF = 50.0 * DX_PI / 180.0;  // 砂かけの扇の半角（全体で約100度）
static const int    SUNA_THROW_FRAMES = 8;                 // 砂かけの放出にかけるフレーム数
static const int    SUNA_GRAINS_PER_FRAME = 20/2;            // 1フレームあたりの砂粒数
static const int    SUNA_SMOKE_FRAMES = 6;                 // 砂煙を出すフレーム数
static const int    SUNA_SMOKE_PER_FRAME = 3/2;              // 1フレームあたりの砂煙数
static const int    SUNA_GATHER_FRAMES = 30;               // 予告の長さ
static const int    SUNA_GATHER_PER_HAND = 2/2;              // 予告で1フレームに手1つあたり出す砂粒数
static const int    SUNA_FIST_BURST = 60/2;                  // 握りこぶし炸裂時の砂粒数
static const int    SUNA_FIST_SMOKE = 8/2;                   // 握りこぶし炸裂時の砂煙数
static const double SUNA_FIST_SPEED = 3.2;                 // 握りこぶしの速度
static const double SUNA_HAND_DX = 26.0;                   // 手の位置（敵中心からの左右のずれ）
static const double SUNA_HAND_DY = 12.0;                   // 手の位置（敵中心からの下方向のずれ）

// 0.0〜1.0 の乱数（リプレイ再現性は GetRand のseedに依存）
static double SunaRand01()
{
    return GetRand(1000) / 1000.0;
}

static void SunaPlaySE(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 手の位置（side: +1=右手, -1=左手）
static double SunaHandX(int side) { return enemy.x + SUNA_HAND_DX * side; }
static double SunaHandY() { return enemy.y + SUNA_HAND_DY; }

// 弾を1つ生成してShotSetの末尾に繋ぐ
static sEnemyShot* SunaAddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->param_i[0] = SUNA_PHASE_STRAIGHT;
    pShot->param_d[3] = speed * cos(muki);
    pShot->param_d[4] = speed * sin(muki);

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// 「減速 → 滞留 → 落下」の動きをする砂系の弾を生成
static sEnemyShot* SunaAddSand(sEnemyShotSet* pSet, double x, double y, double muki, double speed,
    double drag, int linger, double gravity, double terminal, int kind)
{
    sEnemyShot* pShot = SunaAddShot(pSet, x, y, muki, speed, kind);
    pShot->param_i[0] = SUNA_PHASE_DECEL;
    pShot->param_i[1] = linger;
    pShot->param_d[0] = drag;
    pShot->param_d[1] = gravity;
    pShot->param_d[2] = terminal;
    return pShot;
}

// 砂粒（小玉・黄/橙）。減速・滞留・重力はばらつかせる
static void SunaAddGrain(sEnemyShotSet* pSet, double x, double y, double muki, double speed)
{
    double drag = 0.965 + SunaRand01() * 0.015;
    int linger = 10 + GetRand(50);
    double gravity = 0.03 + SunaRand01() * 0.02;
    double terminal = 2.0 + SunaRand01() * 0.8;
    int color = (GetRand(2) == 0) ? SUNA_COL_ORANGE : SUNA_COL_YELLOW;
    SunaAddSand(pSet, x, y, muki, speed, drag, linger, gravity, terminal, img_enemyShotSmallBall[color]);
}

// 砂煙（中玉・白）。砂粒より長く漂い、ゆっくり沈む
static void SunaAddSmoke(sEnemyShotSet* pSet, double x, double y, double muki, double speed)
{
    int linger = 40 + GetRand(50);
    SunaAddSand(pSet, x, y, muki, speed, 0.975, linger, 0.012, 1.1, img_enemyShotMediumBall[SUNA_COL_WHITE]);
}

// 砂系の弾の1フレーム分の更新（移動と、muki・speedの更新）
static void SunaUpdateShot(sEnemyShot* pShot)
{
    double& vx = pShot->param_d[3];
    double& vy = pShot->param_d[4];

    switch (pShot->param_i[0]) {
    case SUNA_PHASE_DECEL:
        vx *= pShot->param_d[0];
        vy *= pShot->param_d[0];
        if (vx * vx + vy * vy < 1.0) pShot->param_i[0] = SUNA_PHASE_LINGER;
        break;
    case SUNA_PHASE_LINGER:
        vx *= 0.90;
        vy *= 0.90;
        if (--pShot->param_i[1] <= 0) pShot->param_i[0] = SUNA_PHASE_FALL;
        break;
    case SUNA_PHASE_FALL:
        vx *= 0.985;
        vy += pShot->param_d[1];
        if (vy > pShot->param_d[2]) vy = pShot->param_d[2];
        break;
    default:
        break;
    }

    pShot->x += vx;
    pShot->y += vy;
    pShot->speed = sqrt(vx * vx + vy * vy);
    if (pShot->speed > 0.05) pShot->muki = atan2(vy, vx); // 停止同然のときは向きを保つ
}

// ShotSetを生成して enemyShotSetHead の末尾に繋ぐ
static sEnemyShotSet* SunaSpawnSet(double x, double y, double muki, sEnemyShotSet::PatternFunc func)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = muki;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// ------------------------------------------------------------
// ① 予告：両手で砂をすくい上げる
// ------------------------------------------------------------
static void ShotSandGather(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) SunaPlaySE(sound_enemyCharge);

    if (pSet->count < SUNA_GATHER_FRAMES) {
        for (int side = -1; side <= 1; side += 2) {
            for (int i = 0; i < SUNA_GATHER_PER_HAND; i++) {
                double x = SunaHandX(side) + (SunaRand01() - 0.5) * 10.0;
                double y = SunaHandY() + (SunaRand01() - 0.5) * 6.0;
                double ang = -DX_PI / 2.0 + (SunaRand01() - 0.5) * 1.2;   // 上向きにふわっと
                double speed = 1.5 + SunaRand01() * 1.5;
                int linger = 3 + GetRand(7);
                int color = (GetRand(1) == 0) ? SUNA_COL_ORANGE : SUNA_COL_YELLOW;
                SunaAddSand(pSet, x, y, ang, speed, 0.94, linger, 0.06, 3.0, img_enemyShotSmallBall[color]);
            }
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        SunaUpdateShot(pShot);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// ② 砂かけ（本体）：自機狙いの扇状に、砂粒・砂煙・きらめきを投げつける
//    pSet->x, y = 手の位置, pSet->muki = 扇の中心方向
// ------------------------------------------------------------
static void ShotSandThrow(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) SunaPlaySE(sound_enemyShot_medium);

    if (pSet->count < SUNA_THROW_FRAMES) {
        // 砂粒：中心ほど密になる三角分布の扇状。初速が速く、空気抵抗で失速する
        for (int i = 0; i < SUNA_GRAINS_PER_FRAME; i++) {
            double r1 = SunaRand01();
            double r2 = SunaRand01();
            double ang = pSet->muki + (r1 + r2 - 1.0) * SUNA_FAN_HALF;
            double speed = 3.0 + SunaRand01() * 4.0;
            double x = pSet->x + (SunaRand01() - 0.5) * 6.0;
            double y = pSet->y + (SunaRand01() - 0.5) * 6.0;
            SunaAddGrain(pSet, x, y, ang, speed);
        }

        // 砂煙：砂粒より遅く、長く漂う
        if (pSet->count < SUNA_SMOKE_FRAMES) {
            for (int i = 0; i < SUNA_SMOKE_PER_FRAME; i++) {
                double r1 = SunaRand01();
                double r2 = SunaRand01();
                double ang = pSet->muki + (r1 + r2 - 1.0) * SUNA_FAN_HALF;
                double speed = 2.5 + SunaRand01() * 2.0;
                SunaAddSmoke(pSet, pSet->x, pSet->y, ang, speed);
            }
        }

        // きらめき：減速せず直進する菱形弾（向きは進行方向）
        {
            double ang = pSet->muki + (SunaRand01() - 0.5) * 1.6;
            SunaAddShot(pSet, pSet->x, pSet->y, ang, 4.0, img_enemyShotDiamond[SUNA_COL_WHITE]);
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        SunaUpdateShot(pShot);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// ④ 握りこぶし：大玉が自機へ飛び、途中で砂をこぼし、炸裂して砂が広がる
//    pSet->x, y = 手の位置, pSet->muki = 飛ぶ方向
// ------------------------------------------------------------
static void ShotSandFist(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        SunaPlaySE(sound_enemyShot_medium);

        sEnemyShot* pFist = SunaAddShot(pSet, pSet->x, pSet->y, pSet->muki, SUNA_FIST_SPEED,
            img_enemyShotLargeBall[SUNA_COL_ORANGE]);
        pFist->param_i[0] = SUNA_PHASE_FIST;

        // 自機との距離の6割ほど進んだところで炸裂させる（自機に届く前に砂になる）
        double dist = sqrt((player.x - pSet->x) * (player.x - pSet->x) + (player.y - pSet->y) * (player.y - pSet->y));
        int burst = (int)(dist * 0.6 / SUNA_FIST_SPEED);
        if (burst < 25) burst = 25;
        if (burst > 70) burst = 70;
        pFist->param_i[1] = burst;
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == SUNA_PHASE_FIST) {
            SunaUpdateShot(pShot); // 等速直進

            // 指の間から砂がこぼれ落ちる
            if (pShot->count % 2 == 0) {
                for (int i = 0; i < 3; i++) {
                    double x = pShot->x + (SunaRand01() - 0.5) * 8.0;
                    double y = pShot->y + (SunaRand01() - 0.5) * 8.0;
                    double ang = SunaRand01() * 2.0 * DX_PI;
                    double speed = 0.3 + SunaRand01() * 0.7;
                    int color = (GetRand(1) == 0) ? SUNA_COL_ORANGE : SUNA_COL_YELLOW;
                    SunaAddSand(pSet, x, y, ang, speed, 0.95, 0, 0.04, 2.5, img_enemyShotSmallBall[color]);
                }
            }

            // 炸裂：親弾を消し、全方位に砂粒と砂煙を放つ
            if (pShot->count >= pShot->param_i[1]) {
                SunaPlaySE(sound_enemyShot_heavy);

                double base = SunaRand01() * 2.0 * DX_PI;
                for (int i = 0; i < SUNA_FIST_BURST; i++) {
                    double ang = base + 2.0 * DX_PI * i / SUNA_FIST_BURST + (SunaRand01() - 0.5) * 0.05;
                    double speed = 2.5 + SunaRand01() * 3.0;
                    SunaAddGrain(pSet, pShot->x, pShot->y, ang, speed);
                }
                for (int i = 0; i < SUNA_FIST_SMOKE; i++) {
                    double ang = base + 2.0 * DX_PI * i / SUNA_FIST_SMOKE + (SunaRand01() - 0.5) * 0.3;
                    double speed = 1.5 + SunaRand01() * 1.0;
                    SunaAddSmoke(pSet, pShot->x, pShot->y, ang, speed);
                }

                // 親弾をリストから外して削除
                sEnemyShot* pNext = pShot->next;
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                delete pShot;
                pShot = pNext;
                continue;
            }
        }
        else {
            SunaUpdateShot(pShot);
        }
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体のパターン
// ------------------------------------------------------------
void EnemyPat_SunakakeBaBa_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 100; // 200から変更しないこと
    }

    // ゆるやかに左右へ揺れる（周期480フレーム）
    enemy.x = 240.0 + 100.0 * sin((count - 1) * 2.0 * DX_PI / 480.0);
    enemy.y = 50.0 + 5.0 * sin((count - 1) * 0.04);

    int t = (count - 1) % SUNA_CYCLE;

    if (t == 0 || t == 170) {
        // 予告：手元に砂をすくい上げる
        SunaSpawnSet(enemy.x, enemy.y, 0.0, ShotSandGather);
    }
    else if (t == 30 || t == 80 || t == 130) {
        // 砂かけ：右手→左手→右手
        int side = (t == 80) ? -1 : 1;
        double hx = SunaHandX(side);
        double hy = SunaHandY();
        // 右手は少し左寄り、左手は少し右寄りに投げ、扇が交差するようにする
        double aim = atan2(player.y - hy, player.x - hx) + 0.10 * side;
        SunaSpawnSet(hx, hy, aim, ShotSandThrow);
    }
    else if (t >= 200 && t <= 256 && (t - 200) % 14 == 0) {
        // 握りこぶし：左右交互に5発
        int idx = (t - 200) / 14;
        int side = (idx % 2 == 0) ? 1 : -1;
        double hx = SunaHandX(side);
        double hy = SunaHandY();
        double aim = atan2(player.y - hy, player.x - hx) + (SunaRand01() - 0.5) * 0.3;
        SunaSpawnSet(hx, hy, aim, ShotSandFist);
    }
}