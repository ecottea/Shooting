// enemyPat_xmasTree.cpp
// 弾幕「きよしこの夜、樹は灯る」
//
// 専用素材を使わず、既存の敵弾の組み合わせだけでクリスマスツリーを表現する。
//   葉           : 鱗弾(緑) を三角形に敷き詰める（3段）
//   幹           : 中楕円弾(橙) を縦向きに2列
//   鉢           : 菱形弾(赤) を台形に並べる
//   ガーランド   : 小玉(黄) を各段にたるませて並べる
//   オーナメント : 中玉(赤/青/マゼンタ/シアン) ×12
//   星           : 中玉(黄)＋菱形(黄)＋小玉(黄/白) で5角星
//   雪           : 小玉(白)・中玉(白) が揺れながら降り続ける
//
// 進行（ShotTree の count を基準とした1周期、kCycle フレームで繰り返す）
//    0 -  : 予告音
//   20 - 134 : 樹の構築（鉢→幹→下段→中段→上段→ガーランド→オーナメント→星の順に出現）
//  170 - 500 : 点灯。オーナメントが上から順に光って自機狙い弾を撃つ／星から放射レーザー
//              ガーランドが1個ずつ剥がれて落ちる
//  500 - 760 : 星の祝福。星から8腕スパイラル（途中で回転方向が反転）
//  730 - 760 : 予告音＋樹が震える
//  760 -     : 崩落。下から上へ順に樹が崩れ、葉は扇状に広がりながら降り注ぐ
//  830       : 星が破裂（全方位に3重のリング＋星の破片が放射状に飛ぶ）
//
// 雪は ShotSnow 側の弾幕セットが常駐して降らせ続ける。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  定数
// ============================================================
static const double kTreeX = 240.0;   // ツリー中心のx座標
static const double kStarY = 72.0;    // 星の中心のy座標
static const int    kCycle = 1000;    // 1周期のフレーム数

static const int kBuildStart = 20;   // 構築開始
static const int kBuildInterval = 2;    // 何フレームごとに1段階ずつ構築するか
static const int kLightStart = 170;  // 点灯開始
static const int kLightEnd = 500;  // 点灯終了
static const int kSpiralStart = 500;  // 星のスパイラル開始
static const int kSpiralEnd = 760;  // 星のスパイラル終了
static const int kShakeStart = 730;  // 震え開始（予告）
static const int kCollapse = 760;  // 崩落開始
static const int kStarBurst = 830;  // 星の破裂
static const int kSetEnd = 900;  // これ以降は弾が全て消えたらセットを破棄してよい

static const double kRowStep = 6.0;   // 葉の行間
static const double kColStep = 8.0;   // 葉の列間

static const int kOrnCount = 12;      // オーナメントの数

// 弾の色（img_enemyShotXxx[] の添字）
enum {
    kColRed = 0, kColYellow, kColGreen, kColCyan, kColBlue,
    kColMagenta, kColWhite, kColBlack, kColOrange
};

// 弾の種別（param_i[0]）
enum {
    kTypeStraight = 0, // 等速直進する汎用弾
    kTypeLeaf,         // 葉
    kTypeTrunk,        // 幹
    kTypePot,          // 鉢
    kTypeGarland,      // ガーランド
    kTypeOrnament,     // オーナメント
    kTypeStar,         // 星の構成弾
    kTypeStarCore      // 星の中心
};

// ツリー構成弾の param の使い方
//   param_i[0] : 種別
//   param_i[1] : 1=樹に付着中 / 0=離脱して自由落下中
//   param_i[2] : 離脱するフレーム
//   param_i[3] : 元の弾画像（オーナメント・星の中心。点滅から戻すため）
//   param_i[4] : オーナメント番号
//   param_i[5] : オーナメントの最後に光ったフレーム
//   param_i[6] : オーナメントの色
//   param_d[0] : 速度x
//   param_d[1] : 速度y
//   param_d[2] : 重力（yの加速度）
//   param_d[3] : yの最大速度
//   param_d[4] : 付着位置x
//   param_d[5] : 付着位置y
//   param_d[6] : 星の構成弾の放射角

