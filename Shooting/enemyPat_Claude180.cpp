#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕：雪だるまビルダー
//   吹雪 → 雪が集まって雪だるまになる → 予告(震える) → 爆散 → 雪玉ころがし → 吹雪 …
//   1サイクル 1260フレーム(21秒、60fps想定)でループする。
//
//   専用素材は使わず、既存の敵弾を組み合わせて表現している。
//     降る雪       : 小玉(白) / 中玉(白) / 菱形弾(シアン・結晶)
//     胴体・頭     : 大玉(白)の外周 + 中玉(白)の内側
//     目・ボタン   : 大玉(黒)
//     口           : 中玉(黒)
//     鼻           : 鱗弾(橙)
//     マフラー     : 菱形弾(赤)
//     バケツ帽子   : 中玉(青、帯だけ黄)
//     腕(枝)       : 短レーザー(黒)
//
//   ShotSetは常駐の1つだけ。全弾の役割を param_i[0] で切り替える。
// ============================================================

// ---------- タイムライン(サイクル内のフレーム) ----------
static const int    SNOWMAN_CYCLE = 1260; // 1サイクルの長さ
static const int    SNOWMAN_T_BUILD = 300;  // 雪だるまの部品が出現し始める
static const int    SNOWMAN_BUILD_SPAN = 80;   // 部品が出現し続ける期間
static const int    SNOWMAN_T_CHARGE = 500;  // 予告(震え始める)
static const int    SNOWMAN_T_BURST = 620;  // 爆散
static const int    SNOWMAN_T_ROLL = 900;  // 雪玉ころがし開始
static const int    SNOWMAN_ROLL_NUM = 4;    // 雪玉の数
static const int    SNOWMAN_ROLL_INTERVAL = 65;   // 雪玉の間隔

// ---------- 雪だるまの形 ----------
static const double SNOWMAN_BASE_X = 240.0;
static const double SNOWMAN_BODY_Y = 290.0;
static const double SNOWMAN_BODY_R = 82.0;
static const double SNOWMAN_HEAD_Y = 160.0;
static const double SNOWMAN_HEAD_R = 56.0;
static const double SNOWMAN_BALL_RADIUS = 30.0;   // 雪玉の見た目の半径(回転量の計算用)

// ---------- 弾の色(img_enemyShotXxx[] のインデックス) ----------
enum {
    SNOWMAN_COL_RED = 0, SNOWMAN_COL_YELLOW, SNOWMAN_COL_GREEN, SNOWMAN_COL_CYAN, SNOWMAN_COL_BLUE,
    SNOWMAN_COL_MAGENTA, SNOWMAN_COL_WHITE, SNOWMAN_COL_BLACK, SNOWMAN_COL_ORANGE
};

// ---------- 弾の種類(このパターンで使うもの) ----------
enum {
    SNOWMAN_SHAPE_SMALL = 0, SNOWMAN_SHAPE_MEDIUM, SNOWMAN_SHAPE_LARGE,
    SNOWMAN_SHAPE_SCALE, SNOWMAN_SHAPE_DIAMOND, SNOWMAN_SHAPE_LASER
};

// ---------- 弾の役割(param_i[0]) 0は未設定扱い ----------
enum {
    SNOWMAN_ROLE_SNOW = 1, // 降る雪
    SNOWMAN_ROLE_PART,     // 雪だるまの部品(集合中・静止中)
    SNOWMAN_ROLE_FACE_WAIT,// 爆散後、発射待ちで震えている弾
    SNOWMAN_ROLE_FLAKE,    // 減速しながら飛び散る雪(止まったら降雪に戻る)
    SNOWMAN_ROLE_ACCEL,    // 一定方向へ加速していく弾(自機狙い・マフラー・しっぽ)
    SNOWMAN_ROLE_HAT,      // 弾む帽子(放物運動)
    SNOWMAN_ROLE_BALL      // 転がる雪玉の構成弾
};

// ---------- 雪だるま部品の分類(param_i[3]) ----------
enum {
    SNOWMAN_CAT_BODY = 0,  // 胴体の白い弾
    SNOWMAN_CAT_HEAD,      // 頭の白い弾
    SNOWMAN_CAT_AIM,       // 目・口・鼻・ボタン・腕(自機狙いで飛ぶ)
    SNOWMAN_CAT_SCARF,     // マフラー
    SNOWMAN_CAT_TAIL,      // マフラーのしっぽ
    SNOWMAN_CAT_HAT        // 帽子
};

