#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>
#include <vector>

namespace {
    constexpr double PI = DX_PI;
    constexpr double TWO_PI = DX_PI * 2.0;
    constexpr double SQRT3 = 1.7320508075688772;

    // 基本正三角形の一辺の長さ（px）
    constexpr double TRI_SIDE = 300.0;
    // 外接円半径（中心から各頂点までの距離）
    constexpr double TRI_RADIUS = TRI_SIDE / SQRT3;
    // 内接円半径（中心から各辺までの距離）
    constexpr double TRI_INRADIUS = TRI_SIDE / (2.0 * SQRT3);

    // 弾の種類識別用（sEnemyShot::param_i[0]）
    enum ShotRole {
        ROLE_DIAMOND = 0, // 辺上等間隔の菱形弾
        ROLE_OVAL = 1, // 辺上を低速移動する楕円弾
        ROLE_LARGE = 2  // 内部を移動し辺で鏡面反射する大玉
    };

    // 基本正三角形のローカル座標系における2D等長変換（回転＋鏡映）
    // (lx, ly) -> (a * lx + b * ly + tx, c * lx + d * ly + ty)
    struct TriIsometry {
        double a = 1.0, b = 0.0, tx = 0.0;
        double c = 0.0, d = 1.0, ty = 0.0;

        void transformPoint(double lx, double ly, double& outX, double& outY) const {
            outX = a * lx + b * ly + tx;
            outY = c * lx + d * ly + ty;
        }

        double transformAngle(double localAngle) const {
            const double dx = std::cos(localAngle);
            const double dy = std::sin(localAngle);
            const double ux = a * dx + b * dy;
            const double uy = c * dx + d * dy;
            return std::atan2(uy, ux);
        }

        // この三角形の辺 i（0, 1, 2）で鏡面反射した隣接三角形の等長変換を返す
        TriIsometry reflectAcrossEdge(int edgeIdx) const {
            // ローカル空間での辺の中点 M と外向き単位法線 N
            double mx = 0.0, my = 0.0, nx = 0.0, ny = 0.0;
            if (edgeIdx == 0) {
                // 頂点0(0, -R) と 頂点1(L/2, R/2) を結ぶ右上辺
                mx = TRI_SIDE * 0.25;
                my = -TRI_RADIUS * 0.25;
                nx = 0.5 * SQRT3;
                ny = -0.5;
            }
            else if (edgeIdx == 1) {
                // 頂点1(L/2, R/2) と 頂点2(-L/2, R/2) を結ぶ下辺
                mx = 0.0;
                my = TRI_RADIUS * 0.5;
                nx = 0.0;
                ny = 1.0;
            }
            else {
                // 頂点2(-L/2, R/2) と 頂点0(0, -R) を結ぶ左上辺
                mx = -TRI_SIDE * 0.25;
                my = -TRI_RADIUS * 0.25;
                nx = -0.5 * SQRT3;
                ny = -0.5;
            }

            // ローカル空間での鏡映行列 R_local = I - 2 * N * N^T, 並進 2*(M·N)*N
            const double r00 = 1.0 - 2.0 * nx * nx;
            const double r01 = -2.0 * nx * ny;
            const double r10 = -2.0 * ny * nx;
            const double r11 = 1.0 - 2.0 * ny * ny;
            const double dotMN = mx * nx + my * ny;
            const double rtx = 2.0 * dotMN * nx;
            const double rty = 2.0 * dotMN * ny;

            // 合成変換：まず R_local を適用してから現在の isometry を適用
            TriIsometry res;
            res.a = a * r00 + b * r10;
            res.b = a * r01 + b * r11;
            res.tx = a * rtx + b * rty + tx;

            res.c = c * r00 + d * r10;
            res.d = c * r01 + d * r11;
            res.ty = c * rtx + d * rty + ty;
            return res;
        }
    };

