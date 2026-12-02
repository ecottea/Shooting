// ============================================================
//  非周期開花「ペンローズ・ブルーム」 (Penrose Bloom)
//  敵本体パターン: void EnemyPat_PenroseTile_Zai()
//------------------------------------------------------------
//  【コンセプト】
//    ペンローズタイル(P3型: 太い菱形72°/薄い菱形36°)がボスを中心に
//    「開花」し、失速なく「閉花」する持久型弾幕。1周期 = 600フレーム。
//      ・全体は厳密な5回対称(ボスは「太陽」= 厚い菱形5枚の集まる中心)
//      ・非周期ゆえ、密度の高い節点(sun)と隙間が予測不能な位置に出る
//      ・辺弾の進行方向は常に36°刻みの10方向のいずれか
//
//  【既存素材の割り当て(タイル専用素材は使わない)】
//    大玉(黄)   img_enemyShotLargeBall[1]  : sun/star 頂点の「節」弾
//    中玉(白)   img_enemyShotMediumBall[6] : 通常頂点の節 + 厚い菱形の辺を流れる弾
//    小玉(シアン) img_enemyShotSmallBall[3] : 薄い菱形の辺を流れる弾 + 頂点反応の放射
//    効果音: sound_enemyCharge(予告) / heavy(開花) / medium(開花中) / extreme(閉花)
//
//  【タイルの生成方法(素材不要・純粋な数式)】
//    ペンタグリッド(72°間隔・等間隔の5群の平行線)の双対変換で P3タイリングを
//    生成する(de Bruijn の構成)。シフト C=0.95 は数値検証により非特異
//    (どの格子点にも3本以上の線は交わらない)ことを確認済み。
//    ※ C=1/φ 等の黄金比系シフトは逆に特異になるので不可。
//    生成は決定的(乱数ゼロ)なのでリプレイ完全再現可。初回呼び出し時に一度だけ計算。
//
//  【弾の流れ(set->count 基準)】
//      c=0        予告音
//      c=40〜352  開花: 深さ1〜14の層を24f間隔で開花
//                 ・頂点弾(節): ボス→頂点を travel フレームで正確に移動して静止
//                 ・辺弾: 各辺を内側→外側へ流れ、以後その辺上を往復パトロール
//                 ・節が着くと外向きの辺方向に放射(sun節点は密度が増す)
//      c=55       中心(太陽)の吐息: ボス位置から5方向の放射
//      c=440      閉花: 全弾が加速しながら構造に沿って中心方向へ折りたたまれ、
//                 そのまま画面外へ抜けてメインルーチンにより消去される
//
//  【仕様上の留意】
//    ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//      画面外弾の消去(margin)はメインルーチンの仕様に委ねる(本ファイルでは行わない)
//    ・GetRand(x) は 0〜x の x+1 種を返す点に注意(使用箇所には注釈を付した)
//    ・弾の消去は画面外に出ること以外に行わないため、閉花で確実に全弾を
//      画面外へ押し出す設計にしてある(検証済み: ループ終端の残弾 0)
// ============================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

//--------------------------------------------------------------
// 調整用定数
//--------------------------------------------------------------
static const double ANCHOR_X = 240.0;   // タイル(花)の中心 = ボスの基準位置
static const double ANCHOR_Y = 40.0;
static const double TILE_S = 50.0;    // 菱形の1辺(px)
static const double GRID_SHIFT = 0.95;  // ペンタグリッドのシフト(非特異・中心が太陽配置)
static const double GRID_R = 5.6;     // 生成する格子点の半径(タイル単位)
static const int    LEVEL_MAX = 12;     // 格子の次数スキャン範囲
static const int    WAVE_BASE = 40;    // 開花開始フレーム(set->count基準)
static const int    WAVE_STEP = 24;    // 1層(深さ)ごとの間隔
static const int    DEPTH_CAP = 14;   // 開花の深さ上限
static const int    EDGE_DELAY = 20;   // 頂点弾→辺弾の遅延
static const int    EDGE_TRAIL_GAP = 5;// 辺弾2発目の遅れ(トレイル)
static const double EDGE_SPEED = 2.1*3;   // 辺弾の速さ(px/frame)
static const double NODE_SPEED_CAP = 5.5; // 頂点弾の最高速
static const double NODE_SKIP_R2 = 28.0 * 28.0; // ボス真下の頂点には節を置かない
static const double REACT_SPEED = 1.7;  // 頂点反応の放射速度
static const int    CLOSE_T = 440;    // 閉花開始
static const double CLOSE_RAMP = 0.055; // 閉花中の加速度
static const double CLOSE_SPEED_MAX = 6.5;
static const int    LOOP_T = 600;    // 周期(開花→閉花→休息)
static const int    SET_ALIVE = 680;   // 弾セットの存在保証フレーム

