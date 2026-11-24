// ============================================================
//  弾幕「砕け散るオランダの涙」(Prince Rupert's Drop)
//
//  オランダの涙（頭は非常に頑丈で、尾が折れると一瞬で全体が砕け散るガラス玉）を
//  既存の敵弾の組み合わせだけで表現する。
//
//  【流れ】 (t = パターン内フレーム, 800フレームで1周してループ)
//   t=  0 : 予告音
//   t= 40 : 小さな涙を8フレーム間隔で5個、扇状に射出（敵位置から膨らみながら生成）
//           各涙は約90フレーム飛翔し、尾の先端が赤く点滅して尾が切断される
//           → 尾の先端から頭へ向けて「破砕の波」が走り、全体がガラス片になる
//   t=380 : 巨大な涙が出現。頭を固定したまま尾が振り子のように画面を薙ぎ払い、
//           200フレーム後に切断 → 巨大な破砕（ガラス片の雨）
//
//  【使用素材】
//   頭      : 中玉(青/シアン/白)、巨大な涙は大玉(白)+中玉
//   尾      : 銃弾(シアン/白)、巨大な涙は中楕円弾
//   尾の先端: 小玉(白→赤で点滅)、巨大な涙は中玉
//   破片    : 菱形弾(白/シアン/青)、鱗弾(青/シアン)、小玉(白のきらめき)
//   ひび割れ: 短レーザー(白)
//
//  【実装方針】
//   ・1個の涙 = 1つの sEnemyShotSet。涙は剛体として扱い、
//     各弾は param_d[] に「ローカル座標」を持ち、毎フレーム世界座標へ変換する。
//   ・破砕時は弾を削除して同じ ShotSet 内に破片（RUPERT_SHARD_*）を生成する。
//   ・乱数は GetRand のみ使用（リプレイ再現性あり）。
//   ・count 等のインクリメントと画面外の弾の消去はメインルーチン側で行われる。
//   ・全ての弾で muki を状況に合わせて設定している
//     （尾=尾の接線方向、頭=涙の向き、破片=進行方向、ひび割れ=飛ぶ方向）。
// ============================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
//  弾の役割（pShot->param_i[0]）
// ------------------------------------------------------------
enum RupertRole {
    RUPERT_HEAD = 0,        // 頭を構成する弾
    RUPERT_CORE,            // 頭の中心の弾（破砕時に大爆発する）
    RUPERT_TAIL,            // 尾の弾
    RUPERT_TAIL_TIP,        // 尾の先端の弾（切断の予告で赤く点滅する）
    RUPERT_SHARD_FALL,      // ガラス片（一度減速して滞空 → 落下）
    RUPERT_SHARD_STRAIGHT   // ひび割れ（直進する短レーザー）
};

// ------------------------------------------------------------
//  涙の寸法
//   ローカル座標: 頭の中心が原点、+x が進行方向（頭側）、-x が尾の側
// ------------------------------------------------------------
struct RupertSpec {
    double headBack;    // 頭の中心から尾の付け根までの距離
    double tailLen;     // 尾の長さ（付け根から最後の弾まで）
    double tailAmp;     // 尾の先端のしなりの振幅
    double tailWaveK;   // 尾のしなりの空間周波数
    double waveSpeed;   // 破砕の波が伝わる速さ(px/フレーム)
    int    snapFrame;   // 涙の生成から尾が切れるまでのフレーム数
};
static const RupertSpec rupertSmall = { 22.5, 126.0, 14.0, 0.050, 14.0, 90 };
static const RupertSpec rupertGiant = { 60.0, 204.0, 22.0, 0.035, 20.0, 200 };

static const int rupertWarnFrame = 24;    // 切断の何フレーム前から予告するか
static const int rupertCycleFrame = 800;   // パターン1周のフレーム数

// ------------------------------------------------------------
//  ユーティリティ
// ------------------------------------------------------------
static double RupertClamp01(double u)
{
    if (u < 0.0) return 0.0;
    if (u > 1.0) return 1.0;
    return u;
}

