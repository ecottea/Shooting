// ============================================================
// 東方幸禄演 夢幻「幻光天極」
// 万華鏡 = 正三角形を各辺で次々と鏡面反射させた
//        正三角形格子による平面充填 + 平行移動 + 回転
// ============================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 定数
// ------------------------------------------------------------
static const double K_TRI_L = 300.0;  // 正三角形の一辺 [px]
static const double K_SQRT3 = 1.7320508075688772;
static const double K_TRI_H = K_TRI_L * K_SQRT3 * 0.5; // 高さ = 259.8

// 1セットあたりの弾数見積もり:
//   菱形: 三角形 50個 x 36 = 1800
//   楕円: 三角形 50個 x  6 =  300
//   大玉: 三角形 50個 x  3 =  150
//   合計 約2250 < プール 4096 なので1セット常駐で足りる。
//   そのため EnemyPat_GenkoTenkyoku_MetaAI() は count==1 で1回だけセットを生成する。

// ------------------------------------------------------------
// sEnemyShot.param の割り当て
// ------------------------------------------------------------
// param_d[0], param_d[1] : ローカル座標 (lx, ly) ※万華鏡タイル座標系
// param_d[2], param_d[3] : ローカル速度 (lvx, lvy) ※大玉のみ
// param_d[4]..[9]       : 所属する三角形の頂点 (x0,y0,x1,y1,x2,y2) ※大玉の反射判定用
// param_d[10],param_d[11]: 楕円弾の辺の始点 (ex, ey) ※楕円のみ
// param_d[12],param_d[13]: 楕円弾の辺の単位方向 (edx, edy)
// param_d[14]            : 楕円弾の辺上の位置 s (0..L)
// param_i[0]             : 種別 0=菱形(固定) / 1=楕円(辺上移動) / 2=大玉(内部反射)
// param_i[1]             : 菱形・楕円の辺方向(描画用mukiの基準)を持つ場合は辺番号
//
// sEnemyShotSet.param の割り当て
// param_d[0],param_d[1] : パターン中心 (cx, cy) ※ワールド座標
// param_d[2]             : パターン回転角 theta
// param_d[3]             : パターン中心の周回角 phi (平行移動用)
// param_d[4]             : パターン中心の周回半径
// param_i[0]             : 初期化済みフラグ

// ------------------------------------------------------------
// ヘルパー: 1発をセットのリスト末尾に追加する
// ------------------------------------------------------------
static sEnemyShot* AddShot(sEnemyShotSet* set, double lx, double ly, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = set->x;
    p->y = set->y;
    p->muki = 0.0;
    p->speed = 0.0;
    p->kind = kind;
    // 画面外判定で消えないように margin を大きく取る。
    // パターンは画面(480x480)をはみ出して敷き詰めるため、
    // デフォルトの 20 では端の弾がすぐ消えてしまう。
    p->margin = 900.0;
    p->param_d[0] = lx;
    p->param_d[1] = ly;
    for (int i = 0; i < 16; i++) { /* param_i は呼び出し側で設定 */ }

    p->prev = set->pEnemyShotHead->prev;
    p->next = set->pEnemyShotHead;
    set->pEnemyShotHead->prev->next = p;
    set->pEnemyShotHead->prev = p;
    return p;
}

// ------------------------------------------------------------
// 大玉: ローカル三角形内部での鏡面反射
// 3辺それぞれについて符号付き距離を測り、
// 外に出たら法線方向に速度を反射させて位置を押し戻す。
// ------------------------------------------------------------
static void ReflectLargeBallInTriangle(sEnemyShot* p)
{
    double x = p->param_d[0];
    double y = p->param_d[1];
    double vx = p->param_d[2];
    double vy = p->param_d[3];

    for (int e = 0; e < 3; e++) {
        double ax = p->param_d[4 + e * 2];
        double ay = p->param_d[5 + e * 2];
        double bx = p->param_d[4 + ((e + 1) % 3) * 2];
        double by = p->param_d[5 + ((e + 1) % 3) * 2];
        // 辺ベクトルと内向き法線
        double ex = bx - ax, ey = by - ay;
        double len = sqrt(ex * ex + ey * ey);
        if (len < 1e-6) continue;
        ex /= len; ey /= len;
        // 三角形の重心側が内側
        double gcx = (p->param_d[4] + p->param_d[6] + p->param_d[8]) / 3.0;
        double gcy = (p->param_d[5] + p->param_d[7] + p->param_d[9]) / 3.0;
        double nx = -ey, ny = ex;
        if ((gcx - ax) * nx + (gcy - ay) * ny < 0) { nx = -nx; ny = -ny; }
        // 弾中心の辺からの符号付き距離 (内側が +)
        double dist = (x - ax) * nx + (y - ay) * ny;
        if (dist < 0.0) {
            // 位置を辺上に押し戻す
            x -= dist * nx;
            y -= dist * ny;
            // 速度を鏡面反射: v' = v - 2(v・n)n
            double vn = vx * nx + vy * ny;
            if (vn < 0) { vx -= 2.0 * vn * nx; vy -= 2.0 * vn * ny; }
        }
    }
    p->param_d[0] = x; p->param_d[1] = y;
    p->param_d[2] = vx; p->param_d[3] = vy;
}

