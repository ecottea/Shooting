#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  弾幕：万華鏡 ― 廻る鏡像(ミラー・ワールド)
//
//  ・敵を中心に、6本の鏡(小玉の列)が放射状に展開する
//  ・鏡で仕切られた60°のウェッジに「ガラス片」を撒くと、
//    鏡で折り返された6つの像として画面全体に増殖する(本物の万華鏡と同じ折り畳み方式)
//  ・ガラス片は鏡に当たると反射し、反射の瞬間だけ白く光る(火花の代わり)
//  ・後半は鏡が回転し、ガラス片は渦を巻く。回転が逆転する瞬間に暖色 → 寒色へ一斉に色替え
//  ・最後は鏡が砕けて自機狙い弾になり、収束する輪が中心で破裂する
//
//  1サイクル = 1800フレーム(60fpsで30秒)
//    0〜 240 : 鏡の展開
//  240〜 840 : ガラス片の投入(鏡は静止)
//  840〜1440 : 鏡が回転、ガラス片が渦を巻く(1140で色替え)
//  1440〜1800: 鏡の砕け散り → 収束する輪 → 中心で花火状に破裂
// ============================================================

// ---------------- 調整用の定数 ----------------
static const double kalCenterX = 240.0;          // 万華鏡の中心(敵本体の位置)
static const double kalCenterY = 150.0;          // 鏡の長さ分、画面外へ出て消えないよう上寄りに置かない
static const int    kalWedge = 6;                // 鏡の本数(ウェッジ数)。必ず偶数にすること
static const double kalWedgeAngle = 2.0 * DX_PI / kalWedge;
static const double kalBaseAngle0 = -DX_PI / 2.0;  // 鏡の初期角(真上に1本)
static const double kalSpokeLen = 165.0;         // 鏡の長さ(回転しても画面外へ出ない長さ)

static const int kalCycle = 1800;                // 1サイクルのフレーム数

// 時刻(サイクル内フレーム)
static const int kalT_GlassStart = 240;          // ガラス片の投入開始
static const int kalT_RotStart = 840;            // 鏡の回転開始
static const int kalT_ColorSwitch = kalT_RotStart + 300; // 回転が逆転する瞬間 = 色替え
static const int kalT_GlassEnd = 1440;           // ガラス片の投入終了
static const int kalT_Warn = 1440;               // 砕ける予兆
static const int kalT_Shatter = 1500;            // 砕け散り開始
static const int kalRingTime = 240;              // 輪が収束するまでの時間
static const int kalT_Firework = kalT_Shatter + kalRingTime; // 中心での破裂
static const int kalFireworkWaves = 2;
static const int kalFireworkGap = 12;
static const int kalFireworkShards = 16-4;         // 1ウェッジあたりの破片数(×像6つ)

// 鏡(小玉の列)
static const double kalBeadSpacing = 9.0;
static const int    kalSpokeEmitInterval = 6;
static const int    kalSpokeBeadCount = 19;      // 1本の鏡あたりの小玉数
static const double kalSpokeRadialSpeed = kalBeadSpacing / kalSpokeEmitInterval; // 全員が同時に到着する速さ

// ガラス片
static const int kalGlassInterval = 12;
static const int kalShardsPerSpawn = 3-1;          // 1回の投入でウェッジ内に撒く破片数(×像6つ)
static const int kalFlashFrames = 8;             // 反射で白く光るフレーム数

// 砕け散り・輪
static const int    kalRingCount = 72;
static const double kalRingSpin = 0.004;

// 弾の色: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
static const int kalColorWhite = 6;
static const int kalPaletteWarm[3] = { 0, 8, 1 }; // 赤・橙・黄
static const int kalPaletteCool[3] = { 2, 3, 4 }; // 緑・シアン・青

// ガラス片を構成する弾の種類
enum {
    kalTypeMediumBall,
    kalTypeDiamond,
    kalTypeScale,
    kalTypeMediumOval,
    kalTypeLargeBall
};

// ガラス片の形(進行方向を基準にした相対位置)
struct sKalShardPoint {
    double along;   // 進行方向への距離
    double across;  // 進行方向と直角方向の距離
    int    type;    // 弾の種類
    int    tone;    // パレット内の番号(0〜2)
};

