// 弾幕：大観覧車《ミラージュ・ホイール》
//
// 敵本体が画面中央の車軸になり、既存の敵弾だけで観覧車を組み立てて回す。
//   外輪    : 小玉(170発・色がチェイスするイルミネーション)
//   内輪    : 小玉(シアン・12個の弧に分かれた隙間つきリング)
//   スポーク: 小玉と中玉(12本×13発)
//   ゴンドラ: 大玉(本体)+鱗弾(屋根)+銃弾(吊り棒)×12基。回転しても常に直立
//
// 流れ(60fps想定)
//   組み立て(0〜140F) → 回転と乗客(〜740F) → 予告と逆回転(〜800F)
//   → 逆回転・加速(〜1280F) → ゴンドラが順に光って花火になり観覧車が解体される(〜1490F)
//   これを kCycleFrames ごとに繰り返す。
//
// 実装方針
//   ・ShotSetは1周期につき1個だけ作り、その中で全フェーズを管理する(aliveは大きな値にしておく)。
//   ・観覧車の回転角はShotSetのparam_d[]に持ち、外輪・スポーク・ゴンドラの位置は毎フレーム極座標から求める。
//     (誤差が蓄積せず、リプレイでも決定的)
//   ・乱数はGetRand()のみ使用する。
//   ・弾のcount、ShotSetのcount、画面外の弾の消去はメインルーチン側に任せる。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  定数
// ============================================================
static const double kPi = DX_PI;

// 観覧車の中心(車軸)。ゴンドラが最下点に来ても画面内に収まるよう、少し上に置く
static const double kHubX = 240.0;
static const double kHubY = 230.0;

static const double kRimRadius = 190.0;    // 外輪の半径
static const double kInnerRadius = 110.0;  // 内輪の半径
static const double kSpokeR0 = 26.0;       // スポークの最初の弾の半径(敵本体と重ならない位置)

// ゴンドラの外輪上の支点からの相対位置(常に直立なので回転しても変わらない)
static const double kGondolaBodyDy = 38.0;   // 本体(大玉)
static const double kGondolaRoofDy = 12.0;   // 屋根(鱗弾)
static const double kGondolaRoofDx = 6.0;
static const double kGondolaHangerDy = 5.0;  // 吊り棒(銃弾)

static const int kSpokeNum = 12;
static const int kSpokeBullets = 13;
static const int kRimNum = 170;
static const int kInnerSegNum = 12;
static const int kInnerSegBullets = 8;
static const int kGondolaNum = 12;

// タイムライン(ShotSetのcount基準)
static const int kSpokeStart = 20;       // スポークが車軸から伸び始める
static const int kInnerStart = 50;       // 内輪が描かれ始める
static const int kRimStart = 62;         // 外輪が描かれ始める
static const int kGondolaStart = 104;    // ゴンドラが1基ずつ点灯する
static const int kP2Start = 140;         // 回転開始(乗客と花びら)
static const int kWarnStart = 740;       // 逆回転の予告
static const int kP3Start = 800;         // 逆回転・加速
static const int kFinaleStart = 1280;    // フィナーレ(ゴンドラが順に光る)
static const int kBurstStart = 1340;     // ゴンドラが順に弾ける(8F間隔)
static const int DT = 24;
static const int kDisperseStart = 1350 + kGondolaNum * (DT - 8);  // 外輪・内輪・スポークが散り始める
static const int kBallWave1 = 1460 + kGondolaNum * (DT - 8);      // 車軸からの大玉ばらまき 1回目
static const int kBallWave2 = 1490 + kGondolaNum * (DT - 8);      // 同 2回目
static const int kCycleFrames = 1850+90;    // 1周期の長さ

// 使う色: 赤・橙・黄・緑・シアン・青・マゼンタ・白
static const int kPalette[8] = { 0, 8, 1, 2, 3, 4, 5, 6 };

// 弾の役割(param_i[0])
enum WheelRole {
    WR_RIM,     // 外輪
    WR_INNER,   // 内輪
    WR_SPOKE,   // スポーク
    WR_HANGER,  // ゴンドラの吊り棒
    WR_BODY,    // ゴンドラ本体
    WR_ROOF,    // ゴンドラの屋根
    WR_FLY,     // 直進する弾
    WR_DROP     // 重力で落ちる弾
};

