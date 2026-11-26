// enemyPat_waterMolecule.cpp
// 弾幕：水分子「H2O ― 三態変化」
//
// 【概要】
//   水分子(H-O-H, 結合角104.5°)を既存の敵弾の組み合わせで表現する。
//   水蒸気(気体) → 水(液体) → 氷(固体) → 融解 → 分解・飛散 と三態変化し、1サイクル1320フレームで繰り返す。
//
// 【分子1個の構成】(分子ローカル座標: 原点=酸素, +x軸=2つの水素の二等分線方向)
//   酸素 O ............ 大玉・赤
//   酸素の電子殻 ...... 小玉・橙 (半径25の円周。共有結合・孤立電子対の方向は避ける) 16発
//   水素 H x2 ......... 中玉・白 (Oから48px, 二等分線から±52.25°)
//   水素の電子殻 ...... 小玉・白 (半径10.5の円周) 8発 x2
//   共有結合 .......... 小玉・黄 (O-H間) 3発 x2
//   孤立電子対 ........ 中楕円弾・青 (二等分線から±125°) x2
//   → 1分子 43発 x 14分子 = 602発
//   水素結合 .......... 小玉・シアン (分子間。水素 → 隣の分子の酸素) 6発 x 18本 = 108発
//   氷の破片 .......... 菱形弾 (氷フェーズ中に格子から自機狙いで発射)
//
// 【タイムライン】(t = count % WATER_CYCLE)
//   t=   0〜 329 気体: 20フレームごとに分子を1個ずつ射出。壁で反射しながら自転して飛び回る
//   t= 330〜 689 液体: 氷格子の位置へバネで引き寄せられ、揺れながら落ち着く。t=480から水素結合が伸び縮みして繋ぐ
//   t= 660       氷結の予告音
//   t= 690〜1049 固体: 六方格子状に停止し弾が氷色になる。格子から氷の破片が自機狙いで飛ぶ
//   t=1020       融解の予告音
//   t=1050〜1169 融解: 水素結合が切れ、分子が自転しながら加速して散らばる
//   t=1170〜1319 分解: 分子がバラバラの原子(弾)となって四方へ飛散
//
// 【設計メモ】
//   ・大玉の半径は20、中玉7、小玉2.5、中楕円弾10.5x7 として配置を設計している。
//   ・ShotSetは1個だけ作り、サイクルを通して使い回す。aliveは常に大きな値にして誤削除を防ぐ。
//   ・分子に属する弾は param_i[0]=分子番号、param_d[0..1]=分子ローカル座標、param_d[2]=muki補正 を持ち、
//     毎フレーム分子の位置・向きから再計算する。分解後は param_i[0]=-1 の自由弾になる。
//   ・全ての弾のmukiは、その場の状況に合わせて設定している(下記 WaterPlaceShots 参照)。

// ============================================================
//  定数
// ============================================================

// 弾の形状
enum {
    WATER_SHAPE_SMALL,   // 小玉
    WATER_SHAPE_MEDIUM,  // 中玉
    WATER_SHAPE_LARGE,   // 大玉
    WATER_SHAPE_OVAL,    // 中楕円弾
    WATER_SHAPE_DIAMOND, // 菱形弾
};

// 弾の役割 (param_i[1])
enum {
    WATER_PART_O,         // 酸素原子
    WATER_PART_H,         // 水素原子
    WATER_PART_H_SHELL,   // 水素の電子殻
    WATER_PART_O_SHELL,   // 酸素の電子殻
    WATER_PART_COVALENT,  // 共有結合
    WATER_PART_LONE_PAIR, // 孤立電子対
    WATER_PART_HBOND,     // 水素結合
    WATER_PART_SHARD,     // 氷の破片
    WATER_PART_COUNT,
};