// 針葉樹の3段（下段, 中段, 上段）
struct sXmasTier {
    double topY, bottomY, halfW;
};
static const sXmasTier kTier[3] = {
    { 176.0, 248.0, 76.0 }, // 下段
    { 130.0, 196.0, 56.0 }, // 中段
    {  90.0, 150.0, 36.0 }, // 上段
};

// 鉢（下の行から順に出す）
static const double kPotY[4] = { 303.0, 298.0, 293.0, 288.0 };
static const double kPotHalfW[4] = { 14.0,  17.0,  20.0,  24.0 };

// オーナメントの位置（上から順に光る）
struct sXmasOrn {
    double dx, y;
};
static const sXmasOrn kOrn[kOrnCount] = {
    // 上段
    { -20.0, 142.0 }, { 16.0, 138.0 }, { -2.0, 118.0 },
    // 中段
    { -30.0, 188.0 }, { 8.0, 176.0 }, { 36.0, 188.0 }, { -8.0, 154.0 },
    // 下段
    { -50.0, 238.0 }, { -8.0, 228.0 }, { 36.0, 240.0 }, { -24.0, 206.0 }, { 22.0, 210.0 },
};
static const int kOrnColor[4] = { kColRed, kColBlue, kColMagenta, kColCyan };

// 構築の総段階数: 鉢4 + 幹2 + 葉(13+12+11) + ガーランド3 + オーナメント12 + 星1
static const int kStageTotal = 4 + 2 + 13 + 12 + 11 + 3 + kOrnCount + 1;

// ============================================================
//  共通処理
// ============================================================