// 弾の種類と色から画像ハンドルを返す
static int SnowmanImg(int shape, int color)
{
    switch (shape) {
    case SNOWMAN_SHAPE_SMALL:   return img_enemyShotSmallBall[color];
    case SNOWMAN_SHAPE_MEDIUM:  return img_enemyShotMediumBall[color];
    case SNOWMAN_SHAPE_LARGE:   return img_enemyShotLargeBall[color];
    case SNOWMAN_SHAPE_SCALE:   return img_enemyShotScale[color];
    case SNOWMAN_SHAPE_DIAMOND: return img_enemyShotDiamond[color];
    default:                    return img_enemyShotLaser[color];
    }
}

// 効果音(連続再生で重ならないように止めてから鳴らす)
static void SnowmanPlaySound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// ShotSetの弾リスト末尾に弾を1つ追加する(役割・パラメータは呼び出し側で設定)
static sEnemyShot* SnowmanAddShot(sEnemyShotSet* pSet, int kind, double x, double y, double muki, double speed)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->margin = 120;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// ------------------------------------------------------------
// 降る雪
//   param_d[0]=落下速度 [1]=横揺れの強さ [2]=横揺れの位相 [3]=横揺れの周期
//   param_d[4]=結晶の初期角 [5]=結晶の回転速度
//   param_i[1]=結晶フラグ [2]=加速開始count [3]=加速にかけるフレーム数(0なら即時)
// ------------------------------------------------------------
static void SnowmanInitSnowMotion(sEnemyShot* p, int rampFrames)
{
    p->param_i[0] = SNOWMAN_ROLE_SNOW;
    p->param_i[1] = 0;
    p->param_i[2] = p->count;
    p->param_i[3] = rampFrames;
    p->param_d[0] = 0.9 + GetRand(60) / 100.0;   // 0.90 〜 1.50
    p->param_d[1] = 0.15 + GetRand(30) / 100.0;  // 0.15 〜 0.45
    p->param_d[2] = GetRand(628) / 100.0;
    p->param_d[3] = 0.03 + GetRand(5) / 100.0;
}

static void SnowmanSpawnSnow(sEnemyShotSet* pSet, double x, double y)
{
    int r = GetRand(99);
    int kind;
    bool crystal = false;
    if (r < 12) {
        kind = SnowmanImg(SNOWMAN_SHAPE_DIAMOND, SNOWMAN_COL_CYAN);   // 雪の結晶
        crystal = true;
    }
    else if (r < 32) {
        kind = SnowmanImg(SNOWMAN_SHAPE_MEDIUM, SNOWMAN_COL_WHITE);   // 大きめの雪粒
    }
    else {
        kind = SnowmanImg(SNOWMAN_SHAPE_SMALL, SNOWMAN_COL_WHITE);    // 雪粒
    }

    sEnemyShot* p = SnowmanAddShot(pSet, kind, x, y, DX_PI * 0.5, 0.0);
    SnowmanInitSnowMotion(p, 0);
    if (crystal) {
        p->param_i[1] = 1;
        p->param_d[0] *= 0.8;                                           // 結晶は少しゆっくり
        p->param_d[4] = GetRand(628) / 100.0;
        p->param_d[5] = (GetRand(1) ? 1.0 : -1.0) * (0.02 + GetRand(3) / 100.0);
    }
}

static void SnowmanStepSnow(sEnemyShot* p, double wind)
{
    double ramp = 1.0;
    if (p->param_i[3] > 0) {
        ramp = (double)(p->count - p->param_i[2]) / (double)p->param_i[3];
        if (ramp > 1.0) ramp = 1.0;
        if (ramp < 0.0) ramp = 0.0;
    }
    double vy = p->param_d[0] * ramp;
    double vx = (wind * p->param_d[0] / 1.2 + p->param_d[1] * cos(p->count * p->param_d[3] + p->param_d[2])) * ramp;
    p->x += vx;
    p->y += vy;

    if (p->param_i[1] == 1) {
        p->muki = p->param_d[4] + p->param_d[5] * p->count;   // 結晶はゆっくり回転
    }
    else if (vx != 0.0 || vy != 0.0) {
        p->muki = atan2(vy, vx);                              // 進行方向
    }
}