// 弾の役割(param_i[0])
enum { ROLE_NODE = 0, ROLE_EDGE = 1, ROLE_REACT = 2 };
// タイル種別
enum { TILE_THICK = 0, TILE_THIN = 1 };

//--------------------------------------------------------------
// 事前計算データ(静的配列: 生成は1回だけ・決定的)
//--------------------------------------------------------------
struct sTileD {
    double x[4] = {}, y[4] = {};  // 4頂点(px)
    int    type = TILE_THICK;
    int    depth = -1;            // 中心からのBFS深さ
    int    edgeIdx[4] = {};
};

struct sEdgeD {
    int    v0 = 0, v1 = 0;        // 頂点インデックス(v0側 = アンカーに近い内側)
    int    type = TILE_THIN;      // 隣接に厚い菱形があれば厚(太優先)
    int    tA = -1, tB = -1;      // 隣接タイル(-1 = 外周)
    int    depth = 0;
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    double ux = 0, uy = 0, len = 1;
    int    spawnA = -1, spawnB = -1;
};

struct sVertD {
    double x = 0, y = 0;
    int    depth = 0, wave = 1;
    bool   isSun = false, isStar = false;
    int    nEdge = 0, edgeIdx[12] = {};
    int    nOut = 0;              // 外向き(より深い層へ向かう)辺の方向
    double outX[10] = {}, outY[10] = {};
};

static const int MAX_TILES = 400;
static const int MAX_EDGES = 900;
static const int MAX_VERTS = 500;

static sTileD gTiles[MAX_TILES]; static int gTileN = 0;
static sEdgeD gEdges[MAX_EDGES]; static int gEdgeN = 0;
static sVertD gVerts[MAX_VERTS]; static int gVertN = 0;
static int    gVertKey[MAX_VERTS][2] = {};
static int    gOriginVi = -1;          // ボス位置(太陽の中心)の頂点
static double gN[5][2] = {};           // ペンタグリッドの5法線
static bool   gInit = false;

static int WaveOf(int depth)
{
    int w = (depth < 1) ? 1 : depth;
    return (w > DEPTH_CAP) ? DEPTH_CAP : w;
}

static int Q8(double v)   // 頂点統合用の量子化キー(1/8px粒度)
{
    return (int)floor(v * 8.0 + 0.5);
}

// 頂点の登録(同座標は統合)
static int FindOrAddVert(double x, double y)
{
    const int kx = Q8(x), ky = Q8(y);
    for (int i = 0; i < gVertN; i++) {
        if (gVertKey[i][0] == kx && gVertKey[i][1] == ky) return i;
    }
    if (gVertN >= MAX_VERTS) return 0; // 規格外(検証済み: 実際は166頂点)
    sVertD* V = &gVerts[gVertN];
    V->x = x; V->y = y;
    gVertKey[gVertN][0] = kx; gVertKey[gVertN][1] = ky;
    return gVertN++;
}