static double RupertEaseOut(double u)
{
    u = RupertClamp01(u);
    return u * (2.0 - u);
}

// ±deg度 の範囲の乱数（ラジアンで返す）
static double RupertJitterRad(int deg)
{
    return (GetRand(deg * 2) - deg) / 180.0 * DX_PI;
}

// 連続して鳴らしても重ならないように、再生中なら止めてから鳴らす
static void RupertPlaySound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// ShotSet の弾リスト末尾に弾を1つ追加する
static sEnemyShot* RupertAddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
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

// 涙の本体を構成する弾を追加する
//  a, b: 頭 → ローカル座標(x, y) / 尾 → (付け根からの距離s, 法線方向のオフセット)
static void RupertAddBody(sEnemyShotSet* pSet, int role, int ring, int kind, double a, double b)
{
    sEnemyShot* pShot = RupertAddShot(pSet, pSet->x, pSet->y, pSet->muki, 0.0, kind);
    pShot->param_i[0] = role;
    pShot->param_i[1] = ring;
    pShot->param_d[0] = a;
    pShot->param_d[1] = b;
}

// 破片を追加する
//  param_d[0],[1] = 速度成分(vx, vy) / param_i[1] = 滞空フレーム数 / param_d[2] = 重力加速度
static void RupertAddShard(sEnemyShotSet* pSet, int role, double x, double y, double ang, double spd, int kind, int hold, double grav)
{
    sEnemyShot* pShot = RupertAddShot(pSet, x, y, ang, spd, kind);
    pShot->param_i[0] = role;
    pShot->param_i[1] = hold;
    pShot->param_d[0] = spd * cos(ang);
    pShot->param_d[1] = spd * sin(ang);
    pShot->param_d[2] = grav;
}

// ガラス片（菱形弾）: 白・シアン中心、ときどき青
static void RupertAddGlass(sEnemyShotSet* pSet, double x, double y, double ang, double spd)
{
    static const int palette[5] = { 6, 3, 6, 3, 4 };
    const int color = palette[GetRand(4)];
    RupertAddShard(pSet, RUPERT_SHARD_FALL, x, y, ang, spd, img_enemyShotDiamond[color], 30 + GetRand(25), 0.030 + GetRand(20) / 1000.0);
}

// 小さな欠片（鱗弾）: 青・シアン
static void RupertAddScale(sEnemyShotSet* pSet, double x, double y, double ang, double spd)
{
    const int color = GetRand(1) ? 4 : 3;
    RupertAddShard(pSet, RUPERT_SHARD_FALL, x, y, ang, spd, img_enemyShotScale[color], 30 + GetRand(25), 0.030 + GetRand(20) / 1000.0);
}

// ひび割れ（短レーザー）: 滞空せず直進する
static void RupertAddCrack(sEnemyShotSet* pSet, double x, double y, double ang, double spd)
{
    RupertAddShard(pSet, RUPERT_SHARD_STRAIGHT, x, y, ang, spd, img_enemyShotLaser[6], 0, 0.0);
}

// きらめき（白い小玉）: 軽くてゆっくり落ちる
static void RupertAddSpark(sEnemyShotSet* pSet, double x, double y, double ang, double spd)
{
    RupertAddShard(pSet, RUPERT_SHARD_FALL, x, y, ang, spd, img_enemyShotSmallBall[6], 10 + GetRand(20), 0.020);
}

