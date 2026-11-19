// ============================================================
//  ブーバキキ弾幕
//
//  ボス1 (enemy.x,  enemy.y)  : ブーバ … 丸くやわらかい弾幕
//  ボス2 (enemy.x2, enemy.y2) : キキ   … 尖ってギザギザの弾幕
//
//  共通の骨組み:
//    「輪郭弾」を一定間隔で発射する。輪郭は中心からの相似形で広がる。
//      ブーバ: 輪郭 r(θ) = 1 + 0.3*sin(3θ+φ)  （角のない3つ山のアメーバ）
//      キキ  : 外頂点7個・内頂点7個の鋭い星型ギザギザ多角形
//    同じ構造で「輪郭の形」だけを変え、ブーバ/キキの印象差を見せる。
//
//  敵HPによる段階 (HPは2体で共用):
//    stage 0 (HP 100%〜67%) : 輪郭弾のみ
//    stage 1 (HP  67%〜33%) : ブーバ=大玉が1回しぼんで小玉をはじく / キキ=弾が1回カクッと折れ曲がる
//    stage 2 (HP  33%〜 0%) : ブーバ=2回はじく / キキ=2回折れ曲がり(ジグザグ)+内側にもう1つ星
//
//  使用素材:
//    ブーバ: 大玉・中玉・小玉 (橙・黄・赤・白の暖色系)
//    キキ  : 菱形弾・短レーザー・鱗弾 (シアン・白・青の寒色系)
// ============================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

static const double kPi = DX_PI;
static const double kTwoPi = DX_PI * 2.0;

// ---------------- ブーバのパラメータ ----------------
static const double kBoubaR0 = 40.0;   // 発射時の輪郭の基準半径(px)
static const double kBoubaGrowth = 0.04;   // 1フレームあたりの拡大率 (初速 = kBoubaR0 * kBoubaGrowth * 形状係数)
static const int    kBoubaPopAge[2] = { 70, 140 }; // 大玉がしぼんで小玉をはじくフレーム(弾自身のcount)

// ブーバを構成する層。同心の輪郭を重ねてふわっとした塊にする。
struct sBoubaLayer {
    int    type;     // 0:大玉 1:中玉 2:小玉
    int    num;      // 1周あたりの弾数
    double scale;    // 輪郭に対する倍率
    double offset;   // 角度の開始位置のずらし(1ステップに対する割合)
    int    colorA;   // 偶数番目の色
    int    colorB;   // 奇数番目の色
};
// 色: 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
static const sBoubaLayer kBoubaLayers[] = {
    { 0, 24, 1.00, 0.00, 8, 8 },   // 芯: 大玉(橙)
    { 1, 48, 0.84, 0.00, 1, 1 },   // 内側: 中玉(黄)
    { 1, 48, 1.16, 0.25, 0, 0 },   // 外側: 中玉(赤)
    { 2, 72, 1.34, 0.50, 1, 8 },   // 外のふわふわ: 小玉(黄/橙)
    { 2, 72, 0.68, 0.00, 8, 1 },   // 内のふわふわ: 小玉(橙/黄)
};
static const int kBoubaLayerNum = (int)(sizeof(kBoubaLayers) / sizeof(kBoubaLayers[0]));

// ---------------- キキのパラメータ ----------------
static const double kKikiR0 = 40.0;  // 発射時の星の外半径(px)
static const double kKikiGrowth = 0.06;  // 1フレームあたりの拡大率
static const double kKikiInner = 0.42;  // 内頂点の半径(外頂点を1.0とした比)。小さいほど尖る
static const int    kKikiBendAge[2] = { 34, 70 };       // 折れ曲がるフレーム(弾自身のcount)
static const int    kKikiStall = 8;                 // 折れ曲がる直前の「溜め」フレーム数
static const double kKikiBendAngle = kPi / 3.0;         // 折れ曲がる角度(60度)
static const double kKikiSpeedMul[3] = { 1.0, 1.5, 1.8 }; // 折れ曲がった回数ごとの速度倍率

// ============================================================
//  共通ユーティリティ
// ============================================================

// 効果音を頭から鳴らす
static void PlaySe(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 弾を1つ生成してShotSetのリスト末尾に連結する
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kindImg)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kindImg;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// ShotSetを生成してメインのリストに連結する
static sEnemyShotSet* CreateShotSet(double x, double y, double muki, int kind, sEnemyShotSet::PatternFunc func)
{
    sEnemyShotSet* p = new sEnemyShotSet;
    p->count = 0;
    p->patternFunc = func;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->kind = kind;

    p->pEnemyShotHead = new sEnemyShot;
    p->pEnemyShotHead->prev = p->pEnemyShotHead;
    p->pEnemyShotHead->next = p->pEnemyShotHead;

    p->prev = enemyShotSetHead.prev;
    p->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = p;
    enemyShotSetHead.prev = p;
    return p;
}