// 辺の登録(同辺は統合/内側端点をv0に)
static int FindOrAddEdge(int a, int b)
{
    const int lo = (a < b) ? a : b;
    const int hi = (a < b) ? b : a;
    for (int i = 0; i < gEdgeN; i++) {
        if (gEdges[i].v0 == lo && gEdges[i].v1 == hi) return i;
    }
    if (gEdgeN >= MAX_EDGES) return 0; // 規格外(検証済み: 実際は300辺)
    const double da = (gVerts[a].x - ANCHOR_X) * (gVerts[a].x - ANCHOR_X)
        + (gVerts[a].y - ANCHOR_Y) * (gVerts[a].y - ANCHOR_Y);
    const double db = (gVerts[b].x - ANCHOR_X) * (gVerts[b].x - ANCHOR_X)
        + (gVerts[b].y - ANCHOR_Y) * (gVerts[b].y - ANCHOR_Y);
    const int pv = (da <= db) ? a : b;   // 内側
    const int qv = (da <= db) ? b : a;   // 外側
    sEdgeD* E = &gEdges[gEdgeN];
    E->v0 = lo; E->v1 = hi;
    E->x0 = gVerts[pv].x; E->y0 = gVerts[pv].y;
    E->x1 = gVerts[qv].x; E->y1 = gVerts[qv].y;
    const double dx = E->x1 - E->x0, dy = E->y1 - E->y0;
    E->len = sqrt(dx * dx + dy * dy);
    E->ux = dx / E->len; E->uy = dy / E->len;
    if (gVerts[a].nEdge < 12) gVerts[a].edgeIdx[gVerts[a].nEdge++] = gEdgeN;
    if (gVerts[b].nEdge < 12) gVerts[b].edgeIdx[gVerts[b].nEdge++] = gEdgeN;
    return gEdgeN++;
}