// ------------------------------------------------------------
//  涙の生成（本体の弾を並べる）
// ------------------------------------------------------------
static void RupertBuildTail(sEnemyShotSet* pSet, bool isGiant)
{
    if (!isGiant) {
        // 銃弾22個(うち先端3個は小玉)。付け根の4個は左右にも1個ずつ足して根元を太くする
        for (int i = 0; i < 22; i++) {
            const double s = i * 6.0;
            int role, kind;
            if (i >= 19) {
                role = RUPERT_TAIL_TIP;
                kind = img_enemyShotSmallBall[6];
            }
            else {
                role = RUPERT_TAIL;
                kind = img_enemyShotBullet[(i % 5 == 0) ? 6 : 3];
            }
            RupertAddBody(pSet, role, 0, kind, s, 0.0);
            if (i < 4) {
                const double off = 3.0 * (1.0 - i / 4.0);
                RupertAddBody(pSet, role, 0, kind, s, off);
                RupertAddBody(pSet, role, 0, kind, s, -off);
            }
        }
    }
    else {
        // 太い鞭: 中楕円弾18個(うち先端2個は中玉)
        for (int i = 0; i < 18; i++) {
            const double s = i * 12.0;
            if (i >= 16) {
                RupertAddBody(pSet, RUPERT_TAIL_TIP, 0, img_enemyShotMediumBall[6], s, 0.0);
            }
            else {
                RupertAddBody(pSet, RUPERT_TAIL, 0, img_enemyShotMediumOval[(i % 4 == 0) ? 6 : 3], s, 0.0);
            }
        }
    }
}

static void RupertBuildHead(sEnemyShotSet* pSet, bool isGiant)
{
    if (!isGiant) {
        // 中玉の同心円: 内側から 青5 / シアン10 / 白15 + 中心に白1
        static const double ringRadius[3] = { 7.5, 15.0, 22.5 };
        static const int    ringNum[3] = { 5, 10, 15 };
        static const int    ringColor[3] = { 4, 3, 6 };
        for (int r = 0; r < 3; r++) {
            const double phase = (r % 2) * DX_PI / ringNum[r];
            for (int j = 0; j < ringNum[r]; j++) {
                const double ang = 2.0 * DX_PI * j / ringNum[r] + phase;
                RupertAddBody(pSet, RUPERT_HEAD, r + 1, img_enemyShotMediumBall[ringColor[r]],
                    ringRadius[r] * cos(ang), ringRadius[r] * sin(ang));
            }
        }
        RupertAddBody(pSet, RUPERT_CORE, 0, img_enemyShotMediumBall[6], 0.0, 0.0);
    }
    else {
        // 中玉の同心円(k番目の輪は 6k 個、半径 12k) k=2..5 + 中心に大玉
        static const int ringColor[6] = { 0, 0, 4, 3, 3, 6 };
        for (int k = 2; k <= 5; k++) {
            const int    n = 6 * k;
            const double radius = 12.0 * k;
            const double phase = (k % 2) * DX_PI / n;
            for (int j = 0; j < n; j++) {
                const double ang = 2.0 * DX_PI * j / n + phase;
                RupertAddBody(pSet, RUPERT_HEAD, k, img_enemyShotMediumBall[ringColor[k]],
                    radius * cos(ang), radius * sin(ang));
            }
        }
        RupertAddBody(pSet, RUPERT_CORE, 0, img_enemyShotLargeBall[6], 0.0, 0.0);
    }
}

