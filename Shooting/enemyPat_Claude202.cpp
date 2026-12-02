// enemyPat_Penrose.cpp
//
// 弾幕「非周期の花弁」
//   ペンローズ・タイル(P3: 太い菱形と細い菱形)をモチーフにした弾幕。
//   タイル専用の素材は無いので、既存の敵弾を組み合わせてタイリングを表現する。
//
//   【弾の割り当て】
//     タイルの辺         : 小玉(青=太い菱形側 / 赤=細い菱形側 / 両方に接する辺は半分ずつ赤青)
//     タイルの頂点       : 中玉(白)。辺が PEN_STAR_DEGREE(既定6)本以上集まる珍しい頂点は大玉(黄)
//     太い菱形の中心     : 菱形弾(シアン)  … 長い対角線の向きに配置
//     細い菱形の中心     : 中楕円弾(橙)    … 長い対角線の向きに配置
//
//   【タイリングの作り方】
//     敵を中心に、頂角36°の黄金三角形(ロビンソン三角形)を10枚並べた「太陽」を作り、
//     黄金比 φ に従って PEN_DEFLATE 回分割(deflation)する。
//     辺・頂点・菱形(同じ底辺を共有する三角形のペア)を抽出して、単位円内の座標として保持する。
//     乱数は使っていないのでリプレイ安全。
//
//   【フェーズ】
//     予告   : 効果音のみ
//     構築   : 内側のタイルから外側へ、弾が静止したまま現れる
//     展開   : タイリング全体がゆっくり回転しながら拡大する(辺には各所に隙間=ドアがある)
//     崩壊   : 菱形の中心の弾が外側から内側へ波状に飛び出す
//              太い菱形 → 自機狙いの菱形弾 / 細い菱形 → 長い対角線方向へ進み加速する中楕円弾
//     消散   : 残った辺・頂点の弾は外側へ流れて画面外に消える
//
//   ※ count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//     画面外の弾の消去はメインルーチン側で行う仕様。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <vector>
#include <algorithm>

namespace {

    // ============================================================
    //  調整用パラメータ
    // ============================================================
    // --- 形状 ---
    const int    PEN_DEFLATE = 4;      // 分割回数。1増えるごとに弾数が約2.6倍になる(3〜5を想定)
    const double PEN_RADIUS = 260.0;  // 構築完了時の「太陽」の半径(px)
    const double PEN_EDGE_SPACING = 9.5;    // 辺の弾の間隔(px)の目安
    const bool   PEN_EDGE_DOOR = true;   // true: 各辺の中央に隙間(ドア)を空ける
    const int    PEN_STAR_DEGREE = 6;      // この本数以上の辺が集まる頂点は大玉にする(5にすると大玉が多すぎてタイルの形が潰れる)

    // --- 時間(フレーム) ---
    const int    PEN_CYCLE = 600;   // 次のサイクルが始まるまでの間隔
    const int    PEN_PRE = 45;    // 予告(弾が出る前の待ち)
    const int    PEN_BUILD = 90;    // 構築にかける時間(中心から外周まで)
    const int    PEN_T_BUILD_END = PEN_PRE + PEN_BUILD;
    const int    PEN_LAUNCH_AFTER = 200;   // 構築完了から崩壊(中心弾の発射)開始までの時間
    const int    PEN_T_LAUNCH = PEN_T_BUILD_END + PEN_LAUNCH_AFTER;
    const int    PEN_LAUNCH_SPREAD = 40;    // 外周が飛び出してから中心が飛び出すまでの時間差
    const int    PEN_DISSOLVE_START = 300;   // 構築完了後、この時間を過ぎると辺・頂点が外へ流れ出す
    const double PEN_DISSOLVE_ACC = 0.04;  // 流れ出す加速度(px/frame^2)