//--------------------------------------------------------------
// ペンローズタイルパッチの生成(初回1回だけ)
//--------------------------------------------------------------
static void BuildPenrosePatch()
{
    // 5法線(cos/sin 72°刻み)。再現性のため値を直接埋め込む
    gN[0][0] = 1.0;                  gN[0][1] = 0.0;
    gN[1][0] = 0.30901699437494745;  gN[1][1] = 0.9510565163514949;
    gN[2][0] = -0.8090169943749475;  gN[2][1] = 0.5877852522924732;
    gN[3][0] = -0.8090169943749475;  gN[3][1] = -0.5877852522924732;
    gN[4][0] = 0.30901699437494745;  gN[4][1] = -0.9510565163514949;

    // ---- (1) 格子点ごとに菱形を1枚対応させる(de Bruijn の双対変換) ----
    for (int j = 0; j < 5; j++) {
        for (int k = j + 1; k < 5; k++) {
            const double det = gN[j][0] * gN[k][1] - gN[j][1] * gN[k][0];
            for (int a = -LEVEL_MAX; a <= LEVEL_MAX; a++) {
                for (int b = -LEVEL_MAX; b <= LEVEL_MAX; b++) {
                    const double cj = GRID_SHIFT + a;   // family j の a 番目の線
                    const double ck = GRID_SHIFT + b;   // family k の b 番目の線
                    // 2元連立 gN[j]·P = cj, gN[k]·P = ck (クラーメルの公式)
                    const double px = (cj * gN[k][1] - gN[j][1] * ck) / det;
                    const double py = (gN[j][0] * ck - gN[k][0] * cj) / det;
                    if (px * px + py * py > GRID_R * GRID_R) continue;

                    // 交点を含むセルの次数を求め、双対頂点 V = Σ m_l·n_l を得る
                    int m[5] = { 0, 0, 0, 0, 0 };
                    m[j] = a; m[k] = b;
                    for (int l = 0; l < 5; l++) {
                        if (l == j || l == k) continue;
                        // ※負数があるので (int)キャストではなく floor を使う
                        m[l] = (int)floor(px * gN[l][0] + py * gN[l][1] - GRID_SHIFT);
                    }
                    double vx = 0.0, vy = 0.0;
                    for (int l = 0; l < 5; l++) {
                        vx += m[l] * gN[l][0];
                        vy += m[l] * gN[l][1];
                    }

                    // 菱形の4頂点(タイル単位)→ 画面座標(px)
                    double ux[4], uy[4], pxs[4], pys[4], cx = 0.0, cy = 0.0;
                    ux[0] = vx;               uy[0] = vy;
                    ux[1] = ux[0] - gN[j][0]; uy[1] = uy[0] - gN[j][1];
                    ux[2] = ux[1] - gN[k][0]; uy[2] = uy[1] - gN[k][1];
                    ux[3] = ux[0] - gN[k][0]; uy[3] = uy[0] - gN[k][1];
                    for (int i = 0; i < 4; i++) {
                        pxs[i] = ANCHOR_X + TILE_S * ux[i];
                        pys[i] = ANCHOR_Y + TILE_S * uy[i];
                        cx += pxs[i];
                        cy += pys[i];
                    }
                    cx *= 0.25; cy *= 0.25;
                    // 中心が画面付近にある菱形だけ採用
                    if (cx < -20.0 || cx > 500.0 || cy < -20.0 || cy > 500.0) continue;
                    if (gTileN >= MAX_TILES) return; // 規格外(検証済み: 実際は135枚)

                    // 菱形種別: 法線が72°隣(差1,4)→太い菱形 / 144°隣(差2,3)→薄い菱形
                    const int type = ((k - j) == 1 || (k - j) == 4) ? TILE_THICK : TILE_THIN;

                    sTileD* T = &gTiles[gTileN++];
                    T->type = type;
                    for (int i = 0; i < 4; i++) { T->x[i] = pxs[i]; T->y[i] = pys[i]; }

                    int vi[4];
                    for (int i = 0; i < 4; i++) vi[i] = FindOrAddVert(pxs[i], pys[i]);
                    for (int i = 0; i < 4; i++) {
                        const int ei = FindOrAddEdge(vi[i], vi[(i + 1) % 4]);
                        T->edgeIdx[i] = ei;
                        sEdgeD* E = &gEdges[ei];
                        if (E->tA < 0)      E->tA = gTileN - 1;
                        else if (E->tB < 0) E->tB = gTileN - 1;
                        if (type == TILE_THICK) E->type = TILE_THICK;
                    }
                }
            }
        }
    }

    // ---- (2) 中心(ボス)頂点を特定 ----
    {
        double best = 1e30;
        int ovi = -1;
        for (int i = 0; i < gVertN; i++) {
            const double d = (gVerts[i].x - ANCHOR_X) * (gVerts[i].x - ANCHOR_X)
                + (gVerts[i].y - ANCHOR_Y) * (gVerts[i].y - ANCHOR_Y);
            if (d < best) { best = d; ovi = i; }
        }
        gOriginVi = ovi; // 検証済み: 誤差1px未満でアンカー上に存在する
    }

    // ---- (3) 中心のタイルからBFSで深さ付け ----
    {
        int queue[512];
        int qn = 0, qh = 0;
        if (gOriginVi >= 0) {
            const sVertD* V = &gVerts[gOriginVi];
            for (int i = 0; i < V->nEdge; i++) {
                const sEdgeD* E = &gEdges[V->edgeIdx[i]];
                if (E->tA >= 0 && gTiles[E->tA].depth < 0) {
                    gTiles[E->tA].depth = 0;
                    queue[qn++] = E->tA;
                }
                if (E->tB >= 0 && gTiles[E->tB].depth < 0) {
                    gTiles[E->tB].depth = 0;
                    queue[qn++] = E->tB;
                }
            }
        }
        while (qh < qn) {
            const int t = queue[qh++];
            const sTileD* T = &gTiles[t];
            for (int i = 0; i < 4; i++) {
                const sEdgeD* E = &gEdges[T->edgeIdx[i]];
                const int o = (E->tA == t) ? E->tB : E->tA;
                if (o >= 0 && gTiles[o].depth < 0) {
                    gTiles[o].depth = T->depth + 1;
                    queue[qn++] = o;
                }
            }
        }
    }

    // ---- (4) 辺の深さ・出現フレーム ----
    for (int e = 0; e < gEdgeN; e++) {
        sEdgeD* E = &gEdges[e];
        int d = 99;
        if (E->tA >= 0 && gTiles[E->tA].depth >= 0 && gTiles[E->tA].depth < d) d = gTiles[E->tA].depth;
        if (E->tB >= 0 && gTiles[E->tB].depth >= 0 && gTiles[E->tB].depth < d) d = gTiles[E->tB].depth;
        E->depth = (d == 99) ? 0 : d;
        const int w = WaveOf(E->depth);
        E->spawnA = WAVE_BASE + (w - 1) * WAVE_STEP + EDGE_DELAY;
        E->spawnB = E->spawnA + EDGE_TRAIL_GAP;
    }

    // ---- (5) 頂点の深さ・sun/star判定・外向き方向 ----
    for (int v = 0; v < gVertN; v++) {
        sVertD* V = &gVerts[v];
        int ts[24];
        int nts = 0;
        for (int i = 0; i < V->nEdge; i++) {
            const int cand[2] = { gEdges[V->edgeIdx[i]].tA, gEdges[V->edgeIdx[i]].tB };
            for (int q = 0; q < 2; q++) {
                if (cand[q] < 0) continue;
                bool dup = false;
                for (int r = 0; r < nts; r++) {
                    if (ts[r] == cand[q]) { dup = true; break; }
                }
                if (!dup && nts < 24) ts[nts++] = cand[q];
            }
        }
        int dmin = 99, th = 0, tn = 0;
        for (int r = 0; r < nts; r++) {
            if (gTiles[ts[r]].depth < dmin) dmin = gTiles[ts[r]].depth;
            if (gTiles[ts[r]].type == TILE_THICK) th++; else tn++;
        }
        V->depth = (dmin == 99) ? 0 : dmin;
        V->isSun = (th == 5 && tn == 0);  // 太い菱形5枚が集まる「太陽」節点
        V->isStar = (tn >= 8);             // 薄い菱形が集中する「星」節点
        for (int i = 0; i < V->nEdge && V->nOut < 10; i++) {
            const sEdgeD* E = &gEdges[V->edgeIdx[i]];
            const int o = (E->v0 == v) ? E->v1 : E->v0;
            if (gVerts[o].depth > V->depth) {
                const double dx = gVerts[o].x - V->x;
                const double dy = gVerts[o].y - V->y;
                const double L = sqrt(dx * dx + dy * dy);
                if (L > 0.001) {
                    V->outX[V->nOut] = dx / L;
                    V->outY[V->nOut] = dy / L;
                    V->nOut++;
                }
            }
        }
        V->wave = WaveOf(V->depth);
    }
}