// ------------------------------------------------------------
//  破砕: 弾1個を砕いて、役割に応じた破片を生成する
// ------------------------------------------------------------
static void RupertShatter(sEnemyShotSet* pSet, const sEnemyShot* pShot, bool isGiant)
{
    const double bx = pShot->x;
    const double by = pShot->y;
    const int    role = pShot->param_i[0];
    const int    ring = pShot->param_i[1];

    if (role == RUPERT_TAIL || role == RUPERT_TAIL_TIP) {
        // 尾: 進行方向と直角（法線方向）の左右へ飛び散る
        const double normalAng = pShot->muki + DX_PI / 2.0;
        const int n = isGiant ? 4 : 2;
        for (int j = 0; j < n; j++) {
            const double ang = normalAng + ((j % 2) ? DX_PI : 0.0) + RupertJitterRad(18);
            RupertAddGlass(pSet, bx, by, ang, 1.5 + GetRand(150) / 100.0);
        }
    }
    else if (role == RUPERT_HEAD) {
        // 頭: 涙の中心から放射状に飛び散る
        const double radial = atan2(by - pSet->y, bx - pSet->x);
        if (isGiant) {
            for (int j = 0; j < 5; j++) {
                RupertAddGlass(pSet, bx, by, radial + RupertJitterRad(25), 2.0 + GetRand(250) / 100.0);
            }
            if (ring >= 4) {
                // 外側の2周からはひび割れ（短レーザー）も走る
                RupertAddCrack(pSet, bx, by, radial + RupertJitterRad(6), 5.0 + GetRand(200) / 100.0);
            }
        }
        else if (ring == 3) {
            for (int j = 0; j < 3; j++) {
                RupertAddGlass(pSet, bx, by, radial + RupertJitterRad(20), 2.0 + GetRand(200) / 100.0);
            }
        }
        else {
            for (int j = 0; j < 2; j++) {
                RupertAddScale(pSet, bx, by, radial + RupertJitterRad(20), 1.5 + GetRand(100) / 100.0);
            }
        }
    }
    else if (role == RUPERT_CORE) {
        // 核: 二重のガラス片リング + ひび割れの放射 + きらめき
        const int ringNum = isGiant ? 40 : 20;
        const int crackNum = isGiant ? 32 : 16;
        const int sparkNum = isGiant ? 20 : 12;

        const double base = GetRand(359) / 180.0 * DX_PI;
        for (int r = 0; r < 2; r++) {
            for (int j = 0; j < ringNum; j++) {
                const double ang = base + r * (DX_PI / ringNum) + 2.0 * DX_PI * j / ringNum + RupertJitterRad(2);
                const double spd = ((r == 0) ? 2.2 : 3.6) + GetRand(60) / 100.0;
                RupertAddGlass(pSet, bx, by, ang, spd);
            }
        }

        const double crackBase = GetRand(359) / 180.0 * DX_PI;
        for (int j = 0; j < crackNum; j++) {
            const double ang = crackBase + 2.0 * DX_PI * j / crackNum + RupertJitterRad(3);
            RupertAddCrack(pSet, bx, by, ang, 5.0 + GetRand(200) / 100.0);
        }

        for (int j = 0; j < sparkNum; j++) {
            const double ang = GetRand(359) / 180.0 * DX_PI;
            RupertAddSpark(pSet, bx, by, ang, 0.4 + GetRand(140) / 100.0);
        }
    }
}

// ------------------------------------------------------------
//  破片の移動
// ------------------------------------------------------------
static void RupertMoveShard(sEnemyShot* pShot)
{
    double vx = pShot->param_d[0];
    double vy = pShot->param_d[1];

    if (pShot->param_i[0] == RUPERT_SHARD_FALL) {
        if (pShot->count < pShot->param_i[1]) {
            // 滞空: 飛び散った勢いが抜けて宙に留まる
            vx *= 0.955;
            vy *= 0.955;
        }
        else {
            // 落下: ガラスの雨
            vy += pShot->param_d[2];
            vx *= 0.995;
            if (vy > 4.5) vy = 4.5;
        }
        pShot->param_d[0] = vx;
        pShot->param_d[1] = vy;
        pShot->muki = atan2(vy, vx);    // 進行方向に向ける
    }
    // RUPERT_SHARD_STRAIGHT は速度一定で直進（muki は生成時の向きのまま）

    pShot->x += vx;
    pShot->y += vy;
    pShot->speed = sqrt(vx * vx + vy * vy);
}