// 弾の色: 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
static const int WATER_PART_SHAPE[WATER_PART_COUNT] = {
    WATER_SHAPE_LARGE,   // O
    WATER_SHAPE_MEDIUM,  // H
    WATER_SHAPE_SMALL,   // H電子殻
    WATER_SHAPE_SMALL,   // O電子殻
    WATER_SHAPE_SMALL,   // 共有結合
    WATER_SHAPE_OVAL,    // 孤立電子対
    WATER_SHAPE_SMALL,   // 水素結合
    WATER_SHAPE_DIAMOND, // 氷の破片
};
static const int WATER_PART_COLOR_NORMAL[WATER_PART_COUNT] = { 0, 6, 6, 8, 1, 4, 3, 3 };
static const int WATER_PART_COLOR_ICE[WATER_PART_COUNT] = { 4, 6, 3, 3, 6, 3, 6, 3 };

// param_i[0] の特殊値
static const int WATER_SHOT_FREE = -1; // 分子に属さない自由弾(自分の speed/muki で直進)
static const int WATER_SHOT_HBOND = -2; // 水素結合の弾(2つの分子の位置から再計算)

// 分子
static const int    WATER_MOL_COUNT = 14;
static const double WATER_H_DIST = 48.0;                          // O-H間の距離
static const double WATER_HALF_ANGLE = 52.25 * DX_PI / 180.0;     // H-O-H結合角の半分
static const double WATER_LONE_ANGLE = 125.0 * DX_PI / 180.0;     // 孤立電子対の方向
static const double WATER_H_SHELL_R = 10.5;                       // 水素の電子殻の半径
static const double WATER_O_SHELL_R = 25.0;                       // 酸素の電子殻の半径
static const int    WATER_HBOND_STEPS = 6;                        // 水素結合1本あたりの弾数
static const double WATER_HBOND_START = 15.0;                     // 水素の中心から結合弾の開始位置まで
static const double WATER_HBOND_END = 29.0;                       // 相手の酸素の中心から結合弾の終了位置まで

// 氷格子 (三角格子。行ごとに4,3,4,3個 = 14個)
static const double WATER_LATTICE_DX = 112.0;
static const double WATER_LATTICE_DY = 97.0;

// タイムライン
static const int WATER_CYCLE = 1320;
static const int WATER_SPAWN_INTERVAL = 20;
static const int WATER_LIQUID_START = 330;
static const int WATER_BOND_START = 480;
static const int WATER_ICE_START = 690;
static const int WATER_MELT_START = 1050;
static const int WATER_DISSOCIATE = 1170;
static const int WATER_SHARD_INTERVAL = 24;

// 分子の運動範囲(中心座標)。分子が画面外に出て弾が消されないようにする
static const double WATER_MIN_X = 45.0;
static const double WATER_MAX_X = 435.0;
static const double WATER_MIN_Y = 45.0;
static const double WATER_MAX_Y = 420.0;

// 液体フェーズのバネ
static const double WATER_SPRING_POS = 0.0010;
static const double WATER_DAMP_POS = 0.982;
static const double WATER_SPRING_ANG = 0.0025;
static const double WATER_DAMP_ANG = 0.97;
static const double WATER_MAX_SPEED = 4.5;

// ============================================================
//  分子の状態
// ============================================================
struct sWaterMol {
    bool   alive = false;
    double x = 0.0, y = 0.0;   // 酸素の位置
    double vx = 0.0, vy = 0.0; // 速度
    double th = 0.0, om = 0.0; // 向き(二等分線の向き)と角速度
    double tx = 0.0, ty = 0.0; // 氷格子での位置
    double phase = 0.0;        // 揺らぎの位相
};

struct sWaterBond {
    int donor;    // 水素を出す分子
    int hIdx;     // 0:+結合角側の水素, 1:-結合角側の水素
    int acceptor; // 酸素で受ける分子
};

static sWaterMol  g_waterMol[WATER_MOL_COUNT];
static sWaterBond g_waterBond[32];
static int        g_waterBondCount = 0;
static double     g_waterSpawnX = 240.0, g_waterSpawnY = 50.0; // 分子の射出位置(敵の位置)

// ============================================================
//  補助関数
// ============================================================
static double WaterNormalizeAngle(double a)
{
    a = fmod(a + DX_PI, 2.0 * DX_PI);
    if (a < 0.0) a += 2.0 * DX_PI;
    return a - DX_PI;
}