// 弾を1発生成して弾幕セットのリストの末尾に繋ぐ
static sEnemyShot* AddShot(sEnemyShotSet* pEnemyShotSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->margin = 80;

    pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
    pEnemyShotSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// 崩落時に樹から離れるフレーム（下の部品ほど早く、上へ向かって崩れていく）
static int CollapseTime(double y)
{
    return kCollapse + (int)((310.0 - y) / 6.0);
}

// ツリー構成弾を1発生成する（付着状態）
static sEnemyShot* AddPart(sEnemyShotSet* pEnemyShotSet, int type, int kind, double x, double y, double muki)
{
    sEnemyShot* pShot = AddShot(pEnemyShotSet, x, y, muki, 0.0, kind);
    pShot->param_i[0] = type;
    pShot->param_i[1] = 1;
    pShot->param_i[2] = CollapseTime(y);
    pShot->param_d[4] = x;
    pShot->param_d[5] = y;
    return pShot;
}

// 段の最終行番号（行は 0 〜 TierRowMax）
static int TierRowMax(int tier)
{
    return (int)((kTier[tier].bottomY - kTier[tier].topY) / kRowStep);
}

// ============================================================
//  樹の構築
// ============================================================

// 鉢の1行
static void BuildPotRow(sEnemyShotSet* pEnemyShotSet, int row)
{
    double y = kPotY[row];
    double hw = kPotHalfW[row];
    int cnt = (int)(2.0 * hw / 9.0) + 1;
    for (int i = 0; i < cnt; i++) {
        double x = kTreeX + (i - (cnt - 1) * 0.5) * 9.0;
        AddPart(pEnemyShotSet, kTypePot, img_enemyShotDiamond[kColRed], x, y, 0.0);
    }
}

// 幹の1行
static void BuildTrunkRow(sEnemyShotSet* pEnemyShotSet, int row)
{
    double y = (row == 0) ? 274.0 : 258.0;
    for (int i = 0; i < 2; i++) {
        double x = kTreeX + (i == 0 ? -7.0 : 7.0);
        AddPart(pEnemyShotSet, kTypeTrunk, img_enemyShotMediumOval[kColOrange], x, y, DX_PI / 2.0);
    }
}

// 葉の1行（三角形の1段の中の1行）
static void BuildLeafRow(sEnemyShotSet* pEnemyShotSet, int tier, int row)
{
    const sXmasTier& ti = kTier[tier];
    int n = TierRowMax(tier);
    double y = ti.topY + row * kRowStep;
    double hw = ti.halfW * (double)row / (double)n;
    int cnt = (int)(2.0 * hw / kColStep) + 1;
    for (int i = 0; i < cnt; i++) {
        double x = kTreeX + (i - (cnt - 1) * 0.5) * kColStep;
        // 葉の向き: 中心は真上、端ほど外向きに傾け、枝が広がる様子にする
        double f = (x - kTreeX) / ti.halfW;
        double muki = -DX_PI / 2.0 + f * 0.7;
        AddPart(pEnemyShotSet, kTypeLeaf, img_enemyShotScale[kColGreen], x, y, muki);
    }
}

// ガーランド（段ごとに1本。左右の端から中央へたるませる）
static void BuildGarland(sEnemyShotSet* pEnemyShotSet, int tier)
{
    const sXmasTier& ti = kTier[tier];
    double yEdge = ti.topY + 0.62 * (ti.bottomY - ti.topY);
    double hwEdge = ti.halfW * 0.62;
    int m = (int)(2.0 * hwEdge / 7.0);
    for (int i = 0; i <= m; i++) {
        double u = -1.0 + 2.0 * (double)i / (double)m;
        double x = kTreeX + u * hwEdge;
        double y = yEdge + 9.0 * (1.0 - u * u);
        sEnemyShot* pShot = AddPart(pEnemyShotSet, kTypeGarland, img_enemyShotSmallBall[kColYellow], x, y, DX_PI / 2.0);
        // 崩落より前に、ランダムなタイミングで1個ずつ剥がれ落ちる
        int release = kLightStart + GetRand(500);
        if (release < pShot->param_i[2]) pShot->param_i[2] = release;
    }
}

// オーナメント1個
static void BuildOrnament(sEnemyShotSet* pEnemyShotSet, int idx)
{
    int col = kOrnColor[idx % 4];
    sEnemyShot* pShot = AddPart(pEnemyShotSet, kTypeOrnament, img_enemyShotMediumBall[col],
        kTreeX + kOrn[idx].dx, kOrn[idx].y, -DX_PI / 2.0);
    pShot->param_i[3] = pShot->kind;
    pShot->param_i[4] = idx;
    pShot->param_i[5] = -1000;
    pShot->param_i[6] = col;
}

// 星（中心の中玉＋5本の腕＋腕の間の白い小玉）
static void BuildStar(sEnemyShotSet* pEnemyShotSet)
{
    StopAndPlaySoundMem(sound_enemyShot_medium);

    sEnemyShot* pCore = AddPart(pEnemyShotSet, kTypeStarCore, img_enemyShotMediumBall[kColYellow],
        kTreeX, kStarY, -DX_PI / 2.0);
    pCore->param_i[3] = pCore->kind;
    pCore->param_i[5] = -1000;

    for (int k = 0; k < 5; k++) {
        double ang = -DX_PI / 2.0 + k * (2.0 * DX_PI / 5.0);
        sEnemyShot* pShot;

        // 腕の根元: 菱形、先端: 小玉
        pShot = AddPart(pEnemyShotSet, kTypeStar, img_enemyShotDiamond[kColYellow],
            kTreeX + 11.0 * cos(ang), kStarY + 11.0 * sin(ang), ang);
        pShot->param_d[6] = ang;
        pShot = AddPart(pEnemyShotSet, kTypeStar, img_enemyShotSmallBall[kColYellow],
            kTreeX + 18.5 * cos(ang), kStarY + 18.5 * sin(ang), ang);
        pShot->param_d[6] = ang;

        // 腕と腕の間: 白い小玉
        double angV = ang + DX_PI / 5.0;
        pShot = AddPart(pEnemyShotSet, kTypeStar, img_enemyShotSmallBall[kColWhite],
            kTreeX + 11.0 * cos(angV), kStarY + 11.0 * sin(angV), angV);
        pShot->param_d[6] = angV;
    }
}

// 構築の段階 stage を1つ進める
static void BuildStage(sEnemyShotSet* pEnemyShotSet, int stage)
{
    int s = stage;

    if (s < 4) { BuildPotRow(pEnemyShotSet, s); return; }
    s -= 4;

    if (s < 2) { BuildTrunkRow(pEnemyShotSet, s); return; }
    s -= 2;

    // 葉: 下段→中段→上段、各段とも下の行から順に
    for (int tier = 0; tier < 3; tier++) {
        int n = TierRowMax(tier);
        if (s <= n) { BuildLeafRow(pEnemyShotSet, tier, n - s); return; }
        s -= n + 1;
    }

    if (s < 3) { BuildGarland(pEnemyShotSet, s); return; } // 下段→中段→上段の順
    s -= 3;

    if (s < kOrnCount) { BuildOrnament(pEnemyShotSet, s); return; }
    s -= kOrnCount;

    if (s == 0) BuildStar(pEnemyShotSet);
}

// ============================================================
//  攻撃
// ============================================================

// オーナメントが光って、自機狙いの銃弾を撃つ（5way × 3列）
static void FireOrnament(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pOrn)
{
    StopAndPlaySoundMem(sound_enemyShot_light);
    static const double speeds[3] = { 1.7, 2.3, 2.9 };
    double base = atan2(player.y - pOrn->y, player.x - pOrn->x);
    for (int row = 0; row < 3; row++) {
        for (int w = -2; w <= 2; w++) {
            double ang = base + w * 0.2*1.3;
            AddShot(pEnemyShotSet, pOrn->x, pOrn->y, ang, speeds[row], img_enemyShotBullet[pOrn->param_i[6]]);
        }
    }
}

// 星から放射状に短レーザー（12方向）
static void FireStarRays(sEnemyShotSet* pEnemyShotSet, int idx)
{
    StopAndPlaySoundMem(sound_enemyShot_medium);
    double base = idx * 0.2;
    for (int i = 0; i < 12; i++) {
        double ang = base + i * (2.0 * DX_PI / 12.0);
        // 短レーザーは半長64なので、尻尾が星の位置に来るよう中心をずらして出す
        AddShot(pEnemyShotSet, kTreeX + 66.0 * cos(ang), kStarY + 66.0 * sin(ang), ang, 2.2,
            img_enemyShotLaser[kColYellow]);
    }
}

// 星の8腕スパイラル（黄の小玉と赤のカード弾を交互に）
static void FireSpiral(sEnemyShotSet* pEnemyShotSet, int t)
{
    if ((t - kSpiralStart) % 10 == 0) StopAndPlaySoundMem(sound_enemyShot_light);

    int seg = (t - kSpiralStart) / 130;
    double dir = (seg % 2 == 0) ? 1.0 : -1.0; // 130フレームごとに回転方向を反転
    pEnemyShotSet->param_d[0] += dir * 0.15;  // スパイラルの現在角度

    for (int k = 0; k < 8; k++) {
        double ang = pEnemyShotSet->param_d[0] + k * DX_PI / 4.0;
        if (k % 2 == 0) {
            AddShot(pEnemyShotSet, kTreeX, kStarY, ang, 1.5, img_enemyShotSmallBall[kColYellow]);
        }
        else {
            AddShot(pEnemyShotSet, kTreeX, kStarY, ang, 1.9, img_enemyShotCard[kColRed]);
        }
    }
}

// 星の破裂: 全方位の3重リング
static void FireStarBurst(sEnemyShotSet* pEnemyShotSet)
{
    StopAndPlaySoundMem(sound_enemyShot_extreme);
    const int n = 48;
    for (int ring = 0; ring < 3; ring++) {
        for (int i = 0; i < n; i++) {
            double ang = (i + 0.5 * ring) * (2.0 * DX_PI / n);
            int kind;
            double speed;
            switch (ring) {
            case 0:  kind = img_enemyShotMediumBall[kColYellow]; speed = 1.3; break;
            case 1:  kind = img_enemyShotSmallBall[kColWhite];   speed = 2.0; break;
            default: kind = img_enemyShotBullet[kColRed];        speed = 2.8; break;
            }
            AddShot(pEnemyShotSet, kTreeX, kStarY, ang, speed, kind);
        }
    }
}

// ============================================================
//  ツリー構成弾の更新
// ============================================================

// 樹から離れる瞬間の初速などを決める
static void ReleasePart(sEnemyShot* pShot)
{
    pShot->param_i[1] = 0;
    double dx = pShot->param_d[4] - kTreeX;

    double vx = 0.0, vy = 0.0, ay = 0.0, vyMax = 3.0;
    switch (pShot->param_i[0]) {
    case kTypeLeaf:
        // 中心軸からの距離に比例して横へ広がる（扇状に降り注ぐ）
        vx = dx * 0.022 + (GetRand(20) - 10) * 0.01;
        vy = -0.6 + GetRand(80) / 100.0;
        ay = 0.028;
        vyMax = 3.0;
        break;
    case kTypeTrunk:
        vx = (GetRand(10) - 5) * 0.02;
        vy = 0.4;
        ay = 0.05;
        vyMax = 3.5;
        break;
    case kTypePot:
        vx = dx * 0.02;
        vy = 0.8;
        ay = 0.05;
        vyMax = 3.5;
        break;
    case kTypeGarland:
        vx = (GetRand(20) - 10) * 0.01;
        vy = 0.2;
        ay = 0.01;
        vyMax = 1.4;
        break;
    case kTypeOrnament:
        pShot->kind = pShot->param_i[3];
        vx = dx * 0.012;
        vy = 0.0;
        ay = 0.012;
        vyMax = 1.6;
        break;
    case kTypeStar:
        // 星の腕が放射状に飛び散る
        vx = cos(pShot->param_d[6]) * 2.6;
        vy = sin(pShot->param_d[6]) * 2.6;
        ay = 0.0;
        vyMax = 99.0;
        break;
    case kTypeStarCore:
        pShot->kind = pShot->param_i[3];
        vx = 0.0;
        vy = 0.0;
        ay = 0.02;
        vyMax = 1.5;
        break;
    default:
        break;
    }
    pShot->param_d[0] = vx;
    pShot->param_d[1] = vy;
    pShot->param_d[2] = ay;
    pShot->param_d[3] = vyMax;
}

static void UpdatePart(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pShot, int t)
{
    int type = pShot->param_i[0];
    bool isStar = (type == kTypeStar || type == kTypeStarCore);

    if (pShot->param_i[1] != 0) {
        // ---- 樹に付着中 ----
        bool release = isStar ? (t >= kStarBurst) : (t >= pShot->param_i[2]);
        if (!release) {
            // 崩落前の震え（星以外）
            double sx = 0.0, sy = 0.0;
            if (!isStar && t >= kShakeStart) {
                int ramp = t - kShakeStart;
                double amp = 2.0 * (ramp < 15 ? ramp / 15.0 : 1.0);
                sx = amp * sin(t * 1.9 + pShot->param_d[5] * 0.37);
                sy = amp * 0.6 * sin(t * 2.3 + pShot->param_d[4] * 0.41);
            }
            pShot->x = pShot->param_d[4] + sx;
            pShot->y = pShot->param_d[5] + sy;

            if (type == kTypeOrnament) {
                // 点灯: 一定間隔で順番に光って攻撃する
                int idx = pShot->param_i[4];
                int st = kLightStart + 20 * idx;
                if (t >= st && t < kLightEnd && (t - st) % 120 == 0) {
                    FireOrnament(pEnemyShotSet, pShot);
                    pShot->param_i[5] = t;
                }
                // 光っている間は白、それ以外は元の色
                pShot->kind = (t - pShot->param_i[5] < 8) ? img_enemyShotMediumBall[kColWhite] : pShot->param_i[3];
            }
            else if (type == kTypeStarCore) {
                // 破裂直前は星の中心が点滅する
                bool flash = (t >= kStarBurst - 20) && ((t / 3) % 2 == 0);
                pShot->kind = flash ? img_enemyShotMediumBall[kColWhite] : pShot->param_i[3];
            }
            return;
        }
        ReleasePart(pShot);
    }

    // ---- 離脱後（重力で落下）----
    pShot->param_d[1] += pShot->param_d[2];
    if (pShot->param_d[1] > pShot->param_d[3]) pShot->param_d[1] = pShot->param_d[3];
    pShot->x += pShot->param_d[0];
    pShot->y += pShot->param_d[1];
    pShot->muki = atan2(pShot->param_d[1], pShot->param_d[0]);
}

// ============================================================
//  弾幕: ツリー
// ============================================================
static void ShotTree(sEnemyShotSet* pEnemyShotSet)
{
    int t = pEnemyShotSet->count;

    // ---- 生成 ----
    if (t == 0) StopAndPlaySoundMem(sound_enemyCharge);

    // 樹の構築
    int step = t - kBuildStart;
    if (step >= 0 && step % kBuildInterval == 0 && step / kBuildInterval < kStageTotal) {
        int stage = step / kBuildInterval;
        if (stage % 2 == 0) StopAndPlaySoundMem(sound_enemyShot_light);
        BuildStage(pEnemyShotSet, stage);
    }

    // 星から放射状のレーザー
    if (t >= kLightStart && t < kLightEnd && (t - kLightStart) % 60 == 0) {
        FireStarRays(pEnemyShotSet, (t - kLightStart) / 60);
    }

    // 星の祝福（スパイラル）
    if (t >= kSpiralStart && t < kSpiralEnd && (t - kSpiralStart) % 5 == 0) {
        FireSpiral(pEnemyShotSet, t);
    }

    // 崩落の予告・崩落
    if (t == kShakeStart) StopAndPlaySoundMem(sound_enemyCharge);
    if (t == kCollapse) StopAndPlaySoundMem(sound_enemyShot_heavy);

    // 星の破裂
    if (t == kStarBurst - 20) StopAndPlaySoundMem(sound_enemyCharge);
    if (t == kStarBurst) FireStarBurst(pEnemyShotSet);

    // 以降は、弾が全て消えたらセットを破棄してよい
    if (t == kSetEnd) pEnemyShotSet->alive = 0;

    // ---- 更新 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == kTypeStraight) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            UpdatePart(pEnemyShotSet, pShot, t);
        }
        pShot = pShot->next;
    }
}

