// ============================================================================
//  enemyPat_tmp.cpp
//  星陣「七刻詠唱 ― Seven Chant」
//  既存の弾画像を「並べて」魔方陣を描く、ボス用スペルパターン(単一ファイル)
//
//  ─ 魔方陣の構成(すべて既存弾の静的配置で描く。専用素材は不要) ─
//    外環の輪(28)         : 大玉(20x20) シアン     半径170 等間隔
//    五芒星の頂点(5)      : 菱形弾(4.5x2.5) 白     半径150
//    五芒星の辺の点線(70) : 小玉(2.5x2.5) 白       各辺14個(頂点kと頂点k+2を結ぶ弦上)
//    内環の輪(20)         : 中玉(7x7) マゼンタ     半径125(外環と逆回転)
//    ルーン札(6)          : カード弾(7x5) 黄       半径105(内環と逆回転)
//    中央の7セグ数字(25)  : 小玉 白                3→2→1→0 のカウントダウン
//
//  ─ 1サイクル(360フレーム)の流れ(敵が生きている間ループ、回転方向は交互) ─
//    rel   0 : 外周から弾が飛来して減速し、輪/星/札が組み上がる(詠唱開始音)
//    rel  60 : 中央に「3」表示(数字は回転しない)
//    rel 120 : 「3」が黄色く爆散 →「2」表示
//    rel 180 : 「2」が爆散 →「1」表示
//    rel 240 : 転成! 全構造弾が赤色化&回転3倍加速、「1」が爆散→「0」表示(重低音)
//    rel 250〜: 五芒星の辺が「辺の延長方向」へ直線ストリーム化(頂点側から順次発射)
//    rel 262 : 外環は渦、内環はリング波、頂点は鈍速放射、札は自機狙いで一斉放射
//    rel 300 : 中央の「0」が赤く大爆散
//    rel 360 : 次の魔方陣(回転角θは引き継ぎ、回転方向を反転)
//
//  ─ 実装メモ ─
//    ・魔方陣は「剛体」として管理: 各弾はローカル極座標(半径,角度)のみを持ち、
//      毎フレーム world = center + rotate(local, θ) で配置する。
//      発射時は現在の回転角からワールド速度へ変換するだけ。
//    ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//      画面外弾の消去はメインルーチンが行う仕様のため、本ファイルでは一切行わない。
//      (消去を自前で行わないため、放射後の弾は画面外へ飛び出して自然消滅を待つ)
//    ・GetRand(x) は 0〜x の x+1 種を返すため、±N が欲しい場合は
//      GetRand(2*N) - N と書くこと。
//    ・弾プール(sEnemyShot 4096)に対し、同時存在ピークは約250程度。
// ============================================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ---------------------------------------------------------------------------
//  定数
// ---------------------------------------------------------------------------

// 弾の色index(img_enemyShotXXX[色] の添字): 0:赤 1:黄 2:緑 3:シアン 4:青
//                                            5:マゼンタ 6:白 7:黒 8:橙
static const int COL_RED = 0;
static const int COL_YEL = 1;
static const int COL_GRN = 2;
static const int COL_CYA = 3;
static const int COL_MAG = 5;
static const int COL_WHI = 6;

// 魔方陣ジオメトリ(ゲーム画面 480x480)
static const double MC_CX = 240.0;          // 魔方陣中心X(画面中央)
static const double MC_CY = 250.0;          // 魔方陣中心Y(敵は画面上端にいる)
static const double R_RING_OUT = 170.0;     // 外環半径
static const double R_STAR = 150.0;     // 五芒星(頂点)半径
static const double R_RING_IN = 125.0;     // 内環半径
static const double R_CARD = 105.0;     // ルーン札半径

static const int N_RING_OUT = 28;          // 外環の弾数
static const int N_RING_IN = 20;          // 内環の弾数
static const int N_STAR_V = 5;           // 五芒星の頂点数
static const int N_STAR_EDGE = 14;          // 1辺あたりの点線弾数
static const int N_CARD = 6;           // ルーン札数

static const double SPIN_A = 0.5 * DX_PI / 180.0;   // 外環+五芒星の角速度(rad/frame)
static const double SPIN_B = -0.7 * DX_PI / 180.0;   // 内環+札の角速度(逆回転)

static const int CYCLE = 360;               // 1サイクルのフレーム数