    // --- 展開 ---
    const double PEN_EXPAND_TAU = 200.0/1.3;  // 拡大倍率 s = 1 + 0.5*(t/TAU)^2
    const double PEN_ROT_RATE = 0.0012; // 回転速度(rad/frame)

    // --- 飛び出す弾の速度 ---
    const double PEN_THICK_V0 = 1.6;    // 太い菱形の中心弾(自機狙い)
    const double PEN_THICK_ACC = 0.045;
    const double PEN_THICK_VMAX = 4.0;
    const double PEN_THIN_V0 = 0.5;    // 細い菱形の中心弾(長い対角線方向)
    const double PEN_THIN_ACC = 0.035;
    const double PEN_THIN_VMAX = 3.2;

    // --- 画面 ---
    const double PEN_SCREEN_SIZE = 480.0;
    const double PEN_CULL_MARGIN = 20.0;   // 出現位置が画面外(この余白を含む)なら出さない

    // ============================================================
    //  黄金比
    // ============================================================
    const double PEN_PHI = 1.6180339887498949;

    // 弾の役割
    enum {
        PEN_ROLE_EDGE = 0,   // 辺の小玉
        PEN_ROLE_VERTEX,     // 頂点の中玉
        PEN_ROLE_STAR,       // 頂点の大玉
        PEN_ROLE_THICK,      // 太い菱形の中心(菱形弾)
        PEN_ROLE_THIN        // 細い菱形の中心(中楕円弾)
    };

    // 弾の色(img_enemyShotXxx[] のインデックス)
    const int PEN_COL_RED = 0;
    const int PEN_COL_YELLOW = 1;
    const int PEN_COL_CYAN = 3;
    const int PEN_COL_BLUE = 4;
    const int PEN_COL_WHITE = 6;
    const int PEN_COL_ORANGE = 8;

    // ============================================================
    //  タイリングの生成(単位円内の座標で保持)
    // ============================================================
    struct sPenVec { double x, y; };
    struct sPenTri { int color; sPenVec a, b, c; };           // color 0:細い菱形の半分(赤) / 1:太い菱形の半分(青)
    struct sPenEdge { sPenVec p, q; bool red, blue; };
    struct sPenVert { sPenVec p; int deg; };

    // 出現する弾1つ分の設計図
    struct sPenDot {
        double ux, uy;      // 単位円内の座標
        int    role;
        int    color;
        double diag;        // 菱形の長い対角線の向き(単位円内の座標系での角度)
        int    appear;      // 出現フレーム
        int    launchDelay; // 中心弾の発射の遅れ
    };

    std::vector<sPenDot> g_penDots;   // 出現順にソート済み。初回の呼び出しで一度だけ作る

    sPenVec PenLerp(const sPenVec& p, const sPenVec& q, double t)
    {
        sPenVec r;
        r.x = p.x + (q.x - p.x) * t;
        r.y = p.y + (q.y - p.y) * t;
        return r;
    }

    bool PenSame(const sPenVec& p, const sPenVec& q)
    {
        return fabs(p.x - q.x) < 1e-6 && fabs(p.y - q.y) < 1e-6;
    }

    // 三角形を1回分割する(deflation)
    void PenDeflate(std::vector<sPenTri>& tris)
    {
        const double inv = 1.0 / PEN_PHI;
        std::vector<sPenTri> out;
        out.reserve(tris.size() * 3);
        for (size_t i = 0; i < tris.size(); i++) {
            const sPenTri& t = tris[i];
            if (t.color == 0) {
                sPenVec p = PenLerp(t.a, t.b, inv);
                out.push_back({ 0, t.c, p, t.b });
                out.push_back({ 1, p, t.c, t.a });
            }
            else {
                sPenVec q = PenLerp(t.b, t.a, inv);
                sPenVec r = PenLerp(t.b, t.c, inv);
                out.push_back({ 1, r, t.c, t.a });
                out.push_back({ 1, q, r, t.b });
                out.push_back({ 0, r, q, t.a });
            }
        }
        tris.swap(out);
    }

