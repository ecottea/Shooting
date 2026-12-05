// enemyPat_magicCircle.cpp
// 弾幕「五芒星結界・陣解（ごぼうせいけっかい・じんかい）」
//
// 敵弾だけで魔法陣（二重円＋五芒星＋ルーン＋回転する核）を描き、
// 詠唱（回転）の後、時計の針が通過した順に陣が崩壊して弾幕へ変わる。
//
// 【流れ（ShotSet の count を T とする）】
//   T=   0〜150 : 展開。敵中心から弾が放射状に広がり、各パーツの位置で停止（＝陣の部品になる）
//   T= 150〜360 : 詠唱。陣が回転（外円・星・ルーンは時計回り、内円は逆回り、核は高速）。
//                 中心から自機狙いの詠唱弾が飛んでくる
//   T= 360〜510 : 崩壊。12時から時計回りに回る「針」が通過した部位から順に解放される
//   T= 400      : 核の風車が6方向へ放射 → 減速 → 反転して戻ってくる
//   T= 520      : 宝珠が解放され、星形に歪んだ全方位リングが画面全体へ広がる（締め）
//
// 【設計メモ】
//   ・陣の各弾は「回転系のローカル座標(lx,ly)」を持ち、毎フレーム位置を計算する（展開中も回転中も同じ式）
//   ・解放された瞬間から速度ベクトル方式（x += speed*cos(muki)）に切り替わる
//   ・GetRand は使用していない（完全に決定論的なのでリプレイ安全）
//   ・count, pEnemyShotSet->count, pEnemyShot->count のインクリメントと画面外弾の消去はメインルーチン側
//   ・全ての弾で muki をその状況に最も適した向き（陣の部品としての向き／進行方向）に設定している
//
// 【sEnemyShot::param の使い方】
//   param_i[0]: 役割(MC_ROLE_*)  [1]: 回転グループ  [2]: 状態(0=陣の一部, 1=解放済み)
//   param_i[3]: 解放フレーム(T)  [4]: 解放を開始したフレーム(T)
//   param_d[0],[1]: 回転系ローカル座標(lx,ly)   [2]: 陣の中での向き(回転角を足して muki にする)
//   param_d[3],[4]: 役割ごとの補助値（LINE: 法線角/扇の振れ幅, TICK: 狙いのぶれ, RUNE: 自転の基準角）
//   param_d[5],[6]: 展開開始フレーム / 展開にかけるフレーム数
//   ※ MC_ROLE_FREE（解放後に追加生成する弾）は param_d[3]=旋回量/F, [4]=加速度/F, [5]=速度の上限(下限)

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  定数
// ============================================================
static const double MC_CENTER_X = 240.0;   // 魔法陣の中心（ゲーム画面は 480x480）
static const double MC_CENTER_Y = 220.0;

static const double MC_R_OUTER = 170.0;                // 外円・五芒星の外接円
static const double MC_R_TICK = 183.0;                // 外円の刻み（鱗弾）
static const double MC_R_INNER = 120.0;                // 内円
static const double MC_R_NODE = MC_R_OUTER * 0.381966; // 五芒星の凹み（線の交点）の半径
static const double MC_R_RUNE_A = 133.0;                // ルーン（カード弾）内側
static const double MC_R_RUNE_B = 152.0;                // ルーン（カード弾）外側
static const double MC_R_BLADE_A = 36.0;                 // 核の風車 内側
static const double MC_R_BLADE_B = 52.0;                 // 核の風車 外側

static const int MC_NUM_OUTER = 96;   // 外円の小玉
static const int MC_NUM_TICK = 36;   // 刻みの鱗弾
static const int MC_NUM_INNER = 60;   // 内円の菱形弾
static const int MC_NUM_LINE = 28;   // 五芒星の1本あたりの小玉
static const int MC_NUM_STAR = 5;    // 五芒星の頂点数・線の数

// 回転グループ
enum {
    MC_GRP_OUTER = 0,   // 外円・刻み・五芒星・ルーン
    MC_GRP_INNER,       // 内円
    MC_GRP_CORE,        // 核の風車・宝珠
    MC_GRP_NUM
};
// 各グループの角速度[rad/frame]（画面は y 下向きなので、正が時計回り）
static const double MC_OMEGA[MC_GRP_NUM] = { 0.0045, -0.0065, 0.022 };