// lo 以上 hi 以下の実数をランダムに返す (GetRand(1000)は0〜1000の1001通り)
static double WaterRandRange(double lo, double hi)
{
    return lo + (hi - lo) * (double)GetRand(1000) / 1000.0;
}

static double WaterRandSign()
{
    return GetRand(1) ? 1.0 : -1.0;
}

static int WaterShotImage(int shape, int color)
{
    switch (shape) {
    case WATER_SHAPE_SMALL:   return img_enemyShotSmallBall[color];
    case WATER_SHAPE_MEDIUM:  return img_enemyShotMediumBall[color];
    case WATER_SHAPE_LARGE:   return img_enemyShotLargeBall[color];
    case WATER_SHAPE_OVAL:    return img_enemyShotMediumOval[color];
    case WATER_SHAPE_DIAMOND: return img_enemyShotDiamond[color];
    }
    return img_enemyShotSmallBall[color];
}

// 弾を1発作ってShotSetのリスト末尾に繋ぐ
static sEnemyShot* WaterAddShot(sEnemyShotSet* pSet, int part)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->kind = WaterShotImage(WATER_PART_SHAPE[part], WATER_PART_COLOR_NORMAL[part]);
    pShot->param_i[0] = WATER_SHOT_FREE;
    pShot->param_i[1] = part;
    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// 分子に属する弾を1発作る (lx,ly: 分子ローカル座標, mukiOffset: 分子の向きに足すmuki)
static void WaterAddPart(sEnemyShotSet* pSet, int id, int part, double lx, double ly, double mukiOffset)
{
    sEnemyShot* pShot = WaterAddShot(pSet, part);
    pShot->param_i[0] = id;
    pShot->param_d[0] = lx;
    pShot->param_d[1] = ly;
    pShot->param_d[2] = mukiOffset;
}

// 分子1個ぶんの弾(43発)を作る
static void WaterAddMoleculeShots(sEnemyShotSet* pSet, int id)
{
    // 酸素原子
    WaterAddPart(pSet, id, WATER_PART_O, 0.0, 0.0, 0.0);

    for (int h = 0; h < 2; h++) {
        const double a = (h == 0) ? WATER_HALF_ANGLE : -WATER_HALF_ANGLE;
        const double hx = WATER_H_DIST * cos(a);
        const double hy = WATER_H_DIST * sin(a);

        // 水素原子 (mukiはOからHへ向かう向き)
        WaterAddPart(pSet, id, WATER_PART_H, hx, hy, a);

        // 水素の電子殻 (mukiは水素から外向き)
        for (int j = 0; j < 8; j++) {
            const double phi = 2.0 * DX_PI * j / 8.0;
            WaterAddPart(pSet, id, WATER_PART_H_SHELL,
                hx + WATER_H_SHELL_R * cos(phi), hy + WATER_H_SHELL_R * sin(phi), phi);
        }

        // 共有結合 (mukiは結合軸の向き)
        for (int j = 0; j < 3; j++) {
            const double d = 24.0 + 4.5 * j;
            WaterAddPart(pSet, id, WATER_PART_COVALENT, d * cos(a), d * sin(a), a);
        }
    }

    // 孤立電子対 (mukiは酸素から外向き。楕円の長軸が放射方向を向く)
    for (int s = -1; s <= 1; s += 2) {
        const double a = s * WATER_LONE_ANGLE;
        WaterAddPart(pSet, id, WATER_PART_LONE_PAIR, 34.0 * cos(a), 34.0 * sin(a), a);
    }

    // 酸素の電子殻 (共有結合・孤立電子対の方向を避けて円周上に並べる。mukiは酸素から外向き)
    const double keep[4] = { WATER_HALF_ANGLE, -WATER_HALF_ANGLE, WATER_LONE_ANGLE, -WATER_LONE_ANGLE };
    for (int j = 0; j < 24; j++) {
        const double ang = 2.0 * DX_PI * j / 24.0;
        bool skip = false;
        for (int k = 0; k < 4; k++) {
            if (fabs(WaterNormalizeAngle(ang - keep[k])) < 15.0 * DX_PI / 180.0) skip = true;
        }
        if (skip) continue;
        WaterAddPart(pSet, id, WATER_PART_O_SHELL, WATER_O_SHELL_R * cos(ang), WATER_O_SHELL_R * sin(ang), ang);
    }
}