    // 辺を追加する。同じ辺が既にあれば、どちらの菱形に接するかのフラグだけ立てる
    void PenAddEdge(std::vector<sPenEdge>& edges, const sPenVec& p, const sPenVec& q, int color)
    {
        for (size_t i = 0; i < edges.size(); i++) {
            sPenEdge& e = edges[i];
            if ((PenSame(e.p, p) && PenSame(e.q, q)) || (PenSame(e.p, q) && PenSame(e.q, p))) {
                if (color == 0) e.red = true; else e.blue = true;
                return;
            }
        }
        sPenEdge e;
        e.p = p;
        e.q = q;
        e.red = (color == 0);
        e.blue = (color != 0);
        edges.push_back(e);
    }

    int PenFindVert(std::vector<sPenVert>& verts, const sPenVec& p)
    {
        for (size_t i = 0; i < verts.size(); i++) {
            if (PenSame(verts[i].p, p)) return (int)i;
        }
        sPenVert v;
        v.p = p;
        v.deg = 0;
        verts.push_back(v);
        return (int)verts.size() - 1;
    }

    void PenAddDot(double ux, double uy, int role, int color, double diag)
    {
        sPenDot d;
        d.ux = ux;
        d.uy = uy;
        d.role = role;
        d.color = color;
        d.diag = diag;
        double r = sqrt(ux * ux + uy * uy);
        if (r > 1.0) r = 1.0;
        // 中心から外周へ向かって出現。菱形の中心は辺より少し遅れて「中身が満ちる」ように出す
        d.appear = PEN_PRE + (int)(r * PEN_BUILD);
        if (role == PEN_ROLE_THICK || role == PEN_ROLE_THIN) d.appear += 8;
        // 外周ほど先に発射(崩壊は外側から内側へ波状に伝わる)
        d.launchDelay = (int)((1.0 - r) * PEN_LAUNCH_SPREAD);
        g_penDots.push_back(d);
    }

    bool PenDotLess(const sPenDot& a, const sPenDot& b)
    {
        return a.appear < b.appear;
    }