// 弾のパラメータの使い方
//   param_i[0]: 役割  param_i[1]: 外輪ならindex、ゴンドラの部品ならゴンドラ番号
//   WR_RIM/INNER/SPOKE/HANGER/BODY/ROOF
//     param_d[0]: 観覧車の回転角に足す基準角
//     param_d[1]: スポークの半径
//     param_d[2], param_d[3]: ゴンドラの部品の支点からの相対位置(dx, dy)
//   WR_DROP
//     param_d[2], param_d[3]: 速度(vx, vy)
// ShotSetのパラメータの使い方
//   param_d[0]: 外輪・スポーク・ゴンドラの回転角  param_d[1]: 内輪の回転角
//   param_d[2]: 外輪の角速度  param_d[3]: 内輪の角速度

// ============================================================
//  ユーティリティ
// ============================================================
static double Deg(double degree)
{
    return degree * kPi / 180.0;
}

static void PlaySe(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 弾を1発追加する
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind, int role)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->param_i[0] = role;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// ゴンドラの部品を1つ追加する(位置は支点からの相対位置、向きは固定)
static sEnemyShot* AddGondolaPart(sEnemyShotSet* pSet, int role, int kind, double muki, int k, double dx, double dy)
{
    sEnemyShot* pShot = AddShot(pSet, kHubX, kHubY, muki, 0.0, kind, role);
    pShot->param_d[0] = -kPi / 2.0 + 2.0 * kPi * k / kGondolaNum;
    pShot->param_d[2] = dx;
    pShot->param_d[3] = dy;
    pShot->param_i[1] = k;
    return pShot;
}

// 観覧車に固定されている弾の位置を、現在の回転角から求める
static void PlaceAttached(const sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    const double wheel = pSet->param_d[0];
    const double inner = pSet->param_d[1];
    double a;

    switch (pShot->param_i[0]) {
    case WR_RIM:
        a = wheel + pShot->param_d[0];
        pShot->x = kHubX + kRimRadius * cos(a);
        pShot->y = kHubY + kRimRadius * sin(a);
        pShot->muki = a + kPi / 2.0;  // 接線方向
        break;
    case WR_INNER:
        a = inner + pShot->param_d[0];
        pShot->x = kHubX + kInnerRadius * cos(a);
        pShot->y = kHubY + kInnerRadius * sin(a);
        pShot->muki = a + kPi / 2.0;  // 接線方向
        break;
    case WR_SPOKE:
        a = wheel + pShot->param_d[0];
        pShot->x = kHubX + pShot->param_d[1] * cos(a);
        pShot->y = kHubY + pShot->param_d[1] * sin(a);
        pShot->muki = a;  // 放射方向
        break;
    case WR_HANGER:
    case WR_BODY:
    case WR_ROOF:
        // 支点は外輪上。部品は支点からの相対位置に固定なので、回転しても直立を保つ(mukiも固定)
        a = wheel + pShot->param_d[0];
        pShot->x = kHubX + kRimRadius * cos(a) + pShot->param_d[2];
        pShot->y = kHubY + kRimRadius * sin(a) + pShot->param_d[3];
        break;
    }
}

// 真上を0、時計回りに増える 0.0〜1.0 の値(散る順番の決定に使う)
static double ClockwiseRatio(double x, double y)
{
    double u = (atan2(y - kHubY, x - kHubX) + kPi / 2.0) / (2.0 * kPi);
    return u - floor(u);
}

// 観覧車から外れて直進する弾にする
static void ToFly(sEnemyShot* pShot, double muki, double speed)
{
    pShot->param_i[0] = WR_FLY;
    pShot->muki = muki;
    pShot->speed = speed;
}

// k番目のゴンドラ本体の現在位置
static void GondolaBodyPos(const sEnemyShotSet* pSet, int k, double* pX, double* pY)
{
    const double a = pSet->param_d[0] - kPi / 2.0 + 2.0 * kPi * k / kGondolaNum;
    *pX = kHubX + kRimRadius * cos(a);
    *pY = kHubY + kRimRadius * sin(a) + kGondolaBodyDy;
}

// ゴンドラが弾ける花火
static void SpawnBurst(sEnemyShotSet* pSet, int k, double bx, double by)
{
    const int c = kPalette[k % 8];
    const double base = Deg(GetRand(359));

    for (int i = 0; i < 24; i++) {
        AddShot(pSet, bx, by, base + 2.0 * kPi * i / 24.0, 1.8, img_enemyShotMediumBall[c], WR_FLY);
        AddShot(pSet, bx, by, base + 2.0 * kPi * (i + 0.5) / 24.0, 1.1, img_enemyShotSmallBall[6], WR_FLY);
    }
    for (int i = 0; i < 12; i++) {
        AddShot(pSet, bx, by, base + 2.0 * kPi * (i + 0.25) / 12.0, 2.6, img_enemyShotDiamond[c], WR_FLY);
    }
}