// 弾の役割 (param_i[0])
enum eRole {
    ROLE_RING_OUT = 0,      // 外環
    ROLE_RING_IN = 1,      // 内環
    ROLE_STAR_V = 2,      // 五芒星の頂点
    ROLE_STAR_E = 3,      // 五芒星の辺
    ROLE_CARD = 4,      // ルーン札
    ROLE_DIGIT = 5,      // 中央の7セグ数字
    ROLE_FREE = 6       // 自由弾(等速直線のみ)
};

// 弾の状態 (param_i[1])
enum eState {
    ST_IN = 0,          // 飛来中(スロットへ減速接近)
    ST_FORM = 1,          // 組み込み済み(剛体回転に追従)
    ST_ACT = 2,          // 放射後(等速直線)
    ST_CHARGE = 3           // 転成済み(赤色化・発射待ち)
};

// 7セグの点灯マスク(セグメント: 0:A上 1:B右上 2:C右下 3:D下 4:E左下 5:F左上 6:G中)
static const int DIGIT_SEG[10][7] = {
    {1,1,1,1,1,1,0}, // 0
    {0,1,1,0,0,0,0}, // 1
    {1,1,0,1,1,0,1}, // 2
    {1,1,1,1,0,0,1}, // 3
    {0,1,1,0,1,1,1}, // 4
    {1,0,1,1,0,1,1}, // 5
    {1,0,1,1,1,1,1}, // 6
    {1,1,1,0,0,0,0}, // 7
    {1,1,1,1,1,1,1}, // 8
    {1,1,1,1,0,1,1}, // 9
};

// ---------------------------------------------------------------------------
//  ヘルパ
// ---------------------------------------------------------------------------

// 弾をリストに追加(サンプルと同一のリンク方式)
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y,
    double muki, double speed, int kind, int role)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->param_i[0] = role;
    p->param_i[1] = ST_ACT;         // 既定は等速直線(自由弾)
    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// 構造弾(魔方陣の部品)を1個生成。
// スロットの外側(半径+50〜90、最大215)に出現し、スロットへ減速接近する。
// (画面+マージン20px の内側に収まるよう出現半径は215でクランプ)
static void SpawnStructBullet(sEnemyShotSet* pSet, int role, int layerB,
    double r, double a, double sub,
    int kind, int kindRed, int fireDelay)
{
    double th = (layerB != 0) ? pSet->param_d[2] : pSet->param_d[0];
    double dir = a + th;                    // スロットのワールド方向
    double spawnR = r + 50.0 + GetRand(40);  // 50〜90 外側(0〜40 の41種)
    if (spawnR > 215.0) spawnR = 215.0;
    double sx = MC_CX + spawnR * cos(dir) + GetRand(9) - 4.0;
    double sy = MC_CY + spawnR * sin(dir) + GetRand(9) - 4.0;

    sEnemyShot* p = AddShot(pSet, sx, sy, 0.0, 0.0, kind, role);
    p->param_i[1] = ST_IN;
    p->param_i[2] = fireDelay;   // 転成(rel 240)後の発射遅延フレーム
    p->param_i[3] = kindRed;     // 転成後の色
    p->param_i[4] = layerB;      // 所属レイヤー(0:A外環+星 / 1:B内環+札)
    p->param_d[0] = r;           // ローカル半径
    p->param_d[1] = a;           // ローカル角度
    p->param_d[4] = sub;         // 補助情報(辺の延長方向など)
}

