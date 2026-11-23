#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 夢幻「幻光天極」実装
// 正三角形格子の万華鏡状平面充填パターンを中速で平行移動＋回転させる

static const double TRI_SIDE = 300.0;
static const double TRI_H = TRI_SIDE * 0.8660254037844386; // sqrt(3)/2
static const double DIAMOND_SPACING = 25.0;
static const int DIAMONDS_PER_EDGE = 12;
static const double OVAL_SPEED = 0.8;
static const int OVALS_PER_EDGE = 2;
static const double LARGE_SPEED = 1.2;
static const int NUM_LARGE = 4;
static const double MARGIN_LARGE = 250.0+9999;

// 再定義
static const double H3 = TRI_H / 3.0;
static const double H23 = TRI_H * 2.0 / 3.0;

// 正三角形内でのバウンス（簡易クランプ＋反射）
static void UpdateBounceTriangle(double& lx, double& ly, double& vx, double& vy)
{
    // 下辺 y >= -H3
    if (ly < -H3) {
        ly = -H3;
        if (vy < 0.0) { vy = -vy; }
    }
    // 右辺クロス積判定
    double cross_r = (ly - H23) * (TRI_SIDE / 2.0) - lx * (-H3 - H23);
    // 重心で cross_r < 0
    double nx_r = (H23 + H3);
    double ny_r = -TRI_SIDE / 2.0;
    double len_r = sqrt(nx_r * nx_r + ny_r * ny_r);
    if (len_r > 1e-6) { nx_r /= len_r; ny_r /= len_r; }
    if (nx_r < 0) { nx_r = -nx_r; ny_r = -ny_r; }

    if (cross_r > 0.0) {
        double dot = vx * nx_r + vy * ny_r;
        if (dot > 0.0) {
            vx -= 2.0 * dot * nx_r;
            vy -= 2.0 * dot * ny_r;
        }
        lx -= nx_r * 3.0;
        ly -= ny_r * 3.0;
    }

    // 左辺
    double cross_l = (ly - H23) * (-TRI_SIDE / 2.0) - lx * (-H3 - H23);
    // 重心で cross_l > 0
    double nx_l = -(H23 + H3);
    double ny_l = -TRI_SIDE / 2.0;
    double len_l = sqrt(nx_l * nx_l + ny_l * ny_l);
    if (len_l > 1e-6) { nx_l /= len_l; ny_l /= len_l; }
    if (nx_l > 0) { nx_l = -nx_l; ny_l = -ny_l; }

    if (cross_l < 0.0) {
        double dot = vx * nx_l + vy * ny_l;
        if (dot > 0.0) {
            vx -= 2.0 * dot * nx_l;
            vy -= 2.0 * dot * ny_l;
        }
        lx -= nx_l * 3.0;
        ly -= ny_l * 3.0;
    }
}

// 弾を追加するヘルパー
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind, double margin)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->margin = margin;
    p->count = 0;
    for (int i = 0; i < 16; ++i) { p->param_i[i] = 0; p->param_d[i] = 0.0; }
    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// 基本パターン生成（1つの正三角形分）を、指定の中心・回転・反転で配置
