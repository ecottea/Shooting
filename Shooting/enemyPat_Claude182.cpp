// 東方永夜抄 Ex「インペリシャブルシューティング」風の弾幕
//
// 基本パターン（ShotImperishable）:
//   1. 高速な菱形160way全方位弾を撃ち、減速して半径Rで停止（margin=240.0）
//   2. 1秒待機
//   3. f(i) = 25*|i%16-8|
//   4. 2秒かけて i番目の弾の半径を R+f(i) にする（弾速0から加速）
//   5. 2秒かけて全ての弾の半径を R に戻す（弾速0から加速）
//   6. 0.5秒待機
//   7. 全ての弾の弾速を高速にする
// 敵本体（EnemyPat_ImperishableShooting_Claude）は、中心(X,Y)・半径R・基準角度・発射間隔を変えながら基本パターンを撃ち続ける。
// 乱数は使わず、IMP_TABLE に並べた値を順番に（末尾まで来たら先頭へ戻って）繰り返す。
//
// ※ 60FPS 前提（1秒 = 60フレーム）
// ※ count / pEnemyShotSet->count / pEnemyShot->count の加算と画面外の弾の消去はメインルーチン側で行う。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  定数
// ============================================================
static const int    IMP_WAY = 160;   // 全方位弾の弾数
static const int    IMP_T_BURST = 24;    // 1. 飛び出して停止するまで（0.4秒）
static const int    IMP_T_WAIT1 = 60;    // 2. 待機（1秒）
static const int    IMP_T_WAVE = 120;   // 4, 5. 半径を変化させる時間（2秒）
static const int    IMP_T_WAIT2 = 30;    // 6. 待機（0.5秒）
static const double IMP_V_FAST = 5.5;   // 7. 最後の高速弾の弾速

// 各段階の開始フレーム（pEnemyShotSet->count 基準）
static const int IMP_B_WAIT1 = IMP_T_BURST;                  //  24: 2. 待機開始
static const int IMP_B_EXPAND = IMP_B_WAIT1 + IMP_T_WAIT1;   //  84: 4. 半径 R → R+f(i)
static const int IMP_B_CONTRACT = IMP_B_EXPAND + IMP_T_WAVE;   // 204: 5. 半径 R+f(i) → R
static const int IMP_B_WAIT2 = IMP_B_CONTRACT + IMP_T_WAVE;  // 324: 6. 待機開始
static const int IMP_B_RELEASE = IMP_B_WAIT2 + IMP_T_WAIT2;   // 354: 7. 高速化

// 弾の色（0:赤、4:青、1:黄、2:緑）。基本パターンごとに順番に切り替える
static const int IMP_COLORS[4] = { 0, 4, 1, 2 };

// 基本パターン1回分のパラメータ
struct sImpEntry {
    int cx, cy;     // 全方位弾の中心
    int radius;     // 半径R
    int angleDeg;   // 基準角度（度）
    int wait;       // 直前の基本パターンを撃ってから、これを撃つまでのフレーム数
};

// ---- TABLE BEGIN ----
// { 中心X, 中心Y, 半径R, 基準角度(度), 直前の基本パターンからの間隔(フレーム) }
// 近い位置は短い間隔、遠い位置は長い間隔になるよう並べてある。
// 先頭の wait は、テーブルを1周して先頭へ戻ってきたときの間隔として使われる。
static const sImpEntry IMP_TABLE[] = {
    { 349, 111, 130, 158,  74 },
    { 353,  50,  80, 306,  70 },
    { 349, 310,  85, 123, 156 },
    { 426, 360,  80, 166,  46 },
    { 342, 334, 105, 209,  64 },
    { 406, 417,  90, 301, 104 },
    { 384, 299, 125, 305,  94 },
    {  80, 262,  70, 228, 156 },
    { 111, 296,  95, 237,  62 },
    { 302, 416,  75, 146, 157 },
    { 389, 212,  95, 176, 169 },
    {  88, 137, 115, 153, 152 },
};
// ---- TABLE END ----
static const int IMP_TABLE_N = (int)(sizeof(IMP_TABLE) / sizeof(IMP_TABLE[0]));

static const int    IMP_FIRST_WAIT = 30;   // 最初の基本パターンを撃つ count
static const double IMP_SAFE_DIST = 30.0; // 発射時に、自機との間に最低限確保する距離（半径Rに加算）

// ============================================================
//  補助関数
// ============================================================
// f(i) = 25*|i%16-8|
static double ImpWaveLength(int i)
{
    int d = i % 16 - 8;
    if (d < 0) d = -d;
    return 25.0 * d;
}