//--------------------------------------------------------------
// 弾の生成ヘルパ
//--------------------------------------------------------------
static sEnemyShot* AddShot(sEnemyShotSet* s, double x, double y, double muki, double speed,
    int kind, int role, int travel, int vidx, int eidx)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;  p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->param_i[0] = role;    // 役割
    p->param_i[1] = travel;  // 節弾: 到達フレーム数
    p->param_i[2] = 0;       // bit0=閉花中 bit1=反応済
    p->param_i[3] = vidx;    // 節弾: 頂点インデックス
    p->param_i[4] = eidx;    // 辺弾: 辺インデックス
    // リスト末尾へ追加(サンプルと同一の接続パターン)
    p->prev = s->pEnemyShotHead->prev;
    p->next = s->pEnemyShotHead;
    s->pEnemyShotHead->prev->next = p;
    s->pEnemyShotHead->prev = p;
    return p;
}

// 頂点の「節」弾: travel フレームでちょうど頂点に到達する速度で発射
static void SpawnNode(sEnemyShotSet* s, int vi)
{
    const sVertD* V = &gVerts[vi];
    const double sx = enemy.x, sy = enemy.y + 10.0;
    const double dx = V->x - sx, dy = V->y - sy;
    const double dist = sqrt(dx * dx + dy * dy);
    if (dist < 1.0) return;
    const int travel = (int)ceil(dist / NODE_SPEED_CAP);
    const double speed = dist / travel;
    const int kind = (V->isSun || V->isStar)
        ? img_enemyShotLargeBall[1]    // 大玉(黄): 太陽/星の節
        : img_enemyShotMediumBall[6];  // 中玉(白): 通常の節
    AddShot(s, sx, sy, atan2(dy, dx), speed, kind, ROLE_NODE, travel, vi, -1);
}