// ------------------------------------------------------------
//  涙1個分のパターン（ShotSet のコールバック）
//   param_i[0]: 状態 (0:健在 1:破砕中 2:破砕完了)
//   param_i[2]: 巨大な涙なら1
//   param_i[3]: 涙の番号（0番だけが切断予告音を鳴らす）
//   param_d[0]: 移動速度 / [1]: 進行方向 / [3]: 揺れの位相
//   param_d[4]: 進行方向の旋回速度 / [5]: 累計移動距離
// ------------------------------------------------------------
static void ShotRupertDrop(sEnemyShotSet* pSet)
{
    const bool isGiant = (pSet->param_i[2] != 0);
    const RupertSpec& spec = isGiant ? rupertGiant : rupertSmall;
    const int t = pSet->count;

    if (t == 0) {
        // 尾 → 頭の順に作る（後から作った弾ほど手前に描画される）
        RupertBuildTail(pSet, isGiant);
        RupertBuildHead(pSet, isGiant);
    }

    int state = pSet->param_i[0];

    // ---- 状態遷移: 健在 → 破砕開始 ----
    if (state == 0) {
        if (t == spec.snapFrame - rupertWarnFrame && pSet->param_i[3] == 0) {
            RupertPlaySound(sound_enemyCharge);     // 切断の予告音
        }
        if (t >= spec.snapFrame) {
            state = pSet->param_i[0] = 1;
            pSet->param_i[4] = t;                   // 破砕の開始フレーム
            RupertPlaySound(isGiant ? sound_enemyShot_extreme : sound_enemyShot_heavy);
        }
    }

    // ---- 涙全体の運動（破砕完了後は本体が無いので不要） ----
    if (state != 2) {
        double bodyAngle;
        if (!isGiant) {
            // 減速しながら少し曲がって飛ぶ。尾が鞭のようにしなるよう向きを揺らす
            const double spd = pSet->param_d[0];
            const double dir = pSet->param_d[1];
            pSet->x += spd * cos(dir);
            pSet->y += spd * sin(dir);
            pSet->param_d[5] += spd;
            pSet->param_d[0] = (spd - 0.03 < 1.2) ? 1.2 : (spd - 0.03);
            pSet->param_d[1] = dir + pSet->param_d[4];
            bodyAngle = dir + 0.30 * sin(0.07 * t + pSet->param_d[3]);
        }
        else {
            // 頭を固定し、真下に垂れた尾が振り子のように左右へ薙ぎ払う
            const double ramp = (t < 40) ? (t / 40.0) : 1.0;
            bodyAngle = -DX_PI / 2.0 + 0.85 * ramp * sin(0.04 * t);
        }
        pSet->muki = bodyAngle;
    }

    // ---- 生成直後の膨らみ（頭と尾が敵の位置から伸びて形になる） ----
    double headGrow, tailGrow;
    if (!isGiant) {
        headGrow = RupertEaseOut((t + 1) / 12.0);
        // 尾の先端は発射位置に残ったまま、移動距離に応じて引き伸ばされる
        tailGrow = RupertClamp01((pSet->param_d[5] + 8.0) / spec.tailLen);
    }
    else {
        headGrow = RupertEaseOut((t + 1) / 30.0);
        tailGrow = RupertEaseOut((t + 1) / 45.0);
    }

    // ---- 尾の先端の点滅（切断の予告） ----
    const bool warn = (state == 1) || (t >= spec.snapFrame - rupertWarnFrame);
    const int tipColor = (warn && ((t / 3) % 2 == 0)) ? 0 : 6;
    const int tipKind = isGiant ? img_enemyShotMediumBall[tipColor] : img_enemyShotSmallBall[tipColor];

    // ---- 破砕の波の先端位置（尾の先端からの距離） ----
    const double waveFront = (state == 1) ? spec.waveSpeed * (t - pSet->param_i[4] + 1) : 0.0;

    const double cb = cos(pSet->muki);
    const double sb = sin(pSet->muki);

    int bodyRemaining = 0;
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next;    // 破砕で pShot を削除するので先に退避
        const int role = pShot->param_i[0];

        if (role == RUPERT_SHARD_FALL || role == RUPERT_SHARD_STRAIGHT) {
            // 生成されたフレームでは動かさない
            if (pShot->count > 0) RupertMoveShard(pShot);
        }
        else {
            double lx, ly, worldMuki, dist;

            if (role == RUPERT_HEAD || role == RUPERT_CORE) {
                const double px = pShot->param_d[0];
                const double py = pShot->param_d[1];
                lx = px * headGrow;
                ly = py * headGrow;
                worldMuki = pSet->muki;
                // 破砕の波は尾の付け根から頭の前方へ同心円状に広がる
                dist = spec.tailLen + sqrt((px + spec.headBack) * (px + spec.headBack) + py * py);
            }
            else {
                // 尾: 付け根からの距離 s の位置を、時間とともに進む波でしならせる
                const double s = pShot->param_d[0];
                const double off = pShot->param_d[1];
                const double u = s / spec.tailLen;
                const double amp = spec.tailAmp * tailGrow;
                const double th = spec.tailWaveK * s - 0.18 * t;
                // 中心線の接線（s で微分）と法線
                const double dly = amp * (sin(th) / spec.tailLen + u * spec.tailWaveK * cos(th));
                double norm = sqrt(dly * dly + tailGrow * tailGrow);
                if (norm < 1e-9) norm = 1e-9;
                const double nx = dly / norm;
                const double ny = tailGrow / norm;

                lx = -(spec.headBack * headGrow + s * tailGrow) + off * nx;
                ly = amp * u * sin(th) + off * ny;
                worldMuki = pSet->muki + atan2(-dly, tailGrow);   // 頭へ向かう接線方向
                dist = spec.tailLen - s;

                if (role == RUPERT_TAIL_TIP) pShot->kind = tipKind;
            }

            pShot->x = pSet->x + lx * cb - ly * sb;
            pShot->y = pSet->y + lx * sb + ly * cb;
            pShot->muki = worldMuki;

            if (state == 1 && dist <= waveFront) {
                // 破砕の波が到達: この弾を砕いて破片に置き換える
                RupertShatter(pSet, pShot, isGiant);
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                delete pShot;
            }
            else {
                bodyRemaining++;
            }
        }
        pShot = pNext;
    }

    // ---- 破砕完了: 以降は破片が消えれば ShotSet も通常どおり削除されるようにする ----
    if (state == 1 && bodyRemaining == 0) {
        pSet->param_i[0] = 2;
        pSet->alive = 0;
    }
}

