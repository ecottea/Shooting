#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <vector>
#include <queue>
#include <cmath>

// ============================================================
//  夢幻「幻光天極」 実装
// ============================================================

// 正三角形の定数
static const double L = 300.0;
static const double R = 173.20508075688772; // L / sqrt(3)
static const double r = 86.60254037844386;  // R / 2

// 頂点座標（重心を原点とする）
static const double V0x = 0.0, V0y = R;
static const double V1x = -L / 2.0, V1y = -r;
static const double V2x = L / 2.0, V2y = -r;

// 各辺の中点
static const double M0x = -75.0, M0y = 43.30127018922193;
static const double M1x = 0.0, M1y = -86.60254037844386;
static const double M2x = 75.0, M2y = 43.30127018922193;

// 各辺の内向き法線（単位ベクトル）
static const double n0x = 0.8660254037844386, n0y = -0.5;
static const double n1x = 0.0, n1y = 1.0;
static const double n2x = -0.8660254037844386, n2y = -0.5;

// 基本パターンの要素
struct BaseElement {
    int type;       // 0=菱形弾, 1=楕円弾, 2=大玉
    double u, v;    // ローカル座標（菱形弾・大玉）
    double angle;   // 向き（菱形弾）
    double s, speed; // 周回距離と速度（楕円弾）
    double vu, vv;  // 速度（大玉）
};

static BaseElement baseElems[41];
static bool baseInitialized = false;

// タイル（アイソメトリ）構造体
struct Tile {
    double m00, m01, m10, m11;
    double tx, ty;
};

static std::vector<Tile> tiles;
static bool tilesInitialized = false;

// ------------------------------------------------------------
//  大玉の更新（正三角形内部で鏡面反射）
// ------------------------------------------------------------
static void UpdateLargeBall(BaseElement& be)
{
    be.u += be.vu;
    be.v += be.vv;

    for (int iter = 0; iter < 3; iter++) {
        bool reflected = false;

        // 辺0
        double d0 = n0x * (be.u - M0x) + n0y * (be.v - M0y);
        if (d0 < 0.0) {
            be.u -= 2.0 * d0 * n0x;
            be.v -= 2.0 * d0 * n0y;
            double vn = be.vu * n0x + be.vv * n0y;
            be.vu -= 2.0 * vn * n0x;
            be.vv -= 2.0 * vn * n0y;
            reflected = true;
        }

        // 辺1
        double d1 = n1x * (be.u - M1x) + n1y * (be.v - M1y);
        if (d1 < 0.0) {
            be.u -= 2.0 * d1 * n1x;
            be.v -= 2.0 * d1 * n1y;
            double vn = be.vu * n1x + be.vv * n1y;
            be.vu -= 2.0 * vn * n1x;
            be.vv -= 2.0 * vn * n1y;
            reflected = true;
        }

        // 辺2
        double d2 = n2x * (be.u - M2x) + n2y * (be.v - M2y);
        if (d2 < 0.0) {
            be.u -= 2.0 * d2 * n2x;
            be.v -= 2.0 * d2 * n2y;
            double vn = be.vu * n2x + be.vv * n2y;
            be.vu -= 2.0 * vn * n2x;
            be.vv -= 2.0 * vn * n2y;
            reflected = true;
        }

        if (!reflected) break;
    }
}