// flip: 1で反射
static void GenerateBasicTriangle(sEnemyShotSet* pSet, double cx, double cy, double rot, int flip,
    int diamondColor, int ovalColor, int largeColor,
    double globalTime)
{
    // ローカル頂点
    double v0x = 0.0, v0y = H23;
    double v1x = -TRI_SIDE / 2.0, v1y = -H3;
    double v2x = TRI_SIDE / 2.0, v2y = -H3;

    // 回転＋反転行列
    double c = cos(rot), s = sin(rot);
    if (flip) s = -s; // 簡易反転（y反転後回転など）

    auto Transform = [&](double lx, double ly, double& ox, double& oy) {
        if (flip) lx = -lx; // x反転で鏡像
        ox = cx + lx * c - ly * s;
        oy = cy + lx * s + ly * c;
    };

    // 辺の方向
    double edgeDirs[3];
    edgeDirs[0] = atan2(v2y - v1y, v2x - v1x); // 下
    edgeDirs[1] = atan2(v0y - v2y, v0x - v2x); // 右
    edgeDirs[2] = atan2(v1y - v0y, v1x - v0x); // 左

    // 菱形弾を辺上に等間隔配置
    for (int e = 0; e < 3; ++e) {
        double sx, sy, ex, ey;
        if (e == 0) { sx = v1x; sy = v1y; ex = v2x; ey = v2y; }
        else if (e == 1) { sx = v2x; sy = v2y; ex = v0x; ey = v0y; }
        else { sx = v0x; sy = v0y; ex = v1x; ey = v1y; }

        double dx = (ex - sx) / (DIAMONDS_PER_EDGE + 1);
        double dy = (ey - sy) / (DIAMONDS_PER_EDGE + 1);
        double muki = edgeDirs[e];
        if (flip) muki = -muki + DX_PI; // 調整

        for (int i = 1; i <= DIAMONDS_PER_EDGE; ++i) {
            double lx = sx + dx * i;
            double ly = sy + dy * i;
            double ox, oy;
            Transform(lx, ly, ox, oy);
            sEnemyShot* p = AddShot(pSet, ox, oy, muki + rot, 0.0, img_enemyShotDiamond[diamondColor], MARGIN_LARGE);
            // 固定なので speed=0, 位置は後で上書きするか、paramで相対保存
            p->param_d[0] = lx; // local x
            p->param_d[1] = ly;
            p->param_d[2] = muki; // local muki
            p->param_i[0] = 0; // type diamond
            p->param_i[1] = flip;
            p->param_d[3] = cx; // instance center x (for later global? wait global applied outside)
            p->param_d[4] = cy;
            p->param_d[5] = rot;
        }
    }

    // 楕円弾: 辺上を低速移動
    for (int e = 0; e < 3; ++e) {
        double sx, sy, ex, ey;
        if (e == 0) { sx = v1x; sy = v1y; ex = v2x; ey = v2y; }
        else if (e == 1) { sx = v2x; sy = v2y; ex = v0x; ey = v0y; }
        else { sx = v0x; sy = v0y; ex = v1x; ey = v1y; }

        double len = TRI_SIDE;
        double muki = edgeDirs[e];
        for (int i = 0; i < OVALS_PER_EDGE; ++i) {
            double phase = (double)i / OVALS_PER_EDGE * len + (e * 40.0);
            double t = fmod(phase + OVAL_SPEED * globalTime, len);
            double ratio = t / len;
            double lx = sx + (ex - sx) * ratio;
            double ly = sy + (ey - sy) * ratio;
            double ox, oy;
            Transform(lx, ly, ox, oy);
            sEnemyShot* p = AddShot(pSet, ox, oy, muki + rot, 0.0, img_enemyShotMediumOval[ovalColor], MARGIN_LARGE);
            p->param_d[0] = (double)e; // edge id
            p->param_d[1] = phase; // initial phase
            p->param_i[0] = 1; // type oval
            p->param_i[1] = flip;
            p->param_d[3] = cx;
            p->param_d[4] = cy;
            p->param_d[5] = rot;
            p->param_d[6] = sx; p->param_d[7] = sy; p->param_d[8] = ex; p->param_d[9] = ey;
        }
    }

    // 大玉: 内部を遅めに移動、辺で反射
    for (int i = 0; i < NUM_LARGE; ++i) {
        double lx = (GetRand(100) - 50) / 100.0 * TRI_SIDE * 0.4;
        double ly = (GetRand(100) - 50) / 100.0 * TRI_H * 0.4;
        double ang = GetRand(360) / 180.0 * DX_PI;
        double vx = LARGE_SPEED * cos(ang);
        double vy = LARGE_SPEED * sin(ang);
        double ox, oy;
        Transform(lx, ly, ox, oy);
        sEnemyShot* p = AddShot(pSet, ox, oy, 0.0, 0.0, img_enemyShotLargeBall[largeColor], MARGIN_LARGE);
        p->param_d[0] = lx;
        p->param_d[1] = ly;
        p->param_d[2] = vx;
        p->param_d[3] = vy;
        p->param_i[0] = 2; // type large
        p->param_i[1] = flip;
        p->param_d[4] = cx;
        p->param_d[5] = cy;
        p->param_d[6] = rot;
    }
}

