#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <vector>
#include <set>
#include <utility>

// ============================================================
//  夢幻「幻光天極」
//
//  基本パターン（一辺300pxの正三角形）
//    ・辺上に菱形弾を等間隔で配置（辺の向きに沿う）
//    ・周上を楕円弾が低速で周回（進行方向＝辺の向き）
//    ・内部を大玉が低速で移動し、弾の中心が辺に達したら鏡面反射
//  これを三角形の各辺で次々と鏡映して正三角形格子状に平面充填（万華鏡）し、
//  全体を平行移動＋回転させる。
//
//  実装方針
//    ・基本三角形を重心原点の「格子座標系」に置く。
//    ・格子上の各三角形は、基本三角形に鏡映を繰り返した合成写像 g（アフィン変換）で得られる。
//      大玉・楕円弾は基本三角形内で1回だけ計算し、g で全タイルへ写す。
//    ・菱形弾は格子辺上に静止しているので、格子座標をそのまま保持する。
//    ・格子座標 → 画面座標は「回転(原点中心) + 平行移動」。
//    ・弾は最初に必要数だけ生成して毎フレーム座標を書き換える（生成・削除は行わない）。
//      画面外判定で消えないよう margin は十分大きくとる。
// ============================================================

namespace {

    // ---------------- 調整用パラメータ ----------------
    const double kTriSide = 300.0;                 // 正三角形の一辺
    const double kSqrt3 = 1.7320508075688772;
    const int    kEdgeDiv = 15-5;                    // 一辺あたりの菱形弾の数（間隔 = 300/15 = 20px）
    const int    kOvalNum = 6;                     // 基本三角形1個あたりの楕円弾（周上に等間隔）
    const double kOvalSpeed = 0.8;                   // 楕円弾の周回速度 [px/frame]
    const int    kBallNum = 3+1;                     // 基本三角形1個あたりの大玉
    const double kBallSpeed = 1.1;                   // 大玉の速さ [px/frame]

    const double kPatCx = 240.0-200;                 // パターン全体の中心（画面中央）
    const double kPatCy = 240.0;
    const double kRotSpeed = 0.006;                 // 回転速度 [rad/frame]（約0.34°/frame）
    const double kTransRadius = 100.0;                 // 平行移動の軌道半径 [px]
    const double kTransOmega = 0.012;                 // 平行移動の位相速度 [rad/frame]（速さ約1.2px/frame）

    // 格子座標系で必要な範囲の半径。
    // 画面の隅(約340) + 弾の大きさ(20) + 平行移動の振れ幅(100) = 460 に余裕を足した値。
    const double kCoverR = 470.0;
    const int    kLatN = 8;                     // 菱形弾の格子点探索範囲（-kLatN〜kLatN）

    const int    kRevealStart = 60;                    // 弾幕が現れ始めるフレーム（それまでは予告音のみ）
    const double kRevealSpeed = 6.0;                   // 敵を中心に弾幕が広がる速さ [px/frame]
    const double kShotMargin = 3000.0;                // 画面外で消えないための margin
    const double kParkX = -1000.0;               // 未出現の弾の待機座標（margin 内の画面外）
    const double kParkY = -1000.0;

    // 弾の役割（param_i[0]）
    const int kRoleDiamond = 0;
    const int kRoleOval = 1;
    const int kRoleBall = 2;

    // ---------------- アフィン変換 ----------------
    // x' = a*x + b*y + tx,  y' = c*x + d*y + ty
    struct sAffine {
        double a, b, c, d, tx, ty;
    };

    struct sTile {
        double  vx[3], vy[3]; // 頂点（格子座標系）
        sAffine g;            // 基本三角形 → この三角形 への写像
    };

    // 基本三角形の頂点（重心が原点）
    void GetBaseVertex(int i, double* px, double* py)
    {
        const double h = kTriSide / kSqrt3; // 重心から頂点までの距離
        switch (i) {
        case 0:  *px = -kTriSide * 0.5; *py = -h * 0.5; break;
        case 1:  *px = kTriSide * 0.5; *py = -h * 0.5; break;
        default: *px = 0.0;             *py = h;        break;
        }
    }