// 魔方陣本体(外環+五芒星+内環+札=計129発)の生成
static void SpawnStructure(sEnemyShotSet* pSet)
{
    // 外環: 大玉シアン(レイヤーA: 正回転)
    for (int i = 0; i < N_RING_OUT; i++) {
        double a = i * 2.0 * DX_PI / N_RING_OUT;
        SpawnStructBullet(pSet, ROLE_RING_OUT, 0, R_RING_OUT, a, 0.0,
            img_enemyShotLargeBall[COL_CYA],
            img_enemyShotLargeBall[COL_RED], 22);
    }
    // 五芒星の頂点: 菱形弾白(レイヤーA)。頂点1つが真上に来るよう-90°
    for (int k = 0; k < N_STAR_V; k++) {
        double a = -DX_PI / 2 + k * 2.0 * DX_PI / N_STAR_V;
        SpawnStructBullet(pSet, ROLE_STAR_V, 0, R_STAR, a, 0.0,
            img_enemyShotDiamond[COL_WHI],
            img_enemyShotDiamond[COL_RED], 22);
    }
    // 五芒星の辺: 小玉白の点線。頂点kと2つ隣の頂点k+2を結ぶ弦上に等間隔配置
    for (int k = 0; k < N_STAR_V; k++) {
        double a1 = -DX_PI / 2 + k * 2.0 * DX_PI / N_STAR_V;
        double a2 = a1 + 2.0 * 2.0 * DX_PI / N_STAR_V;   // 2つ隣(五芒星の結び方)
        double x1 = R_STAR * cos(a1), y1 = R_STAR * sin(a1);
        double x2 = R_STAR * cos(a2), y2 = R_STAR * sin(a2);
        double chord = atan2(y2 - y1, x2 - x1);          // 辺の方向(ローカル系)
        for (int j = 1; j <= N_STAR_EDGE; j++) {
            double t = (double)j / (N_STAR_EDGE + 1);
            double px = x1 + (x2 - x1) * t;
            double py = y1 + (y2 - y1) * t;
            SpawnStructBullet(pSet, ROLE_STAR_E, 0,
                sqrt(px * px + py * py), atan2(py, px), chord,
                img_enemyShotSmallBall[COL_WHI],
                img_enemyShotSmallBall[COL_RED], 8 + j * 2);
        }
    }
    // 内環: 中玉マゼンタ(レイヤーB: 逆回転)。外環とズラすため半刻オフセット
    for (int i = 0; i < N_RING_IN; i++) {
        double a = (i + 0.5) * 2.0 * DX_PI / N_RING_IN;
        SpawnStructBullet(pSet, ROLE_RING_IN, 1, R_RING_IN, a, 0.0,
            img_enemyShotMediumBall[COL_MAG],
            img_enemyShotMediumBall[COL_RED], 22);
    }
    // ルーン札: カード弾黄(レイヤーB)
    for (int k = 0; k < N_CARD; k++) {
        double a = DX_PI / 6 + k * 2.0 * DX_PI / N_CARD;
        SpawnStructBullet(pSet, ROLE_CARD, 1, R_CARD, a, 0.0,
            img_enemyShotCard[COL_YEL],
            img_enemyShotCard[COL_RED], 22);
    }
}

// 中央の7セグ数字を生成(1セグメント=小玉5個、白)。
// 数字は回転しない。中心の周囲(半径40〜70)に出現してから定位置へ収まる。
static void SpawnDigit(sEnemyShotSet* pSet, int num)
{
    const double W = 12.0;      // セグメント枠 半幅
    const double H = 22.0;      // セグメント枠 半高
    for (int s = 0; s < 7; s++) {
        if (DIGIT_SEG[num][s] == 0) continue;
        double x1, y1, x2, y2;
        switch (s) {
        case 0: x1 = -W; y1 = -H; x2 = W; y2 = -H; break;   // A 上
        case 1: x1 = W; y1 = -H; x2 = W; y2 = 0; break;   // B 右上
        case 2: x1 = W; y1 = 0; x2 = W; y2 = H; break;   // C 右下
        case 3: x1 = -W; y1 = H; x2 = W; y2 = H; break;   // D 下
        case 4: x1 = -W; y1 = 0; x2 = -W; y2 = H; break;   // E 左下
        case 5: x1 = -W; y1 = -H; x2 = -W; y2 = 0; break;   // F 左上
        default: x1 = -W; y1 = 0; x2 = W; y2 = 0; break;    // G 中
        }
        for (int i = 0; i < 5; i++) {
            double t = i / 4.0;
            double dx = x1 + (x2 - x1) * t;   // 中心からのオフセット
            double dy = y1 + (y2 - y1) * t;
            double sa = GetRand(359) * DX_PI / 180.0;
            double sr = 40.0 + GetRand(30);
            sEnemyShot* p = AddShot(pSet,
                MC_CX + sr * cos(sa), MC_CY + sr * sin(sa),
                0.0, 0.0,
                img_enemyShotSmallBall[COL_WHI], ROLE_DIGIT);
            p->param_i[1] = ST_IN;
            p->param_d[0] = dx;
            p->param_d[1] = dy;
        }
    }
}

// 表示中の数字を爆散(色を変えて中心から全方向へ)。
static void BurstDigits(sEnemyShotSet* pSet, double speed, int color)
{
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        if (p->param_i[0] == ROLE_DIGIT && p->param_i[1] != ST_ACT) {
            p->param_i[1] = ST_ACT;
            p->kind = img_enemyShotSmallBall[color];
            p->speed = speed;
            p->muki = atan2(p->y - MC_CY, p->x - MC_CX)
                + (GetRand(41) - 20) / 100.0;
        }
        p = p->next;
    }
}