// ------------------------------------------------------------
// 雪だるまの部品
//   param_d[0..1]=出現位置 [2..3]=目標位置 [4]=横揺れ幅(符号付き) [5..6]=所属する球の中心
//   param_d[8]=静止時の向き [9]=補助値(渦の向き/狙いのばらつき/帽子の段) [10]=最高速度
//   param_i[2]=集合にかけるフレーム数 [3]=分類 [4]=通し番号 [5]=発射遅延 [6]=添え弾の数
//   param_i[7]=爆散時のcount
// ------------------------------------------------------------
struct SnowmanBuild {
    sEnemyShotSet* pSet;
    int            frame;   // 部品出現期間内の経過フレーム
    int            index;   // 部品の通し番号
};

static void SnowmanPart(SnowmanBuild& b, int kind, double tx, double ty, double orient, int cat,
    double cx, double cy, double aux = 0.0, int delay = 0, int echo = 0, double maxSpeed = 4.2)
{
    int idx = b.index++;
    // 通し番号ごとに出現フレームをばらけさせる(37と80は互いに素なので全フレームに均等に割り振られる)
    if ((idx * 37) % SNOWMAN_BUILD_SPAN != b.frame) return;

    // 降雪と同じように、画面上端のどこかから現れて目標位置へ集まる
    double sx = GetRand(500) - 10;
    double sy = -8.0;
    sEnemyShot* p = SnowmanAddShot(b.pSet, kind, sx, sy, orient, 0.0);
    p->param_i[0] = SNOWMAN_ROLE_PART;
    p->param_i[2] = 80 + GetRand(40);
    p->param_i[3] = cat;
    p->param_i[4] = idx;
    p->param_i[5] = delay;
    p->param_i[6] = echo;
    p->param_d[0] = sx;
    p->param_d[1] = sy;
    p->param_d[2] = tx;
    p->param_d[3] = ty;
    p->param_d[4] = (GetRand(1) ? 1.0 : -1.0) * (10.0 + GetRand(150) / 10.0);
    p->param_d[5] = cx;
    p->param_d[6] = cy;
    p->param_d[8] = orient;
    p->param_d[9] = aux;
    p->param_d[10] = maxSpeed;
}

