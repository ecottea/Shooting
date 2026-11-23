//=============================================================================
//  東方幸禄演風弾幕  夢幻「幻光天極」
//-----------------------------------------------------------------------------
//  【基本パターン】(一辺300pxの正三角形)
//    ・各辺の向きに沿って菱形弾を等間隔(30px間隔・1辺9個)に配置する
//    ・楕円弾3個が辺に沿って低速で移動する(三角形の周を周回)
//    ・大玉3個が三角形の内部を遅めに移動し、弾の中心が辺に達したら鏡面反射する
//
//  【弾幕全体の構成】
//    ・基本パターンを正三角形の各辺で次々と鏡映して、万華鏡のように
//      正三角形格子状に平面充填していく(60フレームごとに1環ずつ拡大)
//    ・平面充填されたパターン全体を中速で平行移動(円軌道)および回転させる
//
//  【実装方式】
//    万華鏡は「基本パターン1組(マスター)だけを毎フレーム計算し、
//    正三角形格子の各マスへ鏡映変換で写し取る」方式。
//    各マス(三角形)は基本三角形の3辺に関する鏡映を次々に合成した等距離変換
//    で表され、発動時に幅優先探索で生成して重複を除去する。
//    各弾インスタンスは自分のマスへの変換を持ち、毎フレーム
//      マスター座標 →(鏡映変換)→ パターン座標 →(平行移動+回転)→ 画面座標
//    を計算するため、全マスが常に鏡映対称に保たれる。
//    (マスターが辺で反射すると、その辺を挟む隣のマスの鏡像弾も同じ瞬間に
//     同じ辺で反射するので、充填面全体が物理的にもつじつまが合う)
//
//  【使用素材】(enemyPat_sampleForAI.cpp の素材一覧から抜粋して使用)
//    ・菱形弾   img_enemyShotDiamond[6]    白      … 光の格子(指定の弾)
//    ・中楕円弾 img_enemyShotMediumOval[3] シアン  … 辺上を流れる光(指定の弾)
//    ・大玉     img_enemyShotLargeBall[5]  マゼンタ … 三角形内部の魔球(指定の弾)
//    ・効果音   sound_enemyCharge     … 発動の予告音
//              sound_enemyShot_heavy … 発動(基本パターン出現)
//              sound_enemyShot_light … 基本パターンが反射して環が広がる音
//
//  【注意】
//    ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//      画面外の弾の消去はメインルーチンが行う仕様のため、このファイルでは行わない
//    ・充填パターンは画面の外まで広がっているため、全弾の margin を 800
//      (初期値20から変更)に大きく取り、画面外判定で消えないようにしている
//      ※ユーザー指定による意図的な変更
//    ・GetRand(x) は 0 以上 x 以下の x+1 種類の整数を返すため、
//      乱数を使う箇所はすべてこの仕様を考慮した範囲指定にしている
//    ・大玉と楕円弾のマスター状態は sEnemyShotSet::param_d に、
//      弾1個ずつの状態(どのマスに属するか等)は sEnemyShot::param_i / param_d
//      に保存する
//
//  【使い方】
//    このファイルをプロジェクトに追加し、メインルーチンから
//    毎フレーム EnemyPat_GenkoTenkyoku_Zai() を呼び出す
//=============================================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

//-----------------------------------------------------------------------------
//  正三角形(基本パターン)の定義
//  ローカル座標系: 三角形の中心 = 原点(画面座標系: y+ は下方向)
//-----------------------------------------------------------------------------
static const double GENKO_SIDE = 300.0;                          // 一辺の長さ
static const double GENKO_R = GENKO_SIDE / sqrt(3.0);         // 外接半径 173.2
static const double GENKO_RIN = GENKO_SIDE / (2.0 * sqrt(3.0)); // 内接半径 86.6
static const double GENKO_PERIM = GENKO_SIDE * 3.0;               // 周長 900

// 基本三角形の頂点(0:上 1:左下 2:右下)
static const double GENKO_V[3][2] = {
    {  0.0,               -GENKO_R  },
    { -GENKO_SIDE * 0.5,   GENKO_RIN },
    {  GENKO_SIDE * 0.5,   GENKO_RIN },
};