// 詠唱中の軽いプレッシャー: 2way狙い弾(緑の小玉)
static void AimedVolley(sEnemyShotSet* pSet)
{
    double base = atan2(player.y - enemy.y, player.x - enemy.x);
    for (int i = 0; i < 2; i++) {
        AddShot(pSet, enemy.x, enemy.y + 10.0,
            base + (i - 0.5) * 0.24, 2.2,
            img_enemyShotSmallBall[COL_GRN], ROLE_FREE);
    }
}

// 転成発射: 役割ごとに放射方向を決め、等速直線弾へ遷移させる
static void FireCharged(sEnemyShot* p, sEnemyShotSet* pSet)
{
    double th = (p->param_i[4] != 0) ? pSet->param_d[2] : pSet->param_d[0];
    double ra = p->param_d[1] + th;                      // ワールド系の動径方向
    double tang = (pSet->param_d[1] >= 0.0) ? 1.0 : -1.0;  // 渦の巻き方向(レイヤーA用)

    p->param_i[1] = ST_ACT;
    switch (p->param_i[0]) {
    case ROLE_RING_OUT: {   // 外環: 動径2.2+接線1.2 の渦リング
        double vx = 2.2 * cos(ra) - 1.2 * sin(ra) * tang;
        double vy = 2.2 * sin(ra) + 1.2 * cos(ra) * tang;
        p->speed = sqrt(vx * vx + vy * vy);
        p->muki = atan2(vy, vx);
        break;
    }
    case ROLE_RING_IN:      // 内環: 広がるリング波
        p->speed = 2.6;
        p->muki = ra;
        break;
    case ROLE_STAR_V:       // 頂点: 鈍速の動径弾
        p->speed = 1.8;
        p->muki = ra;
        break;
    case ROLE_STAR_E: {     // 辺: 辺の延長方向(外向き側を選択)の直線ストリーム
        double d = p->param_d[4] + th;
        if (cos(d) * (p->x - MC_CX) + sin(d) * (p->y - MC_CY) < 0.0) d += DX_PI;
        p->speed = 3.5;
        p->muki = d;
        break;
    }
    case ROLE_CARD:         // 札: 自機狙い
        p->speed = 3.2;
        p->muki = atan2(player.y - p->y, player.x - p->x);
        break;
    default:
        break;
    }
}

