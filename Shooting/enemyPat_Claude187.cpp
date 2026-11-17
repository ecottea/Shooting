// 爆符「バスガス爆発 バスガス爆発 バスガス爆発」
// バス走行 → ガス漏れ → 火花 → 連鎖爆発 を3サイクル繰り返す弾幕。
// 専用素材は使わず、既存の敵弾(小玉・中玉・大玉・銃弾・鱗弾・菱形弾・中楕円弾・短レーザー)だけで
// バス・ガス・炎・煙を表現する。
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {

    // ============================================================
    //  定数
    // ============================================================
    // 弾の形状 (param_i[1])
    const int BG_SHAPE_SMALL = 0; // 小玉
    const int BG_SHAPE_MEDIUM = 1; // 中玉
    const int BG_SHAPE_LARGE = 2; // 大玉
    const int BG_SHAPE_BULLET = 3; // 銃弾
    const int BG_SHAPE_SCALE = 4; // 鱗弾
    const int BG_SHAPE_DIAMOND = 5; // 菱形弾
    const int BG_SHAPE_OVAL = 6; // 中楕円弾
    const int BG_SHAPE_LASER = 7; // 短レーザー

    // 弾の色
    const int BG_COL_RED = 0;
    const int BG_COL_YELLOW = 1;
    const int BG_COL_GREEN = 2;
    const int BG_COL_CYAN = 3;
    const int BG_COL_WHITE = 6;
    const int BG_COL_BLACK = 7;
    const int BG_COL_ORANGE = 8;

    // 弾の役割 (param_i[0])
    const int BG_ROLE_BUS = 0; // バスの部品: 停止フレームまで一定速度で走り、着火を待つ
    const int BG_ROLE_GAS = 1; // ガス: ゆらゆら沈む。着火を待つ
    const int BG_ROLE_SPARK = 2; // 火花: 敵から着火点へ飛ぶ
    const int BG_ROLE_FRAG = 3; // 着火したバスの破片・火花: 飛び散って重力で落ちる
    const int BG_ROLE_FIREGAS = 4; // 着火したガス: 燃えながら広がり、上昇する
    const int BG_ROLE_FLAME = 5; // 炎: 揺れながら加速上昇
    const int BG_ROLE_SMOKE = 6; // 煙: ゆっくり上昇
    const int BG_ROLE_LINEAR = 7; // 等速直線(閃光リング・自機狙いの破片)

    // パターン全体
    const int    BG_CYCLE_NUM = 3;     // バスガス爆発の回数
    const int    BG_PERIOD = 1100-360;  // 全体の周期(フレーム)。これを過ぎると最初から繰り返す
    const int    BG_SPARK_FRAMES = 50;    // 火花が飛ぶ時間 = バス停止から着火までのフレーム数
    const double BG_BUS_ENTER_L = -102.0; // 左から来るバスの t=0 での中心x (先頭が x=-10 に来る位置)
    const double BG_BUS_ENTER_R = 582.0;  // 右から来るバスの t=0 での中心x (先頭が x=490 に来る位置)
    const int    BG_BUS_PART_MAX = 160;

    // 開始フレーム(周期内)
    const int BG_CYCLE_START[BG_CYCLE_NUM] = { 30, 380-100, 680-160 };

    // ============================================================
    //  データ構造
    // ============================================================
    // バス1台分の設定
    struct sBgBus {
        int    dir; // +1:左→右 / -1:右→左
        double y;   // 車体中心のy
        double tx;  // 停止位置(車体中心のx)
    };

    // 1サイクル分の設定
    struct sBgCycle {
        int     nBus;       // バスの台数
        sBgBus  bus[2];
        int     tStop;      // バスが急停止するフレーム(ShotSetのcount基準)
        int     gasRate;    // バス1台あたり毎フレームのガス発生数
        double  px, py;     // 着火点
        double  waveSpeed;  // 爆発の波面の広がる速さ(px/frame)
        int     ringBig;    // 閃光リング(白 大玉)の数
        int     ringMed;    // 閃光リング(白 中玉)の数
        int     ringScale;  // 閃光リング(橙 鱗弾)の数
        int     aimed;      // 自機狙いの破片(赤 銃弾)の数
        int     flameRate;  // ガス1個が炎を生む確率(%)
        bool    extreme;    // 着火時に extreme の効果音を使うか
    };

    // バスの部品(車体座標: dxは進行方向が正)
    struct sBgPart {
        double dx, dy;
        int    shape;
        int    color;
    };

    const sBgCycle g_bgCycle[BG_CYCLE_NUM] = {
        // 1回目: 左→右、上段。標準
        { 1, { { +1, 130.0, 300.0 }, { 0, 0.0, 0.0 } }, 190, 2, 300.0, 175.0, 4.0, 12, 30, 24,  8, 60, false },
        // 2回目: 右→左、中段。ガスが濃く、速い
        { 1, { { -1, 220.0, 180.0 }, { 0, 0.0, 0.0 } }, 140, 3, 180.0, 270.0, 4.5, 12, 36, 36, 12, 60, false },
        // 3回目: 上下2台が同時に走行し、中央で連鎖爆発
        { 2, { { +1,  90.0, 170.0 }, { -1, 250.0, 310.0 } }, 100, 3, 240.0, 215.0, 5.5, 16, 48, 48, 20, 50, true },
    };

    sBgPart g_bgBusParts[BG_BUS_PART_MAX];
    int     g_bgBusPartNum = 0;
    bool    g_bgBusBuilt = false;

    // ============================================================
    //  ユーティリティ
    // ============================================================
    int BgImg(int shape, int color)
    {
        switch (shape) {
        case BG_SHAPE_SMALL:   return img_enemyShotSmallBall[color];
        case BG_SHAPE_MEDIUM:  return img_enemyShotMediumBall[color];
        case BG_SHAPE_LARGE:   return img_enemyShotLargeBall[color];
        case BG_SHAPE_BULLET:  return img_enemyShotBullet[color];
        case BG_SHAPE_SCALE:   return img_enemyShotScale[color];
        case BG_SHAPE_DIAMOND: return img_enemyShotDiamond[color];
        case BG_SHAPE_OVAL:    return img_enemyShotMediumOval[color];
        default:               return img_enemyShotLaser[color];
        }
    }

    void BgPlaySE(int handle)
    {
        if (CheckSoundMem(handle)) StopSoundMem(handle);
        PlaySoundMem(handle, DX_PLAYTYPE_BACK);
    }

    // 弾を1発追加して返す。vx,vyは param_d[0],[1] に保存する(移動は各役割の更新処理で行う)
    sEnemyShot* BgAddShot(sEnemyShotSet* pSet, double x, double y, int shape, int color,
        double muki, double vx, double vy, int role)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = sqrt(vx * vx + vy * vy);
        pShot->kind = BgImg(shape, color);
        pShot->param_i[0] = role;
        pShot->param_i[1] = shape;
        pShot->param_i[2] = -1; // 着火フレーム
        pShot->param_d[0] = vx;
        pShot->param_d[1] = vy;
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    // ============================================================
    //  バスの形(既存弾の組み合わせ)
    // ============================================================
    void BgAddPart(double dx, double dy, int shape, int color)
    {
        if (g_bgBusPartNum >= BG_BUS_PART_MAX) return;
        sBgPart& part = g_bgBusParts[g_bgBusPartNum++];
        part.dx = dx;
        part.dy = dy;
        part.shape = shape;
        part.color = color;
    }

    // 約180x60pxのバス。描画順は配列順(後ろほど手前)
    void BgBuildBus()
    {
        if (g_bgBusBuilt) return;
        g_bgBusBuilt = true;
        g_bgBusPartNum = 0;

        // 車体の塗装(橙の銃弾を横に2段)
        for (int dx = -84; dx <= 84; dx += 12) {
            BgAddPart(dx, -2.0, BG_SHAPE_BULLET, BG_COL_ORANGE);
            BgAddPart(dx, 12.0, BG_SHAPE_BULLET, BG_COL_ORANGE);
        }
        // 屋根と床(黄の小玉)
        for (int dx = -88; dx <= 88; dx += 8) {
            BgAddPart(dx, -34.0, BG_SHAPE_SMALL, BG_COL_YELLOW);
            BgAddPart(dx, 24.0, BG_SHAPE_SMALL, BG_COL_YELLOW);
        }
        // 前面・背面(黄の小玉)
        for (int dy = -26; dy <= 14; dy += 8) {
            BgAddPart(88.0, dy, BG_SHAPE_SMALL, BG_COL_YELLOW);
            BgAddPart(-88.0, dy, BG_SHAPE_SMALL, BG_COL_YELLOW);
        }
        // 窓(シアンの中楕円弾)
        for (int dx = -72; dx <= 48; dx += 24) {
            BgAddPart(dx, -18.0, BG_SHAPE_OVAL, BG_COL_CYAN);
        }
        // フロントガラス(シアンの中玉)
        BgAddPart(72.0, -22.0, BG_SHAPE_MEDIUM, BG_COL_CYAN);
        BgAddPart(72.0, -8.0, BG_SHAPE_MEDIUM, BG_COL_CYAN);
        // 行先表示(赤の小玉)
        for (int dx = 30; dx <= 78; dx += 8) {
            BgAddPart(dx, -29.0, BG_SHAPE_SMALL, BG_COL_RED);
        }
        // 車輪(黒の大玉)とホイール(白の小玉)
        BgAddPart(-55.0, 28.0, BG_SHAPE_LARGE, BG_COL_BLACK);
        BgAddPart(55.0, 28.0, BG_SHAPE_LARGE, BG_COL_BLACK);
        BgAddPart(-55.0, 28.0, BG_SHAPE_SMALL, BG_COL_WHITE);
        BgAddPart(55.0, 28.0, BG_SHAPE_SMALL, BG_COL_WHITE);
        // ヘッドライト(白の中玉)とテールランプ(赤の中玉)
        BgAddPart(92.0, 10.0, BG_SHAPE_MEDIUM, BG_COL_WHITE);
        BgAddPart(-92.0, 10.0, BG_SHAPE_MEDIUM, BG_COL_RED);
    }

    // バスの走行速度。tStop フレームで tx に停止するように決まる
    double BgBusSpeed(const sBgBus& bus, int tStop)
    {
        double x0 = (bus.dir > 0) ? BG_BUS_ENTER_L : BG_BUS_ENTER_R;
        return fabs(bus.tx - x0) / (double)tStop;
    }

    // フレームtでの車体中心x(tStop以降は停止)
    double BgBusX(const sBgBus& bus, double speed, int t, int tStop)
    {
        int tt = (t < tStop) ? t : tStop;
        double x0 = (bus.dir > 0) ? BG_BUS_ENTER_L : BG_BUS_ENTER_R;
        return x0 + (double)bus.dir * speed * (double)tt;
    }

    // 画面端の出現ラインを越えたか(越えた弾から順に出現させる)
    bool BgInside(int dir, double x)
    {
        return (dir > 0) ? (x >= -10.0) : (x <= 490.0);
    }

    // ============================================================
    //  炎・煙・リング
    // ============================================================
    void BgSpawnFlame(sEnemyShotSet* pSet, double x, double y)
    {
        static const int colTbl[3] = { BG_COL_RED, BG_COL_ORANGE, BG_COL_YELLOW };
        int col = colTbl[GetRand(2)];
        double jx = GetRand(10) - 5.0;
        double jy = GetRand(10) - 5.0;
        double vx = (GetRand(100) - 50) / 100.0 * 0.8;  // -0.4 ～ +0.4
        double vy = -(0.2 + GetRand(60) / 100.0);       // -0.2 ～ -0.8
        sEnemyShot* pShot = BgAddShot(pSet, x + jx, y + jy, BG_SHAPE_SCALE, col, atan2(vy, vx), vx, vy, BG_ROLE_FLAME);
        pShot->param_d[2] = GetRand(628) / 100.0; // 揺れの位相
    }

    void BgSpawnSmoke(sEnemyShotSet* pSet, double px, double py)
    {
        double x = px + (GetRand(180) - 90);
        double y = py + (GetRand(80) - 50);
        double vx = (GetRand(60) - 30) / 100.0;
        double vy = -(0.3 + GetRand(40) / 100.0);
        int shape = (GetRand(9) < 6) ? BG_SHAPE_MEDIUM : BG_SHAPE_SMALL;
        sEnemyShot* pShot = BgAddShot(pSet, x, y, shape, BG_COL_BLACK, atan2(vy, vx), vx, vy, BG_ROLE_SMOKE);
        pShot->param_d[2] = GetRand(628) / 100.0;
    }

    void BgSpawnRing(sEnemyShotSet* pSet, double px, double py, int n, int shape, int color, double speed)
    {
        int off = GetRand(359);
        for (int i = 0; i < n; i++) {
            double a = (off + 360.0 * i / n) / 180.0 * DX_PI;
            BgAddShot(pSet, px, py, shape, color, a, speed * cos(a), speed * sin(a), BG_ROLE_LINEAR);
        }
    }

    // 着火: ガス・バス部品・火花を、燃えながら飛び散る弾に変える
    void BgIgnite(sEnemyShotSet* pSet, sEnemyShot* pShot, const sBgCycle& cy, int t)
    {
        int role = pShot->param_i[0];
        double dx = pShot->x - cy.px;
        double dy = pShot->y - cy.py;
        double ang = atan2(dy, dx);
        if (dx * dx + dy * dy < 4.0) ang = GetRand(359) / 180.0 * DX_PI; // 着火点ちょうどの弾は向きが不定
        ang += (GetRand(40) - 20) / 180.0 * DX_PI;

        double sp;
        if (role == BG_ROLE_GAS) {
            sp = 0.6 + GetRand(140) / 100.0; // 0.6 ～ 2.0
            pShot->param_i[0] = BG_ROLE_FIREGAS;
            if (GetRand(99) < cy.flameRate) BgSpawnFlame(pSet, pShot->x, pShot->y);
        }
        else {
            sp = 1.4 + GetRand(220) / 100.0; // 1.4 ～ 3.6
            pShot->param_i[0] = BG_ROLE_FRAG;
            BgSpawnFlame(pSet, pShot->x, pShot->y);
            BgSpawnFlame(pSet, pShot->x, pShot->y);
        }
        // 短レーザーは爆発の中で長く残ると不自然なので、鱗弾に変える
        if (pShot->param_i[1] == BG_SHAPE_LASER) pShot->param_i[1] = BG_SHAPE_SCALE;

        pShot->param_i[2] = t;
        pShot->param_d[0] = sp * cos(ang);
        pShot->param_d[1] = sp * sin(ang);
        pShot->speed = sp;
        pShot->muki = ang; // 飛んでいく向き
        pShot->kind = BgImg(pShot->param_i[1], BG_COL_YELLOW); // 着火の閃光は黄色から
    }

    // ============================================================
    //  弾幕本体: バス・ガス・爆発
    //  ShotSet.kind = サイクル番号(0〜2)
    // ============================================================
    void ShotBusGas(sEnemyShotSet* pEnemyShotSet)
    {
        const sBgCycle& cy = g_bgCycle[pEnemyShotSet->kind];
        const int t = pEnemyShotSet->count;
        const int tStop = cy.tStop;
        const int tIgn = tStop + BG_SPARK_FRAMES; // 着火フレーム
        const bool burning = (t >= tIgn);
        const double waveR = burning ? (double)(t - tIgn) * cy.waveSpeed : -1.0; // 爆発の波面半径

        BgBuildBus();

        // ---------- 既存の弾の更新 ----------
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            const int role = pShot->param_i[0];

            switch (role) {
            case BG_ROLE_BUS:
                // 停止フレームまで一定速度。停止後は着火を待つ
                if (t <= tStop) pShot->x += pShot->param_d[0];
                break;

            case BG_ROLE_SPARK:
                pShot->x += pShot->param_d[0];
                pShot->y += pShot->param_d[1];
                break;

            case BG_ROLE_GAS: {
                // 減速しつつ、ゆらゆら揺れながら沈んでいく(LPガスは空気より重い)
                double vx = pShot->param_d[0] * 0.985;
                double vy = pShot->param_d[1] + (0.40 - pShot->param_d[1]) * 0.015;
                pShot->param_d[0] = vx;
                pShot->param_d[1] = vy;
                double sx = pShot->param_d[3] * cos(pShot->param_d[2] + pShot->count * 0.06);
                double sy = pShot->param_d[3] * 0.5 * sin(pShot->param_d[2] * 1.3 + pShot->count * 0.05);
                pShot->x += vx + sx;
                pShot->y += vy + sy;
                pShot->muki = atan2(vy + sy, vx + sx);
                break;
            }

            case BG_ROLE_FRAG: {
                // 黄 → 橙 → 赤 と燃え、重力で落ちる
                int age = t - pShot->param_i[2];
                if (age == 8)  pShot->kind = BgImg(pShot->param_i[1], BG_COL_ORANGE);
                if (age == 22) pShot->kind = BgImg(pShot->param_i[1], BG_COL_RED);
                double vx = pShot->param_d[0] * 0.988;
                double vy = pShot->param_d[1] * 0.988 + 0.03;
                pShot->param_d[0] = vx;
                pShot->param_d[1] = vy;
                pShot->x += vx;
                pShot->y += vy;
                pShot->muki = atan2(vy, vx);
                break;
            }

            case BG_ROLE_FIREGAS: {
                // 燃えるガス: 広がって減速しながら、熱で上昇していく
                int age = t - pShot->param_i[2];
                if (age == 6)  pShot->kind = BgImg(pShot->param_i[1], BG_COL_ORANGE);
                if (age == 20) pShot->kind = BgImg(pShot->param_i[1], BG_COL_RED);
                double vx = pShot->param_d[0] * 0.982;
                double vy = pShot->param_d[1] * 0.982 - 0.025;
                pShot->param_d[0] = vx;
                pShot->param_d[1] = vy;
                pShot->x += vx;
                pShot->y += vy;
                pShot->muki = atan2(vy, vx);
                break;
            }

            case BG_ROLE_FLAME: {
                // 炎: 揺れながら上向きに加速
                double vx = pShot->param_d[0];
                double vy = pShot->param_d[1] - 0.03;
                if (vy < -3.2) vy = -3.2;
                pShot->param_d[1] = vy;
                double sway = 0.35 * sin(pShot->param_d[2] + pShot->count * 0.15);
                pShot->x += vx + sway;
                pShot->y += vy;
                pShot->muki = atan2(vy, vx + sway);
                break;
            }

            case BG_ROLE_SMOKE: {
                // 煙: ゆっくり上昇し、少しずつ加速
                double vx = pShot->param_d[0];
                double vy = pShot->param_d[1] - 0.004;
                if (vy < -2.0) vy = -2.0;
                pShot->param_d[1] = vy;
                double sway = 0.25 * sin(pShot->param_d[2] + pShot->count * 0.05);
                pShot->x += vx + sway;
                pShot->y += vy;
                pShot->muki = atan2(vy, vx + sway);
                break;
            }

            case BG_ROLE_LINEAR:
                pShot->x += pShot->param_d[0];
                pShot->y += pShot->param_d[1];
                break;
            }

            // 爆発の波面に触れたら着火(連鎖爆発)
            if (burning && (role == BG_ROLE_BUS || role == BG_ROLE_GAS || role == BG_ROLE_SPARK)) {
                double dx = pShot->x - cy.px;
                double dy = pShot->y - cy.py;
                double r = waveR + 4.0;
                if (dx * dx + dy * dy <= r * r) {
                    BgIgnite(pEnemyShotSet, pShot, cy, t);
                }
            }
            pShot = pShot->next;
        }

        // ---------- バスの出現(画面端を越えた部品から順に出す) ----------
        if (t <= tStop) {
            const double busMuki0 = 0.0;
            for (int b = 0; b < cy.nBus; b++) {
                const sBgBus& bus = cy.bus[b];
                const double speed = BgBusSpeed(bus, tStop);
                const double busX = BgBusX(bus, speed, t, tStop);
                const double busXPrev = (t > 0) ? BgBusX(bus, speed, t - 1, tStop) : 0.0;
                const double muki = (bus.dir > 0) ? busMuki0 : DX_PI;
                for (int i = 0; i < g_bgBusPartNum; i++) {
                    const sBgPart& part = g_bgBusParts[i];
                    double xNow = busX + (double)bus.dir * part.dx;
                    bool inNow = BgInside(bus.dir, xNow);
                    bool inPrev = false;
                    if (t > 0) inPrev = BgInside(bus.dir, busXPrev + (double)bus.dir * part.dx);
                    if (inNow && !inPrev) {
                        BgAddShot(pEnemyShotSet, xNow, bus.y + part.dy, part.shape, part.color,
                            muki, (double)bus.dir * speed, 0.0, BG_ROLE_BUS);
                    }
                }
            }
        }

        // ---------- ガス漏れ ----------
        if (t >= 10 && t < tIgn - 10) {
            for (int b = 0; b < cy.nBus; b++) {
                const sBgBus& bus = cy.bus[b];
                const double speed = BgBusSpeed(bus, tStop);
                const double busX = BgBusX(bus, speed, t, tStop);
                for (int k = 0; k < cy.gasRate; k++) {
                    double x, y, vx, vy;
                    if (GetRand(2) == 0) {
                        // 後部(マフラー付近)から
                        x = busX - (double)bus.dir * 95.0;
                        y = bus.y + 10.0 + (GetRand(20) - 10);
                        vx = -(double)bus.dir * (0.6 + GetRand(80) / 100.0);
                        vy = 0.05 + GetRand(10) / 100.0;
                    }
                    else {
                        // 底面から
                        x = busX + (double)bus.dir * (GetRand(180) - 90);
                        y = bus.y + 50.0 + GetRand(10);
                        vx = (GetRand(60) - 30) / 100.0;
                        vy = 0.10 + GetRand(30) / 100.0;
                    }
                    int shape = (GetRand(3) == 0) ? BG_SHAPE_MEDIUM : BG_SHAPE_SMALL;
                    double phase = GetRand(628) / 100.0;
                    double amp = 0.10 + GetRand(25) / 100.0;
                    if (x < 0.0 || x > 480.0 || y > 480.0) continue; // 画面外には出さない
                    sEnemyShot* pGas = BgAddShot(pEnemyShotSet, x, y, shape, BG_COL_GREEN,
                        atan2(vy, vx), vx, vy, BG_ROLE_GAS);
                    pGas->param_d[2] = phase;
                    pGas->param_d[3] = amp;
                }
            }
        }

        // ---------- 予告(バス急停止 + 火花発射) ----------
        if (t == tStop) {
            BgPlaySE(sound_enemyCharge);
            double sx = enemy.x;
            double sy = enemy.y + 10.0;
            double vx = (cy.px - sx) / (double)BG_SPARK_FRAMES;
            double vy = (cy.py - sy) / (double)BG_SPARK_FRAMES;
            double ang = atan2(vy, vx);
            BgAddShot(pEnemyShotSet, sx, sy, BG_SHAPE_LASER, BG_COL_ORANGE, ang, vx, vy, BG_ROLE_SPARK);
            BgAddShot(pEnemyShotSet, sx, sy, BG_SHAPE_MEDIUM, BG_COL_WHITE, ang, vx, vy, BG_ROLE_SPARK);
        }

        // ---------- 着火の瞬間: 閃光リングと自機狙いの破片 ----------
        if (t == tIgn) {
            BgPlaySE(cy.extreme ? sound_enemyShot_extreme : sound_enemyShot_heavy);
            BgSpawnRing(pEnemyShotSet, cy.px, cy.py, cy.ringBig, BG_SHAPE_LARGE, BG_COL_WHITE, 2.4);
            BgSpawnRing(pEnemyShotSet, cy.px, cy.py, cy.ringMed, BG_SHAPE_MEDIUM, BG_COL_WHITE, 3.2);
            BgSpawnRing(pEnemyShotSet, cy.px, cy.py, cy.ringScale, BG_SHAPE_SCALE, BG_COL_ORANGE, 4.0);
            double aim = atan2(player.y - cy.py, player.x - cy.px);
            for (int i = 0; i < cy.aimed; i++) {
                double a = aim + (GetRand(60) - 30) / 180.0 * DX_PI;
                double sp = 3.0 + GetRand(200) / 100.0;
                BgAddShot(pEnemyShotSet, cy.px, cy.py, BG_SHAPE_BULLET, BG_COL_RED, a,
                    sp * cos(a), sp * sin(a), BG_ROLE_LINEAR);
            }
        }

        // ---------- 爆発が広がっている間の効果音 ----------
        if (t > tIgn && t < tIgn + 40 && (t - tIgn) % 8 == 4) {
            BgPlaySE(sound_enemyShot_medium);
        }

        // ---------- 黒煙(着火の少し後から毎フレーム2発) ----------
        if (t >= tIgn + 4 && t < tIgn + 44) {
            BgSpawnSmoke(pEnemyShotSet, cy.px, cy.py);
            BgSpawnSmoke(pEnemyShotSet, cy.px, cy.py);
        }
    }

    // ShotSet を1つ作ってリストに登録する(kind = サイクル番号)
    void BgCreateShotSet(int cycleIdx)
    {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBusGas;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = cycleIdx;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

} // namespace

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_BasuGasuBakuhatsu_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.maxHp = enemy.hp = 200;
    }
    // 画面上部をゆったり左右に揺れる
    enemy.x = 240.0 + 70.0 * sin(count * 0.015);
    enemy.y = 40.0 + 8.0 * sin(count * 0.04);

    // 周期内の経過フレーム。BG_CYCLE_START のタイミングで各サイクルを開始する
    int f = (count - 1) % BG_PERIOD;
    for (int i = 0; i < BG_CYCLE_NUM; i++) {
        if (f == BG_CYCLE_START[i]) BgCreateShotSet(i);
    }
}