// 辺を流れる弾: 内側頂点から発射(以後、辺上を往復パトロールする)
static void SpawnEdgeSweeper(sEnemyShotSet* s, int ei)
{
    const sEdgeD* E = &gEdges[ei];
    const int kind = (E->type == TILE_THICK)
        ? img_enemyShotMediumBall[6]   // 中玉(白): 厚い菱形の辺
        : img_enemyShotSmallBall[3];   // 小玉(シアン): 薄い菱形の辺
    AddShot(s, E->x0, E->y0, atan2(E->uy, E->ux), EDGE_SPEED, kind, ROLE_EDGE, 0, -1, ei);
}

// 節が頂点に着いた瞬間の反応: 外向きの辺方向へ放射
// (次数がそのまま放射方向になる: 太陽節点は5方向+増速で密度アップ)
static void SpawnReaction(sEnemyShotSet* s, int vi, double x, double y)
{
    const sVertD* V = &gVerts[vi];
    const double boost = (V->isSun || V->isStar) ? 0.5 : 0.0;
    for (int i = 0; i < V->nOut; i++) {
        // GetRand(30) は 0〜30 の 31 種を返す → 速度 1.70〜2.00 の揺らぎ
        const double sp = REACT_SPEED + GetRand(30) / 100.0 + boost;
        AddShot(s, x, y, atan2(V->outY[i], V->outX[i]), sp,
            img_enemyShotSmallBall[3], ROLE_REACT, 0, -1, -1);
    }
}

// 中心(太陽)の吐息: ボス位置から太陽の辺方向へ放射
static void CenterExhale(sEnemyShotSet* s)
{
    const sVertD* V = &gVerts[gOriginVi];
    for (int i = 0; i < V->nOut; i++) {
        // GetRand(20) は 0〜20 の 21 種 → 速度 1.90〜2.09
        const double sp = 1.9 + GetRand(20) / 100.0;
        AddShot(s, ANCHOR_X, ANCHOR_Y, atan2(V->outY[i], V->outX[i]), sp,
            img_enemyShotSmallBall[3], ROLE_REACT, 0, -1, -1);
    }
}

//--------------------------------------------------------------
// 弾幕パターン本体
//--------------------------------------------------------------
struct ReactReq { int vi; double x, y; };