struct sKalShardShape {
    int            count;
    sKalShardPoint points[5];
};

static const int kalShapeCount = 5;
static const sKalShardShape kalShards[kalShapeCount] = {
    // 三つ葉
    { 3, { {   0.0,  0.0, kalTypeMediumBall, 0 },
           {  -9.0,  8.0, kalTypeMediumBall, 1 },
           {  -9.0, -8.0, kalTypeMediumBall, 1 } } },
           // 矢じり
           { 4, { {   6.0,  0.0, kalTypeDiamond,    0 },
                  {  -3.0,  7.0, kalTypeScale,      2 },
                  {  -3.0, -7.0, kalTypeScale,      2 },
                  { -12.0,  0.0, kalTypeMediumBall, 1 } } },
                  // 宝石
                  { 3, { {   0.0,  0.0, kalTypeMediumOval, 2 },
                         { -10.0,  7.0, kalTypeDiamond,    0 },
                         { -10.0, -7.0, kalTypeDiamond,    0 } } },
                         // しずく
                         { 3, { {   0.0,  0.0, kalTypeScale,      0 },
                                {  -9.0,  0.0, kalTypeScale,      1 },
                                { -18.0,  0.0, kalTypeScale,      2 } } },
                                // 大きなガラス片
                                { 1, { {   0.0,  0.0, kalTypeLargeBall,  1 } } },
};

// ---------------- 共通ユーティリティ ----------------