// 全ての弾の色を氷色/通常色に切り替える
static void WaterRecolor(sEnemyShotSet* pSet, bool ice)
{
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int part = pShot->param_i[1];
        const int color = ice ? WATER_PART_COLOR_ICE[part] : WATER_PART_COLOR_NORMAL[part];
        pShot->kind = WaterShotImage(WATER_PART_SHAPE[part], color);
        pShot = pShot->next;
    }
}

// ============================================================
//  サイクルの初期化・イベント
// ============================================================

// 氷格子の位置を分子にランダムに割り当て、水素結合の組を決める
static void WaterInitCycle()
{
    double cellX[WATER_MOL_COUNT], cellY[WATER_MOL_COUNT];
    int n = 0;
    for (int row = 0; row < 4; row++) {
        const int    cols = (row % 2 == 0) ? 4 : 3;
        const double x0 = (row % 2 == 0) ? 72.0 : 128.0;
        for (int col = 0; col < cols; col++) {
            cellX[n] = x0 + WATER_LATTICE_DX * col;
            cellY[n] = 85.0 + WATER_LATTICE_DY * row;
            n++; // 4+3+4+3 = 14 = WATER_MOL_COUNT
        }
    }

    // Fisher-Yatesでシャッフル (GetRand(i)は0〜iの整数)
    for (int i = n - 1; i > 0; i--) {
        const int j = GetRand(i);
        const double tmpX = cellX[i], tmpY = cellY[i];
        cellX[i] = cellX[j]; cellY[i] = cellY[j];
        cellX[j] = tmpX;     cellY[j] = tmpY;
    }

    for (int i = 0; i < WATER_MOL_COUNT; i++) {
        g_waterMol[i] = sWaterMol();
        g_waterMol[i].tx = cellX[i];
        g_waterMol[i].ty = cellY[i];
        g_waterMol[i].phase = WaterRandRange(0.0, 2.0 * DX_PI);
    }

    // 氷では全分子が下向き(th=90°)なので、H(0)は左下、H(1)は右下の隣の分子の酸素と水素結合する
    g_waterBondCount = 0;
    for (int i = 0; i < WATER_MOL_COUNT; i++) {
        for (int h = 0; h < 2; h++) {
            const double wantX = g_waterMol[i].tx + ((h == 0) ? -0.5 : 0.5) * WATER_LATTICE_DX;
            const double wantY = g_waterMol[i].ty + WATER_LATTICE_DY;
            for (int j = 0; j < WATER_MOL_COUNT; j++) {
                if (fabs(g_waterMol[j].tx - wantX) < 1.0 && fabs(g_waterMol[j].ty - wantY) < 1.0) {
                    g_waterBond[g_waterBondCount].donor = i;
                    g_waterBond[g_waterBondCount].hIdx = h;
                    g_waterBond[g_waterBondCount].acceptor = j;
                    g_waterBondCount++;
                }
            }
        }
    }
}

// 気体の分子を敵の位置から射出
static void WaterSpawnMolecule(sEnemyShotSet* pSet, int id)
{
    sWaterMol& m = g_waterMol[id];
    m.alive = true;
    m.x = g_waterSpawnX;
    m.y = g_waterSpawnY;
    const double ang = WaterRandRange(0.12, 0.88) * DX_PI; // 下向きの半円
    const double sp = WaterRandRange(2.4, 3.4);
    m.vx = cos(ang) * sp;
    m.vy = sin(ang) * sp;
    m.th = WaterRandRange(0.0, 2.0 * DX_PI);
    m.om = WaterRandSign() * WaterRandRange(0.03, 0.07);
    WaterAddMoleculeShots(pSet, id);
}