// 弾の配置パラメータ
static const int    GENKO_DIAMOND_DIV = 10;    // 一辺の分割数(菱形弾は9個、頂点上は避ける)
static const int    GENKO_OVAL_NUM = 3;     // 楕円弾の数(少量)
static const int    GENKO_BALL_NUM = 3;     // 大玉の数(何個か)
static const double GENKO_OVAL_SPEED = 0.5;   // 楕円弾の速度(低速)
static const double GENKO_SHOT_MARGIN = 800.0+9999; // 全弾共通のmargin(大きめに取る)

// 万華鏡(鏡映群)のパラメータ
static const double GENKO_RANGE_R = 580.0+1000;   // 画面を完全に覆う格子の半径
static const int    GENKO_DEPTH_MAX = 8;       // 反射回数(深さ)の上限
static const int    GENKO_RING_INTERVAL = 60;     // 環を1つ広げる間隔(フレーム)
static const double GENKO_ROT_SPEED = 0.0035;  // 全体回転(中速 rad/frame)
static const double GENKO_MOVE_SPEED = 0.012;   // 全体平行移動(円軌道)の角速度
static const double GENKO_MOVE_R = 60.0*4;    // 全体平行移動の軌道半径

//-----------------------------------------------------------------------------
//  等距離変換(鏡映の合成で得られる)
//    x' = m00*x + m01*y + tx   /   y' = m10*x + m11*y + ty
//-----------------------------------------------------------------------------
struct GenkoIso {
    double m00, m01, m10, m11;
    double tx, ty;
};

// 万華鏡の格子(三角形マス)リスト: 幅優先探索で生成
static GenkoIso GenkoTriIso[64];
static int      GenkoTriDepth[64];
static int      GenkoTriNum = 0;
static int      GenkoMaxDepth = 0;

// 菱形弾を生成済みの辺(パターン座標での辺中点・隣接マスとの重複生成防止)
static double   GenkoEdgeMx[160];
static double   GenkoEdgeMy[160];
static int      GenkoEdgeNum = 0;

// 基本三角形の各辺(外向き法線と辺上の点): 大玉の鏡面反射・内部判定に使用
static double   GenkoSnx[3], GenkoSny[3];
static double   GenkoSpx[3], GenkoSpy[3];

//-----------------------------------------------------------------------------
//  等距離変換の小関数
//-----------------------------------------------------------------------------
// 合成 r = A ∘ B (先にBを適用してからAを適用)
static GenkoIso GenkoComposeIso(const GenkoIso& A, const GenkoIso& B)
{
    GenkoIso r;
    r.m00 = A.m00 * B.m00 + A.m01 * B.m10;
    r.m01 = A.m00 * B.m01 + A.m01 * B.m11;
    r.m10 = A.m10 * B.m00 + A.m11 * B.m10;
    r.m11 = A.m10 * B.m01 + A.m11 * B.m11;
    r.tx = A.m00 * B.tx + A.m01 * B.ty + A.tx;
    r.ty = A.m10 * B.tx + A.m11 * B.ty + A.ty;
    return r;
}

// 適用
static void GenkoApplyIso(const GenkoIso& A, double x, double y, double& ox, double& oy)
{
    ox = A.m00 * x + A.m01 * y + A.tx;
    oy = A.m10 * x + A.m11 * y + A.ty;
}

// 基本三角形の辺 e(0〜2)を含む直線に関する鏡映(ローカル座標)
static GenkoIso GenkoEdgeReflect(int e)
{
    int f = (e + 1) % 3;
    double px = GENKO_V[e][0], py = GENKO_V[e][1];
    double ux = GENKO_V[f][0] - px, uy = GENKO_V[f][1] - py;
    double L = sqrt(ux * ux + uy * uy);
    ux /= L;  uy /= L;
    GenkoIso M;
    M.m00 = 2.0 * ux * ux - 1.0;
    M.m01 = 2.0 * ux * uy;
    M.m10 = 2.0 * ux * uy;
    M.m11 = 2.0 * uy * uy - 1.0;
    M.tx = px - (M.m00 * px + M.m01 * py);
    M.ty = py - (M.m10 * px + M.m11 * py);
    return M;
}