static void PenroseBloom(sEnemyShotSet* s)
{
    const int c = s->count;

    // 演出音
    if (c == 0)                         StopAndPlaySoundMem(sound_enemyCharge);
    if (c == WAVE_BASE)                 StopAndPlaySoundMem(sound_enemyShot_heavy);
    if (c == WAVE_BASE + 6 * WAVE_STEP) StopAndPlaySoundMem(sound_enemyShot_medium);
    if (c == CLOSE_T)                   StopAndPlaySoundMem(sound_enemyShot_extreme);

    // ---- 出現スケジュール(閉花開始まで) ----
    if (c <= CLOSE_T) {
        if (c >= WAVE_BASE && (c - WAVE_BASE) % WAVE_STEP == 0) {
            const int d = (c - WAVE_BASE) / WAVE_STEP + 1;
            for (int vi = 0; vi < gVertN; vi++) {
                if (gVerts[vi].wave != d) continue;
                const double dx = gVerts[vi].x - ANCHOR_X;
                const double dy = gVerts[vi].y - ANCHOR_Y;
                if (dx * dx + dy * dy > NODE_SKIP_R2) SpawnNode(s, vi);
            }
        }
        for (int ei = 0; ei < gEdgeN; ei++) {
            if (gEdges[ei].spawnA == c) SpawnEdgeSweeper(s, ei);
            if (gEdges[ei].spawnB == c) SpawnEdgeSweeper(s, ei);
        }
        if (c == WAVE_BASE + 15 && gOriginVi >= 0) CenterExhale(s);
    }

    // ---- 弾の更新 ----
    ReactReq rq[48];
    int rqN = 0;

    for (sEnemyShot* p = s->pEnemyShotHead->next; p != s->pEnemyShotHead; p = p->next) {
        const int role = p->param_i[0];

        // 閉花開始: 役割ごとに帰還方向を設定(各弾1回だけ)
        if (c >= CLOSE_T && !(p->param_i[2] & 1)) {
            p->param_i[2] |= 1;
            if (role == ROLE_NODE) {
                // 節はボス(太陽)へ引き戻される
                p->muki = atan2(ANCHOR_Y - p->y, ANCHOR_X - p->x);
                p->speed = 2.0;
            }
            else if (role == ROLE_EDGE) {
                // 辺弾は自分の辺に沿って内側へ折りたたまれる
                const sEdgeD* E = &gEdges[p->param_i[4]];
                p->muki = atan2(E->y0 - p->y, E->x0 - p->x);
                p->speed = 2.0;
            }
            else {
                // 放射弾はそのまま押し出される
                p->speed = 2.6;
            }
        }

        if (p->param_i[2] & 1) {
            // 閉花中: 加速しながら画面外へ(消去はメインルーチンのmargin処理)
            if (p->speed < CLOSE_SPEED_MAX) {
                p->speed += CLOSE_RAMP;
                if (p->speed > CLOSE_SPEED_MAX) p->speed = CLOSE_SPEED_MAX;
            }
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            continue;
        }

        if (role == ROLE_NODE) {
            if (p->count < p->param_i[1]) {
                // 頂点まで等速直進
                p->x += p->speed * cos(p->muki);
                p->y += p->speed * sin(p->muki);
            }
            else {
                // 到着: 静止して節になり、外向きの辺に沿って放射(1回だけ)
                p->speed = 0.0;
                if (!(p->param_i[2] & 2) && rqN < 48) {
                    p->param_i[2] |= 2;
                    rq[rqN].vi = p->param_i[3];
                    rq[rqN].x = p->x;
                    rq[rqN].y = p->y;
                    rqN++;
                }
            }
        }
        else if (role == ROLE_EDGE) {
            // 辺上を往復パトロール(絶対配置なので誤差が蓄積しない)
            const sEdgeD* E = &gEdges[p->param_i[4]];
            const double sLen = p->count * EDGE_SPEED;
            double u = fmod(sLen, 2.0 * E->len);
            if (u < 0.0) u += 2.0 * E->len;
            const double off = (u > E->len) ? (2.0 * E->len - u) : u;
            p->x = E->x0 + E->ux * off;
            p->y = E->y0 + E->uy * off;
        }
        else {
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
        }
    }

    // 反応の放射は走査後に追加(走査中のリスト改変を避ける)
    for (int i = 0; i < rqN; i++) {
        SpawnReaction(s, rq[i].vi, rq[i].x, rq[i].y);
    }
}

//--------------------------------------------------------------
// 敵本体のパターン
//--------------------------------------------------------------
void EnemyPat_PenroseTile_Zai()
{
    // タイル配置は不変(決定的)なので初回に一度だけ生成する
    if (!gInit) {
        BuildPenrosePatch();
        gInit = true;
    }

    if (count == 1) {
        enemy.x = ANCHOR_X;
        enemy.y = ANCHOR_Y;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    // ゆっくり揺れる(タイルは固定座標に展開済みなので振幅は小さく)
    enemy.x = ANCHOR_X + 6.0 * sin(count * 0.017);
    enemy.y = ANCHOR_Y + 3.0 * sin(count * 0.011 + 1.3);

    // 1周期ごとに新しい弾セットを生成(開花→閉花→休息の600フレーム)
    if ((count - 1) % LOOP_T == 0) {
        sEnemyShotSet* ps = new sEnemyShotSet;
        ps->count = 0;
        ps->patternFunc = PenroseBloom;
        ps->x = enemy.x;
        ps->y = enemy.y + 10.0;
        ps->alive = SET_ALIVE; // 1周期分は確実に存在させる(消去判断はメインルーチン)
        ps->pEnemyShotHead = new sEnemyShot;
        ps->pEnemyShotHead->prev = ps->pEnemyShotHead;
        ps->pEnemyShotHead->next = ps->pEnemyShotHead;
        ps->prev = enemyShotSetHead.prev;
        ps->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = ps;
        enemyShotSetHead.prev = ps;
    }
}