// 水素結合の弾を作る
static void WaterCreateHBonds(sEnemyShotSet* pSet)
{
    for (int b = 0; b < g_waterBondCount; b++) {
        for (int k = 0; k < WATER_HBOND_STEPS; k++) {
            sEnemyShot* pShot = WaterAddShot(pSet, WATER_PART_HBOND);
            pShot->param_i[0] = WATER_SHOT_HBOND;
            pShot->param_i[4] = b;
            pShot->param_i[5] = k;
        }
    }
}

// 氷結: 全分子を格子点にぴったり固定する
static void WaterFreeze()
{
    for (int i = 0; i < WATER_MOL_COUNT; i++) {
        sWaterMol& m = g_waterMol[i];
        m.x = m.tx; m.y = m.ty;
        m.vx = m.vy = 0.0;
        m.th = DX_PI / 2.0;
        m.om = 0.0;
    }
}

// 融解: 分子が格子の中心から外へ散らばり始める。水素結合の弾は切れて自由弾になる
static void WaterMelt(sEnemyShotSet* pSet)
{
    for (int i = 0; i < WATER_MOL_COUNT; i++) {
        sWaterMol& m = g_waterMol[i];
        const double ang = atan2(m.ty - 230.0, m.tx - 240.0) + WaterRandRange(-0.4, 0.4);
        m.vx = cos(ang) * 1.0;
        m.vy = sin(ang) * 1.0;
        m.om = WaterRandSign() * WaterRandRange(0.04, 0.08);
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == WATER_SHOT_HBOND) {
            pShot->param_i[0] = WATER_SHOT_FREE;
            pShot->speed = WaterRandRange(0.5, 1.6);
            pShot->muki = WaterRandRange(0.0, 2.0 * DX_PI);
        }
        pShot = pShot->next;
    }
}

// 分解: 分子に属する全ての弾が原子(自由弾)となって四方へ飛び散る
static void WaterDissociate(sEnemyShotSet* pSet)
{
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int id = pShot->param_i[0];
        if (id >= 0) {
            const sWaterMol& m = g_waterMol[id];
            const double dx = pShot->x - m.x;
            const double dy = pShot->y - m.y;
            // 酸素から外向きに飛ぶ。酸素自身は中心にいるのでランダムな向き
            const double ang = (dx * dx + dy * dy < 1.0) ? WaterRandRange(0.0, 2.0 * DX_PI) : atan2(dy, dx);
            const double sp = WaterRandRange(1.4, 3.0);
            const double vx = m.vx + cos(ang) * sp;
            const double vy = m.vy + sin(ang) * sp;
            pShot->speed = sqrt(vx * vx + vy * vy)/3;
            pShot->muki = atan2(vy, vx);
            pShot->param_i[0] = WATER_SHOT_FREE;
        }
        pShot = pShot->next;
    }
}

// 氷の破片: 格子の分子3個から自機狙いの菱形弾を5-way(中央ほど速い矢じり型)で撃つ
static void WaterFireShards(sEnemyShotSet* pSet)
{
    StopAndPlaySoundMem(sound_enemyShot_light);
    for (int n = 0; n < 3; n++) {
        const sWaterMol& m = g_waterMol[GetRand(WATER_MOL_COUNT - 1)];
        const double aim = atan2(player.y - m.y, player.x - m.x);
        for (int j = -2; j <= 2; j++) {
            sEnemyShot* pShot = WaterAddShot(pSet, WATER_PART_SHARD);
            pShot->x = m.x;
            pShot->y = m.y;
            pShot->muki = aim + 0.13 * j;
            pShot->speed = 2.2 + 0.3 * (2 - (j < 0 ? -j : j));
        }
    }
}

// ============================================================
//  分子の運動
// ============================================================

// 壁で反射させる
static void WaterBounce(sWaterMol& m)
{
    if (m.x < WATER_MIN_X) { m.x = WATER_MIN_X; m.vx = fabs(m.vx); }
    if (m.x > WATER_MAX_X) { m.x = WATER_MAX_X; m.vx = -fabs(m.vx); }
    if (m.y < WATER_MIN_Y) { m.y = WATER_MIN_Y; m.vy = fabs(m.vy); }
    if (m.y > WATER_MAX_Y) { m.y = WATER_MAX_Y; m.vy = -fabs(m.vy); }
}