// 効果音を頭から鳴らし直す
static void kalPlaySe(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 弾をShotSetのリスト末尾に追加する
static void kalLinkShot(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// ShotSetを生成してリストに登録する
static sEnemyShotSet* kalCreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = 0.0;
    pSet->kind = 0;
    pSet->alive = kalCycle + 10; // サイクル終了まで(弾が一時的に0個でも)消えないようにする

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// 鏡の角速度[rad/frame]。回転開始 → 加速 → 等速 → 逆転 → 等速 → 減速 → 停止
// 1サイクルの回転量の合計はちょうど0になる(終了時に初期角へ戻る)
static double kalOmega(int i)
{
    const double om = 0.010/3;
    const int k = i - kalT_RotStart;
    if (k < 0)   return 0.0;
    if (k < 60)  return om * k / 60.0;
    if (k < 240) return om;
    if (k < 360) return om * (1.0 - 2.0 * (k - 240) / 120.0);
    if (k < 540) return -om;
    if (k < 600) return -om * (600 - k) / 60.0;
    return 0.0;
}

// 時刻tにおける鏡の基準角(鏡の列とガラス片の折り返しで同じ値を使うので常に一致する)
static double kalMirrorAngle(int t)
{
    double a = kalBaseAngle0;
    for (int i = 0; i < t; i++) a += kalOmega(i);
    return a;
}

// 展開平面上の点(ux, uy)(中心基準)を、基本ウェッジへ折り畳む
//   *pRadius : 中心からの距離
//   *pLocal  : 基本ウェッジ内の角度 [0, kalWedgeAngle]
//   *pWedge  : 元の点が属するウェッジ番号
static void kalFold(double ux, double uy, double base, double* pRadius, double* pLocal, int* pWedge)
{
    const double twoPi = 2.0 * DX_PI;
    double a = atan2(uy, ux) - base;
    a -= floor(a / twoPi) * twoPi; // [0, 2π)
    int m = (int)(a / kalWedgeAngle);
    if (m < 0) m = 0;
    if (m >= kalWedge) m = kalWedge - 1;
    double local = a - m * kalWedgeAngle;
    if (m % 2 == 1) local = kalWedgeAngle - local; // 奇数番のウェッジは鏡像
    *pRadius = sqrt(ux * ux + uy * uy);
    *pLocal = local;
    *pWedge = m;
}

// 向きの折り畳み(位置と同じ変換を向きにも適用する)
static double kalFoldDirection(double h, double base, int m)
{
    const double rel = h - base;
    if (m % 2 == 0) return rel - m * kalWedgeAngle;
    return (m + 1) * kalWedgeAngle - rel;
}

// 基本ウェッジ内の角度 local を、j番目の像の角度へ変換する(偶数番は回転コピー、奇数番は鏡像コピー)
static double kalImageAngle(int j, double base, double local)
{
    if (j % 2 == 0) return base + j * kalWedgeAngle + local;
    return base + (j + 1) * kalWedgeAngle - local;
}

// 弾の種類と色から画像を取得する
static int kalGlassImage(int type, int color)
{
    switch (type) {
    case kalTypeMediumBall: return img_enemyShotMediumBall[color];
    case kalTypeDiamond:    return img_enemyShotDiamond[color];
    case kalTypeScale:      return img_enemyShotScale[color];
    case kalTypeMediumOval: return img_enemyShotMediumOval[color];
    case kalTypeLargeBall:  return img_enemyShotLargeBall[color];
    }
    return img_enemyShotSmallBall[color];
}

// ガラス片を1つ生成する(形に含まれる弾 × 万華鏡の像の数だけ弾を作る)
//   originAngle : 発射位置の角度(展開平面、ワールド座標系)
//   r0          : 中心からの発射距離
//   heading     : 進行方向(展開平面)
//   turn        : 1フレームあたりの旋回量(渦を巻く)
static void kalSpawnShard(sEnemyShotSet* pSet, double originAngle, double r0,
    double heading, double speed, double turn, int shape)
{
    const sKalShardShape& sh = kalShards[shape];
    const double ox = r0 * cos(originAngle);
    const double oy = r0 * sin(originAngle);
    const double cs = cos(heading);
    const double sn = sin(heading);

    for (int k = 0; k < sh.count; k++) {
        const sKalShardPoint& pt = sh.points[k];
        const double ux = ox + pt.along * cs - pt.across * sn;
        const double uy = oy + pt.along * sn + pt.across * cs;

        for (int j = 0; j < kalWedge; j++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pSet->x; // 実際の位置は直後の更新処理で決まる
            pShot->y = pSet->y;
            pShot->muki = heading;
            pShot->speed = speed;
            pShot->kind = kalGlassImage(pt.type, kalPaletteWarm[pt.tone]);

            pShot->param_d[0] = ux;      // 展開平面上の位置
            pShot->param_d[1] = uy;
            pShot->param_d[2] = heading; // 展開平面上の進行方向
            pShot->param_d[3] = turn;
            pShot->param_i[0] = j;       // 何番目の像か
            pShot->param_i[2] = pt.type;
            pShot->param_i[3] = pt.tone;
            pShot->param_i[4] = -1;      // 直前のウェッジ番号(-1: 未設定)
            pShot->param_i[7] = 0;       // 反射フラッシュの残りフレーム

            kalLinkShot(pSet, pShot);
        }
    }
}

// ---------------- 弾幕：ガラス片(折り畳み方式の万華鏡) ----------------
static void ShotKalGlass(sEnemyShotSet* pSet)
{
    const int t = pSet->count;
    const double base = kalMirrorAngle(t);

    // ---- ガラス片の投入 ----
    if (t >= kalT_GlassStart && t < kalT_GlassEnd && (t - kalT_GlassStart) % kalGlassInterval == 0) {
        if (((t - kalT_GlassStart) / kalGlassInterval) % 2 == 0) kalPlaySe(sound_enemyShot_light);

        for (int i = 0; i < kalShardsPerSpawn; i++) {
            // GetRand(x) は 0 から x までの x+1 種類の整数を返す。呼び出し順を固定するため1文ずつ書く
            const double phi0 = GetRand(1000) / 1000.0 * kalWedgeAngle;
            const double r0 = 8.0 + GetRand(30);
            const double originAngle = base + phi0;
            const double heading = originAngle + (GetRand(90) - 45) / 180.0 * DX_PI;
            const double speed = 1.4 + GetRand(100) / 100.0;
            double turn = 0.0;
            if (t >= kalT_RotStart) { // 後半は渦を巻く
                turn = 0.004 + GetRand(60) / 10000.0;
                if (GetRand(1) == 0) turn = -turn;
            }
            const int shape = GetRand(kalShapeCount - 1);

            kalSpawnShard(pSet, originAngle, r0, heading, speed, turn, shape);
        }
    }

    // ---- 中心での花火状の破裂(6方向対称) ----
    for (int wave = 0; wave < kalFireworkWaves; wave++) {
        if (t != kalT_Firework + wave * kalFireworkGap) continue;
        if (wave == 0) kalPlaySe(sound_enemyShot_extreme);

        for (int i = 0; i < kalFireworkShards; i++) {
            const double phi0 = (i + 0.25 + 0.5 * wave) / kalFireworkShards * kalWedgeAngle;
            const double originAngle = base + phi0;
            const double speed = 1.8 + 0.3 * (i % 4) + 0.2 * wave;
            const int shape = (i + wave) % kalShapeCount;

            kalSpawnShard(pSet, originAngle, 6.0, originAngle, speed, 0.0, shape);
        }
    }

    // ---- 更新 ----
    const double cx = pSet->x;
    const double cy = pSet->y;
    const int* pal = (t >= kalT_ColorSwitch) ? kalPaletteCool : kalPaletteWarm;

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        // 展開平面での運動(旋回しながら直進)
        pShot->param_d[2] += pShot->param_d[3];
        const double h = pShot->param_d[2];
        pShot->param_d[0] += pShot->speed * cos(h);
        pShot->param_d[1] += pShot->speed * sin(h);

        // 鏡で折り畳み、自分の像の位置に配置する
        double radius, local;
        int m;
        kalFold(pShot->param_d[0], pShot->param_d[1], base, &radius, &local, &m);
        const int j = pShot->param_i[0];

        const double ang = kalImageAngle(j, base, local);
        pShot->x = cx + radius * cos(ang);
        pShot->y = cy + radius * sin(ang);
        pShot->muki = kalImageAngle(j, base, kalFoldDirection(h, base, m));

        // 鏡をまたいだ(反射した)瞬間だけ白く光る
        if (pShot->param_i[4] < 0) {
            pShot->param_i[4] = m;
        }
        else if (pShot->param_i[4] != m) {
            pShot->param_i[4] = m;
            pShot->param_i[7] = kalFlashFrames;
        }
        int color = pal[pShot->param_i[3]];
        if (pShot->param_i[7] > 0) {
            color = kalColorWhite;
            pShot->param_i[7]--;
        }
        pShot->kind = kalGlassImage(pShot->param_i[2], color);

        pShot = pShot->next;
    }
}

// ---------------- 弾幕：鏡の骨格 / 砕け散り / 収束する輪 ----------------
// param_i[1] : 弾の役割  0=鏡の小玉、1=自由に直進する弾、2=収束する輪の小玉
static void ShotKalMirror(sEnemyShotSet* pSet)
{
    const int t = pSet->count;
    const double base = kalMirrorAngle(t);
    const double cx = pSet->x;
    const double cy = pSet->y;

    // ---- 効果音 ----
    if (t == 0) kalPlaySe(sound_enemyCharge);
    if (t == kalT_Warn) kalPlaySe(sound_enemyCharge);
    if (t == kalT_Shatter) kalPlaySe(sound_enemyShot_heavy);

    // ---- ① 鏡の展開:中心から小玉を流し、全員が同時に所定の位置で止まる ----
    if (t % kalSpokeEmitInterval == 0 && t / kalSpokeEmitInterval < kalSpokeBeadCount) {
        const int n = t / kalSpokeEmitInterval;
        const double target = kalSpokeLen - kalBeadSpacing * n;
        // 外側の小玉から順に砕ける(内側ほど遅い)
        const int fireTime = kalT_Shatter + (int)((kalSpokeLen - target) / kalSpokeLen * 60.0);

        for (int s = 0; s < kalWedge; s++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = cx;
            pShot->y = cy;
            pShot->muki = base + s * kalWedgeAngle;
            pShot->speed = 0.0;
            pShot->kind = img_enemyShotSmallBall[kalColorWhite];

            pShot->param_i[0] = s;        // 何番目の鏡か
            pShot->param_i[1] = 0;
            pShot->param_i[2] = fireTime;
            pShot->param_i[3] = n;
            pShot->param_d[0] = 0.0;      // 現在の半径
            pShot->param_d[1] = target;   // 最終的な半径

            kalLinkShot(pSet, pShot);
        }
    }

    // ---- ④ 収束する輪の生成 ----
    if (t == kalT_Shatter) {
        for (int i = 0; i < kalRingCount; i++) {
            const double theta = base + 2.0 * DX_PI * i / kalRingCount;
            sEnemyShot* pRing = new sEnemyShot;
            pRing->x = cx + kalSpokeLen * cos(theta);
            pRing->y = cy + kalSpokeLen * sin(theta);
            pRing->muki = theta + DX_PI;
            pRing->speed = 0.0;
            pRing->kind = img_enemyShotSmallBall[i % 6];

            pRing->param_i[0] = i;
            pRing->param_i[1] = 2;
            pRing->param_d[0] = theta;

            kalLinkShot(pSet, pRing);
        }
    }

    // ---- 更新 ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int role = pShot->param_i[1];

        if (role == 0) {
            // 鏡の小玉
            if (t >= pShot->param_i[2]) {
                // ③ 砕け散り:ガラス片の色に染まった自機狙い弾に変わる
                const int s = pShot->param_i[0];
                const int n = pShot->param_i[3];
                const int color = s % 6;
                const double aim = atan2(player.y - pShot->y, player.x - pShot->x);
                const double v = 2.2 + 0.2 * (n % 4);

                pShot->param_i[1] = 1;
                pShot->muki = aim;
                pShot->speed = v;
                pShot->kind = img_enemyShotMediumBall[color];

                if (n % 2 == 0) { // 1つおきに3方向弾にする
                    for (int side = -1; side <= 1; side += 2) {
                        sEnemyShot* pSide = new sEnemyShot;
                        pSide->x = pShot->x;
                        pSide->y = pShot->y;
                        pSide->muki = aim + side * 0.22;
                        pSide->speed = v;
                        pSide->kind = img_enemyShotScale[color];
                        pSide->param_i[1] = 1;
                        kalLinkShot(pSet, pSide);
                    }
                }
            }
            else {
                // 鏡の位置(回転する鏡に追従する)
                double r = pShot->param_d[0];
                const double target = pShot->param_d[1];
                if (r < target) {
                    r += kalSpokeRadialSpeed;
                    if (r > target) r = target;
                    pShot->param_d[0] = r;
                }
                const double ang = base + pShot->param_i[0] * kalWedgeAngle;
                pShot->x = cx + r * cos(ang);
                pShot->y = cy + r * sin(ang);
                pShot->muki = ang;

                // 砕ける直前は白と鏡ごとの色で点滅する
                if (t >= kalT_Warn) {
                    const int c = ((t / 4) % 2 == 0) ? kalColorWhite : (pShot->param_i[0] % 6);
                    pShot->kind = img_enemyShotSmallBall[c];
                }
            }
        }
        else if (role == 2) {
            // 収束する輪の小玉:ゆっくり回りながら中心へ縮む
            const int elapsed = t - kalT_Shatter;
            const double theta = pShot->param_d[0] + elapsed * kalRingSpin;

            if (elapsed >= kalRingTime) {
                // 中心で破裂:外向きに飛ぶ(1つおきに速さを変えて2重の輪にする)
                const int i = pShot->param_i[0];
                pShot->param_i[1] = 1;
                pShot->x = cx;
                pShot->y = cy;
                pShot->muki = theta;
                pShot->speed = (i % 2 == 0) ? 1.6 : 2.4;
                pShot->kind = img_enemyShotMediumBall[i % 6];
            }
            else {
                const double r = kalSpokeLen * (1.0 - (double)elapsed / kalRingTime);
                pShot->x = cx + r * cos(theta);
                pShot->y = cy + r * sin(theta);
                pShot->muki = theta + DX_PI; // 中心向き
            }
        }

        // 自由に直進する弾(砕けた鏡の弾、破裂した輪)
        if (pShot->param_i[1] == 1) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// ---------------- 敵本体のパターン ----------------
void EnemyPat_Kaleidoscope_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = kalCenterX;
        enemy.y = kalCenterY;
        enemy.maxHp = enemy.hp = 300; // 200から変更しないこと
    }

    // サイクルの先頭で、鏡の骨格とガラス片のShotSetを生成する(同時に生成するのでcountが揃う)
    if ((count - 1) % kalCycle == 0) {
        kalCreateShotSet(ShotKalMirror, kalCenterX, kalCenterY);
        kalCreateShotSet(ShotKalGlass, kalCenterX, kalCenterY);
    }
}