// 基本三角形の各辺の外向き法線を計算(発動時に1回呼ぶ)
static void GenkoInitSides()
{
    for (int e = 0; e < 3; e++) {
        int f = (e + 1) % 3;
        double ux = GENKO_V[f][0] - GENKO_V[e][0];
        double uy = GENKO_V[f][1] - GENKO_V[e][1];
        double L = sqrt(ux * ux + uy * uy);
        double nx = uy / L, ny = -ux / L;
        // 三角形の中心(原点)が内側 = (原点 - 辺上の点)・n < 0 になる向きに揃える
        if ((0.0 - GENKO_V[e][0]) * nx + (0.0 - GENKO_V[e][1]) * ny > 0.0) {
            nx = -nx;  ny = -ny;
        }
        GenkoSnx[e] = nx;  GenkoSny[e] = ny;
        GenkoSpx[e] = GENKO_V[e][0];  GenkoSpy[e] = GENKO_V[e][1];
    }
}

// 基本三角形の内部判定(厳密内側)
static bool GenkoIsInsideTri(double x, double y)
{
    for (int e = 0; e < 3; e++) {
        double d = (x - GenkoSpx[e]) * GenkoSnx[e] + (y - GenkoSpy[e]) * GenkoSny[e];
        if (d >= 0.0) return false;
    }
    return true;
}

// 周長パラメータ s(0〜周長)から、周上の点と進行方向(単位ベクトル)を得る
static void GenkoPerimeterPos(double s, double& px, double& py, double& dx, double& dy)
{
    while (s >= GENKO_PERIM) s -= GENKO_PERIM;
    while (s < 0.0)          s += GENKO_PERIM;
    int e = (int)(s / GENKO_SIDE);
    if (e > 2) e = 2;
    double t = (s - GENKO_SIDE * e) / GENKO_SIDE;
    int f = (e + 1) % 3;
    px = GENKO_V[e][0] + (GENKO_V[f][0] - GENKO_V[e][0]) * t;
    py = GENKO_V[e][1] + (GENKO_V[f][1] - GENKO_V[e][1]) * t;
    dx = (GENKO_V[f][0] - GENKO_V[e][0]) / GENKO_SIDE;
    dy = (GENKO_V[f][1] - GENKO_V[e][1]) / GENKO_SIDE;
}

//-----------------------------------------------------------------------------
//  弾の生成
//-----------------------------------------------------------------------------
// 弾インスタンスを1個生成してセットの弾リストに繋ぐ
static sEnemyShot* GenkoAddShot(sEnemyShotSet* pEnemyShotSet, int kindImage)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->kind = kindImage;
    pEnemyShot->margin = GENKO_SHOT_MARGIN; // 平面充填パターンが画面外にはみ出ても消えないよう大きく取る
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// 三角形マス T の3辺に菱形弾を等間隔配置(既に他のマスが生成した共有辺はスキップ)
static void GenkoCreateDiamonds(sEnemyShotSet* pEnemyShotSet, const GenkoIso& T)
{
    for (int e = 0; e < 3; e++) {
        int f = (e + 1) % 3;
        // 辺の中点(パターン座標)で生成済み判定(マス間で共有される辺への対策)
        double mx, my;
        GenkoApplyIso(T, (GENKO_V[e][0] + GENKO_V[f][0]) * 0.5,
            (GENKO_V[e][1] + GENKO_V[f][1]) * 0.5, mx, my);
        bool used = false;
        for (int j = 0; j < GenkoEdgeNum; j++) {
            if (fabs(GenkoEdgeMx[j] - mx) < 0.5 && fabs(GenkoEdgeMy[j] - my) < 0.5) {
                used = true;  break;
            }
        }
        if (used || GenkoEdgeNum >= 160) continue;
        GenkoEdgeMx[GenkoEdgeNum] = mx;
        GenkoEdgeMy[GenkoEdgeNum] = my;
        GenkoEdgeNum++;

        // 辺の向き(ローカル) → パターン座標での向き(弾画像の回転角に使用)
        double ux = (GENKO_V[f][0] - GENKO_V[e][0]) / GENKO_SIDE;
        double uy = (GENKO_V[f][1] - GENKO_V[e][1]) / GENKO_SIDE;
        double ang = atan2(T.m10 * ux + T.m11 * uy, T.m00 * ux + T.m01 * uy);

        // 頂点上を避けて等間隔に配置(k=1〜9、間隔=300/10=30px)
        for (int k = 1; k < GENKO_DIAMOND_DIV; k++) {
            double lx = GENKO_V[e][0] + ux * GENKO_SIDE * (k / (double)GENKO_DIAMOND_DIV);
            double ly = GENKO_V[e][1] + uy * GENKO_SIDE * (k / (double)GENKO_DIAMOND_DIV);
            double px, py;
            GenkoApplyIso(T, lx, ly, px, py);

            sEnemyShot* pEnemyShot = GenkoAddShot(pEnemyShotSet, img_enemyShotDiamond[6]); // 白
            pEnemyShot->param_i[0] = 0;   // 0: 菱形弾(パターン座標で固定)
            pEnemyShot->param_d[0] = px;  // パターン座標
            pEnemyShot->param_d[1] = py;
            pEnemyShot->param_d[2] = ang; // パターン座標での辺の向き
        }
    }
}