// パターン更新関数
static void ShotGenkouTenkyoku(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 効果音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // グローバルパラメータ初期化
        pEnemyShotSet->param_d[0] = 0.0; // global rot
        pEnemyShotSet->param_d[1] = 240.0; // global tx (画面中央付近)
        pEnemyShotSet->param_d[2] = 200.0; // global ty
        pEnemyShotSet->param_d[3] = 1.2; // translate speed x
        pEnemyShotSet->param_d[4] = 0.6; // translate speed y
        pEnemyShotSet->param_d[5] = 0.008; // rot speed (rad/frame)

        // 正三角形格子の生成（限られた範囲で平面充填風）
        // 格子ベクトル
        double vx1 = TRI_SIDE;
        double vy1 = 0.0;
        double vx2 = TRI_SIDE / 2.0;
        double vy2 = TRI_H;

        int range = 2; // -2..2 で約25個の三角形
        int colors[] = { 3, 5, 1, 4, 0, 2 }; // cyan magenta yellow blue red green
        int ci = 0;

        for (int i = -range; i <= range; ++i) {
            for (int j = -range; j <= range; ++j) {
                int ai = i < 0 ? -i : i;
                int aj = j < 0 ? -j : j;
                if (ai + aj > range + 1) continue; // 少し丸く
                double cx = i * vx1 + j * vx2;
                double cy = i * vy1 + j * vy2;
                // 偶奇で反転
                int flip = ((i + j) & 1);
                double localRot = flip ? DX_PI / 3.0 : 0.0; // 少し回転オフセット

                int dcol = colors[ci % 6];
                int ocol = colors[(ci + 1) % 6];
                int lcol = colors[(ci + 2) % 6];
                ci++;

                GenerateBasicTriangle(pEnemyShotSet, cx, cy, localRot, flip, dcol, ocol, lcol, 0.0);
            }
        }
    }

    // 毎フレーム: グローバル変換更新
    double& grot = pEnemyShotSet->param_d[0];
    double& gtx = pEnemyShotSet->param_d[1];
    double& gty = pEnemyShotSet->param_d[2];
    double gspdx = pEnemyShotSet->param_d[3];
    double gspdy = pEnemyShotSet->param_d[4];
    double grots = pEnemyShotSet->param_d[5];

    grot += grots;
    gtx += gspdx;
    gty += gspdy;

    // 画面端で折り返し風（緩やかに）
    if (gtx < 50.0 || gtx > 430.0) pEnemyShotSet->param_d[3] = -gspdx;
    if (gty < 50.0 || gty > 400.0) pEnemyShotSet->param_d[4] = -gspdy;

    double gc = cos(grot), gs = sin(grot);

    // 全弾の位置を再計算（ローカル → インスタンス → グローバル）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    double t = (double)pEnemyShotSet->count;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int type = pShot->param_i[0];
        int flip = pShot->param_i[1];
        double icx = pShot->param_d[type == 2 ? 4 : 3];
        double icy = pShot->param_d[type == 2 ? 5 : 4];
        double irot = pShot->param_d[type == 2 ? 6 : 5];

        double lx, ly, localMuki = 0.0;

        if (type == 0) { // diamond 固定
            lx = pShot->param_d[0];
            ly = pShot->param_d[1];
            localMuki = pShot->param_d[2];
        }
        else if (type == 1) { // oval 移動
            int e = (int)pShot->param_d[0];
            double phase = pShot->param_d[1];
            double sx = pShot->param_d[6], sy = pShot->param_d[7];
            double ex = pShot->param_d[8], ey = pShot->param_d[9];
            double len = TRI_SIDE;
            double tt = fmod(phase + OVAL_SPEED * t, len);
            if (tt < 0) tt += len;
            double ratio = tt / len;
            lx = sx + (ex - sx) * ratio;
            ly = sy + (ey - sy) * ratio;
            localMuki = atan2(ey - sy, ex - sx);
        }
        else { // large バウンス
            lx = pShot->param_d[0];
            ly = pShot->param_d[1];
            double& vx = pShot->param_d[2];
            double& vy = pShot->param_d[3];
            // 更新
            lx += vx;
            ly += vy;
            UpdateBounceTriangle(lx, ly, vx, vy);
            pShot->param_d[0] = lx;
            pShot->param_d[1] = ly;
            localMuki = atan2(vy, vx);
        }

        // インスタンス変換
        double ic = cos(irot), is = sin(irot);
        if (flip) {
            lx = -lx;
        }
        double mx = icx + lx * ic - ly * is;
        double my = icy + lx * is + ly * ic;

        // グローバル変換（平行移動＋回転）
        pShot->x = gtx + mx * gc - my * gs;
        pShot->y = gty + mx * gs + my * gc;
        pShot->muki = localMuki + irot + grot;
        if (flip) pShot->muki = -pShot->muki;

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_GenkoTenkyoku_Grok()
{
    static int initialized = 0;
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200;
        initialized = 0;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x = 240.0 + 60.0 * sin(count * 0.015);
        enemy.y = 80.0 + 10.0 * sin(count * 0.01);
    }

    // パターンを1回だけ生成（長寿命）
    if (count == 30 && !initialized) {
        initialized = 1;
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotGenkouTenkyoku;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999; // ほぼ無限
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