    void BuildPenroseTable()
    {
        if (!g_penDots.empty()) return;

        // ---- 1. 頂角36°の三角形10枚の「太陽」 ----
        std::vector<sPenTri> tris;
        for (int i = 0; i < 10; i++) {
            double a1 = (2 * i - 1) * DX_PI / 10.0;
            double a2 = (2 * i + 1) * DX_PI / 10.0;
            sPenTri t;
            t.color = 0;
            t.a.x = 0.0; t.a.y = 0.0;
            t.b.x = cos(a1); t.b.y = sin(a1);
            t.c.x = cos(a2); t.c.y = sin(a2);
            if (i % 2 == 0) std::swap(t.b, t.c);   // 1枚おきに鏡像にして隣と辺を共有させる
            tris.push_back(t);
        }

        // ---- 2. 分割 ----
        for (int i = 0; i < PEN_DEFLATE; i++) PenDeflate(tris);

        // ---- 3. 辺(脚 AB, AC)と頂点 ----
        //   底辺 BC は菱形の内側の対角線なので辺には含めない
        std::vector<sPenEdge> edges;
        for (size_t i = 0; i < tris.size(); i++) {
            PenAddEdge(edges, tris[i].a, tris[i].b, tris[i].color);
            PenAddEdge(edges, tris[i].a, tris[i].c, tris[i].color);
        }
        std::vector<sPenVert> verts;
        for (size_t i = 0; i < edges.size(); i++) {
            int ip = PenFindVert(verts, edges[i].p);
            verts[ip].deg++;
            int iq = PenFindVert(verts, edges[i].q);
            verts[iq].deg++;
        }

        // ---- 4. 辺の小玉 ----
        const double spacingUnit = PEN_EDGE_SPACING / PEN_RADIUS;
        for (size_t i = 0; i < edges.size(); i++) {
            const sPenEdge& e = edges[i];
            double dx = e.q.x - e.p.x, dy = e.q.y - e.p.y;
            double len = sqrt(dx * dx + dy * dy);
            int half = (int)floor(len / (2.0 * spacingUnit) + 0.5);
            if (half < 1) half = 1;
            int intervals = half * 2;   // 偶数にして、中央(k==half)をドアにできるようにする
            for (int k = 1; k < intervals; k++) {
                if (PEN_EDGE_DOOR && k == half) continue;
                double t = (double)k / (double)intervals;
                int color = PEN_COL_BLUE;
                if (e.red && e.blue) color = (k < half) ? PEN_COL_RED : PEN_COL_BLUE;
                else if (e.red) color = PEN_COL_RED;
                PenAddDot(e.p.x + dx * t, e.p.y + dy * t, PEN_ROLE_EDGE, color, 0.0);
            }
        }

        // ---- 5. 頂点 ----
        for (size_t i = 0; i < verts.size(); i++) {
            if (verts[i].deg >= PEN_STAR_DEGREE) {
                PenAddDot(verts[i].p.x, verts[i].p.y, PEN_ROLE_STAR, PEN_COL_YELLOW, 0.0);
            }
            else {
                PenAddDot(verts[i].p.x, verts[i].p.y, PEN_ROLE_VERTEX, PEN_COL_WHITE, 0.0);
            }
        }

        // ---- 6. 菱形の中心 ----
        //   同じ底辺 BC を共有する同色の三角形2枚で1つの菱形になる(外周の片割れは中心弾を出さない)
        std::vector<char> used(tris.size(), 0);
        for (size_t i = 0; i < tris.size(); i++) {
            if (used[i]) continue;
            const sPenTri& ti = tris[i];
            for (size_t j = i + 1; j < tris.size(); j++) {
                if (used[j]) continue;
                const sPenTri& tj = tris[j];
                if (tj.color != ti.color) continue;
                bool same = (PenSame(ti.b, tj.b) && PenSame(ti.c, tj.c)) || (PenSame(ti.b, tj.c) && PenSame(ti.c, tj.b));
                if (!same) continue;

                used[i] = used[j] = 1;
                double cx = (ti.b.x + ti.c.x) * 0.5;
                double cy = (ti.b.y + ti.c.y) * 0.5;
                if (ti.color == 1) {
                    // 太い菱形: 底辺BCが長い対角線
                    double diag = atan2(ti.c.y - ti.b.y, ti.c.x - ti.b.x);
                    PenAddDot(cx, cy, PEN_ROLE_THICK, PEN_COL_CYAN, diag);
                }
                else {
                    // 細い菱形: 頂点A同士を結ぶ線が長い対角線
                    double diag = atan2(tj.a.y - ti.a.y, tj.a.x - ti.a.x);
                    PenAddDot(cx, cy, PEN_ROLE_THIN, PEN_COL_ORANGE, diag);
                }
                break;
            }
        }

        // ---- 7. 出現順に並べる ----
        std::stable_sort(g_penDots.begin(), g_penDots.end(), PenDotLess);
    }

    // ============================================================
    //  タイリング全体の状態(拡大・回転・流れ出し)
    // ============================================================
    struct sPenMesh {
        double cx, cy;       // 中心
        double s;            // 拡大倍率
        double theta;        // 回転角
        double cosT, sinT;
        double dissolve;     // 外側へ流す距離
    };

    void PenMeshPos(const sPenMesh& m, double ux, double uy, double* px, double* py)
    {
        double lx = ux * PEN_RADIUS * m.s;
        double ly = uy * PEN_RADIUS * m.s;
        double x = m.cx + lx * m.cosT - ly * m.sinT;
        double y = m.cy + lx * m.sinT + ly * m.cosT;
        if (m.dissolve > 0.0) {
            double rx = x - m.cx, ry = y - m.cy;
            double r = sqrt(rx * rx + ry * ry);
            if (r < 1e-6) { rx = 0.0; ry = -1.0; r = 1.0; }   // ちょうど中心の弾は真上へ流す
            x += rx / r * m.dissolve;
            y += ry / r * m.dissolve;
        }
        *px = x;
        *py = y;
    }