// ------------------------------------------------------------
// 万華鏡パターン本体
// ------------------------------------------------------------
static void ShotKaleido(sEnemyShotSet* set)
{
    // ---------- 初期化: count==0 の1回だけ全弾を生成 ----------
    if (set->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // パターン中心の初期値 (ワールド座標は毎フレーム Enemy 位置基準で更新)
        set->param_d[0] = set->x;
        set->param_d[1] = set->y;
        set->param_d[2] = 0.0;   // theta
        set->param_d[3] = 0.0;   // phi
        set->param_d[4] = 60.0;  // 周回半径
        set->param_i[0] = 1;

        // 基底ベクトル: e1=(L,0), e2=(L/2, H)
        const double e1x = K_TRI_L, e1y = 0.0;
        const double e2x = K_TRI_L * 0.5, e2y = K_TRI_H;

        // 画面 480x480 + margin を覆うのに十分な範囲。
        // i,j in [-2,2] の菱形セル x (上向き / 下向き) = 50三角形。
        for (int i = -2; i <= 2; i++) {
            for (int j = -2; j <= 2; j++) {
                double ox = i * e1x + j * e2x;
                double oy = i * e1y + j * e2y;
                // 菱形セルを2つの三角形に分ける。
                // これが「各辺で次々と反射させた」充填と等価になる:
                // 隣り合う三角形は辺を共有し、向きが反転している。
                for (int tri = 0; tri < 2; tri++) {
                    double vx[3], vy[3];
                    if (tri == 0) { // 上向き
                        vx[0] = ox;         vy[0] = oy;
                        vx[1] = ox + e1x;    vy[1] = oy + e1y;
                        vx[2] = ox + e2x;    vy[2] = oy + e2y;
                    }
                    else {        // 下向き (反射された三角形)
                        vx[0] = ox + e1x;         vy[0] = oy + e1y;
                        vx[1] = ox + e2x;         vy[1] = oy + e2y;
                        vx[2] = ox + e1x + e2x;   vy[2] = oy + e1y + e2y;
                    }

                    // --- (1) 菱形弾: 3辺上に等間隔に配置、辺の向きに沿わせる ---
                    // 間隔 25px -> 1辺 12個。頂点の重複を避けるため s は 0 を含み L を含まない。
                    const double spacing = 25.0;
                    const int nEdge = (int)(K_TRI_L / spacing); // 12
                    for (int e = 0; e < 3; e++) {
                        double ax = vx[e], ay = vy[e];
                        double bx = vx[(e + 1) % 3], by = vy[(e + 1) % 3];
                        double edx = (bx - ax) / K_TRI_L;
                        double edy = (by - ay) / K_TRI_L;
                        for (int k = 0; k < nEdge; k++) {
                            double s = k * spacing;
                            double lx = ax + edx * s;
                            double ly = ay + edy * s;
                            // 色: 辺ごとに変えると万華鏡の対称性が見える。
                            // 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
                            int col = (e * 3 + (i + j + 10) % 3) % 9;
                            sEnemyShot* p = AddShot(set, lx, ly, img_enemyShotDiamond[col]);
                            p->param_i[0] = 0;
                            p->param_i[1] = e;
                            // 辺方向を覚えておく (muki は毎フレーム theta + 辺方向で更新)
                            p->param_d[12] = edx;
                            p->param_d[13] = edy;
                        }
                    }

                    // --- (2) 楕円弾: 各辺上を低速で移動 ---
                    // 1辺あたり 2個、3辺で 6個。色は菱形と対になる色にする。
                    for (int e = 0; e < 3; e++) {
                        double ax = vx[e], ay = vy[e];
                        double bx = vx[(e + 1) % 3], by = vy[(e + 1) % 3];
                        double edx = (bx - ax) / K_TRI_L;
                        double edy = (by - ay) / K_TRI_L;
                        for (int k = 0; k < 2; k++) {
                            double s = (k * 0.5 + 0.25) * K_TRI_L; // 辺の 1/4, 3/4 地点
                            int col = (e * 3 + 1) % 9;
                            sEnemyShot* p = AddShot(set,
                                ax + edx * s, ay + edy * s,
                                img_enemyShotMediumOval[col]);
                            p->param_i[0] = 1;
                            p->param_i[1] = e;
                            p->param_d[10] = ax;  p->param_d[11] = ay;
                            p->param_d[12] = edx; p->param_d[13] = edy;
                            p->param_d[14] = s;
                        }
                    }

                    // --- (3) 大玉: 内部で遅めに移動、辺で鏡面反射 ---
                    // 1三角形あたり 3個。重心付近にランダムに置く。
                    // GetRand(x) は 0..x の x+1 種類を返すことに注意。
                    for (int k = 0; k < 3; k++) {
                        double gcx = (vx[0] + vx[1] + vx[2]) / 3.0;
                        double gcy = (vy[0] + vy[1] + vy[2]) / 3.0;
                        // 重心 ±40px の範囲に分散
                        double lx = gcx + (GetRand(80) - 40);
                        double ly = gcy + (GetRand(80) - 40);
                        // 遅めの速度 0.4〜0.8、ランダムな方向
                        double ang = GetRand(360) / 180.0 * DX_PI;
                        double spd = 0.4 + GetRand(40) / 100.0;
                        int col = (k * 3 + 2) % 9;
                        sEnemyShot* p = AddShot(set, lx, ly, img_enemyShotLargeBall[col]);
                        p->param_i[0] = 2;
                        p->param_d[2] = cos(ang) * spd;
                        p->param_d[3] = sin(ang) * spd;
                        p->param_d[4] = vx[0]; p->param_d[5] = vy[0];
                        p->param_d[6] = vx[1]; p->param_d[7] = vy[1];
                        p->param_d[8] = vx[2]; p->param_d[9] = vy[2];
                    }
                }
            }
        }
    }

    // ---------- パターンの平行移動 + 回転 (中速) ----------
    // 中心は敵の周りを半径 60px でゆっくり周回 (平行移動)。
    // 全体は 0.004 rad/frame で回転。どちらも中速に収まる。
    set->param_d[3] += 0.006;                    // phi
    set->param_d[2] += 0.004;                    // theta
    double theta = set->param_d[2];
    double phi = set->param_d[3];
    double cx = set->x + cos(phi) * set->param_d[4];
    double cy = set->y + sin(phi) * set->param_d[4];
    set->param_d[0] = cx;
    set->param_d[1] = cy;
    double c = cos(theta), s = sin(theta);

    // ---------- 全弾のローカル更新 + ワールド変換 ----------
    sEnemyShot* pShot = set->pEnemyShotHead->next;
    while (pShot != set->pEnemyShotHead) {
        if (pShot->param_i[0] == 1) {
            // 楕円弾: 辺上を低速で移動し、端で折り返す (往復)
            pShot->param_d[14] += 0.6;
            if (pShot->param_d[14] > K_TRI_L) pShot->param_d[14] -= K_TRI_L;
            pShot->param_d[0] = pShot->param_d[10] + pShot->param_d[12] * pShot->param_d[14];
            pShot->param_d[1] = pShot->param_d[11] + pShot->param_d[13] * pShot->param_d[14];
            // muki = パターン回転 + 辺方向
            pShot->muki = theta + atan2(pShot->param_d[13], pShot->param_d[12]);
        }
        else if (pShot->param_i[0] == 2) {
            // 大玉: ローカル座標で移動してから三角形の辺で鏡面反射
            pShot->param_d[0] += pShot->param_d[2];
            pShot->param_d[1] += pShot->param_d[3];
            ReflectLargeBallInTriangle(pShot);
            pShot->muki = theta; // 大玉は回転だけ受ける
        }
        else {
            // 菱形弾: ローカル固定。muki = パターン回転 + 辺方向
            pShot->muki = theta + atan2(pShot->param_d[13], pShot->param_d[12]);
        }

        // ローカル -> ワールド: 回転 + 平行移動
        double lx = pShot->param_d[0];
        double ly = pShot->param_d[1];
        pShot->x = cx + (lx * c - ly * s);
        pShot->y = cy + (lx * s + ly * c);

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体
// ------------------------------------------------------------
void EnemyPat_GenkoTenkyoku_MetaAI()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 120.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // 敵本体は画面上部でゆっくり左右に漂うだけ。
        // 弾幕パターンの中心は ShotKaleido 側で敵位置 + 周回で決まる。
        enemy.x = 240.0 + sin(count * 0.008) * 60.0;
        enemy.y = 120.0 + sin(count * 0.013) * 10.0;
    }

    // 万華鏡セットは1回だけ生成し、常駐させる。
    // 2セット目を作るとプール(4096)を超えるため、繰り返し生成しない。
    if (count == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKaleido;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        // 毎フレーム、常駐セットの基準位置を敵に追従させる。
        // (count はメインルーチンで自動インクリメントされる)
        sEnemyShotSet* set = enemyShotSetHead.next;
        while (set != &enemyShotSetHead) {
            if (set->patternFunc == ShotKaleido) {
                set->x = enemy.x;
                set->y = enemy.y;
            }
            set = set->next;
        }
    }
}