// ------------------------------------------------------------
//  基本要素の初期化
// ------------------------------------------------------------
static void InitBaseElements()
{
    // 菱形弾（各辺10個、頂点を避けて等間隔）
    for (int e = 0; e < 3; e++) {
        double sx, sy, ex, ey;
        if (e == 0) { sx = V0x; sy = V0y; ex = V1x; ey = V1y; }
        else if (e == 1) { sx = V1x; sy = V1y; ex = V2x; ey = V2y; }
        else { sx = V2x; sy = V2y; ex = V0x; ey = V0y; }

        double angle = atan2(ey - sy, ex - sx);
        for (int i = 0; i < 10; i++) {
            double t = (i + 0.5) / 10.0;
            int idx = e * 10 + i;
            baseElems[idx].type = 0;
            baseElems[idx].u = sx + t * (ex - sx);
            baseElems[idx].v = sy + t * (ey - sy);
            baseElems[idx].angle = angle;
        }
    }

    // 楕円弾（周囲を6個が周回）
    for (int i = 0; i < 6; i++) {
        int idx = 30 + i;
        baseElems[idx].type = 1;
        baseElems[idx].s = i * 150.0;
        baseElems[idx].speed = 0.5;
    }

    // 大玉（内部を5個が跳ね回る）
    for (int i = 0; i < 5; i++) {
        int idx = 36 + i;
        baseElems[idx].type = 2;
    }
    baseElems[36].u = 0.0;   baseElems[36].v = 0.0;   baseElems[36].vu = 0.8;  baseElems[36].vv = 0.3;
    baseElems[37].u = 40.0;  baseElems[37].v = 20.0;  baseElems[37].vu = -0.6; baseElems[37].vv = 0.7;
    baseElems[38].u = -40.0; baseElems[38].v = 20.0;  baseElems[38].vu = 0.5;  baseElems[38].vv = -0.8;
    baseElems[39].u = 20.0;  baseElems[39].v = -30.0; baseElems[39].vu = -0.7; baseElems[39].vv = -0.4;
    baseElems[40].u = -20.0; baseElems[40].v = -30.0; baseElems[40].vu = 0.4;  baseElems[40].vv = 0.9;

    baseInitialized = true;
}

// ------------------------------------------------------------
//  タイル（鏡映群）の生成
// ------------------------------------------------------------
static void InitTiles()
{
    tiles.clear();

    Tile start = { 1, 0, 0, 1, 0, 0 };
    tiles.push_back(start);

    std::vector<std::pair<double, double>> visited;
    visited.push_back({ 0.0, 0.0 });

    std::queue<int> q;
    q.push(0);

    const double R_max = 650.0;

    while (!q.empty()) {
        int idx = q.front();
        q.pop();
        Tile cur = tiles[idx];

        for (int r = 0; r < 3; r++) {
            double M_r[2][2];
            double t_r[2];

            if (r == 0) {
                M_r[0][0] = -0.5; M_r[0][1] = 0.8660254037844386;
                M_r[1][0] = 0.8660254037844386; M_r[1][1] = 0.5;
                t_r[0] = -150.0; t_r[1] = 86.60254037844386;
            }
            else if (r == 1) {
                M_r[0][0] = 1.0; M_r[0][1] = 0.0;
                M_r[1][0] = 0.0; M_r[1][1] = -1.0;
                t_r[0] = 0.0; t_r[1] = -173.20508075688772;
            }
            else {
                M_r[0][0] = -0.5; M_r[0][1] = -0.8660254037844386;
                M_r[1][0] = -0.8660254037844386; M_r[1][1] = 0.5;
                t_r[0] = 150.0; t_r[1] = 86.60254037844386;
            }

            double m00 = cur.m00 * M_r[0][0] + cur.m01 * M_r[1][0];
            double m01 = cur.m00 * M_r[0][1] + cur.m01 * M_r[1][1];
            double m10 = cur.m10 * M_r[0][0] + cur.m11 * M_r[1][0];
            double m11 = cur.m10 * M_r[0][1] + cur.m11 * M_r[1][1];

            double tx = cur.m00 * t_r[0] + cur.m01 * t_r[1] + cur.tx;
            double ty = cur.m10 * t_r[0] + cur.m11 * t_r[1] + cur.ty;

            if (tx * tx + ty * ty > R_max * R_max) continue;

            bool found = false;
            for (auto& p : visited) {
                double dx = p.first - tx;
                double dy = p.second - ty;
                if (dx * dx + dy * dy < 1e-6) { found = true; break; }
            }
            if (found) continue;

            Tile nt = { m00, m01, m10, m11, tx, ty };
            int nidx = (int)tiles.size();
            tiles.push_back(nt);
            visited.push_back({ tx, ty });
            q.push(nidx);
        }
    }

    tilesInitialized = true;
}