// 三角形マス T の内部パターン(楕円弾・大玉の鏡像)を配置
static void GenkoCreateInner(sEnemyShotSet* pEnemyShotSet, const GenkoIso& T)
{
    for (int k = 0; k < GENKO_OVAL_NUM; k++) {
        sEnemyShot* pEnemyShot = GenkoAddShot(pEnemyShotSet, img_enemyShotMediumOval[3]); // シアン
        pEnemyShot->param_i[0] = 1;   // 1: 楕円弾(辺上を周回するマスターの鏡像)
        pEnemyShot->param_i[1] = k;   // マスターの番号
        pEnemyShot->param_d[0] = T.m00;  // 自分のマスへの等距離変換
        pEnemyShot->param_d[1] = T.m01;
        pEnemyShot->param_d[2] = T.m10;
        pEnemyShot->param_d[3] = T.m11;
        pEnemyShot->param_d[4] = T.tx;
        pEnemyShot->param_d[5] = T.ty;
    }
    for (int k = 0; k < GENKO_BALL_NUM; k++) {
        sEnemyShot* pEnemyShot = GenkoAddShot(pEnemyShotSet, img_enemyShotLargeBall[5]);  // マゼンタ
        pEnemyShot->param_i[0] = 2;   // 2: 大玉(内部を移動・鏡面反射するマスターの鏡像)
        pEnemyShot->param_i[1] = k;
        pEnemyShot->param_d[0] = T.m00;
        pEnemyShot->param_d[1] = T.m01;
        pEnemyShot->param_d[2] = T.m10;
        pEnemyShot->param_d[3] = T.m11;
        pEnemyShot->param_d[4] = T.tx;
        pEnemyShot->param_d[5] = T.ty;
    }
}

// 指定した深さ(基本三角形からの反射回数)のマスの基本パターンを全て生成
static void GenkoCreateRing(sEnemyShotSet* pEnemyShotSet, int depth)
{
    for (int i = 0; i < GenkoTriNum; i++) {
        if (GenkoTriDepth[i] != depth) continue;
        GenkoCreateInner(pEnemyShotSet, GenkoTriIso[i]);     // 楕円弾+大玉
        GenkoCreateDiamonds(pEnemyShotSet, GenkoTriIso[i]);  // 菱形弾(未生成の辺のみ)
    }
}

//-----------------------------------------------------------------------------
//  万華鏡の格子を構築: 基本三角形を各辺で次々と鏡映(幅優先探索・重複除去)
//  生成結果は正三角形格子(3.3.3.3.3.3…)の各マスと等距離変換になる
//-----------------------------------------------------------------------------
static void GenkoBuildTiling()
{
    GenkoTriNum = 0;
    // 深さ0 = 基本パターンの三角形そのもの
    GenkoTriIso[0].m00 = 1.0;  GenkoTriIso[0].m01 = 0.0;
    GenkoTriIso[0].m10 = 0.0;  GenkoTriIso[0].m11 = 1.0;
    GenkoTriIso[0].tx = 0.0;  GenkoTriIso[0].ty = 0.0;
    GenkoTriDepth[0] = 0;
    GenkoTriNum = 1;

    // GenkoTriNum が増えながらの幅優先探索(自分の辺で鏡映した隣マスを次々追加)
    for (int i = 0; i < GenkoTriNum; i++) {
        if (GenkoTriDepth[i] >= GENKO_DEPTH_MAX) continue;
        for (int e = 0; e < 3; e++) {
            GenkoIso c = GenkoComposeIso(GenkoTriIso[i], GenkoEdgeReflect(e));
            double cx = c.tx, cy = c.ty;  // マスの中心(基本三角形の中心は原点)
            if (sqrt(cx * cx + cy * cy) > GENKO_RANGE_R) continue;  // 画面を覆う範囲に限定
            bool found = false;
            for (int j = 0; j < GenkoTriNum; j++) {
                if (fabs(GenkoTriIso[j].tx - cx) < 0.5 &&
                    fabs(GenkoTriIso[j].ty - cy) < 0.5) {
                    found = true;  break;
                }
            }
            if (found || GenkoTriNum >= 64) continue;
            GenkoTriIso[GenkoTriNum] = c;
            GenkoTriDepth[GenkoTriNum] = GenkoTriDepth[i] + 1;
            GenkoTriNum++;
        }
    }

    GenkoMaxDepth = 0;
    for (int i = 0; i < GenkoTriNum; i++) {
        if (GenkoTriDepth[i] > GenkoMaxDepth) GenkoMaxDepth = GenkoTriDepth[i];
    }
}