// 弾の役割
enum {
    MC_ROLE_OUTER = 0,  // 外円
    MC_ROLE_TICK,       // 外円の刻み
    MC_ROLE_INNER,      // 内円
    MC_ROLE_LINE,       // 五芒星の線
    MC_ROLE_TIP,        // 五芒星の頂点
    MC_ROLE_NODE,       // 五芒星の内側交点
    MC_ROLE_RUNE,       // ルーン文字
    MC_ROLE_BLADE,      // 核の風車
    MC_ROLE_JEWEL,      // 中心の宝珠
    MC_ROLE_FREE        // 解放後に追加生成される弾
};

// タイムライン（ShotSet の count 基準）
static const int MC_PRE = 60;    // 敵が中心へ移動する準備時間（ShotSet 生成前）
static const int MC_REL_START = 360;   // 崩壊の開始
static const int MC_REL_SPAN = 120;   // 針が一周する時間
static const int MC_BLADE_REL = 400;   // 核の風車の放射
static const int MC_FINAL = 520;   // 宝珠の解放（締め）
static const int MC_CYCLE = MC_PRE + MC_FINAL + 200; // 繰り返し周期（敵本体側）

// ============================================================
//  ユーティリティ
// ============================================================

// 自機狙いの角度
static double MC_Aim(double fromX, double fromY)
{
    return atan2(player.y - fromY, player.x - fromX);
}

static double MC_CapMax(double v, double limit)
{
    return (v > limit) ? limit : v;
}

// 五芒星の頂点 k の角度（k=0 が真上、時計回りに 72 度ずつ）
static double MC_StarAngle(int k)
{
    return -DX_PI / 2.0 + 2.0 * DX_PI * (double)k / (double)MC_NUM_STAR;
}

// 回転グループ group における、フレーム frame の回転角
static double MC_GroupAngle(int group, int frame)
{
    return MC_OMEGA[group] * (double)frame;
}

// 「時計の針」が bullet の位置を通過するフレームを返す。
// thetaLocal: 回転系での極角（T=0 時点）、group: 回転グループ。
// 針は 12 時の方向から時計回りに MC_REL_SPAN フレームで一周する。
static int MC_HandFrame(double thetaLocal, int group)
{
    // 解放時（針が通る頃）のワールド角を概算する
    double a = thetaLocal + MC_OMEGA[group] * ((double)MC_REL_START + MC_REL_SPAN * 0.5);
    double h = fmod(a + DX_PI / 2.0, 2.0 * DX_PI);
    if (h < 0.0) h += 2.0 * DX_PI;
    return MC_REL_START + (int)(h / (2.0 * DX_PI) * MC_REL_SPAN);
}

// ShotSet のリスト末尾に弾を1つ追加（muki は必ず指定する）
static sEnemyShot* MC_AddShot(sEnemyShotSet* pSet, int kind, double x, double y, double muki, double speed)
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

// 陣の部品となる弾を追加（中心から startFrame に生成され、dur フレームかけて所定位置へ広がる）
static sEnemyShot* MC_AddFormation(sEnemyShotSet* pSet, int kind, int role, int group,
    double lx, double ly, double localMuki,
    int startFrame, int dur, int releaseFrame)
{
    sEnemyShot* pShot = MC_AddShot(pSet, kind, pSet->x, pSet->y,
        localMuki + MC_GroupAngle(group, startFrame), 0.0);
    pShot->param_i[0] = role;
    pShot->param_i[1] = group;
    pShot->param_i[2] = 0;
    pShot->param_i[3] = releaseFrame;
    pShot->param_d[0] = lx;
    pShot->param_d[1] = ly;
    pShot->param_d[2] = localMuki;
    pShot->param_d[5] = (double)startFrame;
    pShot->param_d[6] = (double)dur;
    return pShot;
}

// 解放後の追加弾（等速／加速／旋回）。limit は加速時の速度上限（減速時は下限）
static void MC_AddFree(sEnemyShotSet* pSet, int kind, double x, double y, double muki, double speed,
    double turn, double accel, double limit)
{
    sEnemyShot* pShot = MC_AddShot(pSet, kind, x, y, muki, speed);
    pShot->param_i[0] = MC_ROLE_FREE;
    pShot->param_i[2] = 1;
    pShot->param_i[4] = pSet->count;
    pShot->param_d[3] = turn;
    pShot->param_d[4] = accel;
    pShot->param_d[5] = limit;
}