    // 直線 uv に関する鏡映 ρ を g の後に合成する: out = ρ ∘ g
    void ComposeReflection(const sAffine& g, double ux, double uy, double vx, double vy, sAffine* out)
    {
        double dx = vx - ux, dy = vy - uy;
        const double len = sqrt(dx * dx + dy * dy);
        dx /= len; dy /= len;
        const double pa = 2.0 * dx * dx - 1.0;
        const double pb = 2.0 * dx * dy;
        const double pc = pb;
        const double pd = 2.0 * dy * dy - 1.0;

        out->a = pa * g.a + pb * g.c;
        out->b = pa * g.b + pb * g.d;
        out->c = pc * g.a + pd * g.c;
        out->d = pc * g.b + pd * g.d;

        const double tx = g.tx - ux, ty = g.ty - uy;
        out->tx = ux + pa * tx + pb * ty;
        out->ty = uy + pc * tx + pd * ty;
    }

    void ApplyPoint(const sAffine& g, double x, double y, double* ox, double* oy)
    {
        *ox = g.a * x + g.b * y + g.tx;
        *oy = g.c * x + g.d * y + g.ty;
    }

    void ApplyDir(const sAffine& g, double x, double y, double* ox, double* oy)
    {
        *ox = g.a * x + g.b * y;
        *oy = g.c * x + g.d * y;
    }

    std::pair<int, int> TileKey(const sTile& t)
    {
        const double cx = (t.vx[0] + t.vx[1] + t.vx[2]) / 3.0;
        const double cy = (t.vy[0] + t.vy[1] + t.vy[2]) / 3.0;
        return std::make_pair((int)floor(cx + 0.5), (int)floor(cy + 0.5));
    }

    // 基本三角形から鏡映で広げ、格子座標系の原点付近を覆うタイル集合を作る
    void BuildTiles(std::vector<sTile>& tiles)
    {
        const double circumR = kTriSide / kSqrt3;
        const double limit = kCoverR + circumR; // タイルの重心がこの距離以内なら対象

        tiles.clear();
        std::set<std::pair<int, int> > visited;

        sTile base;
        for (int i = 0; i < 3; i++) GetBaseVertex(i, &base.vx[i], &base.vy[i]);
        base.g.a = 1.0; base.g.b = 0.0; base.g.c = 0.0; base.g.d = 1.0;
        base.g.tx = 0.0; base.g.ty = 0.0;
        tiles.push_back(base);
        visited.insert(TileKey(base));

        for (size_t i = 0; i < tiles.size(); i++) {
            const sTile cur = tiles[i]; // push_back で再配置されるのでコピーを使う
            for (int e = 0; e < 3; e++) {
                const int iu = e, iv = (e + 1) % 3, iw = (e + 2) % 3;

                sTile nt;
                nt.vx[0] = cur.vx[iu]; nt.vy[0] = cur.vy[iu];
                nt.vx[1] = cur.vx[iv]; nt.vy[1] = cur.vy[iv];
                // 正三角形なので、辺 uv に関する w の鏡像は u+v-w
                nt.vx[2] = cur.vx[iu] + cur.vx[iv] - cur.vx[iw];
                nt.vy[2] = cur.vy[iu] + cur.vy[iv] - cur.vy[iw];

                const double cx = (nt.vx[0] + nt.vx[1] + nt.vx[2]) / 3.0;
                const double cy = (nt.vy[0] + nt.vy[1] + nt.vy[2]) / 3.0;
                if (cx * cx + cy * cy > limit * limit) continue;

                const std::pair<int, int> k = TileKey(nt);
                if (visited.count(k)) continue;
                visited.insert(k);

                ComposeReflection(cur.g, cur.vx[iu], cur.vy[iu], cur.vx[iv], cur.vy[iv], &nt.g);
                tiles.push_back(nt);
            }
        }
    }

    // 基本三角形の周上の位置・向き（s: 0〜3*一辺）
    void GetBasePerimeter(double s, double* px, double* py, double* dx, double* dy)
    {
        int e = (int)(s / kTriSide);
        if (e < 0) e = 0;
        if (e > 2) e = 2;
        const double f = (s - e * kTriSide) / kTriSide;

        double x0, y0, x1, y1;
        GetBaseVertex(e, &x0, &y0);
        GetBaseVertex((e + 1) % 3, &x1, &y1);

        *px = x0 + (x1 - x0) * f;
        *py = y0 + (y1 - y0) * f;
        *dx = (x1 - x0) / kTriSide;
        *dy = (y1 - y0) / kTriSide;
    }