// ============================================================
//  弾幕: 降雪（常駐）
//    param_d[0] : 基準x   param_d[1] : 揺れの振幅
//    param_d[2] : 位相    param_d[3] : 揺れの周波数   param_d[4] : sin(位相)
// ============================================================
static void SpawnSnow(sEnemyShotSet* pEnemyShotSet, int kind, double speed, double amp)
{
    double x = 10.0 + GetRand(460);
    sEnemyShot* pShot = AddShot(pEnemyShotSet, x, -8.0, DX_PI / 2.0, speed, kind);
    pShot->param_d[0] = x;
    pShot->param_d[1] = amp;
    pShot->param_d[2] = GetRand(628) / 100.0;
    pShot->param_d[3] = 0.03 + GetRand(40) / 1000.0;
    pShot->param_d[4] = sin(pShot->param_d[2]);
}

static void ShotSnow(sEnemyShotSet* pEnemyShotSet)
{
    // 小雪: 毎フレーム1発
    if (pEnemyShotSet->count % 8 == 0) {
        SpawnSnow(pEnemyShotSet, img_enemyShotSmallBall[kColWhite], 1.0 + GetRand(120) / 100.0, 4.0 + GetRand(12));
    }

    // 大きめの雪: 4フレームに1発。ゆっくり大きく揺れる
    if (pEnemyShotSet->count % 32 == 0) {
        SpawnSnow(pEnemyShotSet, img_enemyShotMediumBall[kColWhite], 0.7 + GetRand(70) / 100.0, 8.0 + GetRand(14));
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 発生位置からのずれが sin の変化分だけになるよう、sin(位相)を引いておく
        double nx = pShot->param_d[0]
            + pShot->param_d[1] * (sin(pShot->param_d[2] + pShot->count * pShot->param_d[3]) - pShot->param_d[4]);
        double dxStep = nx - pShot->x;
        pShot->x = nx;
        pShot->y += pShot->speed;
        pShot->muki = atan2(pShot->speed, dxStep); // 実際の進行方向
        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体
// ============================================================
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = kTreeX;
    pEnemyShotSet->y = kStarY;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = 0;
    pEnemyShotSet->alive = 99999; // フェーズ中は弾が0になっても消さない

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// 敵本体のパターン
void EnemyPat_ChristmasTree_Claude()
{
    if (count == 1) {
        enemy.x = kTreeX;
        enemy.y = 34.0;
        enemy.maxHp = enemy.hp = 200;

        // 降雪は最初に1つだけ作って降らせ続ける
        CreateShotSet(ShotSnow);
    }

    // 敵本体はツリーの上でゆっくり左右に揺れる
    enemy.x = kTreeX + 36.0 * sin(count * 0.02);

    // ツリーの弾幕は kCycle フレームごとに繰り返す
    if ((count - 1) % kCycle == 0) {
        CreateShotSet(ShotTree);
    }
}