// 車軸(敵本体)からの大玉ばらまき。wave=0なら中玉の輪、wave=1なら菱形弾の輪を添える
static void SpawnBigBalls(sEnemyShotSet* pSet, int wave)
{
    const double base = Deg(GetRand(359));

    for (int i = 0; i < 8; i++) {
        const double muki = base + 2.0 * kPi * i / 8.0;
        AddShot(pSet, enemy.x, enemy.y, muki, 0.8, img_enemyShotLargeBall[kPalette[(i + wave * 4) % 8]], WR_FLY);
    }
    for (int i = 0; i < 24; i++) {
        const double muki = base + 2.0 * kPi * (i + 0.5) / 24.0;
        if (wave == 0) {
            AddShot(pSet, enemy.x, enemy.y, muki, 1.4, img_enemyShotMediumBall[kPalette[i % 8]], WR_FLY);
        }
        else {
            AddShot(pSet, enemy.x, enemy.y, muki, 1.7, img_enemyShotDiamond[kPalette[i % 8]], WR_FLY);
        }
    }
}

// ============================================================
//  弾幕：大観覧車
// ============================================================
static void WheelPattern(sEnemyShotSet* pSet)
{
    const int f = pSet->count;
    sEnemyShot* pShot;

    // フェーズをまたいで弾がゼロになっても消されないよう、全弾を出し終えるまでは大きな値にしておく
    if (f == 0) pSet->alive = 99999;
    if (f > kBallWave2) pSet->alive = 0;

    // ---- 回転(目標角速度に向かってなめらかに変化) ----
    {
        double wTarget = 0.0;
        double wInnerTarget = 0.0;
        if (f >= kP2Start && f < kWarnStart) {
            wTarget = Deg(0.30);
            wInnerTarget = Deg(0.30);
        }
        else if (f >= kP3Start && f < kFinaleStart) {
            wTarget = -Deg(0.45);       // 外輪は逆回転・1.5倍速
            wInnerTarget = Deg(0.40);   // 内輪は外輪と逆向き
        }
        pSet->param_d[2] += (wTarget - pSet->param_d[2]) * 0.06;
        pSet->param_d[3] += (wInnerTarget - pSet->param_d[3]) * 0.06;
        pSet->param_d[0] += pSet->param_d[2];
        pSet->param_d[1] += pSet->param_d[3];
    }

    // ---- 効果音 ----
    if (f == 0 || f == kWarnStart || f == kFinaleStart) PlaySe(sound_enemyCharge);
    if (f == kP3Start) PlaySe(sound_enemyShot_heavy);
    if (f == kDisperseStart) PlaySe(sound_enemyShot_extreme);

    // ---- 組み立て：スポークが車軸から外へ伸びる ----
    for (int j = 0; j < kSpokeBullets; j++) {
        if (f != kSpokeStart + j * 4) continue;
        const double r = kSpokeR0 + j * (kRimRadius - kSpokeR0) / (kSpokeBullets - 1);
        const int kind = (j % 2 == 0) ? img_enemyShotMediumBall[1] : img_enemyShotSmallBall[6];
        for (int s = 0; s < kSpokeNum; s++) {
            pShot = AddShot(pSet, kHubX, kHubY, 0.0, 0.0, kind, WR_SPOKE);
            pShot->param_d[0] = -kPi / 2.0 + 2.0 * kPi * s / kSpokeNum;
            pShot->param_d[1] = r;
            pShot->param_i[1] = s;
            PlaceAttached(pSet, pShot);
        }
        if (j % 4 == 0) PlaySe(sound_enemyShot_light);
    }

    // ---- 組み立て：内輪(12個の弧。弧どうしの間に隙間を残す) ----
    for (int i = 0; i < kInnerSegNum * kInnerSegBullets; i++) {
        if (f != kInnerStart + i / 2) continue;
        const int seg = i / kInnerSegBullets;
        const int idx = i % kInnerSegBullets;
        pShot = AddShot(pSet, kHubX, kHubY, 0.0, 0.0, img_enemyShotSmallBall[3], WR_INNER);
        pShot->param_d[0] = -kPi / 2.0 + 2.0 * kPi * seg / kInnerSegNum
            + Deg(-8.0 + 16.0 * idx / (kInnerSegBullets - 1));
        pShot->param_i[1] = i;
        PlaceAttached(pSet, pShot);
    }

    // ---- 組み立て：外輪が時計回りに描かれる ----
    for (int i = 0; i < kRimNum; i++) {
        if (f != kRimStart + i * 2 / 5) continue;
        pShot = AddShot(pSet, kHubX, kHubY, 0.0, 0.0, img_enemyShotSmallBall[6], WR_RIM);
        pShot->param_d[0] = -kPi / 2.0 + 2.0 * kPi * i / kRimNum;
        pShot->param_i[1] = i;
        PlaceAttached(pSet, pShot);
    }

    // ---- 組み立て：ゴンドラが1基ずつ点灯する ----
    for (int k = 0; k < kGondolaNum; k++) {
        if (f != kGondolaStart + 3 * k) continue;
        const int c = kPalette[k % 8];

        // 本体 → 屋根(左右) → 吊り棒 の順に追加(後に追加したものが手前に描かれる)
        pShot = AddGondolaPart(pSet, WR_BODY, img_enemyShotLargeBall[c], kPi / 2.0, k, 0.0, kGondolaBodyDy);
        PlaceAttached(pSet, pShot);
        for (int side = 0; side < 2; side++) {
            const double sgn = (side == 0) ? -1.0 : 1.0;
            // 左の屋根は右上がり(-25度)、右の屋根は右下がり(+25度)で山形にする
            pShot = AddGondolaPart(pSet, WR_ROOF, img_enemyShotScale[c], Deg(25.0) * sgn, k,
                kGondolaRoofDx * sgn, kGondolaRoofDy);
            PlaceAttached(pSet, pShot);
        }
        pShot = AddGondolaPart(pSet, WR_HANGER, img_enemyShotBullet[6], kPi / 2.0, k, 0.0, kGondolaHangerDy);
        PlaceAttached(pSet, pShot);
        PlaySe(sound_enemyShot_light);
    }

    // ---- 回転中：スポークから放射される花びら(中玉) ----
    if (f >= kP2Start && f < kFinaleStart && f % 12 == 6) {
        const double speed = (f < kP3Start) ? 1.1 : 1.3;
        for (int s = 0; s < kSpokeNum; s++) {
            const double a = pSet->param_d[0] - kPi / 2.0 + 2.0 * kPi * s / kSpokeNum;
            const int c = kPalette[(s + f / 12) % 8];
            AddShot(pSet, kHubX + kSpokeR0 * cos(a), kHubY + kSpokeR0 * sin(a), a, speed,
                img_enemyShotMediumBall[c], WR_FLY);
        }
    }

    // ---- 回転中：上半分のゴンドラが乗客を落とす ----
    {
        const bool dropP2 = (f >= kP2Start + 12 && f < kWarnStart && f % 24 == 0);
        const bool dropP3 = (f >= kP3Start + 10 && f < kFinaleStart && f % 20 == 0);
        if (dropP2 || dropP3) {
            bool any = false;
            for (int k = 0; k < kGondolaNum; k++) {
                const double a = pSet->param_d[0] - kPi / 2.0 + 2.0 * kPi * k / kGondolaNum;
                if (sin(a) > -0.15) continue;  // 下半分のゴンドラは何もしない(安全な足場)

                double bx, by;
                GondolaBodyPos(pSet, k, &bx, &by);
                const int c = kPalette[(k + f / 20) % 8];

                // 真下に落ちる乗客：中玉1発と、左右に少しだけ膨らむ小玉2発
                pShot = AddShot(pSet, bx, by + 22.0, kPi / 2.0, 0.3, img_enemyShotMediumBall[c], WR_DROP);
                pShot->param_d[2] = 0.0;
                pShot->param_d[3] = 0.3;
                for (int side = 0; side < 2; side++) {
                    const double sgn = (side == 0) ? -1.0 : 1.0;
                    pShot = AddShot(pSet, bx + 9.0 * sgn, by + 18.0, kPi / 2.0, 0.2,
                        img_enemyShotSmallBall[kPalette[(c + 4) % 8]], WR_DROP);
                    pShot->param_d[2] = 0.25 * sgn;
                    pShot->param_d[3] = 0.2;
                }

                // 逆回転中は自機狙いの菱形弾も加える(少しだけずらす)
                if (dropP3) {
                    const double aim = atan2(player.y - by, player.x - bx) + Deg(GetRand(16) - 8);
                    AddShot(pSet, bx, by, aim, 2.3, img_enemyShotDiamond[c], WR_FLY);
                }
                any = true;
            }
            if (any) PlaySe(sound_enemyShot_light);
        }
    }

    // ---- フィナーレ：ゴンドラが順に弾ける ----
    for (int k = 0; k < kGondolaNum; k++) {
        if (f != kBurstStart + 8*2 * k) continue;
        double bx, by;
        GondolaBodyPos(pSet, k, &bx, &by);
        SpawnBurst(pSet, k, bx, by);
        PlaySe(sound_enemyShot_heavy);
    }

    // ---- フィナーレ：車軸からの大玉ばらまき ----
    if (f == kBallWave1) {
        SpawnBigBalls(pSet, 0);
        PlaySe(sound_enemyShot_extreme);
    }
    if (f == kBallWave2) {
        SpawnBigBalls(pSet, 1);
        PlaySe(sound_enemyShot_heavy);
    }

    // ---- 全弾の移動 ----
    pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int role = pShot->param_i[0];

        switch (role) {
        case WR_RIM:
            PlaceAttached(pSet, pShot);
            // イルミネーション：色が外輪を流れる。フィナーレでは白一色
            if (f >= kFinaleStart) {
                pShot->kind = img_enemyShotSmallBall[6];
            }
            else if (f >= kP2Start) {
                pShot->kind = img_enemyShotSmallBall[kPalette[(pShot->param_i[1] / 5 + f / 6) % 8]];
            }
            // 解体：時計回りに外へ散る
            if (f >= kDisperseStart && f >= kDisperseStart + (int)(ClockwiseRatio(pShot->x, pShot->y) * 90.0)) {
                ToFly(pShot, atan2(pShot->y - kHubY, pShot->x - kHubX), 1.3 + GetRand(80) / 100.0);
            }
            break;

        case WR_INNER:
            PlaceAttached(pSet, pShot);
            if (f >= kDisperseStart && f >= kDisperseStart + (int)(ClockwiseRatio(pShot->x, pShot->y) * 90.0)) {
                ToFly(pShot, atan2(pShot->y - kHubY, pShot->x - kHubX), 1.2 + GetRand(60) / 100.0);
            }
            break;

        case WR_SPOKE:
            PlaceAttached(pSet, pShot);
            if (f >= kDisperseStart) {
                const double delay = ClockwiseRatio(pShot->x, pShot->y) * 90.0 + pShot->param_d[1] / kRimRadius * 10.0;
                if (f >= kDisperseStart + (int)delay) {
                    // 外側の弾ほど速く飛ぶので、スポークが放射状の光線に伸びる
                    ToFly(pShot, atan2(pShot->y - kHubY, pShot->x - kHubX),
                        1.0 + pShot->param_d[1] / kRimRadius * 1.3);
                }
            }
            break;

        case WR_HANGER:
        case WR_BODY:
        case WR_ROOF: {
            const int k = pShot->param_i[1];
            PlaceAttached(pSet, pShot);
            // 順番に光る(本体が白くなる)
            if (role == WR_BODY && f >= kFinaleStart + 5 * k) {
                pShot->kind = img_enemyShotLargeBall[6];
            }
            // 弾ける：部品が外へ飛び散る
            if (f >= kBurstStart + DT * k) {
                const double rad = atan2(pShot->y - kHubY, pShot->x - kHubX);
                if (role == WR_BODY) {
                    ToFly(pShot, rad, 1.5);
                }
                else if (role == WR_ROOF) {
                    ToFly(pShot, rad + ((pShot->param_d[2] < 0.0) ? -0.6 : 0.6), 2.0);
                }
                else {
                    ToFly(pShot, rad, 1.2);
                }
            }
            break;
        }

        case WR_FLY:
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            break;

        case WR_DROP:
            // 重力で加速しながら落ちる(終端速度あり)
            pShot->param_d[3] += 0.035;
            if (pShot->param_d[3] > 3.4) pShot->param_d[3] = 3.4;
            pShot->x += pShot->param_d[2];
            pShot->y += pShot->param_d[3];
            pShot->speed = sqrt(pShot->param_d[2] * pShot->param_d[2] + pShot->param_d[3] * pShot->param_d[3]);
            pShot->muki = atan2(pShot->param_d[3], pShot->param_d[2]);
            break;
        }

        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_FerrisWheel_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 100; // 200から変更しないこと
    }

    // 観覧車の車軸(画面中央)へ移動する
    enemy.x += (kHubX - enemy.x) * 0.07;
    enemy.y += (kHubY - enemy.y) * 0.07;

    // 周期の頭で観覧車のShotSetを1個だけ作る
    if ((count - 1) % kCycleFrames == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = WheelPattern;
        pEnemyShotSet->x = kHubX;
        pEnemyShotSet->y = kHubY;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}