static void ImpPlaySE(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// ============================================================
//  弾幕：基本パターン1回分
//    pEnemyShotSet->x, y       : 全方位弾の中心
//    pEnemyShotSet->muki       : 基準角度（0番目の弾の向き）
//    pEnemyShotSet->kind       : 弾の色（0～8）
//    pEnemyShotSet->param_d[0] : 半径R
//  弾は全て中心から放射状に動くので、各弾の位置は「中心＋半径×(cosθ, sinθ)」で直接求める。
//  （加算誤差が溜まらず、半径Rにぴったり止まる）
//  pShot->param_i[0] : 弾の番号 i
//  pShot->param_d[0] : 外向きの角度 θ
// ============================================================
static void ShotImperishable(sEnemyShotSet* pEnemyShotSet)
{
    const int    c = pEnemyShotSet->count;
    const double radius = pEnemyShotSet->param_d[0];

    // 1. 発射
    if (c == 0) {
        ImpPlaySE(sound_enemyShot_heavy);

        for (int i = 0; i < IMP_WAY; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            const double theta = pEnemyShotSet->muki + 2.0 * DX_PI * i / IMP_WAY;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = theta;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotDiamond[pEnemyShotSet->kind];
            pEnemyShot->margin = 240.0; // 画面外判定で消えないようにする
            pEnemyShot->param_i[0] = i;
            pEnemyShot->param_d[0] = theta;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 7. 高速化の効果音
    if (c == IMP_B_RELEASE) ImpPlaySE(sound_enemyShot_medium);

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const double theta = pShot->param_d[0];

        if (c >= IMP_B_RELEASE) {
            // 7. 全ての弾を高速にして外向きに飛ばす
            if (c == IMP_B_RELEASE) {
                pShot->muki = theta;
                pShot->speed = IMP_V_FAST;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            const double f = ImpWaveLength(pShot->param_i[0]);
            double r;              // 中心からの距離
            double speed = 0.0;    // その時点の弾速
            double muki = theta;   // 実際に動く向き（待機中は外向き）

            if (c < IMP_B_WAIT1) {
                // 1. 高速で飛び出し、等減速して半径Rで停止
                const double u = (c + 1) / (double)IMP_T_BURST;
                r = radius * (1.0 - (1.0 - u) * (1.0 - u));
                speed = 2.0 * radius / IMP_T_BURST * (1.0 - u);
            }
            else if (c < IMP_B_EXPAND) {
                // 2. 待機
                r = radius;
            }
            else if (c < IMP_B_CONTRACT) {
                // 4. 弾速0から等加速して R → R+f(i)
                const double u = (c - IMP_B_EXPAND + 1) / (double)IMP_T_WAVE;
                r = radius + f * u * u;
                speed = 2.0 * f / IMP_T_WAVE * u;
            }
            else if (c < IMP_B_WAIT2) {
                // 5. 弾速0から等加速して R+f(i) → R（内向きに動く）
                const double u = (c - IMP_B_CONTRACT + 1) / (double)IMP_T_WAVE;
                r = radius + f * (1.0 - u * u);
                speed = 2.0 * f / IMP_T_WAVE * u;
                muki = theta + DX_PI;
            }
            else {
                // 6. 待機
                r = radius;
            }

            pShot->x = pEnemyShotSet->x + r * cos(theta);
            pShot->y = pEnemyShotSet->y + r * sin(theta);
            pShot->muki = muki;
            pShot->speed = speed;
        }

        pShot = pShot->next;
    }
}

// 基本パターンを1つ発生させる
static void ImpSpawnSet(double x, double y, double muki, double radius, int color)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = ShotImperishable;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = color;
    pEnemyShotSet->param_d[0] = radius;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// 自機を巻き込まない中心座標を選ぶ（乱数は使わず、決まった順番で候補を試す）
//  候補の順番: テーブル通り → 左右反転 → 上下反転 → 点対称
//  最初に「自機との距離 >= R+IMP_SAFE_DIST」を満たした候補を使う。
//  自機がテーブル通りの位置に居なければ、常にテーブル通りの位置になる。
static void ImpAvoidPlayer(const sImpEntry& e, double* pOutX, double* pOutY)
{
    const double xs[4] = { (double)e.cx, 480.0 - e.cx, (double)e.cx, 480.0 - e.cx };
    const double ys[4] = { (double)e.cy, (double)e.cy, 480.0 - e.cy, 480.0 - e.cy };
    const double safeDist = e.radius + IMP_SAFE_DIST;

    int best = 0;
    double bestDist = -1.0;
    for (int k = 0; k < 4; k++) {
        const double dx = player.x - xs[k];
        const double dy = player.y - ys[k];
        const double pd = sqrt(dx * dx + dy * dy);
        if (pd >= safeDist) {
            *pOutX = xs[k];
            *pOutY = ys[k];
            return;
        }
        if (pd > bestDist) {
            bestDist = pd;
            best = k;
        }
    }
    *pOutX = xs[best];
    *pOutY = ys[best];
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_ImperishableShooting_Claude()
{
    static int nextShotCount; // 次の基本パターンを撃つ count
    static int shotNum;       // これまでに撃った基本パターンの数

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 300; // 200から変更しないこと
        nextShotCount = IMP_FIRST_WAIT;
        shotNum = 0;
    }

    if (count == nextShotCount) {
        const sImpEntry& e = IMP_TABLE[shotNum % IMP_TABLE_N];

        double cx, cy;
        ImpAvoidPlayer(e, &cx, &cy);

        ImpSpawnSet(cx, cy, e.angleDeg * DX_PI / 180.0, e.radius, IMP_COLORS[shotNum % 4]);
        shotNum++;

        nextShotCount = count + IMP_TABLE[shotNum % IMP_TABLE_N].wait*2;
    }
}