// ============================================================
//  展開（陣の生成スケジュール）
// ============================================================
static void MC_SpawnFormation(sEnemyShotSet* pSet, int T)
{
    // ---- 外円（小玉・青）96発。T=0 に一斉に放射 ----
    if (T == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        for (int i = 0; i < MC_NUM_OUTER; i++) {
            double th = 2.0 * DX_PI * i / MC_NUM_OUTER;
            int rel = MC_HandFrame(th, MC_GRP_OUTER);
            MC_AddFormation(pSet, img_enemyShotSmallBall[4], MC_ROLE_OUTER, MC_GRP_OUTER,
                MC_R_OUTER * cos(th), MC_R_OUTER * sin(th), th + DX_PI / 2.0,
                0, 90, rel);
        }
    }

    // ---- 内円（菱形弾・シアン）60発。外円と逆回転 ----
    if (T == 20) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        for (int i = 0; i < MC_NUM_INNER; i++) {
            double th = 2.0 * DX_PI * i / MC_NUM_INNER;
            int rel = MC_HandFrame(th, MC_GRP_INNER) + 12;
            // 内円は反時計回りに回るので、菱形弾は反時計回りの接線方向を向ける
            MC_AddFormation(pSet, img_enemyShotDiamond[3], MC_ROLE_INNER, MC_GRP_INNER,
                MC_R_INNER * cos(th), MC_R_INNER * sin(th), th - DX_PI / 2.0,
                20, 80, rel);
        }
    }

    // ---- 五芒星の線（小玉・白）。線ごとに時間差で「描かれていく」 ----
    if (T == 30) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
    }
    for (int k = 0; k < MC_NUM_STAR; k++) {
        int j = T - (30 + 8 * k);
        if (j < 0 || j >= MC_NUM_LINE) continue;

        // 線 k は 頂点 k と 頂点 k+2 を結ぶ
        double a0 = MC_StarAngle(k);
        double a1 = MC_StarAngle(k + 2);
        double x0 = MC_R_OUTER * cos(a0), y0 = MC_R_OUTER * sin(a0);
        double x1 = MC_R_OUTER * cos(a1), y1 = MC_R_OUTER * sin(a1);
        double f = ((double)j + 0.5) / (double)MC_NUM_LINE;
        double lineAngle = atan2(y1 - y0, x1 - x0);
        double normalAngle = MC_StarAngle(k + 1);       // 線の外向き法線（線の中点の方向）
        int rel = MC_HandFrame(normalAngle, MC_GRP_OUTER) + j;

        sEnemyShot* pShot = MC_AddFormation(pSet, img_enemyShotSmallBall[6], MC_ROLE_LINE, MC_GRP_OUTER,
            x0 + (x1 - x0) * f, y0 + (y1 - y0) * f, lineAngle,
            T, 60, rel);
        pShot->param_d[3] = normalAngle;                // 解放時の基準方向（ローカル）
        pShot->param_d[4] = (f - 0.5) * 0.80;           // 扇状に広げるための振れ幅
    }

    // ---- 外円の刻み（鱗弾・マゼンタ）36発。中心向き ----
    if (T == 50) {
        for (int i = 0; i < MC_NUM_TICK; i++) {
            double th = 2.0 * DX_PI * i / MC_NUM_TICK;
            int rel = MC_HandFrame(th, MC_GRP_OUTER);
            sEnemyShot* pShot = MC_AddFormation(pSet, img_enemyShotScale[5], MC_ROLE_TICK, MC_GRP_OUTER,
                MC_R_TICK * cos(th), MC_R_TICK * sin(th), th + DX_PI,
                50, 70, rel);
            pShot->param_d[3] = (double)((i % 5) - 2) * 0.05;   // 狙いに入れる決定論的なぶれ
        }
    }

    // ---- 五芒星の頂点（大玉・赤）5発 ----
    if (T == 60) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        for (int k = 0; k < MC_NUM_STAR; k++) {
            double a = MC_StarAngle(k);
            int rel = MC_HandFrame(a, MC_GRP_OUTER) + 8;
            MC_AddFormation(pSet, img_enemyShotLargeBall[0], MC_ROLE_TIP, MC_GRP_OUTER,
                MC_R_OUTER * cos(a), MC_R_OUTER * sin(a), a,
                60, 70, rel);
        }
    }

    // ---- 五芒星の内側交点（中玉・黄）5発 ----
    if (T == 70) {
        for (int k = 0; k < MC_NUM_STAR; k++) {
            double a = MC_StarAngle(k) + DX_PI / (double)MC_NUM_STAR;   // 頂点と頂点の間（凹みの方向）
            int rel = MC_HandFrame(a, MC_GRP_OUTER) + 4;
            MC_AddFormation(pSet, img_enemyShotMediumBall[1], MC_ROLE_NODE, MC_GRP_OUTER,
                MC_R_NODE * cos(a), MC_R_NODE * sin(a), a,
                70, 60, rel);
        }
    }

    // ---- ルーン（カード弾・橙）10枚＝5組。星の凹みの外側に2枚1組 ----
    if (T == 80) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        for (int m = 0; m < MC_NUM_STAR; m++) {
            double a = MC_StarAngle(m) + DX_PI / (double)MC_NUM_STAR;
            for (int c = 0; c < 2; c++) {
                double r = (c == 0) ? MC_R_RUNE_A : MC_R_RUNE_B;
                double localMuki = (c == 0) ? a : a + DX_PI / 2.0;     // 1枚は放射方向、もう1枚は接線方向
                int rel = MC_HandFrame(a, MC_GRP_OUTER) + 8 * c;
                MC_AddFormation(pSet, img_enemyShotCard[8], MC_ROLE_RUNE, MC_GRP_OUTER,
                    r * cos(a), r * sin(a), localMuki,
                    80, 60, rel);
            }
        }
    }

    // ---- 核の風車（中楕円弾・緑）12発＝6枚羽根×2 ----
    if (T == 100) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        for (int s = 0; s < 6; s++) {
            double a = -DX_PI / 2.0 + DX_PI / 3.0 * s;
            for (int c = 0; c < 2; c++) {
                double r = (c == 0) ? MC_R_BLADE_A : MC_R_BLADE_B;
                MC_AddFormation(pSet, img_enemyShotMediumOval[2], MC_ROLE_BLADE, MC_GRP_CORE,
                    r * cos(a), r * sin(a), a,
                    100, 50, MC_BLADE_REL);
            }
        }
    }

    // ---- 中心の宝珠（大玉・白）1発 ----
    if (T == 110) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        MC_AddFormation(pSet, img_enemyShotLargeBall[6], MC_ROLE_JEWEL, MC_GRP_CORE,
            0.0, 0.0, 0.0,
            110, 1, MC_FINAL);
    }
}