// 気体・融解: 等速直線運動 + 自転 + 壁で反射
static void WaterGasMotion(sWaterMol& m)
{
    m.x += m.vx;
    m.y += m.vy;
    m.th += m.om;
    WaterBounce(m);
}

// 液体: 氷格子の位置へバネで引き寄せられ、揺れながら落ち着く
static void WaterLiquidMotion(sWaterMol& m, int t)
{
    // 揺らぎの強さ(液体フェーズの開始で1、氷結直前で0)
    double env = (double)(WATER_ICE_START - t) / (double)(WATER_ICE_START - WATER_LIQUID_START);
    if (env < 0.0) env = 0.0;
    if (env > 1.0) env = 1.0;

    const double targetX = m.tx + 12.0 * env * cos(t * 0.045 + m.phase);
    const double targetY = m.ty + 12.0 * env * sin(t * 0.037 + m.phase * 1.7);
    m.vx = (m.vx + (targetX - m.x) * WATER_SPRING_POS) * WATER_DAMP_POS;
    m.vy = (m.vy + (targetY - m.y) * WATER_SPRING_POS) * WATER_DAMP_POS;
    const double sp = sqrt(m.vx * m.vx + m.vy * m.vy);
    if (sp > WATER_MAX_SPEED) {
        m.vx *= WATER_MAX_SPEED / sp;
        m.vy *= WATER_MAX_SPEED / sp;
    }
    m.x += m.vx;
    m.y += m.vy;

    // 向きも氷の向き(下向き)へバネで寄せつつ、ゆらゆら揺らす
    const double thTarget = DX_PI / 2.0 + 0.35 * env * sin(t * 0.05 + m.phase);
    m.om = (m.om + WaterNormalizeAngle(thTarget - m.th) * WATER_SPRING_ANG) * WATER_DAMP_ANG;
    m.th += m.om;

    WaterBounce(m);
}

// 融解: 気体の運動をしながら徐々に加速する
static void WaterMeltMotion(sWaterMol& m)
{
    m.vx *= 1.012;
    m.vy *= 1.012;
    const double sp = sqrt(m.vx * m.vx + m.vy * m.vy);
    if (sp > WATER_MAX_SPEED) {
        m.vx *= WATER_MAX_SPEED / sp;
        m.vy *= WATER_MAX_SPEED / sp;
    }
    WaterGasMotion(m);
}

// ============================================================
//  弾の配置 (毎フレーム、分子の状態から全弾の位置とmukiを決める)
// ============================================================
static void WaterPlaceHBond(sEnemyShot* pShot)
{
    const sWaterBond& b = g_waterBond[pShot->param_i[4]];
    const sWaterMol& donor = g_waterMol[b.donor];
    const sWaterMol& acceptor = g_waterMol[b.acceptor];

    // 水素の位置
    const double hAng = donor.th + ((b.hIdx == 0) ? WATER_HALF_ANGLE : -WATER_HALF_ANGLE);
    const double hx = donor.x + WATER_H_DIST * cos(hAng);
    const double hy = donor.y + WATER_H_DIST * sin(hAng);

    // 水素から相手の酸素へ向かう単位ベクトル
    const double dx = acceptor.x - hx;
    const double dy = acceptor.y - hy;
    const double len = sqrt(dx * dx + dy * dy);
    const double ux = (len < 1.0e-6) ? cos(hAng) : dx / len;
    const double uy = (len < 1.0e-6) ? sin(hAng) : dy / len;

    // 水素の電子殻の外側から、相手の酸素の手前まで等間隔に並べる (分子が揺れると結合が伸び縮みする)
    const double sx = hx + ux * WATER_HBOND_START;
    const double sy = hy + uy * WATER_HBOND_START;
    const double ex = acceptor.x - ux * WATER_HBOND_END;
    const double ey = acceptor.y - uy * WATER_HBOND_END;
    const double r = (pShot->param_i[5] + 0.5) / (double)WATER_HBOND_STEPS;

    pShot->x = sx + (ex - sx) * r;
    pShot->y = sy + (ey - sy) * r;
    pShot->muki = atan2(uy, ux); // 結合の向き(水素→酸素)
    pShot->speed = 0.0;
}