// 雪だるま全体の部品表。毎フレーム同じ順序で走査し、自分の出現フレームの部品だけ生成する。
static void SnowmanBuildParts(sEnemyShotSet* pSet, int frame)
{
    SnowmanBuild b = { pSet, frame, 0 };
    const double bx = SNOWMAN_BASE_X;
    const double by = SNOWMAN_BODY_Y, br = SNOWMAN_BODY_R;
    const double hy = SNOWMAN_HEAD_Y, hr = SNOWMAN_HEAD_R;

    const int imgLW = SnowmanImg(SNOWMAN_SHAPE_LARGE, SNOWMAN_COL_WHITE);
    const int imgMW = SnowmanImg(SNOWMAN_SHAPE_MEDIUM, SNOWMAN_COL_WHITE);
    const int imgLK = SnowmanImg(SNOWMAN_SHAPE_LARGE, SNOWMAN_COL_BLACK);
    const int imgMK = SnowmanImg(SNOWMAN_SHAPE_MEDIUM, SNOWMAN_COL_BLACK);
    const int imgSO = SnowmanImg(SNOWMAN_SHAPE_SCALE, SNOWMAN_COL_ORANGE);
    const int imgDR = SnowmanImg(SNOWMAN_SHAPE_DIAMOND, SNOWMAN_COL_RED);
    const int imgMB = SnowmanImg(SNOWMAN_SHAPE_MEDIUM, SNOWMAN_COL_BLUE);
    const int imgMY = SnowmanImg(SNOWMAN_SHAPE_MEDIUM, SNOWMAN_COL_YELLOW);
    const int imgLZ = SnowmanImg(SNOWMAN_SHAPE_LASER, SNOWMAN_COL_BLACK);

    // ---- 胴体: 外周に大玉(白)36発 ----
    for (int i = 0; i < 36; i++) {
        double a = DX_PI * 2.0 * i / 36.0;
        SnowmanPart(b, imgLW, bx + br * cos(a), by + br * sin(a), 0.0, SNOWMAN_CAT_BODY, bx, by,
            (i % 2 == 0) ? 1.0 : -1.0);
    }
    // ---- 胴体: 内側に中玉(白)を3重 ----
    {
        static const double ringR[3] = { 62.0, 42.0, 22.0 };
        static const int    ringN[3] = { 28, 20, 12 };
        for (int k = 0; k < 3; k++) {
            for (int i = 0; i < ringN[k]; i++) {
                double a = DX_PI * 2.0 * i / ringN[k] + k * 0.3;
                SnowmanPart(b, imgMW, bx + ringR[k] * cos(a), by + ringR[k] * sin(a), 0.0, SNOWMAN_CAT_BODY, bx, by,
                    (k % 2 == 0) ? -1.0 : 1.0);
            }
        }
    }
    // ---- 頭: 外周に大玉(白)26発 + 内側に中玉(白)20発 ----
    for (int i = 0; i < 26; i++) {
        double a = DX_PI * 2.0 * i / 26.0;
        SnowmanPart(b, imgLW, bx + hr * cos(a), hy + hr * sin(a), 0.0, SNOWMAN_CAT_HEAD, bx, hy,
            (i % 2 == 0) ? 1.0 : -1.0);
    }
    for (int i = 0; i < 20; i++) {
        double a = DX_PI * 2.0 * i / 20.0 + 0.15;
        SnowmanPart(b, imgMW, bx + hr * 0.75 * cos(a), hy + hr * 0.75 * sin(a), 0.0, SNOWMAN_CAT_HEAD, bx, hy, -1.0);
    }

    // ---- 目: 大玉(黒) ----
    for (int s = -1; s <= 1; s += 2) {
        SnowmanPart(b, imgLK, bx + s * 19.0, hy - 12.0, 0.0, SNOWMAN_CAT_AIM, bx, hy,
            (s < 0) ? 0.05 : -0.05, 0, 2, 4.4);
    }
    // ---- 口: 中玉(黒)を笑った弧に11発。左から右へ順番に自機狙いで扇状に発射 ----
    for (int i = 0; i < 11; i++) {
        double a = (25.0 + 130.0 * i / 10.0) * DX_PI / 180.0;
        SnowmanPart(b, imgMK, bx + 25.0 * cos(a), hy + 8.0 + 10.0 * sin(a), 0.0, SNOWMAN_CAT_AIM, bx, hy,
            (i - 5) * 0.05, 20 + i * 3, 2, 4.0);
    }
    // ---- 鼻: 鱗弾(橙)を縦に5発。連なって速く飛んでくる ----
    for (int i = 0; i < 5; i++) {
        SnowmanPart(b, imgSO, bx, hy - 6.0 + 3.0 * i, DX_PI * 0.5, SNOWMAN_CAT_AIM, bx, hy,
            0.0, 12 + i * 4, 0, 6.0);
    }
    // ---- ボタン: 大玉(黒)3発 ----
    for (int k = 0; k < 3; k++) {
        SnowmanPart(b, imgLK, bx, by - 28.0 + 26.0 * k, 0.0, SNOWMAN_CAT_AIM, bx, by,
            (k - 1) * 0.2, 36 + k * 14, 2, 4.0);
    }

    // ---- マフラー: 菱形弾(赤) 17発 x 2段 ----
    for (int row = 0; row < 2; row++) {
        for (int i = 0; i < 17; i++) {
            double dx = (i - 8) * 7.0;
            double y = 208.0 + row * 6.0 + 0.0035 * dx * dx;
            SnowmanPart(b, imgDR, bx + dx, y, 0.0, SNOWMAN_CAT_SCARF, bx, y);
        }
    }
    // ---- マフラーのしっぽ: 菱形弾(赤)を縦に6発 ----
    for (int k = 0; k < 6; k++) {
        SnowmanPart(b, imgDR, bx + 40.0, 226.0 + 6.0 * k, DX_PI * 0.5, SNOWMAN_CAT_TAIL, bx, 226.0);
    }

    // ---- バケツ帽子: 中玉(青)。ツバ13発 + 4段x9発(下から2段目だけ黄色の帯) ----
    for (int i = 0; i < 13; i++) {
        SnowmanPart(b, imgMB, bx + (i - 6) * 7.0, 102.0, 0.0, SNOWMAN_CAT_HAT, bx, 102.0, 0.0);
    }
    for (int row = 1; row <= 4; row++) {
        for (int i = 0; i < 9; i++) {
            SnowmanPart(b, (row == 1) ? imgMY : imgMB, bx + (i - 4) * 7.0, 102.0 - row * 7.0, 0.0,
                SNOWMAN_CAT_HAT, bx, 102.0, (double)row);
        }
    }

    // ---- 腕: 短レーザー(黒)。左右に主枝と小枝を1本ずつ。自機狙いの槍になる ----
    for (int s = -1; s <= 1; s += 2) {
        double th1 = (s < 0) ? DX_PI + 0.55 : -0.55;
        double th2 = (s < 0) ? DX_PI + 1.15 : -1.15;
        double baseX = bx + s * (br - 6.0);
        double baseY = by - 22.0;
        double mx = baseX + 32.0 * cos(th1);
        double my = baseY + 32.0 * sin(th1);
        SnowmanPart(b, imgLZ, mx, my, th1, SNOWMAN_CAT_AIM, bx, by,
            s * 0.12, 26 + (s > 0 ? 6 : 0), 0, 5.0);
        SnowmanPart(b, imgLZ, mx + 32.0 * cos(th2), my + 32.0 * sin(th2), th2, SNOWMAN_CAT_AIM, bx, by,
            s * -0.12, 38 + (s > 0 ? 6 : 0), 0, 5.0);
    }
}