// ============================================================
//  詠唱弾（詠唱中に中心から飛んでくる自機狙い）
// ============================================================
static void MC_ChantVolley(sEnemyShotSet* pSet, int T)
{
    if (T >= 170 && T < 350 && (T % 30) == 20) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        double aim = MC_Aim(pSet->x, pSet->y);
        for (int n = -3; n <= 3; n++) {
            MC_AddFree(pSet, img_enemyShotSmallBall[2], pSet->x, pSet->y,
                aim + n * 0.20, 1.7, 0.0, 0.0, 0.0);
        }
    }
}

// ============================================================
//  解放（陣の一部 → 通常の弾）
// ============================================================
static void MC_StartRelease(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    int T = pSet->count;
    pShot->param_i[2] = 1;
    pShot->param_i[4] = T;

    // 現在位置の中心からの極角（時計回りが正）
    double polar = atan2(pShot->y - pSet->y, pShot->x - pSet->x);

    switch (pShot->param_i[0]) {
    case MC_ROLE_OUTER:
        // 時計回りの接線方向へ。外円がほどけて大きな渦になる
        pShot->muki = polar + DX_PI / 2.0;
        pShot->speed = 0.8;
        break;

    case MC_ROLE_INNER:
        // 反時計回りの接線方向へ。外円と逆向きの渦
        pShot->muki = polar - DX_PI / 2.0;
        pShot->speed = 0.9;
        break;

    case MC_ROLE_TICK:
        // 外側から自機へ収束する狙い弾
        pShot->muki = MC_Aim(pShot->x, pShot->y) + pShot->param_d[3];
        pShot->speed = 1.0;
        break;

    case MC_ROLE_LINE:
        // 線の外向き法線方向へ、扇状に剥がれる
        pShot->muki = pShot->param_d[3] + MC_GroupAngle(pShot->param_i[1], T) + pShot->param_d[4];
        pShot->speed = 0.8;
        break;

    case MC_ROLE_TIP: {
        // 本命の狙い弾。同時に周囲へ小玉の7way×3層を撒く
        double aim = MC_Aim(pShot->x, pShot->y);
        pShot->muki = aim;
        pShot->speed = 1.6;
        StopAndPlaySoundMem(sound_enemyShot_extreme);
        static const int fanColor[3] = { 1, 8, 0 };   // 黄・橙・赤
        for (int layer = 0; layer < 3; layer++) {
            double sp = 1.8 + 0.6 * layer;
            for (int n = -3; n <= 3; n++) {
                double ang = aim + n * 0.12 + (layer % 2) * 0.06;
                MC_AddFree(pSet, img_enemyShotSmallBall[fanColor[layer]], pShot->x, pShot->y,
                    ang, sp, 0.0, 0.0, 0.0);
            }
        }
        break;
    }

    case MC_ROLE_NODE:
        // 内側の交点は中心から外へ放射
        pShot->muki = polar;
        pShot->speed = 1.0;
        break;

    case MC_ROLE_RUNE:
        // その場で停止して自転を始める（自転後に自機へ飛ぶ）
        pShot->speed = 0.0;
        pShot->param_d[3] = pShot->muki;   // 自転の基準角
        break;

    case MC_ROLE_BLADE:
        // 風車の羽根は現在の向き（放射方向）へ飛び出す
        pShot->speed = 2.6;
        break;

    case MC_ROLE_JEWEL: {
        // 締め：宝珠が放たれ、全方位リングが画面全体へ広がる
        StopAndPlaySoundMem(sound_enemyShot_extreme);
        pShot->muki = MC_Aim(pShot->x, pShot->y);
        pShot->speed = 0.5;

        // リングA：大玉 10発（赤・橙）
        for (int i = 0; i < 10; i++) {
            double th = 2.0 * DX_PI * i / 10.0 + DX_PI / 10.0;
            MC_AddFree(pSet, img_enemyShotLargeBall[(i % 2 == 0) ? 0 : 8], pShot->x, pShot->y,
                th, 1.6, 0.0, 0.0, 0.0);
        }
        // リングB：中玉 40発×2層。速度を5回対称に変調して五芒星形に広がる（頂点が真上）。
        //          2層目は半ピッチずらして速度を上げ、時間とともに星が二重になる
        //          ※ 隙間が潰れて避けられなくならないよう、1層あたり40発に抑えている
        for (int layer = 0; layer < 2; layer++) {
            for (int i = 0; i < 40; i++) {
                double th = 2.0 * DX_PI * (i + 0.5 * layer) / 40.0;
                double base = (layer == 0) ? 2.0 : 2.5;
                double sp = base * (1.0 + 0.30 * cos(5.0 * (th + DX_PI / 2.0)));
                MC_AddFree(pSet, img_enemyShotMediumBall[(layer == 0) ? 1 : 6], pShot->x, pShot->y,
                    th, sp, 0.0, 0.0, 0.0);
            }
        }
        // リングC：小玉 60発。6回対称に変調しつつ時計回りに旋回
        for (int i = 0; i < 60; i++) {
            double th = 2.0 * DX_PI * i / 60.0 + DX_PI / 60.0;
            double sp = 2.7 * (1.0 + 0.22 * cos(6.0 * (th + DX_PI / 2.0)));
            MC_AddFree(pSet, img_enemyShotSmallBall[(i % 2 == 0) ? 3 : 4], pShot->x, pShot->y,
                th, sp, 0.0035, 0.0, 0.0);
        }
        break;
    }

    default:
        break;
    }
}