    // 格子状に平面充填する正三角形群を生成
    std::vector<TriIsometry> BuildTriangleLattice(double maxRadius) {
        std::vector<TriIsometry> result;
        TriIsometry root;
        result.push_back(root);

        for (std::size_t idx = 0; idx < result.size(); ++idx) {
            const TriIsometry cur = result[idx];
            for (int e = 0; e < 3; ++e) {
                TriIsometry next = cur.reflectAcrossEdge(e);
                double cx = 0.0, cy = 0.0;
                next.transformPoint(0.0, 0.0, cx, cy);

                if (std::hypot(cx, cy) > maxRadius) continue;

                bool duplicated = false;
                for (const auto& existing : result) {
                    double ex = 0.0, ey = 0.0;
                    existing.transformPoint(0.0, 0.0, ex, ey);
                    const double detDiff =
                        std::fabs((existing.a * existing.d - existing.b * existing.c) -
                            (next.a * next.d - next.b * next.c));
                    if (std::hypot(ex - cx, ey - cy) < 1.0 && detDiff < 1e-3) {
                        duplicated = true;
                        break;
                    }
                }
                if (!duplicated) {
                    result.push_back(next);
                }
            }
        }
        return result;
    }

    // 角度を [-PI, PI] に正規化
    double NormalizeAngle(double rad) {
        while (rad > PI) rad -= TWO_PI;
        while (rad < -PI) rad += TWO_PI;
        return rad;
    }

    // 基本正三角形（中心原点、一辺 TRI_SIDE）の各辺の始点・終点・単位接線・内向き単位法線を取得
    // 頂点:
    //   V0 = (0, -TRI_RADIUS)
    //   V1 = (TRI_SIDE * 0.5, TRI_RADIUS * 0.5)
    //   V2 = (-TRI_SIDE * 0.5, TRI_RADIUS * 0.5)
    void GetEdgeSegment(int edgeIdx,
        double& sx, double& sy,
        double& ex, double& ey,
        double& tx, double& ty,
        double& inNx, double& inNy) {
        const double v0x = 0.0, v0y = -TRI_RADIUS;
        const double v1x = TRI_SIDE * 0.5, v1y = TRI_RADIUS * 0.5;
        const double v2x = -TRI_SIDE * 0.5, v2y = TRI_RADIUS * 0.5;

        if (edgeIdx == 0) {
            sx = v0x; sy = v0y;
            ex = v1x; ey = v1y;
        }
        else if (edgeIdx == 1) {
            sx = v1x; sy = v1y;
            ex = v2x; ey = v2y;
        }
        else {
            sx = v2x; sy = v2y;
            ex = v0x; ey = v0y;
        }

        tx = (ex - sx) / TRI_SIDE;
        ty = (ey - sy) / TRI_SIDE;
        // (tx, ty) を反時計回りに90度回転すると三角形内部向きの法線になる
        inNx = -ty;
        inNy = tx;
    }

    // 弾をリンクリスト末尾へ追加
    void AppendShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // ワールド座標へ変換（格子平行移動＋全体回転）
    void UpdateShotWorldTransform(sEnemyShot* pShot,
        double latticeX, double latticeY,
        double rotAngle) {
        // param_d[0], param_d[1]: 格子空間座標 (ux, uy)
        // param_d[2]: 格子空間での進行方向（rad）
        const double ux = pShot->param_d[0];
        const double uy = pShot->param_d[1];
        const double uAngle = pShot->param_d[2];

        const double c = std::cos(rotAngle);
        const double s = std::sin(rotAngle);

        pShot->x = latticeX + (ux * c - uy * s);
        pShot->y = latticeY + (ux * s + uy * c);
        pShot->muki = NormalizeAngle(uAngle + rotAngle);
    }
} // namespace