// 集合中・静止中の部品の動き
static void SnowmanStepPart(sEnemyShot* p, int t)
{
    double u = (double)p->count / (double)p->param_i[2];
    if (u > 1.0) u = 1.0;
    double e = u * u * (3.0 - 2.0 * u);   // ゆっくり動き出して、ゆっくり止まる

    double x = p->param_d[0] + (p->param_d[2] - p->param_d[0]) * e;
    double y = p->param_d[1] + (p->param_d[3] - p->param_d[1]) * e;
    x += p->param_d[4] * sin(u * DX_PI * 3.0) * (1.0 - u);   // 降雪のように横に揺れながら集まる

    // 予告: 爆散に向けて震えが強くなる
    if (t >= SNOWMAN_T_CHARGE && t < SNOWMAN_T_BURST) {
        double k = (double)(t - SNOWMAN_T_CHARGE) / (double)(SNOWMAN_T_BURST - SNOWMAN_T_CHARGE);
        double amp = 0.3 + 1.7 * k;
        x += amp * sin(p->count * 1.9 + p->param_i[4] * 0.8);
        y += amp * cos(p->count * 1.5 + p->param_i[4] * 1.1);
    }

    p->x = x;
    p->y = y;
    p->muki = p->param_d[8];
}

// 爆散の瞬間: 部品を分類ごとの動きに切り替える
static void SnowmanBurst(sEnemyShot* p)
{
    switch (p->param_i[3]) {
    case SNOWMAN_CAT_BODY:
    case SNOWMAN_CAT_HEAD:
    {
        // 球の中心から外向きに飛散(遠い弾ほど速い)。渦の向きを交互にして螺旋状に広げる
        double dx = p->x - p->param_d[5];
        double dy = p->y - p->param_d[6];
        double d = sqrt(dx * dx + dy * dy);
        double ang = atan2(dy, dx) + 0.35 * p->param_d[9];
        p->param_i[0] = SNOWMAN_ROLE_FLAKE;
        p->muki = ang;
        p->speed = 0.9 + d * 0.032;
        p->param_d[0] = 0.962 + GetRand(10) / 1000.0;   // 減衰率
        break;
    }
    case SNOWMAN_CAT_AIM:
        // 発射待ち(遅延は param_i[5])
        p->param_i[0] = SNOWMAN_ROLE_FACE_WAIT;
        p->param_i[7] = p->count;
        break;
    case SNOWMAN_CAT_SCARF:
    {
        // マフラー: 中心から左右へ加速して流れる(外側ほど速い)。ひらひら波打つ
        double rx = p->param_d[2] - SNOWMAN_BASE_X;
        p->param_i[0] = SNOWMAN_ROLE_ACCEL;
        p->speed = 1.0 + fabs(rx) * 0.045;
        p->param_d[0] = 0.02;
        p->param_d[1] = 5.0;
        p->param_d[2] = 0.9;                       // 波打ちの強さ
        p->param_d[3] = p->param_i[4] * 0.7;       // 波打ちの位相
        p->param_d[4] = (rx < 0.0) ? DX_PI : 0.0;  // 進行方向
        p->muki = p->param_d[4];
        break;
    }
    case SNOWMAN_CAT_TAIL:
        p->param_i[0] = SNOWMAN_ROLE_ACCEL;
        p->speed = 0.8;
        p->param_d[0] = 0.05;
        p->param_d[1] = 4.5;
        p->param_d[2] = 0.0;
        p->param_d[3] = 0.0;
        p->param_d[4] = DX_PI * 0.5;
        p->muki = DX_PI * 0.5;
        break;
    case SNOWMAN_CAT_HAT:
    {
        // 帽子: 上に弾んでから降ってくる。上の段ほど高く跳ね、横にも広がる
        int row = (int)(p->param_d[9] + 0.5);
        double dx = p->x - SNOWMAN_BASE_X;
        p->param_i[0] = SNOWMAN_ROLE_HAT;
        p->param_d[0] = dx / 42.0 * 1.6 + (GetRand(40) - 20) / 80.0;   // 横速度
        p->param_d[1] = -(2.0 + row * 0.22) - GetRand(30) / 100.0;     // 縦速度(上向き)
        break;
    }
    default:
        break;
    }
}