// 涙を1個生成する
static void RupertCreateDrop(double x, double y, double dir, int dropIndex, bool isGiant)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = ShotRupertDrop;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = dir;
    pSet->kind = dropIndex;
    pSet->alive = 99999;    // 破砕で弾が一時的に無くなっても削除されないよう、破砕完了まで大きな値にしておく
    pSet->param_i[0] = 0;
    pSet->param_i[2] = isGiant ? 1 : 0;
    pSet->param_i[3] = dropIndex;
    pSet->param_d[0] = 3.2;                             // 初速（1.2まで減速）
    pSet->param_d[1] = dir;
    pSet->param_d[3] = GetRand(628) / 100.0;            // 揺れの位相
    pSet->param_d[4] = (GetRand(20) - 10) * 0.0006;     // 進行方向の旋回速度
    pSet->param_d[5] = 0.0;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
}

// ------------------------------------------------------------
//  敵本体のパターン
// ------------------------------------------------------------
void EnemyPat_PrinceRupertsDrop_Claude()
{
    static double fanBase = DX_PI / 2.0;    // 扇の中心方向（0番の涙の射出時に決める）

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;       // 200から変更しないこと
    }

    const int t = (count - 1) % rupertCycleFrame;

    // 予告音
    if (t == 0) {
        RupertPlaySound(sound_enemyCharge);
    }

    // 小さな涙を扇状に5個
    if (t >= 40 && t < 40 + 8 * 5 && (t - 40) % 8 == 0) {
        const int i = (t - 40) / 8;
        const double launchX = enemy.x;
        const double launchY = enemy.y + 10.0;

        if (i == 0) {
            // 自機方向を中心にする（真下から±約26度の範囲に制限）
            fanBase = atan2(player.y - launchY, player.x - launchX);
            const double lo = DX_PI / 2.0 - 0.45;
            const double hi = DX_PI / 2.0 + 0.45;
            if (fanBase < lo) fanBase = lo;
            if (fanBase > hi) fanBase = hi;
        }
        RupertPlaySound(sound_enemyShot_medium);
        RupertCreateDrop(launchX, launchY, fanBase + (i - 2) * 0.5, i, false);
    }

    // 巨大な涙
    if (t == 350) {
        RupertPlaySound(sound_enemyCharge);
    }
    if (t == 380) {
        RupertPlaySound(sound_enemyShot_heavy);
        RupertCreateDrop(240.0, 125.0, -DX_PI / 2.0, 0, true);
    }
}