// 夢幻「幻光天極」弾幕処理
static void ShotMugenGenkoTenkyoku(sEnemyShotSet* pEnemyShotSet)
{
    // param_d[0], param_d[1]: 格子中心の平行移動位置
    // param_d[2]: 全体の回転角（rad）
    // param_d[3], param_d[4]: 格子中心の平行移動速度（vx, vy）
    // param_d[5]: 全体の角速度（rad/frame）

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        // 画面(480x480)を平行移動・回転しても覆えるよう格子半径を設定
        const std::vector<TriIsometry> lattice = BuildTriangleLattice(680.0+680);

        // 色選定（0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙）
        const int diamondColor = 5; // マゼンタ
        const int ovalColor = 3; // シアン
        const int largeColor = 6; // 白

        pEnemyShotSet->param_d[0] = 240.0;
        pEnemyShotSet->param_d[1] = 240.0;
        pEnemyShotSet->param_d[2] = 0.0;

        // 中速での平行移動速度と回転速度を設定（GetRand(x) は 0..x の x+1 通り）
        const double moveSpeed = 2.1;
        const double initDir = (GetRand(359)) * (PI / 180.0);
        pEnemyShotSet->param_d[3] = moveSpeed * std::cos(initDir);
        pEnemyShotSet->param_d[4] = moveSpeed * std::sin(initDir);
        const int rotSign = (GetRand(1) == 0) ? 1 : -1;
        pEnemyShotSet->param_d[5] = rotSign * 0.011/2; // 中速回転（約0.63度/frame）

        constexpr int DIAMOND_PER_EDGE = 5; // 各辺の菱形弾数（1三角形あたり15発）
        constexpr int OVAL_PER_EDGE = 2; // 各辺の楕円弾数（1三角形あたり6発）
        constexpr double OVAL_SPEED = 0.55; // 楕円弾の低速移動速度
        constexpr double LARGE_SPEED = 0.85; // 大玉の低速移動速度

        for (std::size_t tIdx = 0; tIdx < lattice.size(); ++tIdx) {
            const TriIsometry& iso = lattice[tIdx];

            // 1. 正三角形の各辺に沿って菱形弾を等間隔配置
            for (int e = 0; e < 3; ++e) {
                double sx, sy, ex, ey, tx, ty, inNx, inNy;
                GetEdgeSegment(e, sx, sy, ex, ey, tx, ty, inNx, inNy);
                const double edgeAngle = std::atan2(ty, tx);

                for (int k = 0; k < DIAMOND_PER_EDGE; ++k) {
                    const double ratio = (static_cast<double>(k) + 0.5) / static_cast<double>(DIAMOND_PER_EDGE);
                    const double lx = sx + (ex - sx) * ratio;
                    const double ly = sy + (ey - sy) * ratio;

                    double ux = 0.0, uy = 0.0;
                    iso.transformPoint(lx, ly, ux, uy);
                    const double uAngle = iso.transformAngle(edgeAngle);

                    sEnemyShot* pShot = new sEnemyShot;
                    pShot->kind = img_enemyShotDiamond[diamondColor];
                    pShot->speed = 0.0;
                    pShot->margin = 500.0+9999;
                    pShot->param_i[0] = ROLE_DIAMOND;
                    pShot->param_d[0] = ux;
                    pShot->param_d[1] = uy;
                    pShot->param_d[2] = uAngle;
                    pShot->param_d[3] = lx;
                    pShot->param_d[4] = ly;
                    pShot->param_d[5] = edgeAngle;

                    UpdateShotWorldTransform(pShot,
                        pEnemyShotSet->param_d[0],
                        pEnemyShotSet->param_d[1],
                        pEnemyShotSet->param_d[2]);
                    AppendShot(pEnemyShotSet, pShot);
                }
            }

            // 2. 正三角形の辺上を、少量の楕円弾が辺の向きに沿って低速移動
            for (int e = 0; e < 3; ++e) {
                double sx, sy, ex, ey, tx, ty, inNx, inNy;
                GetEdgeSegment(e, sx, sy, ex, ey, tx, ty, inNx, inNy);
                const double edgeAngle = std::atan2(ty, tx);

                for (int k = 0; k < OVAL_PER_EDGE; ++k) {
                    // 辺上の位置 s in [0, TRI_SIDE]
                    const double sPos = (TRI_SIDE / (OVAL_PER_EDGE + 1)) * (k + 1);
                    const double lx = sx + tx * sPos;
                    const double ly = sy + ty * sPos;

                    double ux = 0.0, uy = 0.0;
                    iso.transformPoint(lx, ly, ux, uy);
                    const double uAngle = iso.transformAngle(edgeAngle);

                    sEnemyShot* pShot = new sEnemyShot;
                    pShot->kind = img_enemyShotMediumOval[ovalColor];
                    pShot->speed = OVAL_SPEED;
                    pShot->margin = 500.0+9999;
                    pShot->param_i[0] = ROLE_OVAL;
                    pShot->param_i[1] = e; // 所属する辺番号
                    pShot->param_d[0] = ux;
                    pShot->param_d[1] = uy;
                    pShot->param_d[2] = uAngle;
                    pShot->param_d[3] = sPos;      // 辺始点からの距離
                    pShot->param_d[4] = OVAL_SPEED; // 辺上の速度（符号付き）

                    UpdateShotWorldTransform(pShot,
                        pEnemyShotSet->param_d[0],
                        pEnemyShotSet->param_d[1],
                        pEnemyShotSet->param_d[2]);
                    AppendShot(pEnemyShotSet, pShot);
                }
            }

            // 3. 何個かの大玉が正三角形の内部で遅めに移動し、辺に達したら鏡面反射
            // 三角形内部の安全な初期位置（内接円半径より内側に配置）
            constexpr int LARGE_PER_TRI = 2;
            for (int m = 0; m < LARGE_PER_TRI; ++m) {
                const double rInit = 25.0 + 20.0 * m;
                const double thetaInit = (m == 0) ? (PI * 0.25) : (-PI * 0.65);
                const double lx = rInit * std::cos(thetaInit);
                const double ly = rInit * std::sin(thetaInit);

                const double moveAngle = (m == 0) ? (PI * 0.15) : (-PI * 0.35);
                const double lvx = LARGE_SPEED * std::cos(moveAngle);
                const double lvy = LARGE_SPEED * std::sin(moveAngle);

                double ux = 0.0, uy = 0.0;
                iso.transformPoint(lx, ly, ux, uy);
                const double uAngle = iso.transformAngle(moveAngle);

                sEnemyShot* pShot = new sEnemyShot;
                pShot->kind = img_enemyShotLargeBall[largeColor];
                pShot->speed = LARGE_SPEED;
                pShot->margin = 500.0+9999;
                pShot->param_i[0] = ROLE_LARGE;
                pShot->param_i[1] = static_cast<int>(tIdx);
                pShot->param_d[0] = ux;
                pShot->param_d[1] = uy;
                pShot->param_d[2] = uAngle;
                pShot->param_d[3] = lx;
                pShot->param_d[4] = ly;
                pShot->param_d[5] = lvx;
                pShot->param_d[6] = lvy;

                UpdateShotWorldTransform(pShot,
                    pEnemyShotSet->param_d[0],
                    pEnemyShotSet->param_d[1],
                    pEnemyShotSet->param_d[2]);
                AppendShot(pEnemyShotSet, pShot);
            }
        }
    }

    // 全体の平行移動・回転を更新
    double& latticeX = pEnemyShotSet->param_d[0];
    double& latticeY = pEnemyShotSet->param_d[1];
    double& rotAngle = pEnemyShotSet->param_d[2];
    double& vx = pEnemyShotSet->param_d[3];
    double& vy = pEnemyShotSet->param_d[4];
    const double omega = pEnemyShotSet->param_d[5];

    latticeX += vx;
    latticeY += vy;
    // 画面中央付近(240, 240)から大きく離れすぎないよう緩やかに引き戻す
    latticeX += (240.0 - latticeX) * 0.0025;
    latticeY += (240.0 - latticeY) * 0.0025;
    rotAngle = NormalizeAngle(rotAngle + omega);

    // 格子生成時の等長変換リストを保持（内部大玉の座標変換に利用）
    static const std::vector<TriIsometry> sLattice = BuildTriangleLattice(680.0);

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const int role = pShot->param_i[0];

        if (role == ROLE_DIAMOND) {
            // 菱形弾は格子空間に固定（全体の平行移動・回転に追従）
            // param_d[0], param_d[1], param_d[2] はそのまま
        }
        else if (role == ROLE_OVAL) {
            // 正三角形の辺上を辺の向きに沿って低速移動
            const int e = pShot->param_i[1];
            double& sPos = pShot->param_d[3];
            double& vEdge = pShot->param_d[4];

            sPos += vEdge;
            if (sPos > TRI_SIDE) {
                sPos = TRI_SIDE - (sPos - TRI_SIDE);
                vEdge = -std::fabs(vEdge);
            }
            else if (sPos < 0.0) {
                sPos = -sPos;
                vEdge = std::fabs(vEdge);
            }

            double sx, sy, ex, ey, tx, ty, inNx, inNy;
            GetEdgeSegment(e, sx, sy, ex, ey, tx, ty, inNx, inNy);

            const double lx = sx + tx * sPos;
            const double ly = sy + ty * sPos;
            const double dirAngle = (vEdge >= 0.0) ? std::atan2(ty, tx) : std::atan2(-ty, -tx);

            // 現在の格子座標(param_d[0], param_d[1])の局所オフセットを保持して更新
            // 初期配置時の格子中心位置を復元するため、逆変換で格子空間座標を更新
            const double c = std::cos(rotAngle);
            const double s = std::sin(rotAngle);
            // ワールド座標から現在格子座標を引いたものを回転逆変換して格子空間座標を得る
            // （簡単のため、初期生成時の格子中心(240,240)からの相対位置で管理）
            const double relX = (pShot->x - latticeX);
            const double relY = (pShot->y - latticeY);
            const double prevUx = relX * c + relY * s;
            const double prevUy = -relX * s + relY * c;

            // 辺の接線変位（vEdge * dt）を格子空間へ反映
            const double prevAngle = pShot->param_d[2];
            pShot->param_d[0] = prevUx + vEdge * std::cos(prevAngle);
            pShot->param_d[1] = prevUy + vEdge * std::sin(prevAngle);
            pShot->param_d[2] = NormalizeAngle(dirAngle + (prevAngle - std::atan2(ty, tx)));
        }
        else if (role == ROLE_LARGE) {
            // 正三角形内部で低速移動し、辺に達したら鏡面反射
            const std::size_t tIdx = static_cast<std::size_t>(pShot->param_i[1]);
            double& lx = pShot->param_d[3];
            double& ly = pShot->param_d[4];
            double& lvx = pShot->param_d[5];
            double& lvy = pShot->param_d[6];

            lx += lvx;
            ly += lvy;

            // 3辺それぞれについて、内向き法線との内積（辺からの距離）を判定
            // 正三角形内部では (P - S) · N_in >= 0
            for (int e = 0; e < 3; ++e) {
                double sx, sy, ex, ey, tx, ty, inNx, inNy;
                GetEdgeSegment(e, sx, sy, ex, ey, tx, ty, inNx, inNy);

                const double distIn = (lx - sx) * inNx + (ly - sy) * inNy;
                if (distIn < 0.0) {
                    // 辺を跨いだ分を鏡面反射で内側へ戻す
                    lx -= 2.0 * distIn * inNx;
                    ly -= 2.0 * distIn * inNy;

                    // 速度ベクトルの法線成分を反転（鏡面反射）
                    const double vn = lvx * inNx + lvy * inNy;
                    lvx -= 2.0 * vn * inNx;
                    lvy -= 2.0 * vn * inNy;
                }
            }

            if (tIdx < sLattice.size()) {
                double ux = 0.0, uy = 0.0;
                sLattice[tIdx].transformPoint(lx, ly, ux, uy);
                const double localMoveAngle = std::atan2(lvy, lvx);
                pShot->param_d[0] = ux;
                pShot->param_d[1] = uy;
                pShot->param_d[2] = sLattice[tIdx].transformAngle(localMoveAngle);
            }
        }

        UpdateShotWorldTransform(pShot, latticeX, latticeY, rotAngle);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_GenkoTenkyoku_Gemini()
{
    static int moveDir = 1;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 85.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        player.y += 20;
        moveDir = 1;

        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }
    else {
        enemy.x += 0.75 * static_cast<double>(moveDir);
        if (enemy.x > 330.0) moveDir = -1;
        else if (enemy.x < 150.0) moveDir = 1;
    }

    // 弾幕セットを1つ生成し、以降は継続更新する
    if (count == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMugenGenkoTenkyoku;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 999999;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}