// 発射待ちの弾: 震えながら待ち、時間が来たら自機狙いで加速して飛ぶ
static void SnowmanStepFaceWait(sEnemyShotSet* pSet, sEnemyShot* p)
{
    int wait = p->count - p->param_i[7];

    p->x = p->param_d[2] + 1.6 * sin(p->count * 2.1 + p->param_i[4]);
    p->y = p->param_d[3] + 1.6 * cos(p->count * 1.7 + p->param_i[4] * 1.3);
    p->muki = p->param_d[8];
    if (wait < p->param_i[5]) return;

    double aim = atan2(player.y - p->y, player.x - p->x) + p->param_d[9];
    double maxSpeed = p->param_d[10];
    int echo = p->param_i[6];

    p->param_i[0] = SNOWMAN_ROLE_ACCEL;
    p->speed = 1.0;
    p->param_d[0] = 0.07;
    p->param_d[1] = maxSpeed;
    p->param_d[2] = 0.0;
    p->param_d[3] = 0.0;
    p->param_d[4] = aim;
    p->muki = aim;

    // 添え弾: 両脇に小玉(黒)を並べて飛ばす
    for (int k = 0; k < echo; k++) {
        double off = (k - (echo - 1) / 2.0) * 0.22;
        sEnemyShot* q = SnowmanAddShot(pSet, SnowmanImg(SNOWMAN_SHAPE_SMALL, SNOWMAN_COL_BLACK),
            p->x, p->y, aim + off, 1.0);
        q->param_i[0] = SNOWMAN_ROLE_ACCEL;
        q->param_d[0] = 0.07;
        q->param_d[1] = maxSpeed;
        q->param_d[4] = aim + off;
    }
}

// 飛び散る雪: 減速して止まったら降雪に戻る
static void SnowmanStepFlake(sEnemyShot* p)
{
    p->x += p->speed * cos(p->muki);
    p->y += p->speed * sin(p->muki);
    p->speed *= p->param_d[0];
    if (p->speed < 0.3) {
        SnowmanInitSnowMotion(p, 60);   // 60フレームかけて落ち始める
    }
}

// 一定方向へ加速する弾。param_d[2]が0以外なら進行方向に対して縦に波打つ
//   param_d[0]=加速度 [1]=最高速度 [2]=波打ちの強さ [3]=波打ちの位相 [4]=進行方向
static void SnowmanStepAccel(sEnemyShot* p)
{
    double h = p->param_d[4];
    p->speed += p->param_d[0];
    if (p->speed > p->param_d[1]) p->speed = p->param_d[1];

    double vx = p->speed * cos(h);
    double vy = p->speed * sin(h);
    if (p->param_d[2] != 0.0) {
        vy += p->param_d[2] * cos(p->count * 0.14 + p->param_d[3]);
        p->muki = atan2(vy, vx);
    }
    else {
        p->muki = h;
    }
    p->x += vx;
    p->y += vy;
}

// 弾む帽子: 重力で放物線を描く
static void SnowmanStepHat(sEnemyShot* p)
{
    p->x += p->param_d[0];
    p->y += p->param_d[1];
    p->param_d[1] += 0.09;
    p->muki = atan2(p->param_d[1], p->param_d[0]);
}