// 三角波: 0から始まり -1〜1 を往復する。折り返しが鋭い(キキの動き用)
static double TriWave(int frame, int period)
{
    const double ph = (double)(frame % period) / period;
    if (ph < 0.25) return 4.0 * ph;
    if (ph < 0.75) return 2.0 - 4.0 * ph;
    return 4.0 * ph - 4.0;
}

// ============================================================
//  ブーバの弾幕
//    pSet->kind     : stage (0〜2)
//    pSet->param_i[0] : 波の通し番号 (偶数波=谷が自機側 / 奇数波=山が自機側)
//    pSet->muki     : 発射時の自機狙い方向
//
//  弾のパラメータ:
//    param_d[0] : 放射方向θ(=muki)   param_d[1] : 基準速度   param_d[2] : 呼吸の位相ψ
//    param_i[0] : 種類(0:大玉 1:中玉 2:小玉 3:はじけた小玉)
//    param_i[1] : 色   param_i[2] : はじけた回数
// ============================================================
static int BoubaImg(int type, int color)
{
    switch (type) {
    case 0:  return img_enemyShotLargeBall[color];
    case 1:  return img_enemyShotMediumBall[color];
    default: return img_enemyShotSmallBall[color];
    }
}

static void ShotBouba(sEnemyShotSet* pSet)
{
    const int stage = pSet->kind;

    if (pSet->count == 0) {
        PlaySe(sound_enemyShot_medium);

        const double aim = pSet->muki;
        // 3つ山の位相。偶数波は谷(r小)が自機側、奇数波は山(r大)が自機側を向く
        const double phi = (pSet->param_i[0] % 2 == 0) ? (-kPi / 2.0 - 3.0 * aim)
            : (kPi / 2.0 - 3.0 * aim);

        for (int l = 0; l < kBoubaLayerNum; l++) {
            const sBoubaLayer& layer = kBoubaLayers[l];
            for (int i = 0; i < layer.num; i++) {
                const double theta = kTwoPi * (i + layer.offset) / layer.num;
                // ブーバの輪郭: 角のない滑らかな3つ山
                const double r = (1.0 + 0.30 * sin(3.0 * theta + phi)) * layer.scale;
                // 速度を輪郭の半径に比例させると、輪郭の形を保ったまま相似形に膨らむ
                const double base = kBoubaGrowth * kBoubaR0 * r;
                const int color = (i % 2 == 0) ? layer.colorA : layer.colorB;

                sEnemyShot* p = AddShot(pSet,
                    pSet->x + kBoubaR0 * r * cos(theta),
                    pSet->y + kBoubaR0 * r * sin(theta),
                    theta,   // muki: 輪郭の法線方向(外向き)
                    base,
                    BoubaImg(layer.type, color));
                p->param_d[0] = theta;
                p->param_d[1] = base;
                p->param_d[2] = 3.0 * theta + phi;
                p->param_i[0] = layer.type;
                p->param_i[1] = color;
                p->param_i[2] = 0;
            }
        }
    }

    bool popped = false;
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int age = pShot->count;
        const int role = pShot->param_i[0];
        const double dir = pShot->param_d[0];
        const double base = pShot->param_d[1];
        const double psi = pShot->param_d[2];

        double sp, lat; // 放射方向の速さ / 横方向の速さ
        if (role == 3) {
            // はじけた小玉は等速直線
            sp = base;
            lat = 0.0;
        }
        else {
            // 呼吸: 山の位相ψに沿って速さが脈打ち、輪郭がぷよぷよ波打つ
            sp = base * (1.0 + 0.45 * sin(0.10 * age + psi)/2);
            // 横方向のゆらぎ(ゆらゆら)
            lat = 0.40 * sin(0.08 * age + psi + 1.0)/2;
        }
        pShot->speed = sp;
        pShot->x += sp * cos(dir) - lat * sin(dir);
        pShot->y += sp * sin(dir) + lat * cos(dir);

        // stage1以降: 大玉がしぼんで小玉をはじく
        if (role == 0 && stage >= 1) {
            const int popMax = (stage >= 2) ? 2 : 1;
            const int pops = pShot->param_i[2];
            if (pops < popMax && age == kBoubaPopAge[pops]) {
                const int n = (stage >= 2) ? 6-4 : 8-4;
                // GetRand(x) は 0〜x の x+1 通り。リプレイ再現性あり
                const double ang0 = dir + kTwoPi * GetRand(99) / 100.0 / n;
                for (int k = 0; k < n; k++) {
                    const double a = ang0 + kTwoPi * k / n;
                    const double v = 0.90 + GetRand(40) / 100.0;
                    const int shardColor = (pops == 0) ? 6 : 1; // 1回目:白 2回目:黄
                    sEnemyShot* q = AddShot(pSet, pShot->x, pShot->y, a, v, img_enemyShotSmallBall[shardColor]);
                    q->param_d[0] = a;
                    q->param_d[1] = v;
                    q->param_d[2] = 0.0;
                    q->param_i[0] = 3;
                    q->param_i[1] = shardColor;
                }
                pShot->param_i[2] = pops + 1;
                // しぼむ: 大玉→中玉→小玉
                const int col = pShot->param_i[1];
                pShot->kind = (pops == 0) ? img_enemyShotMediumBall[col] : img_enemyShotSmallBall[col];
                popped = true;
            }
        }

        pShot = pShot->next;
    }

    if (popped) PlaySe(sound_enemyShot_light);
}

