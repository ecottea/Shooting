#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  螺旋丸 -Rasengan-
//   フェーズ0: 溜め   … 敵の前方に回転する球体を生成（球体そのものが弾で構成される）
//   フェーズ1: 射出   … 自機方向へ加速しながら押し出し、後ろに螺旋の軌跡を撒く
//   フェーズ2: 炸裂   … 球体を構成していた弾が接線方向に解放され、螺旋アーム＋衝撃波が広がる
//  全体を 1 つの sEnemyShotSet で管理する。
// ============================================================

// ---------- 調整用定数 ----------
static const double kRasenTwoPi = DX_PI * 2.0;
static const int    kRasenCycleFrames = 300+60;   // 発動間隔
static const int    kRasenChargeFrames = 90;    // 溜めの長さ
static const int    kRasenFlyMaxFrames = 120*999;   // 射出の最大長さ（超えたら炸裂）
static const int    kRasenBurstFrames = 60;    // 螺旋アームを撃ち続ける長さ
static const int    kRasenRing2Delay = 20;    // 2つ目の衝撃波が出るまでの遅れ
static const double kRasenBallRadius = 46.0;  // 球体の半径
static const double kRasenBallOffsetY = 56.0;  // 敵から球体までの距離
static const double kRasenBurstDistance = 100.0-90; // 自機にこの距離まで近づいたら炸裂

static const int    kRasenRingBullets = 56;    // 渦リング1本あたりの弾数（×3本）
static const int    kRasenOuterCount = 60;    // 外殻の粒の数
static const int    kRasenInnerCount = 28;    // 内殻の粒の数
static const int    kRasenMidRingCount = 8;     // 芯の周りを回る中玉の数
static const int    kRasenShockCount = 72;    // 衝撃波リングの弾数
static const int    kRasenArmCount = 6;     // 螺旋アームの本数

// 弾の色 (img_enemyShotXxx[色])
static const int kRasenColorCyan = 3;
static const int kRasenColorBlue = 4;
static const int kRasenColorWhite = 6;

// 渦リング3本の設定（回転倍率・首振り位相・首振り速度倍率・向き）
static const double kRasenRingSpinMul[3] = { 1.0, -1.25, 0.8 };
static const double kRasenRingPhi0[3] = { 0.6, 1.4, 2.2 };
static const double kRasenRingPrecMul[3] = { 1.0, 0.7, 1.3 };
static const double kRasenRingAlpha0[3] = { 0.0, DX_PI / 3.0, DX_PI * 2.0 / 3.0 };

// ---------- sEnemyShot::param_i の使い方 ----------
//  [0] 種類 (kRasenType*)  [1] 解放済みフラグ (0:球体に付属 / 1:自由飛行)  [2] リング番号
// ---------- sEnemyShot::param_d の使い方 ----------
//  [0..2] 付属中: リングの初期角 or 球面上の単位ベクトル
//  [10] 旋回量(rad/f)  [11] 加速度  [12] 最高速度   （自由飛行中）
enum {
    kRasenTypeCore = 0,   // 芯（大玉）
    kRasenTypeRing,       // 渦リング（中楕円弾）
    kRasenTypeOuter,      // 外殻の粒（小玉）
    kRasenTypeInner,      // 内殻の粒（小玉）
    kRasenTypeMidRing,    // 芯の周りの中玉
    kRasenTypeFree        // 生成時から自由飛行する弾
};

// ---------- sEnemyShotSet の param の使い方 ----------
enum {
    kRasenSetPhase = 0,       // param_i: 0溜め 1射出 2炸裂
    kRasenSetLaunchFrame,     // param_i: 射出を開始したフレーム
    kRasenSetBurstFrame       // param_i: 炸裂したフレーム
};
enum {
    kRasenSetSpin = 0,        // param_d: 球体の回転角（累積）
    kRasenSetRadius,          // param_d: 現在の球体の半径
    kRasenSetBallMuki,        // param_d: 球体の進行方向
    kRasenSetBallVx,          // param_d: 球体の速度x
    kRasenSetBallVy,          // param_d: 球体の速度y
    kRasenSetArmBase          // param_d: 炸裂時の基準角
};