//-----------------------------------------------------------------------------
//  弾幕パターン本体: 夢幻「幻光天極」
//  sEnemyShotSet::param_d[4*k+0..3] : 大玉kのマスター状態 x,y,vx,vy(ローカル座標)
//  sEnemyShotSet::param_d[12+k]     : 楕円弾kの周長パラメータ
//  sEnemyShotSet::param_i[0]        : 次に生成する環の深さ
//  sEnemyShot::param_i[0]           : 弾の役割 0:菱形弾 1:楕円弾 2:大玉
//  sEnemyShot::param_i[1]           : 対応するマスターの番号(楕円弾・大玉)
//  sEnemyShot::param_d[0..3],[4],[5]: 自分のマスへの等距離変換(楕円弾・大玉)
//  sEnemyShot::param_d[0],[1],[2]   : パターン座標と向き(菱形弾)
//-----------------------------------------------------------------------------
static void ShotGenkoTenkyoku(sEnemyShotSet* pEnemyShotSet)
{
    int sc = pEnemyShotSet->count;

    if (sc == 0) {
        // ---- 初期化: 正三角形格子(鏡映群)の構築 ----
        GenkoInitSides();
        GenkoBuildTiling();
        GenkoEdgeNum = 0;

        // ---- 大玉: 三角形内部の初期位置と速度を乱数で決定 ----
        // GetRand(x) は 0〜x の x+1 種類を返すので範囲指定に注意
        for (int k = 0; k < GENKO_BALL_NUM; k++) {
            double x, y;
            do {
                x = GetRand(3000) / 10.0 - 150.0;        // -150.0〜+150.0
                y = GetRand(2600) / 10.0 - 173.0;        // -173.0〜+87.0
            } while (!GenkoIsInsideTri(x, y));           // 三角形の内部になるまでリトライ
            double ang = GetRand(359) / 180.0 * DX_PI;   // 0〜359度(360種類)
            double sp = 0.55 + GetRand(35) / 100.0;     // 0.55〜0.90(遅め)
            pEnemyShotSet->param_d[4 * k + 0] = x;
            pEnemyShotSet->param_d[4 * k + 1] = y;
            pEnemyShotSet->param_d[4 * k + 2] = sp * cos(ang);
            pEnemyShotSet->param_d[4 * k + 3] = sp * sin(ang);
        }
        // ---- 楕円弾: 各辺の中点から周回開始(3個で三角形の回転対称を保つ) ----
        for (int k = 0; k < GENKO_OVAL_NUM; k++) {
            pEnemyShotSet->param_d[12 + k] = GENKO_SIDE * k + GENKO_SIDE * 0.5;
        }
        pEnemyShotSet->param_i[0] = 1;  // 次は深さ1の環

        // 発動音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 基本パターン(深さ0)を出現
        GenkoCreateRing(pEnemyShotSet, 0);
    }
    else if (sc % GENKO_RING_INTERVAL == 0 && pEnemyShotSet->param_i[0] <= GenkoMaxDepth) {
        // ---- 基本パターンを各辺で次々と反射して平面充填(万華鏡) ----
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        GenkoCreateRing(pEnemyShotSet, pEnemyShotSet->param_i[0]);
        pEnemyShotSet->param_i[0]++;
    }

    // ---- 基本パターン(マスター)の更新 ----
    // 大玉: 内部を遅めに移動し、弾の中心が辺に達したら鏡面反射
    for (int k = 0; k < GENKO_BALL_NUM; k++) {
        double* b = &pEnemyShotSet->param_d[4 * k];
        b[0] += b[2];
        b[1] += b[3];
        for (int e = 0; e < 3; e++) {
            double d = (b[0] - GenkoSpx[e]) * GenkoSnx[e] + (b[1] - GenkoSpy[e]) * GenkoSny[e];
            if (d >= 0.0) {
                double dot = b[2] * GenkoSnx[e] + b[3] * GenkoSny[e];
                b[2] -= 2.0 * dot * GenkoSnx[e];  // 速度を鏡面反射
                b[3] -= 2.0 * dot * GenkoSny[e];
                b[0] -= d * GenkoSnx[e];          // 位置を辺の内側へ戻す
                b[1] -= d * GenkoSny[e];
            }
        }
    }
    // 楕円弾: 辺に沿って低速で移動(三角形の周を周回)
    for (int k = 0; k < GENKO_OVAL_NUM; k++) {
        pEnemyShotSet->param_d[12 + k] += GENKO_OVAL_SPEED;
        if (pEnemyShotSet->param_d[12 + k] >= GENKO_PERIM) {
            pEnemyShotSet->param_d[12 + k] -= GENKO_PERIM;
        }
    }

    // ---- 平面充填パターン全体を中速で平行移動・回転 ----
    double rot = sc * GENKO_ROT_SPEED;                      // 全体回転
    double orbA = sc * GENKO_MOVE_SPEED;                     // 平行移動(円軌道)
    double cR = cos(rot), sR = sin(rot);
    double ox = pEnemyShotSet->x + GENKO_MOVE_R * cos(orbA);
    double oy = pEnemyShotSet->y + GENKO_MOVE_R * sin(orbA);

    // ---- 全弾インスタンスの画面座標を更新 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double px, py, mk;
        if (pShot->param_i[0] == 0) {
            // 菱形弾: パターン座標は不変(格子ごと動く)
            px = pShot->param_d[0];
            py = pShot->param_d[1];
            mk = pShot->param_d[2];
        }
        else {
            // 楕円弾・大玉: マスターのローカル状態を自分のマスの鏡映変換で写す
            int k = pShot->param_i[1];
            double lx, ly, ldx, ldy;
            if (pShot->param_i[0] == 1) {
                GenkoPerimeterPos(pEnemyShotSet->param_d[12 + k], lx, ly, ldx, ldy);
            }
            else {
                lx = pEnemyShotSet->param_d[4 * k + 0];
                ly = pEnemyShotSet->param_d[4 * k + 1];
                ldx = pEnemyShotSet->param_d[4 * k + 2];
                ldy = pEnemyShotSet->param_d[4 * k + 3];
            }
            px = pShot->param_d[0] * lx + pShot->param_d[1] * ly + pShot->param_d[4];
            py = pShot->param_d[2] * lx + pShot->param_d[3] * ly + pShot->param_d[5];
            double dx = pShot->param_d[0] * ldx + pShot->param_d[1] * ldy;
            double dy = pShot->param_d[2] * ldx + pShot->param_d[3] * ldy;
            mk = atan2(dy, dx);
        }
        pShot->x = cR * px - sR * py + ox;
        pShot->y = sR * px + cR * py + oy;
        pShot->muki = mk + rot;  // 弾画像の向きも全体回転に合わせて更新
        pShot = pShot->next;
    }
}

//-----------------------------------------------------------------------------
//  敵本体のパターン: 夢幻「幻光天極」
//-----------------------------------------------------------------------------
void EnemyPat_GenkoTenkyoku_Zai()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 110.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと

        // 発動の予告音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }
    else {
        // 発動中はゆっくりと揺れながら浮遊する
        enemy.x = 240.0 + 45.0 * sin((count - 1) * 0.012);
        enemy.y = 110.0 + 10.0 * sin((count - 1) * 0.021);
    }

    // 予告(2秒)後に万華鏡を発動。以後は1つのセットが毎フレーム全体を更新し続ける
    if (count == 121-60) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotGenkoTenkyoku;
        pEnemyShotSet->x = 240.0;    // 万華鏡の中心 = 画面中央
        pEnemyShotSet->y = 240.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 1000000;  // 常時弾が存在するセットのため存在保証を長めに確保
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}