// ------------------------------------------------------------
// 転がる雪玉(大玉 + 大玉の輪 + 中玉の輪で1個の雪玉を表現)
//   param_d[0..1]=出発位置 [2]=進行方向 [3]=初速 [4]=加速度 [5]=中心からの距離 [6]=初期角 [7]=回転の向き
//   param_i[3]=雪を剥がす弾か [4]=剥がすタイミングのずれ
// ------------------------------------------------------------
static void SnowmanAddBallMember(sEnemyShotSet* pSet, int kind, double sx, double sy, double dir,
    double r, double phi0, int shed, int shedPhase)
{
    sEnemyShot* p = SnowmanAddShot(pSet, kind, sx + r * cos(phi0), sy + r * sin(phi0), dir, 0.0);
    p->param_i[0] = SNOWMAN_ROLE_BALL;
    p->param_i[3] = shed;
    p->param_i[4] = shedPhase;
    p->param_d[0] = sx;
    p->param_d[1] = sy;
    p->param_d[2] = dir;
    p->param_d[3] = 1.2;
    p->param_d[4] = 0.025;
    p->param_d[5] = r;
    p->param_d[6] = phi0;
    p->param_d[7] = (cos(dir) >= 0.0) ? 1.0 : -1.0;
}

static void SnowmanSpawnRollBall(sEnemyShotSet* pSet, double sx, double sy)
{
    // 自機に向かって転がす(真横に近い向きにはならないよう下向きに制限)
    double dir = atan2(player.y - sy, player.x - sx);
    if (dir < 0.3) dir = 0.3;
    if (dir > DX_PI - 0.3) dir = DX_PI - 0.3;

    const int imgL = SnowmanImg(SNOWMAN_SHAPE_LARGE, SNOWMAN_COL_WHITE);
    const int imgM = SnowmanImg(SNOWMAN_SHAPE_MEDIUM, SNOWMAN_COL_WHITE);

    SnowmanAddBallMember(pSet, imgL, sx, sy, dir, 0.0, 0.0, 0, 0);
    for (int i = 0; i < 10; i++) {
        SnowmanAddBallMember(pSet, imgL, sx, sy, dir, 16.0, DX_PI * 2.0 * i / 10.0, 0, 0);
    }
    for (int i = 0; i < 16; i++) {
        SnowmanAddBallMember(pSet, imgM, sx, sy, dir, 27.0, DX_PI * 2.0 * i / 16.0 + 0.2, 1, (i * 5) % 18);
    }
}

static void SnowmanStepBall(sEnemyShotSet* pSet, sEnemyShot* p)
{
    double c = (double)p->count;
    double s = p->param_d[3] * c + 0.5 * p->param_d[4] * c * c;   // 中心が進んだ距離
    double dir = p->param_d[2];
    double cx = p->param_d[0] + cos(dir) * s;
    double cy = p->param_d[1] + sin(dir) * s;
    double phi = p->param_d[6] + p->param_d[7] * s / SNOWMAN_BALL_RADIUS;   // 転がった分だけ回る
    double nx = cx + p->param_d[5] * cos(phi);
    double ny = cy + p->param_d[5] * sin(phi);

    double dx = nx - p->x;
    double dy = ny - p->y;
    if (dx != 0.0 || dy != 0.0) p->muki = atan2(dy, dx);
    p->x = nx;
    p->y = ny;

    // 外側の弾は、転がりながら後方に雪を剥がしていく
    if (p->param_i[3] == 1 && p->count > 0 && (p->count + p->param_i[4]) % 18 == 0) {
        double back = dir + DX_PI + (GetRand(100) - 50) / 100.0 * 1.2;
        int kind = (GetRand(99) < 25) ? SnowmanImg(SNOWMAN_SHAPE_MEDIUM, SNOWMAN_COL_WHITE)
            : SnowmanImg(SNOWMAN_SHAPE_SMALL, SNOWMAN_COL_WHITE);
        sEnemyShot* q = SnowmanAddShot(pSet, kind, p->x, p->y, back, 0.8 + GetRand(40) / 100.0);
        q->param_i[0] = SNOWMAN_ROLE_FLAKE;
        q->param_d[0] = 0.95 + GetRand(20) / 1000.0;
    }
}