// ============================================================
//  ユーティリティ
// ============================================================
static void RasenPlaySe(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 弾を1つ生成してリストの末尾に追加する
static sEnemyShot* RasenAddShot(sEnemyShotSet* pSet, int kind, double x, double y, double muki, double speed)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// 生成時から自由飛行する弾を追加する（毎フレーム: muki += curve, speed += acc（maxSpeedで頭打ち））
static void RasenAddFreeShot(sEnemyShotSet* pSet, int kind, double x, double y, double muki,
    double speed, double curve, double acc, double maxSpeed)
{
    sEnemyShot* pShot = RasenAddShot(pSet, kind, x, y, muki, speed);
    pShot->param_i[0] = kRasenTypeFree;
    pShot->param_i[1] = 1;
    pShot->param_d[10] = curve;
    pShot->param_d[11] = acc;
    pShot->param_d[12] = maxSpeed;
}

// 奥行きに応じた色（手前:白 / 中間:シアン / 奥:青）で立体感を出す
static int RasenDepthColor(double depth, double threshold)
{
    if (depth > threshold)  return kRasenColorWhite;
    if (depth > -threshold) return kRasenColorCyan;
    return kRasenColorBlue;
}

// 球体に付属している弾の、球体中心からの相対位置と奥行き(-1〜1, 正が手前)を求める
static void RasenEvalOffset(const sEnemyShot* pShot, double spin, double radius,
    double& ox, double& oy, double& depth)
{
    ox = 0.0;
    oy = 0.0;
    depth = 0.0;

    switch (pShot->param_i[0]) {
    case kRasenTypeRing: {
        // 3D空間で首を振りながら回る円を、画面に正射影した楕円
        int k = pShot->param_i[2];
        double theta = pShot->param_d[0] + spin * kRasenRingSpinMul[k];
        double phi = kRasenRingPhi0[k] + spin * 0.30 * kRasenRingPrecMul[k];
        double alpha = kRasenRingAlpha0[k] + spin * 0.12;
        double u = radius * cos(theta);
        double v = radius * sin(theta) * sin(phi);
        double ca = cos(alpha), sa = sin(alpha);
        ox = u * ca - v * sa;
        oy = u * sa + v * ca;
        depth = sin(theta) * cos(phi);
        break;
    }
    case kRasenTypeOuter:
    case kRasenTypeInner: {
        // 球面上の点を、画面内の軸まわりに回転（ロドリゲスの回転公式）して射影
        bool outer = (pShot->param_i[0] == kRasenTypeOuter);
        double axisAngle = outer ? -0.5 : 0.7;
        double gamma = outer ? spin * 0.9 : -spin * 1.4;
        double rad = outer ? radius : radius * 0.62;
        double vx = pShot->param_d[0], vy = pShot->param_d[1], vz = pShot->param_d[2];
        double ax = cos(axisAngle), ay = sin(axisAngle);
        double cg = cos(gamma), sg = sin(gamma);
        double dotAV = ax * vx + ay * vy;
        double crossX = ay * vz;
        double crossY = -ax * vz;
        double crossZ = ax * vy - ay * vx;
        double rx = vx * cg + crossX * sg + ax * dotAV * (1.0 - cg);
        double ry = vy * cg + crossY * sg + ay * dotAV * (1.0 - cg);
        double rz = vz * cg + crossZ * sg;
        ox = rad * rx;
        oy = rad * ry;
        depth = rz;
        break;
    }
    case kRasenTypeMidRing: {
        double theta = pShot->param_d[0] + spin * 1.8;
        ox = radius * 0.45 * cos(theta);
        oy = radius * 0.45 * sin(theta);
        break;
    }
    default: // 芯
        break;
    }
}

// ============================================================
//  球体の生成
// ============================================================
static void RasenCreateBall(sEnemyShotSet* pSet)
{
    const double bx = pSet->x;
    const double by = pSet->y;
    const double goldenAngle = DX_PI * (3.0 - sqrt(5.0));
    sEnemyShot* pShot;

    // 芯（当たり判定の核になる白い大玉）
    pShot = RasenAddShot(pSet, img_enemyShotLargeBall[kRasenColorWhite], bx, by, DX_PI / 2.0, 0.0);
    pShot->param_i[0] = kRasenTypeCore;

    // 芯の周りを高速で回る中玉
    for (int i = 0; i < kRasenMidRingCount; i++) {
        pShot = RasenAddShot(pSet, img_enemyShotMediumBall[kRasenColorCyan], bx, by, 0.0, 0.0);
        pShot->param_i[0] = kRasenTypeMidRing;
        pShot->param_d[0] = kRasenTwoPi * i / kRasenMidRingCount;
    }

    // 内殻（小玉をフィボナッチ球面に配置）
    for (int i = 0; i < kRasenInnerCount; i++) {
        double z = 1.0 - 2.0 * (i + 0.5) / kRasenInnerCount;
        double r = sqrt(1.0 - z * z);
        double ph = goldenAngle * i;
        pShot = RasenAddShot(pSet, img_enemyShotSmallBall[kRasenColorCyan], bx, by, 0.0, 0.0);
        pShot->param_i[0] = kRasenTypeInner;
        pShot->param_d[0] = r * cos(ph);
        pShot->param_d[1] = r * sin(ph);
        pShot->param_d[2] = z;
    }

    // 外殻（小玉をフィボナッチ球面に配置）
    for (int i = 0; i < kRasenOuterCount; i++) {
        double z = 1.0 - 2.0 * (i + 0.5) / kRasenOuterCount;
        double r = sqrt(1.0 - z * z);
        double ph = goldenAngle * i;
        pShot = RasenAddShot(pSet, img_enemyShotSmallBall[kRasenColorWhite], bx, by, 0.0, 0.0);
        pShot->param_i[0] = kRasenTypeOuter;
        pShot->param_d[0] = r * cos(ph);
        pShot->param_d[1] = r * sin(ph);
        pShot->param_d[2] = z;
    }

    // 渦リング（中楕円弾）3本
    for (int k = 0; k < 3; k++) {
        for (int j = 0; j < kRasenRingBullets; j++) {
            pShot = RasenAddShot(pSet, img_enemyShotMediumOval[kRasenColorCyan], bx, by, 0.0, 0.0);
            pShot->param_i[0] = kRasenTypeRing;
            pShot->param_i[2] = k;
            pShot->param_d[0] = kRasenTwoPi * j / kRasenRingBullets + k * 0.37;
        }
    }
}

// ============================================================
//  炸裂：付属していた弾を、回転の接線方向＋外向きの速度で解放する
// ============================================================
static void RasenReleaseShot(sEnemyShot* pShot, double ox, double oy, const sEnemyShotSet* pSet)
{
    const double ballMuki = pSet->param_d[kRasenSetBallMuki];
    const double ballVx = pSet->param_d[kRasenSetBallVx];
    const double ballVy = pSet->param_d[kRasenSetBallVy];
    const int type = pShot->param_i[0];

    pShot->param_i[1] = 1;

    // 芯はそのまま進行方向へゆっくり流れていく
    if (type == kRasenTypeCore) {
        pShot->muki = ballMuki;
        pShot->speed = 1.6*0.9;
        pShot->param_d[10] = 0.0;
        pShot->param_d[11] = 0.0;
        pShot->param_d[12] = 1.6;
        return;
    }

    // 接線方向(現在のmuki)と外向き方向
    double tx = cos(pShot->muki), ty = sin(pShot->muki);
    double len = sqrt(ox * ox + oy * oy);
    double rx, ry;
    if (len > 0.001) {
        rx = ox / len;
        ry = oy / len;
    }
    else {
        rx = cos(pShot->muki - DX_PI / 2.0);
        ry = sin(pShot->muki - DX_PI / 2.0);
    }

    double tangentSpeed, radialSpeed;
    switch (type) {
    case kRasenTypeRing:   tangentSpeed = 2.4; radialSpeed = 1.5; break;
    case kRasenTypeOuter:  tangentSpeed = 1.8; radialSpeed = 2.4; break;
    case kRasenTypeInner:  tangentSpeed = 1.2; radialSpeed = 3.0; break;
    default:               tangentSpeed = 1.0; radialSpeed = 3.2; break; // 中玉
    }

    // 球体の進行方向の勢いも少し引き継ぐ
    double vx = tx * tangentSpeed*0.9 + rx * radialSpeed*0.9 + ballVx * 0.35;
    double vy = ty * tangentSpeed*0.9 + ry * radialSpeed*0.9 + ballVy * 0.35;
    double speed = sqrt(vx * vx + vy * vy);

    pShot->muki = atan2(vy, vx);
    pShot->speed = speed;

    // 軌道の回転方向に曲がり続けることで、渦巻き状に広がる
    double crossRT = rx * ty - ry * tx;
    pShot->param_d[10] = (crossRT >= 0.0) ? 0.010 : -0.010;
    pShot->param_d[11] = 0.012;
    pShot->param_d[12] = speed + 1.0;
}

// ============================================================
//  球体に付属している弾の更新
// ============================================================
static void RasenUpdateAttachedShot(sEnemyShot* pShot, const sEnemyShotSet* pSet, bool releaseNow)
{
    const double spin = pSet->param_d[kRasenSetSpin];
    const double radius = pSet->param_d[kRasenSetRadius];

    double ox, oy, depth;
    RasenEvalOffset(pShot, spin, radius, ox, oy, depth);
    pShot->x = pSet->x + ox;
    pShot->y = pSet->y + oy;

    // 向き: 回転に沿った接線方向（球体自体の移動や膨張は含めない）
    double rm = (radius > 1.0) ? radius : 1.0;
    double ax, ay, bx, by, d0, d1;
    RasenEvalOffset(pShot, spin, rm, ax, ay, d0);
    RasenEvalOffset(pShot, spin + 0.06, rm, bx, by, d1);
    double dx = bx - ax, dy = by - ay;
    if (dx * dx + dy * dy > 1.0e-8) pShot->muki = atan2(dy, dx);
    else pShot->muki = pSet->param_d[kRasenSetBallMuki];

    // 奥行きに応じて色を変える
    switch (pShot->param_i[0]) {
    case kRasenTypeRing:
        pShot->kind = img_enemyShotMediumOval[RasenDepthColor(depth, 0.4)];
        break;
    case kRasenTypeOuter:
        pShot->kind = img_enemyShotSmallBall[RasenDepthColor(depth, 0.3)];
        break;
    case kRasenTypeInner:
        pShot->kind = img_enemyShotSmallBall[(depth > 0.0) ? kRasenColorCyan : kRasenColorBlue];
        break;
    default:
        break;
    }

    if (releaseNow) RasenReleaseShot(pShot, ox, oy, pSet);
}

// ============================================================
//  弾幕本体
// ============================================================
static void ShotRasengan(sEnemyShotSet* pSet)
{
    const int t = pSet->count;

    // ---------- 初期化（溜め開始） ----------
    if (t == 0) {
        pSet->param_i[kRasenSetPhase] = 0;
        pSet->param_i[kRasenSetLaunchFrame] = 0;
        pSet->param_i[kRasenSetBurstFrame] = 0;
        pSet->param_d[kRasenSetSpin] = 0.0;
        pSet->param_d[kRasenSetRadius] = 0.0;
        pSet->param_d[kRasenSetBallMuki] = DX_PI / 2.0;
        pSet->param_d[kRasenSetBallVx] = 0.0;
        pSet->param_d[kRasenSetBallVy] = 0.0;
        pSet->param_d[kRasenSetArmBase] = 0.0;
        pSet->x = enemy.x;
        pSet->y = enemy.y + kRasenBallOffsetY;

        RasenPlaySe(sound_enemyCharge); // 予告音
        RasenCreateBall(pSet);
    }

    int phase = pSet->param_i[kRasenSetPhase];
    bool burstNow = false;
    bool emitTrail = false;
    double omega = 0.0;

    // ---------- 溜め → 射出への切り替え ----------
    if (phase == 0 && t >= kRasenChargeFrames) {
        double dx = player.x - pSet->x;
        double dy = player.y - pSet->y;
        //if (dy < 40.0) dy = 40.0; // 自機が上にいても必ず下向きに撃つ
        pSet->param_d[kRasenSetBallMuki] = atan2(dy, dx);
        pSet->param_i[kRasenSetLaunchFrame] = t;
        pSet->param_i[kRasenSetPhase] = phase = 1;
        RasenPlaySe(sound_enemyShot_medium);
    }

    if (phase == 0) {
        // ----- 溜め: 敵の前で球体が育ち、回転が加速する -----
        double u = (double)t / (double)kRasenChargeFrames;
        if (u > 1.0) u = 1.0;
        pSet->param_d[kRasenSetRadius] = kRasenBallRadius * u * u * (3.0 - 2.0 * u);
        omega = 0.05 + 0.15 * u * u;
        pSet->x = enemy.x;
        pSet->y = enemy.y + kRasenBallOffsetY;
        pSet->param_d[kRasenSetBallVx] = 0.0;
        pSet->param_d[kRasenSetBallVy] = 0.0;
    }
    else if (phase == 1) {
        // ----- 射出: 自機方向へ加速しながら押し出す -----
        int ft = t - pSet->param_i[kRasenSetLaunchFrame];
        double sp = 1.0 + 2.2 * ((ft < 80) ? ft / 80.0 : 1.0);
        double mk = pSet->param_d[kRasenSetBallMuki];
        double vx = sp * cos(mk);
        double vy = sp * sin(mk);
        pSet->param_d[kRasenSetBallVx] = vx*0.9;
        pSet->param_d[kRasenSetBallVy] = vy*0.9;
        pSet->x += vx;
        pSet->y += vy;
        pSet->param_d[kRasenSetRadius] = kRasenBallRadius * (1.0 + 0.04 * sin(ft * 0.6));
        omega = 0.20 + 0.0006 * ft;

        // 炸裂条件: 自機に近づいた / 時間切れ / 画面端に近づいた
        double ddx = player.x - pSet->x;
        double ddy = player.y - pSet->y;
        bool nearPlayer = (ddx * ddx + ddy * ddy) < (kRasenBurstDistance * kRasenBurstDistance);
        bool timeOver = (ft >= kRasenFlyMaxFrames);
        bool outArea = (pSet->x < 60.0-40 || pSet->x > 420.0+40 || pSet->y > 420.0+40||pSet->y<20);
        if (nearPlayer || timeOver || outArea) {
            burstNow = true;
            pSet->param_i[kRasenSetPhase] = 2;
            pSet->param_i[kRasenSetBurstFrame] = t;
            pSet->param_d[kRasenSetArmBase] = GetRand(359) * DX_PI / 180.0;
        }
        else if (ft % 3 == 0) {
            emitTrail = true;
        }
    }
    pSet->param_d[kRasenSetSpin] += omega;

    // ---------- 全弾の更新 ----------
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[1] == 0) {
            // 球体に付属中（炸裂フレームなら解放する）
            RasenUpdateAttachedShot(pShot, pSet, burstNow);
        }
        else {
            // 自由飛行中
            pShot->muki += pShot->param_d[10];
            pShot->speed += pShot->param_d[11];
            if (pShot->speed > pShot->param_d[12]) pShot->speed = pShot->param_d[12];
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }

    // ---------- 射出中: 後ろに残す螺旋の軌跡（鱗弾） ----------
    if (emitTrail) {
        static const int trailColor[3] = { kRasenColorCyan, kRasenColorBlue, kRasenColorWhite };
        const double radius = pSet->param_d[kRasenSetRadius];
        for (int k = 0; k < 3; k++) {
            double psi = pSet->param_d[kRasenSetSpin] + kRasenTwoPi * k / 3.0;
            double px = pSet->x + radius * 0.95 * cos(psi);
            double py = pSet->y + radius * 0.95 * sin(psi);
            // ほぼ停滞して漂い、徐々に加速して流れていく
            RasenAddFreeShot(pSet, img_enemyShotScale[trailColor[k]], px, py, psi + DX_PI / 2.0,
                0.5, 0.0, 0.022, 3.2);
        }
    }

    // ---------- 炸裂: 衝撃波・螺旋アーム ----------
    if (pSet->param_i[kRasenSetPhase] == 2) {
        const int bt = t - pSet->param_i[kRasenSetBurstFrame];
        const double cx0 = pSet->x;
        const double cy0 = pSet->y;
        const double base = pSet->param_d[kRasenSetArmBase];

        if (bt == 0) {
            RasenPlaySe(sound_enemyShot_extreme);

            // 衝撃波リング①（白の銃弾、時計回りに渦を巻きながら広がる）
            for (int i = 0; i < kRasenShockCount; i++) {
                double a = base + kRasenTwoPi * i / kRasenShockCount;
                RasenAddFreeShot(pSet, img_enemyShotBullet[kRasenColorWhite],
                    cx0 + 10.0 * cos(a), cy0 + 10.0 * sin(a), a,
                    3.6, 0.007, 0.0, 3.6);
            }
            // 低速の大玉（白）
            for (int i = 0; i < 5; i++) {
                double a = base + kRasenTwoPi * i / 5.0 + DX_PI / 5.0;
                RasenAddFreeShot(pSet, img_enemyShotLargeBall[kRasenColorWhite],
                    cx0, cy0, a, 1.2, 0.0, 0.0, 1.2);
            }
        }

        if (bt == kRasenRing2Delay) {
            RasenPlaySe(sound_enemyShot_heavy);

            // 衝撃波リング②（シアンの銃弾、半ピッチずらして逆回りに渦を巻く）
            for (int i = 0; i < kRasenShockCount; i++) {
                double a = base + DX_PI / kRasenShockCount + kRasenTwoPi * i / kRasenShockCount;
                RasenAddFreeShot(pSet, img_enemyShotBullet[kRasenColorCyan],
                    cx0 + 10.0 * cos(a), cy0 + 10.0 * sin(a), a,
                    2.8, -0.007, 0.0, 2.8);
            }
        }

        if (bt < kRasenBurstFrames) {
            if (bt > 0 && bt % 10 == 0) RasenPlaySe(sound_enemyShot_light);

            if (bt % 2 == 0) {
                // 時計回りに回転する螺旋アーム（菱形弾）
                double ang0 = base + bt * 0.13;
                for (int a = 0; a < kRasenArmCount; a++) {
                    double ang = ang0 + kRasenTwoPi * a / kRasenArmCount;
                    int color = (a % 2 == 0) ? kRasenColorBlue : kRasenColorCyan;
                    RasenAddFreeShot(pSet, img_enemyShotDiamond[color],
                        cx0 + 8.0 * cos(ang), cy0 + 8.0 * sin(ang), ang,
                        3.0, 0.0, 0.0, 3.0);
                }
            }
            else {
                // 反時計回りに回転する螺旋アーム（鱗弾）。交差して格子状の隙間ができる
                double ang0 = base + DX_PI / kRasenArmCount - bt * 0.13;
                for (int a = 0; a < kRasenArmCount; a++) {
                    double ang = ang0 + kRasenTwoPi * a / kRasenArmCount;
                    int color = (a % 2 == 0) ? kRasenColorWhite : kRasenColorCyan;
                    RasenAddFreeShot(pSet, img_enemyShotScale[color],
                        cx0 + 8.0 * cos(ang), cy0 + 8.0 * sin(ang), ang,
                        2.4, 0.0, 0.0, 2.4);
                }
            }
        }
    }
}

// ============================================================
//  弾幕セットの生成
// ============================================================
static void RasenSpawn()
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = ShotRasengan;
    pEnemyShotSet->x = enemy.x;
    pEnemyShotSet->y = enemy.y + kRasenBallOffsetY;
    pEnemyShotSet->muki = DX_PI / 2.0;
    pEnemyShotSet->kind = 0;
    // 弾の生成が全て終わるまでは、弾が一時的にゼロになっても消されないようにする
    pEnemyShotSet->alive = kRasenChargeFrames + kRasenFlyMaxFrames + kRasenBurstFrames + 60;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_Rasengan_Claude()
{
    if (count == 1) {
        enemy.maxHp = enemy.hp = 150; // 200から変更しないこと
    }

    // ゆっくり左右に揺れる（溜め中の球体は敵に追従する）
    enemy.x = 240.0 + 90.0 * sin(count * 0.012);
    enemy.y = 40.0 + 8.0 * sin(count * 0.03);

    if (count % kRasenCycleFrames == 1) {
        RasenSpawn();
    }
}