static void WaterPlaceShots(sEnemyShotSet* pSet)
{
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int id = pShot->param_i[0];
        if (id >= 0) {
            // 分子に属する弾: 分子ローカル座標を回転して配置。mukiは分子の向き+各弾の補正(外向き・結合軸向きなど)
            const sWaterMol& m = g_waterMol[id];
            const double c = cos(m.th);
            const double s = sin(m.th);
            const double lx = pShot->param_d[0];
            const double ly = pShot->param_d[1];
            pShot->x = m.x + lx * c - ly * s;
            pShot->y = m.y + lx * s + ly * c;
            pShot->muki = m.th + pShot->param_d[2];
            pShot->speed = sqrt(m.vx * m.vx + m.vy * m.vy);
        }
        else if (id == WATER_SHOT_HBOND) {
            WaterPlaceHBond(pShot);
        }
        else {
            // 自由弾: 自分のmuki方向へ直進 (mukiは進行方向のまま)
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ============================================================
//  弾幕本体
// ============================================================
static void WaterMoleculePattern(sEnemyShotSet* pEnemyShotSet)
{
    const int t = pEnemyShotSet->count % WATER_CYCLE;

    // サイクルを何周してもShotSetが消えないようにする
    pEnemyShotSet->alive = pEnemyShotSet->count + 99999;

    if (t == 0) {
        WaterInitCycle();
    }

    // 気体: 分子を1個ずつ射出
    if (t % WATER_SPAWN_INTERVAL == 0 && t / WATER_SPAWN_INTERVAL < WATER_MOL_COUNT) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        WaterSpawnMolecule(pEnemyShotSet, t / WATER_SPAWN_INTERVAL);
    }

    // 液体: 水素結合が繋がる
    if (t == WATER_BOND_START) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        WaterCreateHBonds(pEnemyShotSet);
    }

    // 氷結・融解の予告音
    if (t == WATER_ICE_START - 30 || t == WATER_MELT_START - 30) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // 固体: 氷結
    if (t == WATER_ICE_START) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        WaterFreeze();
        WaterRecolor(pEnemyShotSet, true);
    }

    // 固体: 格子から氷の破片
    if (t >= WATER_ICE_START + 30 && t < WATER_MELT_START - 30
        && (t - WATER_ICE_START) % WATER_SHARD_INTERVAL == 0) {
        WaterFireShards(pEnemyShotSet);
    }

    // 融解
    if (t == WATER_MELT_START) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);
        WaterMelt(pEnemyShotSet);
        WaterRecolor(pEnemyShotSet, false);
    }

    // 分解・飛散
    if (t == WATER_DISSOCIATE) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        WaterDissociate(pEnemyShotSet);
    }

    // 分子の運動
    if (t < WATER_DISSOCIATE) {
        for (int i = 0; i < WATER_MOL_COUNT; i++) {
            sWaterMol& m = g_waterMol[i];
            if (!m.alive) continue;
            if (t < WATER_LIQUID_START)        WaterGasMotion(m);
            else if (t < WATER_ICE_START)      WaterLiquidMotion(m, t);
            else if (t < WATER_MELT_START) { /* 氷: 静止 */ }
            else                               WaterMeltMotion(m);
        }
    }

    // 全弾の位置とmukiを更新
    WaterPlaceShots(pEnemyShotSet);
}

// 敵本体のパターン
void EnemyPat_WaterMolecule_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと

        // 弾幕を管理するShotSetは1個だけ作り、全サイクルで使い回す
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = WaterMoleculePattern;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        // 敵は上部中央付近でゆっくり左右に揺れる
        enemy.x = 240.0 + 36.0 * sin(count * 0.012);
    }

    // 分子の射出位置は敵のすぐ下
    g_waterSpawnX = enemy.x;
    g_waterSpawnY = enemy.y + 10.0;
}