// ------------------------------------------------------------
//  弾幕パターン関数
// ------------------------------------------------------------
static void ShotKaleidoscope(sEnemyShotSet* pEnemyShotSet)
{
    if (!baseInitialized) InitBaseElements();
    if (!tilesInitialized) InitTiles();

    // 初回スポーン
    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        int numTiles = (int)tiles.size();
        for (int ti = 0; ti < numTiles; ti++) {
            for (int bi = 0; bi < 41; bi++) {
                sEnemyShot* pShot = new sEnemyShot;
                pShot->param_i[0] = ti;
                pShot->param_i[1] = bi;
                pShot->margin = 2000.0;

                int type = baseElems[bi].type;
                if (type == 0)      pShot->kind = img_enemyShotDiamond[3];      // シアン
                else if (type == 1) pShot->kind = img_enemyShotMediumOval[1];   // 黄
                else                pShot->kind = img_enemyShotLargeBall[0];    // 赤

                pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                pEnemyShotSet->pEnemyShotHead->prev = pShot;
            }
        }
    }

    // 楕円弾の更新
    for (int i = 0; i < 6; i++) {
        BaseElement& be = baseElems[30 + i];
        be.s += be.speed;
        while (be.s >= 900.0) be.s -= 900.0;
    }

    // 大玉の更新
    for (int i = 0; i < 5; i++) {
        BaseElement& be = baseElems[36 + i];
        UpdateLargeBall(be);
    }

    // 全体変換（平行移動＋回転）
    int T = pEnemyShotSet->count;
    double phi = 0.005 * T;
    double cosphi = cos(phi);
    double sinphi = sin(phi);

    double M_global00 = cosphi, M_global01 = -sinphi;
    double M_global10 = sinphi, M_global11 = cosphi;

    double ox = 40.0 * sin(0.01 * T)+T*0.2;
    double oy = 30.0 * cos(0.013 * T)+T*0.2;
    double t_global_x = 240.0 + ox;
    double t_global_y = 240.0 + oy;

    // 各弾の位置更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int ti = pShot->param_i[0];
        int bi = pShot->param_i[1];
        Tile& tile = tiles[ti];

        // タイル変換と全体変換の合成
        double m00 = M_global00 * tile.m00 + M_global01 * tile.m10;
        double m01 = M_global00 * tile.m01 + M_global01 * tile.m11;
        double m10 = M_global10 * tile.m00 + M_global11 * tile.m10;
        double m11 = M_global10 * tile.m01 + M_global11 * tile.m11;
        double tx = M_global00 * tile.tx + M_global01 * tile.ty + t_global_x;
        double ty = M_global10 * tile.tx + M_global11 * tile.ty + t_global_y;

        BaseElement& be = baseElems[bi];
        double u, v, angle;

        if (be.type == 0) {
            // 菱形弾（静止）
            u = be.u;
            v = be.v;
            angle = be.angle;
        }
        else if (be.type == 1) {
            // 楕円弾（周回）
            double s = be.s;
            if (s < 300.0) {
                double t = s / 300.0;
                u = V0x + t * (V1x - V0x);
                v = V0y + t * (V1y - V0y);
                angle = atan2(V1y - V0y, V1x - V0x);
            }
            else if (s < 600.0) {
                double t = (s - 300.0) / 300.0;
                u = V1x + t * (V2x - V1x);
                v = V1y + t * (V2y - V1y);
                angle = atan2(V2y - V1y, V2x - V1x);
            }
            else {
                double t = (s - 600.0) / 300.0;
                u = V2x + t * (V0x - V2x);
                v = V2y + t * (V0y - V2y);
                angle = atan2(V0y - V2y, V0x - V2x);
            }
        }
        else {
            // 大玉
            u = be.u;
            v = be.v;
            angle = 0.0;
        }

        pShot->x = m00 * u + m01 * v + tx;
        pShot->y = m10 * u + m11 * v + ty;

        if (be.type == 0 || be.type == 1) {
            double dx = cos(angle);
            double dy = sin(angle);
            double wx = m00 * dx + m01 * dy;
            double wy = m10 * dx + m11 * dy;
            pShot->muki = atan2(wy, wx);
        }
        else {
            pShot->muki = 0.0;
        }
        pShot->speed = 0.0;

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  敵本体のパターン関数
// ------------------------------------------------------------
void EnemyPat_GenkoTenkyoku_DeepSeek()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        shot_count = 0;

        // 初期化
        if (!baseInitialized) InitBaseElements();
        if (!tilesInitialized) InitTiles();

        // 弾幕セットを生成
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKaleidoscope;
        pEnemyShotSet->x = 240.0;
        pEnemyShotSet->y = 240.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 100000;

        pEnemyShotSet->pEnemyShotHead = nullptr;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }
}