    bool PenOutOfScreen(double x, double y)
    {
        return x < -PEN_CULL_MARGIN || x > PEN_SCREEN_SIZE + PEN_CULL_MARGIN
            || y < -PEN_CULL_MARGIN || y > PEN_SCREEN_SIZE + PEN_CULL_MARGIN;
    }

    // ============================================================
    //  弾幕本体
    // ============================================================
    void ShotPenrose(sEnemyShotSet* pEnemyShotSet)
    {
        BuildPenroseTable();

        const int f = pEnemyShotSet->count;
        const double baseAngle = pEnemyShotSet->param_d[0];
        const double rotDir = pEnemyShotSet->param_d[1];

        // ---- 効果音 ----
        if (f == 0) StopAndPlaySoundMem(sound_enemyCharge);                              // 予告
        if (f >= PEN_PRE && f < PEN_T_BUILD_END && (f - PEN_PRE) % 18 == 0) StopAndPlaySoundMem(sound_enemyShot_light);
        if (f == PEN_T_BUILD_END) StopAndPlaySoundMem(sound_enemyShot_heavy);            // 構築完了
        if (f == PEN_T_LAUNCH - 30) StopAndPlaySoundMem(sound_enemyCharge);              // 崩壊の予告
        if (f == PEN_T_LAUNCH) StopAndPlaySoundMem(sound_enemyShot_extreme);             // 崩壊開始

        // ---- タイリング全体の状態 ----
        int te = f - PEN_T_BUILD_END;      // 構築完了からの経過
        if (te < 0) te = 0;
        sPenMesh mesh;
        mesh.cx = pEnemyShotSet->x;
        mesh.cy = pEnemyShotSet->y;
        double ts = (double)te / PEN_EXPAND_TAU;
        mesh.s = 1.0 + 0.5 * ts * ts;
        mesh.theta = baseAngle + rotDir * PEN_ROT_RATE * (double)te;
        mesh.cosT = cos(mesh.theta);
        mesh.sinT = sin(mesh.theta);
        mesh.dissolve = 0.0;
        if (te > PEN_DISSOLVE_START) {
            double d = (double)(te - PEN_DISSOLVE_START);
            mesh.dissolve = PEN_DISSOLVE_ACC * d * d;
        }

        // ---- 出現 ----
        int cursor = pEnemyShotSet->param_i[0];
        while (cursor < (int)g_penDots.size() && g_penDots[cursor].appear <= f) {
            const sPenDot& dot = g_penDots[cursor];
            cursor++;

            double x, y;
            PenMeshPos(mesh, dot.ux, dot.uy, &x, &y);
            if (PenOutOfScreen(x, y)) continue;   // どうせメインルーチンに消されるので出さない

            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = x;
            pEnemyShot->y = y;
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->param_i[0] = dot.role;
            pEnemyShot->param_i[1] = PEN_T_LAUNCH + dot.launchDelay;   // 中心弾の発射フレーム
            pEnemyShot->param_i[2] = 0;                                // 0:タイリングに乗っている / 1:飛行中
            pEnemyShot->param_d[0] = dot.ux;
            pEnemyShot->param_d[1] = dot.uy;
            pEnemyShot->param_d[2] = dot.diag;

            // 弾の種類と半径: 小玉(2.5)、中玉(7.0)、大玉(20.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)
            switch (dot.role) {
            case PEN_ROLE_EDGE:   pEnemyShot->kind = img_enemyShotSmallBall[dot.color];  break;
            case PEN_ROLE_VERTEX: pEnemyShot->kind = img_enemyShotMediumBall[dot.color]; break;
            case PEN_ROLE_STAR:   pEnemyShot->kind = img_enemyShotLargeBall[dot.color];  break;
            case PEN_ROLE_THICK:  pEnemyShot->kind = img_enemyShotDiamond[dot.color];    break;
            case PEN_ROLE_THIN:   pEnemyShot->kind = img_enemyShotMediumOval[dot.color]; break;
            }

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        pEnemyShotSet->param_i[0] = cursor;
        // 全部出し終えたら、弾が全て消えた時点でこのShotSetも消えるようにする
        if (cursor >= (int)g_penDots.size()) pEnemyShotSet->alive = 0;

        // ---- 弾の更新 ----
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[2] == 1) {
                // 飛行中: 加速しながら直進(muki は発射時の向きのまま)
                pShot->speed += pShot->param_d[3];
                if (pShot->speed > pShot->param_d[4]) pShot->speed = pShot->param_d[4];
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else {
                // タイリングに乗っている: 全体の拡大・回転に合わせて位置を決める
                double ox = pShot->x, oy = pShot->y;
                double x, y;
                PenMeshPos(mesh, pShot->param_d[0], pShot->param_d[1], &x, &y);
                pShot->x = x;
                pShot->y = y;
                pShot->speed = sqrt((x - ox) * (x - ox) + (y - oy) * (y - oy));

                int role = pShot->param_i[0];
                if (role == PEN_ROLE_THICK || role == PEN_ROLE_THIN) {
                    // 菱形の長い対角線の向き(タイリングと一緒に回る)
                    pShot->muki = mesh.theta + pShot->param_d[2];

                    if (f >= pShot->param_i[1]) {
                        // 崩壊: 中心弾が飛び出す
                        pShot->param_i[2] = 1;
                        if (role == PEN_ROLE_THICK) {
                            // 太い菱形: 自機狙い
                            pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                            pShot->speed = PEN_THICK_V0;
                            pShot->param_d[3] = PEN_THICK_ACC;
                            pShot->param_d[4] = PEN_THICK_VMAX;
                        }
                        else {
                            // 細い菱形: 長い対角線の方向(画面の下向きを選ぶ)へ。時間差で加速
                            double ang = mesh.theta + pShot->param_d[2];
                            if (sin(ang) < 0.0) ang += DX_PI;
                            pShot->muki = ang;
                            pShot->speed = PEN_THIN_V0;
                            pShot->param_d[3] = PEN_THIN_ACC;
                            pShot->param_d[4] = PEN_THIN_VMAX;
                        }
                    }
                }
                else {
                    // 辺・頂点の弾(球)は、拡大の向き=中心から外向きを muki にする
                    double rx = x - mesh.cx, ry = y - mesh.cy;
                    if (rx * rx + ry * ry > 1e-6) pShot->muki = atan2(ry, rx);
                    else pShot->muki = -DX_PI / 2.0;
                }
            }
            pShot = pShot->next;
        }
    }

} // namespace

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_PenroseTile_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 120.0;
        enemy.maxHp = enemy.hp = 200;
    }

    // PEN_CYCLE フレームごとにタイリングを1つ展開する
    if ((count - 1) % PEN_CYCLE == 0) {
        int cycle = (count - 1) / PEN_CYCLE;

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPenrose;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = cycle;
        pEnemyShotSet->alive = 99999;   // 弾を出し終えるまでは、弾がゼロでも消されないようにする
        // 1周目は「太陽」の36°の扇の中心が真下を向く。サイクルごとに向きと回転方向を入れ替える
        pEnemyShotSet->param_d[0] = DX_PI / 10.0 + (double)(cycle % 2) * DX_PI / 5.0;
        pEnemyShotSet->param_d[1] = (cycle % 2 == 0) ? 1.0 : -1.0;
        pEnemyShotSet->param_i[0] = 0;  // 次に出す弾の番号

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}