// ===========================================================================
//  魔方陣パターン本体(pEnemyShotSet->count を 0..359 のサイクルで回す)
// ===========================================================================
static void ShotMagicCircle(sEnemyShotSet* pSet)
{
    int rel = pSet->count % CYCLE;      // サイクル内の位置

    // ---- 新しい魔方陣の詠唱開始(初回は count の値に関わらず必ず実行) ----
    if (rel == 0 || pSet->param_i[5] == 0) {
        pSet->param_i[5]++;             // 周回数+1
        pSet->param_d[1] = (pSet->param_i[5] % 2 == 1) ? SPIN_A : -SPIN_A;
        pSet->param_d[3] = (pSet->param_i[5] % 2 == 1) ? SPIN_B : -SPIN_B;
        StopAndPlaySoundMem(sound_enemyCharge);
        SpawnStructure(pSet);
    }

    // ---- 旧数字の爆散(新数字より先に処理すること) ----
    if (rel == 120 || rel == 180 || rel == 240) {
        BurstDigits(pSet, 2.4, COL_YEL);
    }

    // ---- 7セグカウントダウン 3→2→1→0 ----
    if (rel == 60 || rel == 120 || rel == 180 || rel == 240) {
        static const int chant[4] = { 3, 2, 1, 0 };
        SpawnDigit(pSet, chant[(rel - 60) / 60]);
        StopAndPlaySoundMem(sound_enemyShot_light);
    }

    // ---- 詠唱中の軽い狙い弾 ----
    if (rel == 80 || rel == 140 || rel == 200) {
        AimedVolley(pSet);
    }

    // ---- rel 240: 転成(全構造弾を赤色化し、発射時刻を設定) ----
    if (rel == 240) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        sEnemyShot* p = pSet->pEnemyShotHead->next;
        while (p != pSet->pEnemyShotHead) {
            int role = p->param_i[0];
            if (role <= ROLE_CARD &&
                (p->param_i[1] == ST_IN || p->param_i[1] == ST_FORM)) {
                p->param_i[1] = ST_CHARGE;
                p->kind = p->param_i[3];               // 赤色へ変色
                p->param_i[5] = pSet->count + p->param_i[2]; // 発射フレーム(絶対)
            }
            p = p->next;
        }
    }

    // ---- rel 300: 中央の「0」の大爆散(赤) ----
    if (rel == 300) {
        BurstDigits(pSet, 3.4, COL_RED);
    }

    // ---- 回転角の更新(詠唱開始rel60から。転成直前rel240〜269は3倍に加速) ----
    if (rel >= 60) {
        double acc = (rel >= 240 && rel < 270) ? 3.0 : 1.0;
        pSet->param_d[0] += pSet->param_d[1] * acc;   // θA(外環+五芒星)
        pSet->param_d[2] += pSet->param_d[3] * acc;   // θB(内環+札)
    }
    double thA = pSet->param_d[0];
    double thB = pSet->param_d[2];

    // ---- 全弾の状態更新 ----
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        int state = p->param_i[1];
        if (state == ST_IN) {
            // スロット(数字は固定点、構造弾は回転レイヤー上)へ減速接近
            double tx, ty, ease, cap;
            if (p->param_i[0] == ROLE_DIGIT) {
                tx = MC_CX + p->param_d[0];
                ty = MC_CY + p->param_d[1];
                ease = 0.18;  cap = 20.0;
            }
            else {
                double th = (p->param_i[4] != 0) ? thB : thA;
                double a = p->param_d[1] + th;
                tx = MC_CX + p->param_d[0] * cos(a);
                ty = MC_CY + p->param_d[0] * sin(a);
                ease = 0.12;  cap = 14.0;
            }
            double dx = tx - p->x, dy = ty - p->y;
            double dist = sqrt(dx * dx + dy * dy);
            if (dist < 3.0) {
                p->x = tx;  p->y = ty;
                p->param_i[1] = ST_FORM;
            }
            else {
                double step = ease * dist;
                if (step > cap) step = cap;
                p->muki = atan2(dy, dx);
                p->x += dx / dist * step;
                p->y += dy / dist * step;
            }
        }
        else if (state == ST_FORM) {
            // 魔方陣の剛体として配置(数字は回転しない)
            if (p->param_i[0] == ROLE_DIGIT) {
                p->x = MC_CX + p->param_d[0];
                p->y = MC_CY + p->param_d[1];
            }
            else {
                double th = (p->param_i[4] != 0) ? thB : thA;
                double a = p->param_d[1] + th;
                p->x = MC_CX + p->param_d[0] * cos(a);
                p->y = MC_CY + p->param_d[0] * sin(a);
                p->muki = a + DX_PI / 2;              // 接線方向を向く(描画用)
            }
        }
        else if (state == ST_CHARGE) {
            // 赤熱化済み。回転に追従しつつ発射時刻を待つ
            double th = (p->param_i[4] != 0) ? thB : thA;
            double a = p->param_d[1] + th;
            p->x = MC_CX + p->param_d[0] * cos(a);
            p->y = MC_CY + p->param_d[0] * sin(a);
            if (pSet->count >= p->param_i[5]) FireCharged(p, pSet);
        }
        else {  // ST_ACT: 等速直線(画面外への消去はメインルーチンが行う)
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
        }
        p = p->next;
    }
}

// ===========================================================================
//  敵本体のパターン: 星陣「七刻詠唱」
// ===========================================================================
void EnemyPat_MagicSquare_Zai()
{
    static int muki;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;    // 200から変更しないこと
        muki = 1;

        // 魔方陣用の弾グループを1つだけ生成(以後はShotMagicCircleがサイクル管理)
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMagicCircle;
        pEnemyShotSet->x = MC_CX;        // 基準位置は魔方陣の中心
        pEnemyShotSet->y = MC_CY;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 10000000; // ループし続けるため存在保証を長くする
        pEnemyShotSet->param_i[5] = 0;   // 周回数(0=初回未実行フラグを兼ねる)
        pEnemyShotSet->param_d[0] = 0.0; // θA 外環+五芒星の回転角
        pEnemyShotSet->param_d[2] = 0.0; // θB 内環+札の回転角
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        // ゆったりと左右に揺れて、詠唱(弾の射出)の起点となる
        enemy.x += 0.6 * (double)muki;
        if (count % 150 == 75) muki *= -1;
    }
}