// ============================================================
//  キキの弾幕
//    pSet->kind     : stage (0〜2)
//    pSet->param_i[0] : 波の通し番号 (偶数波=尖りが自機側 / 奇数波=谷が自機側)
//    pSet->muki     : 発射時の自機狙い方向
//
//  弾のパラメータ:
//    param_d[0] : 進行方向   param_d[1] : 基準速度
//    param_i[0] : 種類(0:菱形弾 1:短レーザー 2:鱗弾)
//    param_i[1] : 折れ曲がる向き(+1/-1)  param_i[2] : 折れ曲がった回数
//    param_i[3] : 折れ曲がる最大回数
// ============================================================

// 星型ギザギザ多角形1つ分の弾を生成する
//   外頂点(尖り)7個・内頂点(谷)7個の計14頂点。各辺に菱形弾を並べる。
static void SpawnKikiStar(sEnemyShotSet* pSet, double a0, double growth,
    int colorA, int colorB, int perEdge,
    bool withSpikes, int scaleNum, int nBend, bool zigzagPerBullet)
{
    double vx[14], vy[14];
    for (int v = 0; v < 14; v++) {
        const double ang = a0 + kPi * v / 7.0;
        const double r = (v % 2 == 0) ? 1.0 : kKikiInner;
        vx[v] = r * cos(ang);
        vy[v] = r * sin(ang);
    }

    // 辺: 菱形弾を並べる。muki は辺の向きに揃えて刃のような線に見せる
    for (int e = 0; e < 14; e++) {
        const int nxt = (e + 1) % 14;
        const double ex = vx[nxt] - vx[e];
        const double ey = vy[nxt] - vy[e];
        const double edgeDir = atan2(ey, ex);
        const int color = (e % 2 == 0) ? colorA : colorB;

        for (int k = 0; k < perEdge; k++) {
            const double t = (double)k / perEdge;
            const double px = vx[e] + ex * t;
            const double py = vy[e] + ey * t;
            const double rr = sqrt(px * px + py * py);
            const double radialDir = atan2(py, px);
            const double base = growth * kKikiR0 * rr; // 輪郭の相似形を保つ

            sEnemyShot* p = AddShot(pSet,
                pSet->x + kKikiR0 * px,
                pSet->y + kKikiR0 * py,
                edgeDir, base, img_enemyShotDiamond[color]);
            p->param_d[0] = radialDir;
            p->param_d[1] = base;
            p->param_i[0] = 0;
            const bool plus = zigzagPerBullet ? (((e + k) % 2) != 0) : ((e % 2) != 0);
            p->param_i[1] = plus ? 1 : -1;
            p->param_i[2] = 0;
            p->param_i[3] = nBend;
        }
    }

    if (!withSpikes) return;

    // 外頂点(尖り)ごとに、短レーザーと鱗弾を放射方向へ並べて棘を強調する
    for (int v = 0; v < 14; v += 2) {
        const double tipDir = atan2(vy[v], vx[v]);

        const double laserBase = growth * kKikiR0;
        sEnemyShot* pl = AddShot(pSet,
            pSet->x + kKikiR0 * vx[v],
            pSet->y + kKikiR0 * vy[v],
            tipDir, laserBase, img_enemyShotLaser[6]);
        pl->param_d[0] = tipDir;
        pl->param_d[1] = laserBase;
        pl->param_i[0] = 1;

        for (int j = 0; j < scaleNum; j++) {
            const double sc = 1.08 + 0.12 * j;
            const double scaleBase = growth * kKikiR0 * sc;
            sEnemyShot* ps = AddShot(pSet,
                pSet->x + kKikiR0 * vx[v] * sc,
                pSet->y + kKikiR0 * vy[v] * sc,
                tipDir, scaleBase, img_enemyShotScale[3]);
            ps->param_d[0] = tipDir;
            ps->param_d[1] = scaleBase;
            ps->param_i[0] = 2;
        }
    }
}