// ============================================================
//  陣の一部の更新（展開中・回転中）
// ============================================================
static void MC_UpdateFormation(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    int T = pSet->count;

    // 展開の進行度（イーズアウト）
    double u = ((double)T - pShot->param_d[5]) / pShot->param_d[6];
    if (u < 0.0) u = 0.0;
    if (u > 1.0) u = 1.0;
    double s = 1.0 - (1.0 - u) * (1.0 - u);

    double a = MC_GroupAngle(pShot->param_i[1], T);
    double c = cos(a), sn = sin(a);
    double lx = pShot->param_d[0], ly = pShot->param_d[1];

    double nx = pSet->x + s * (lx * c - ly * sn);
    double ny = pSet->y + s * (lx * sn + ly * c);

    // speed は実際の移動量に同期させておく
    pShot->speed = sqrt((nx - pShot->x) * (nx - pShot->x) + (ny - pShot->y) * (ny - pShot->y));
    pShot->x = nx;
    pShot->y = ny;
    pShot->muki = pShot->param_d[2] + a;   // 陣の部品としての向き
}

// ============================================================
//  解放後の更新
// ============================================================
static void MC_UpdateReleased(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    int T = pSet->count;
    int age = T - pShot->param_i[4];

    switch (pShot->param_i[0]) {
    case MC_ROLE_OUTER:
        pShot->speed = MC_CapMax(0.8 + 0.026 * age, 3.4);
        if (age < 300) pShot->muki += 0.0085;      // 時計回りに旋回しながら加速＝外へ膨らむ渦
        break;

    case MC_ROLE_INNER:
        pShot->speed = MC_CapMax(0.9 + 0.030 * age, 3.6);
        if (age < 300) pShot->muki -= 0.0095;      // 反時計回りの渦
        break;

    case MC_ROLE_TICK:
        pShot->speed = MC_CapMax(1.0 + 0.030 * age, 3.2);
        break;

    case MC_ROLE_LINE:
        pShot->speed = MC_CapMax(0.8 + 0.022 * age, 3.0);
        break;

    case MC_ROLE_TIP:
        pShot->speed = MC_CapMax(1.6 + 0.012 * age, 2.6);
        break;

    case MC_ROLE_NODE:
        pShot->speed = MC_CapMax(1.0 + 0.030 * age, 2.8);
        break;

    case MC_ROLE_RUNE:
        if (age < 40) {
            // 停止したままゆっくり自転（muki で自転を表現）
            pShot->speed = 0.0;
            pShot->muki = pShot->param_d[3] + 0.18 * age;
        }
        else {
            if (age == 40) pShot->muki = MC_Aim(pShot->x, pShot->y);   // 自機へ向き直る
            pShot->speed = MC_CapMax(0.5 + 0.05 * (age - 40), 4.0);
        }
        break;

    case MC_ROLE_BLADE:
        if (age < 60) {
            pShot->speed = 2.6 * (1.0 - age / 60.0);   // 減速
        }
        else {
            if (age == 60) pShot->muki += DX_PI;       // 反転
            pShot->speed = MC_CapMax(0.045 * (age - 60), 3.4);
        }
        break;

    case MC_ROLE_JEWEL:
        pShot->speed = MC_CapMax(0.5 + 0.015 * age, 2.4);
        break;

    case MC_ROLE_FREE:
        pShot->muki += pShot->param_d[3];
        pShot->speed += pShot->param_d[4];
        if (pShot->param_d[4] > 0.0 && pShot->speed > pShot->param_d[5]) pShot->speed = pShot->param_d[5];
        if (pShot->param_d[4] < 0.0 && pShot->speed < pShot->param_d[5]) pShot->speed = pShot->param_d[5];
        break;

    default:
        break;
    }

    pShot->x += pShot->speed * cos(pShot->muki);
    pShot->y += pShot->speed * sin(pShot->muki);
}