    // 大玉を1フレーム進める（基本三角形内。弾の中心が辺に達したら鏡面反射）
    void UpdateBalls(sEnemyShotSet* pSet)
    {
        for (int k = 0; k < kBallNum; k++) {
            double* b = &pSet->param_d[k * 4]; // x, y, vx, vy
            b[0] += b[2];
            b[1] += b[3];

            // 頂点付近では複数の辺を越えることがあるので数回繰り返す
            for (int iter = 0; iter < 4; iter++) {
                bool hit = false;
                for (int e = 0; e < 3; e++) {
                    double x0, y0, x1, y1;
                    GetBaseVertex(e, &x0, &y0);
                    GetBaseVertex((e + 1) % 3, &x1, &y1);

                    // 内向き単位法線（重心＝原点側が正）
                    double nx = -(y1 - y0) / kTriSide;
                    double ny = (x1 - x0) / kTriSide;
                    if (nx * (-x0) + ny * (-y0) < 0.0) { nx = -nx; ny = -ny; }

                    const double dist = nx * (b[0] - x0) + ny * (b[1] - y0);
                    if (dist < 0.0) {
                        b[0] -= 2.0 * dist * nx;
                        b[1] -= 2.0 * dist * ny;
                        const double vn = b[2] * nx + b[3] * ny;
                        if (vn < 0.0) {
                            b[2] -= 2.0 * vn * nx;
                            b[3] -= 2.0 * vn * ny;
                        }
                        hit = true;
                    }
                }
                if (!hit) break;
            }
        }
    }

    // 弾を生成してリストに追加（座標は後で更新するので待機座標に置く）
    sEnemyShot* AddShot(sEnemyShotSet* pSet, int kindImg, int role, int idx)
    {
        sEnemyShot* p = new sEnemyShot;
        p->kind = kindImg;
        p->margin = kShotMargin;
        p->x = kParkX;
        p->y = kParkY;
        p->speed = 0.0;
        p->muki = 0.0;
        p->param_i[0] = role;
        p->param_i[1] = idx;

        p->prev = pSet->pEnemyShotHead->prev;
        p->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = p;
        pSet->pEnemyShotHead->prev = p;
        return p;
    }

    void StoreAffine(sEnemyShot* p, const sAffine& g)
    {
        p->param_d[0] = g.a;  p->param_d[1] = g.b;
        p->param_d[2] = g.c;  p->param_d[3] = g.d;
        p->param_d[4] = g.tx; p->param_d[5] = g.ty;
    }

    sAffine LoadAffine(const sEnemyShot* p)
    {
        sAffine g;
        g.a = p->param_d[0];  g.b = p->param_d[1];
        g.c = p->param_d[2];  g.d = p->param_d[3];
        g.tx = p->param_d[4]; g.ty = p->param_d[5];
        return g;
    }