static void ShotKiki(sEnemyShotSet* pSet)
{
    const int stage = pSet->kind;

    if (pSet->count == 0) {
        PlaySe((stage >= 2) ? sound_enemyShot_extreme : sound_enemyShot_heavy);

        const double aim = pSet->muki;
        // 偶数波は尖りが自機を向き、奇数波は谷が自機を向く
        const double a0 = aim + ((pSet->param_i[0] % 2 != 0) ? kPi / 7.0 : 0.0);
        const int nBend = (stage >= 2) ? 2 : ((stage >= 1) ? 1 : 0);
        const int perEdge = (stage >= 1) ? 14 : 10;
        const int scaleNum = (stage >= 1) ? 5 : 3;

        // 外側の星: シアン/白の菱形弾 + 白い短レーザー + シアンの鱗弾
        SpawnKikiStar(pSet, a0, kKikiGrowth, 3, 6, perEdge, true, scaleNum, nBend, stage >= 2);
        // stage2: 半歩ずらした青い星を内側に重ね、谷を埋めて鋭い交差を作る
        if (stage >= 2) {
            SpawnKikiStar(pSet, a0 + kPi / 7.0, 0.045, 4, 3, 10, false, 0, nBend, true);
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int age = pShot->count;
        const int role = pShot->param_i[0];
        double dir = pShot->param_d[0];
        double mul = 1.0;

        // 菱形弾: 溜め(ほぼ停止)→カクッと折れ曲がって加速
        if (role == 0 && pShot->param_i[3] > 0) {
            int done = pShot->param_i[2];
            bool stall = false;
            if (done < pShot->param_i[3]) {
                const int t = kKikiBendAge[done];
                if (age == t) {
                    // 1回目: +向きに折れる / 2回目: 逆向きへ(ジグザグ)
                    const double ang = ((done == 0) ? 1.0 : -2.0) * kKikiBendAngle * pShot->param_i[1];
                    dir += ang;
                    pShot->param_d[0] = dir;
                    pShot->muki = dir; // 折れた後は進行方向に菱形の先を向ける
                    done++;
                    pShot->param_i[2] = done;
                }
                else if (age >= t - kKikiStall && age < t) {
                    stall = true;
                }
            }
            mul = stall ? 0.18 : kKikiSpeedMul[done];
        }

        const double sp = pShot->param_d[1] * mul;
        pShot->speed = sp;
        pShot->x += sp * cos(dir);
        pShot->y += sp * sin(dir);

        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_BoubaKikiEffect_Claude()
{
    static int boubaNext, kikiNext;   // 次に撃つフレーム
    static int boubaWave, kikiWave;   // 何波目か

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        boubaNext = 1;
        kikiNext = 61;                // ブーバの半周期ずらして交互に撃つ
        boubaWave = 0;
        kikiWave = 0;
    }

    // --- 移動 ---
    // ブーバ(左側): サイン波でゆったり左右 + ぷよぷよ上下
    enemy.x = 150.0 + 55.0 * sin(kTwoPi * count / 300.0);
    enemy.y = 50.0 + 8.0 * sin(kTwoPi * count / 90.0);
    // キキ(右側): 三角波で折り返しが鋭く、上下もカクカク
    enemy.x2 = 330.0 - 55.0 * TriWave(count, 240);
    enemy.y2 = 46.0 + 8.0 * fabs(TriWave(count, 90));

    // --- 段階 (HP 2/3, 1/3 で切り替え) ---
    const int stage = (enemy.hp * 3 > enemy.maxHp * 2) ? 0 : ((enemy.hp * 3 > enemy.maxHp) ? 1 : 2);
    const int interval = (stage == 0) ? 120+60 : ((stage == 1) ? 110+60 : 100+60);

    // --- 予告音 (発射の30フレーム前) ---
    if (count == boubaNext - 30 || count == kikiNext - 30) {
       // PlaySe(sound_enemyCharge);
    }

    // --- ブーバ発射 ---
    if (count >= boubaNext) {
        const double sx = enemy.x;
        const double sy = enemy.y + 10.0;
        sEnemyShotSet* pSet = CreateShotSet(sx, sy, atan2(player.y - sy, player.x - sx), stage, ShotBouba);
        pSet->param_i[0] = boubaWave++;
        boubaNext = count + interval;
    }

    // --- キキ発射 ---
    if (count >= kikiNext) {
        const double sx = enemy.x2;
        const double sy = enemy.y2 + 10.0;
        sEnemyShotSet* pSet = CreateShotSet(sx, sy, atan2(player.y - sy, player.x - sx), stage, ShotKiki);
        pSet->param_i[0] = kikiWave++;
        kikiNext = count + interval;
    }
}