// ------------------------------------------------------------
// 弾幕：雪だるまビルダー(常駐ShotSet)
// ------------------------------------------------------------
static void ShotSnowmanBuilder(sEnemyShotSet* pEnemyShotSet)
{
    const int t = pEnemyShotSet->count % SNOWMAN_CYCLE;

    // 風: 時間でゆっくり向きが変わる
    const double wind = 0.40 * sin(pEnemyShotSet->count * 0.011) + 0.15 * sin(pEnemyShotSet->count * 0.037 + 1.0);

    // 最初に画面全体へ雪を敷き詰めておく
    if (pEnemyShotSet->count == 0) {
        for (int i = 0; i < 220/3; i++) {
            SnowmanSpawnSnow(pEnemyShotSet, GetRand(480), GetRand(420));
        }
    }

    // 降雪(1フレームあたり平均約0.95発)。風が強いときは風上の画面端からも降らせる
    {
        int n = (GetRand(99) < 80/3) ? 1 : 0;
        if (GetRand(99) < 15/3) n++;
        for (int i = 0; i < n; i++) {
            if (fabs(wind) > 0.2 && GetRand(99) < 40) {
                double sx = (wind > 0.0) ? -10.0 : 490.0;
                SnowmanSpawnSnow(pEnemyShotSet, sx, GetRand(380));
            }
            else {
                SnowmanSpawnSnow(pEnemyShotSet, GetRand(500) - 10, -8.0);
            }
        }
    }

    // 雪だるまの部品が降雪の中から現れて集まってくる
    if (t >= SNOWMAN_T_BUILD && t < SNOWMAN_T_BUILD + SNOWMAN_BUILD_SPAN) {
        SnowmanBuildParts(pEnemyShotSet, t - SNOWMAN_T_BUILD);
    }

    // 効果音
    if (t == SNOWMAN_T_CHARGE) SnowmanPlaySound(sound_enemyCharge);
    if (t == SNOWMAN_T_BURST) SnowmanPlaySound(sound_enemyShot_heavy);
    if (t == SNOWMAN_T_BURST + 20) SnowmanPlaySound(sound_enemyShot_light);

    // 雪玉ころがし: 敵が左右に動きながら雪玉を転がす
    for (int k = 0; k < SNOWMAN_ROLL_NUM; k++) {
        if (t == SNOWMAN_T_ROLL + k * SNOWMAN_ROLL_INTERVAL) {
            SnowmanPlaySound(sound_enemyShot_medium);
            SnowmanSpawnRollBall(pEnemyShotSet, enemy.x, enemy.y + 12.0);
        }
    }

    // 全弾を更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        switch (pShot->param_i[0]) {
        case SNOWMAN_ROLE_SNOW:
            SnowmanStepSnow(pShot, wind);
            break;
        case SNOWMAN_ROLE_PART:
            if (t == SNOWMAN_T_BURST) SnowmanBurst(pShot);
            else                      SnowmanStepPart(pShot, t);
            break;
        case SNOWMAN_ROLE_FACE_WAIT:
            SnowmanStepFaceWait(pEnemyShotSet, pShot);
            break;
        case SNOWMAN_ROLE_FLAKE:
            SnowmanStepFlake(pShot);
            break;
        case SNOWMAN_ROLE_ACCEL:
            SnowmanStepAccel(pShot);
            break;
        case SNOWMAN_ROLE_HAT:
            SnowmanStepHat(pShot);
            break;
        case SNOWMAN_ROLE_BALL:
            SnowmanStepBall(pEnemyShotSet, pShot);
            break;
        default:
            break;
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Snowman_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = SNOWMAN_BASE_X;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと

        // 全フェーズを担当するShotSetを1つだけ作り、ずっと使い回す
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnowmanBuilder;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI * 0.5;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999; // 弾が一時的にゼロになっても消えないようにする

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 敵の動き
    //   吹雪の間 : 左右にゆっくり揺れ、雪だるまの構築前に中央へ戻る
    //   構築〜爆散: 中央で待機
    //   雪玉の間 : 左右に大きく動きながら雪玉を転がす(サイクルの終わりで中央に戻る)
    const int t = (count > 0) ? (count - 1) % SNOWMAN_CYCLE : 0;
    double ex = SNOWMAN_BASE_X;
    if (t < SNOWMAN_T_BUILD) {
        double env = (SNOWMAN_T_BUILD - t) / 90.0;
        if (env > 1.0) env = 1.0;
        ex += 120.0 * sin(t * DX_PI * 2.0 / 260.0) * env;
    }
    else if (t >= SNOWMAN_T_ROLL - 30) {
        const int t0 = SNOWMAN_T_ROLL - 30;
        double env = (t - t0) / 60.0;
        double env2 = (SNOWMAN_CYCLE - 1 - t) / 60.0;
        if (env2 < env) env = env2;
        if (env > 1.0) env = 1.0;
        if (env < 0.0) env = 0.0;
        ex += 150.0 * sin((t - t0) * DX_PI * 2.0 / 260.0) * env;
    }
    enemy.x = ex;
}