// ============================================================
//  弾幕：五芒星結界・陣解（ShotSet 1つで全体を管理）
// ============================================================
static void ShotMagicCircle(sEnemyShotSet* pEnemyShotSet)
{
    int T = pEnemyShotSet->count;

    MC_SpawnFormation(pEnemyShotSet, T);
    MC_ChantVolley(pEnemyShotSet, T);

    // 崩壊の開始合図
    if (T == MC_REL_START) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[2] == 0) {
            if (T >= pShot->param_i[3]) {
                MC_StartRelease(pEnemyShotSet, pShot);   // 解放フレームに達した
            }
            else {
                MC_UpdateFormation(pEnemyShotSet, pShot);
                pShot = pShot->next;
                continue;
            }
        }
        MC_UpdateReleased(pEnemyShotSet, pShot);
        pShot = pShot->next;
    }

    // 全ての生成が終わったら、弾が全て消えた時点でShotSetも消えるようにする
    if (T == MC_FINAL + 1) {
        pEnemyShotSet->alive = 0;
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_MagicCircle_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
    }

    int t = (count - 1) % MC_CYCLE;

    // 魔法陣の中心へ移動
    if (t < MC_PRE) {
        enemy.x += (MC_CENTER_X - enemy.x) * 0.09;
        enemy.y += (MC_CENTER_Y - enemy.y) * 0.09;
    }

    // 予告音
    if (t == 20) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // 魔法陣の展開開始
    if (t == MC_PRE) {
        enemy.x = MC_CENTER_X;
        enemy.y = MC_CENTER_Y;

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMagicCircle;
        pEnemyShotSet->x = MC_CENTER_X;
        pEnemyShotSet->y = MC_CENTER_Y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999;   // フェーズ間で弾がゼロになっても削除されないように（終盤で0に戻す）

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}