    // 弾幕本体：万華鏡
    void ShotKaleidoscope(sEnemyShotSet* pSet)
    {
        const double L = kTriSide;

        // ---------------- 初期化・弾の生成 ----------------
        if (pSet->count == 0) {
            // 大玉の初期状態（基本三角形内, param_d[k*4..k*4+3] = x, y, vx, vy）
            const double inR = L / (2.0 * kSqrt3); // 内接円半径
            const double phase = GetRand(359) / 180.0 * DX_PI;
            for (int k = 0; k < kBallNum; k++) {
                const double a = phase + 2.0 * DX_PI * k / kBallNum;
                const double v = GetRand(359) / 180.0 * DX_PI;
                pSet->param_d[k * 4 + 0] = inR * 0.5 * cos(a);
                pSet->param_d[k * 4 + 1] = inR * 0.5 * sin(a);
                pSet->param_d[k * 4 + 2] = kBallSpeed * cos(v);
                pSet->param_d[k * 4 + 3] = kBallSpeed * sin(v);
            }

            std::vector<sTile> tiles;
            BuildTiles(tiles);

            // 大玉（下に描かれるよう先に生成）
            for (size_t t = 0; t < tiles.size(); t++) {
                for (int k = 0; k < kBallNum; k++) {
                    sEnemyShot* p = AddShot(pSet, img_enemyShotLargeBall[0], kRoleBall, k);
                    StoreAffine(p, tiles[t].g);
                }
            }

            // 菱形弾：格子の全辺に等間隔で配置（頂点上には置かず、頂点をまたいでも間隔が等しくなる）
            // 格子ベクトル a=(L,0), b=(L/2, L√3/2), 辺の種類は a, b, b-a の3方向
            const double edgeVx[3] = { L, L * 0.5, -L * 0.5 };
            const double edgeVy[3] = { 0.0, L * kSqrt3 * 0.5, L * kSqrt3 * 0.5 };
            const int    edgeColor[3] = { 3, 4, 5 }; // シアン・青・マゼンタ
            const double originX = -L * 0.5;            // 基本三角形の重心が原点になるように格子をずらす
            const double originY = -L / (2.0 * kSqrt3);
            for (int i = -kLatN; i <= kLatN; i++) {
                for (int j = -kLatN; j <= kLatN; j++) {
                    const double px = originX + i * L + j * L * 0.5;
                    const double py = originY + j * L * kSqrt3 * 0.5;
                    for (int type = 0; type < 3; type++) {
                        for (int k = 0; k < kEdgeDiv; k++) {
                            const double f = (k + 0.5) / kEdgeDiv;
                            const double qx = px + edgeVx[type] * f;
                            const double qy = py + edgeVy[type] * f;
                            if (qx * qx + qy * qy > kCoverR * kCoverR) continue;

                            sEnemyShot* p = AddShot(pSet, img_enemyShotDiamond[edgeColor[type]], kRoleDiamond, type);
                            p->param_d[0] = qx;
                            p->param_d[1] = qy;
                            p->param_d[2] = atan2(edgeVy[type], edgeVx[type]); // 辺の向き（格子座標系）
                        }
                    }
                }
            }

            // 楕円弾
            for (size_t t = 0; t < tiles.size(); t++) {
                for (int k = 0; k < kOvalNum; k++) {
                    sEnemyShot* p = AddShot(pSet, img_enemyShotMediumOval[1], kRoleOval, k);
                    StoreAffine(p, tiles[t].g);
                }
            }
        }

        // 弾幕の出現合図
        if (pSet->count == kRevealStart) {
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        }

        UpdateBalls(pSet);

        // ---------------- 座標更新 ----------------
        const int    c = pSet->count;
        const double th = kRotSpeed * c;
        const double cs = cos(th), sn = sin(th);
        const double phi = kTransOmega * c;
        const double ox = kPatCx + kTransRadius * cos(phi);
        const double oy = kPatCy + kTransRadius * sin(phi);
        const double revealR = (c - kRevealStart) * kRevealSpeed;
        const double perimeter = 3.0 * L;

        sEnemyShot* pHead = pSet->pEnemyShotHead;
        for (sEnemyShot* p = pHead->next; p != pHead; p = p->next) {
            double qx = 0.0, qy = 0.0; // 格子座標系での位置
            double ang = 0.0;          // 格子座標系での向き

            switch (p->param_i[0]) {
            case kRoleDiamond:
                qx = p->param_d[0];
                qy = p->param_d[1];
                ang = p->param_d[2];
                break;

            case kRoleOval: {
                const double s = fmod(p->param_i[1] * perimeter / kOvalNum + kOvalSpeed * c, perimeter);
                double bx, by, bdx, bdy, dx, dy;
                GetBasePerimeter(s, &bx, &by, &bdx, &bdy);
                const sAffine g = LoadAffine(p);
                ApplyPoint(g, bx, by, &qx, &qy);
                ApplyDir(g, bdx, bdy, &dx, &dy);
                ang = atan2(dy, dx);
                break;
            }

            default: { // kRoleBall
                const double* b = &pSet->param_d[p->param_i[1] * 4];
                double dx, dy;
                const sAffine g = LoadAffine(p);
                ApplyPoint(g, b[0], b[1], &qx, &qy);
                ApplyDir(g, b[2], b[3], &dx, &dy);
                ang = atan2(dy, dx);
                break;
            }
            }

            // 格子座標 → 画面座標（回転 + 平行移動）
            const double wx = ox + cs * qx - sn * qy;
            const double wy = oy + sn * qx + cs * qy;
            p->muki = ang + th;

            // 敵を中心に広がる円の内側だけ出現させる
            double nx = kParkX, ny = kParkY;
            const double rx = wx - pSet->x, ry = wy - pSet->y;
            if (revealR >= 0.0 && rx * rx + ry * ry <= revealR * revealR) {
                nx = wx;
                ny = wy;
            }

            const double mx = nx - p->x, my = ny - p->y;
            const double sp = sqrt(mx * mx + my * my);
            p->speed = (sp < 50.0) ? sp : 0.0; // 出現・待機の瞬間移動は速度に含めない
            p->x = nx;
            p->y = ny;
        }
    }

} // namespace

// 敵本体のパターン
void EnemyPat_GenkoTenkyoku_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと

        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKaleidoscope;
        pEnemyShotSet->x = enemy.x; // 弾幕が広がる中心
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999; // 弾幕が終わるまで ShotSet を消さない

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}