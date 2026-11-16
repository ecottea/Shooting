#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================================
// 珠符「五爪龍の珠」
//  ダブルスポイラー風の弾幕
//  基本パターンA: 五芒星(長さ300の線分 x 5本) を自機狙い広角5wayで射出
//  基本パターンB: 小玉全方位弾
//
//  前提仕様(メインルーチン側で行うため、ここでは触らないこと):
//    - count, pEnemyShotSet->count, pEnemyShot->count のインクリメント
//    - 画面外の弾の消去 (margin を超えたら消去)
//  GetRand(x) は 0〜x の x+1種類を返す関数だが、
//  この弾幕は再現性と読みやすさのため乱数を使わず、
//  セット番号から決定的に決まる幾何学パターンにしている。
// ============================================================================

// ----------------------------------------------------------------------------
// 共通ヘルパー: 弾セット / 弾の生成と連結
//  サンプルと同一の連結手順。new は PoolAllocator 経由でプールを使う。
// ----------------------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func,
    double x, double y, double muki,
    int kind, int setIndex)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = muki;
    pSet->kind = kind;
    // param_i[0] = セット番号 i (Aでは回転方向 (i+j)%2 の i に使う)
    pSet->param_i[0] = setIndex;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

static sEnemyShot* CreateEnemyShot(sEnemyShotSet* pSet,
    double x, double y, double muki, double speed,
    int kind, double margin)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->margin = margin;
    // pShot->count はメインルーチンが自動で +1 するので触らない

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// ----------------------------------------------------------------------------
// 基本パターンA: 五芒星
//
//  幾何学:
//    五芒星は外接円上の5頂点を {0 -> 2 -> 4 -> 1 -> 3 -> 0} の順で結ぶ。
//    1辺の長さを 300 にしたいので、外接円半径 R は
//      300 = 2 * R * sin(72°)  より  R = 300 / (2*sin(72°)) ≒ 157.7
//
//  動き:
//    j番目の五芒星(j=0..4)は、中心がボス位置から
//      移動方向 = pSet->muki + (j-2)*SPREAD
//      速度 CENTER_SPEED
//    で直進する。同時に中心まわりで自転する。
//    自転方向は (i+j)%2 で決まる。0なら +, 1なら -。
//    各弾は毎フレーム「中心 + 回転した相対位置」から再計算する剛体方式なので、
//    形が崩れず、レーザー同士の重なりも維持される。
//
//  素材の選び方 (サンプルの一覧から必要なものだけ抜粋):
//    線分   : img_enemyShotLaser[5]  短レーザー(64.0x4.0) / 色5:マゼンタ
//             1辺 300 を 8個で割ると間隔 300/7 ≒ 42.9。
//             レーザー長 64 に対して約21重なるので隙間ができない。
//             5辺 x 8個 x 5個 = 200個。
//    頂点   : img_enemyShotMediumBall[6]  中玉(7.0x7.0) / 色6:白
//             「珠」を白い中玉で表現。5頂点 x 5個 = 25個。
//             合計 225個 / 1セット。
//    効果音 : sound_enemyShot_heavy  大技らしい重い音。
//
//  margin:
//    五芒星は半径約158ある大きな剛体で、中心が画面外に出ても
//    辺の一部がまだ画面内に残る。そのため全弾 margin = 240 にして、
//    画面外判定で途中でちぎれないようにする。
// ----------------------------------------------------------------------------
static void ShotPentagram(sEnemyShotSet* pSet)
{
    const int PENTA_NUM = 5;        // 5way
    const int SEG_NUM = 5;          // 五芒星の辺の数
    const int LASER_PER_SEG = 8;    // 1辺あたりのレーザー数
    const double SEG_LEN = 300.0;   // 1辺の長さ
    const double RADIUS = SEG_LEN / (2.0 * sin(2.0 * DX_PI / 5.0)); // ≒157.7
    const double SPREAD = 0.40*1.4;     // 5wayの間隔 [rad] ≒23度、全体で約92度の広角
    const double CENTER_SPEED = 1.1;  // 五芒星中心の直進速度
    const double ROT_SPEED = 0.016*0.5;   // 自転速度 [rad/frame]
    const int ORDER[5] = { 0, 2, 4, 1, 3 }; // 五芒星の結ぶ順

    // --- 生成 (count == 0 の1回だけ) ---
    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        for (int j = 0; j < PENTA_NUM; j++) {
            // 線分 = 短レーザーを並べる
            for (int s = 0; s < SEG_NUM; s++) {
                for (int k = 0; k < LASER_PER_SEG; k++) {
                    sEnemyShot* pShot = CreateEnemyShot(
                        pSet, pSet->x, pSet->y, 0.0, 0.0,
                        img_enemyShotLaser[5], 240.0);
                    // 剛体再計算のための識別子
                    pShot->param_i[0] = j; // 五芒星番号 j
                    pShot->param_i[1] = 0; // 0:レーザー
                    pShot->param_i[2] = s; // 辺番号 s
                    pShot->param_i[3] = k; // 辺上の位置 k (0..7)
                }
            }
            // 頂点 = 中玉
            for (int v = 0; v < 5; v++) {
                sEnemyShot* pShot = CreateEnemyShot(
                    pSet, pSet->x, pSet->y, 0.0, 0.0,
                    img_enemyShotMediumBall[6], 240.0);
                pShot->param_i[0] = j; // 五芒星番号 j
                pShot->param_i[1] = 1; // 1:頂点
                pShot->param_i[2] = v; // 頂点番号 v
                pShot->param_i[3] = 0;
            }
        }
    }

    // --- 毎フレーム: 5個分の中心・頂点・辺の向きを先に求める ---
    const int setIndex = pSet->param_i[0]; // i
    const double elapsed = (double)pSet->count;

    double cx[5], cy[5];         // 五芒星中心
    double vx[5][5], vy[5][5];   // 頂点座標 [j][v]
    double segMuki[5][5];        // 辺の向き [j][s]

    for (int j = 0; j < PENTA_NUM; j++) {
        const double moveDir = pSet->muki + (j - 2) * SPREAD;
        cx[j] = pSet->x + cos(moveDir) * CENTER_SPEED * elapsed;
        cy[j] = pSet->y + sin(moveDir) * CENTER_SPEED * elapsed;

        // (i+j)%2 で自転方向を反転。0なら+, 1なら-
        const double rotDir = ((setIndex + j) % 2 == 0) ? 1.0 : -1.0;
        const double theta0 = moveDir + rotDir * ROT_SPEED * elapsed;

        for (int v = 0; v < 5; v++) {
            const double ang = theta0 + v * 2.0 * DX_PI / 5.0;
            vx[j][v] = cx[j] + RADIUS * cos(ang);
            vy[j][v] = cy[j] + RADIUS * sin(ang);
        }
        for (int s = 0; s < SEG_NUM; s++) {
            const int a = ORDER[s];
            const int b = ORDER[(s + 1) % SEG_NUM];
            segMuki[j][s] = atan2(vy[j][b] - vy[j][a], vx[j][b] - vx[j][a]);
        }
    }

    // --- 各弾を剛体として再配置 ---
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const int j = pShot->param_i[0];
        const int type = pShot->param_i[1];
        if (type == 1) {
            // 頂点: 中玉
            const int v = pShot->param_i[2];
            pShot->x = vx[j][v];
            pShot->y = vy[j][v];
            // 中玉は円なので見た目に muki は不要だが、放射方向にしておく
            pShot->muki = atan2(vy[j][v] - cy[j], vx[j][v] - cx[j]);
        }
        else {
            // 線分: レーザー
            const int s = pShot->param_i[2];
            const int k = pShot->param_i[3];
            const int a = ORDER[s];
            const int b = ORDER[(s + 1) % SEG_NUM];
            const double t = (double)k / (double)(LASER_PER_SEG - 1); // 0..1
            pShot->x = vx[j][a] * (1.0 - t) + vx[j][b] * t;
            pShot->y = vy[j][a] * (1.0 - t) + vy[j][b] * t;
            pShot->muki = segMuki[j][s];
        }
        pShot = pShot->next;
    }
}

// ----------------------------------------------------------------------------
// 基本パターンB: 小玉全方位弾
//
//  素材: img_enemyShotSmallBall[8]  小玉(2.5x2.5) / 色8:橙
//        Aのマゼンタ+白と色が被らず、隙間を埋める小玉として視認しやすい。
//  32方向、速度 2.0。セットごとに半ピッチずらして 64方向相当の密度にする。
//  効果音: sound_enemyShot_light (Aより軽く、短い間隔で連射するため)
//  margin はデフォルトの 20 のまま。
// ----------------------------------------------------------------------------
static void ShotOmniSmall(sEnemyShotSet* pSet)
{
    const int OMNI_NUM = 32;
    const double SPEED = 2.0;

    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // セットごとに半ピッチずらす。交互にずれるので重なりが減る。
        const double offset = pSet->param_i[0] * (DX_PI / (double)OMNI_NUM);
        for (int k = 0; k < OMNI_NUM; k++) {
            const double ang = offset + k * 2.0 * DX_PI / (double)OMNI_NUM;
            CreateEnemyShot(pSet, pSet->x, pSet->y, ang, SPEED,
                img_enemyShotSmallBall[8], 20.0);
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ----------------------------------------------------------------------------
// 敵本体
//  ボスはサンプルと同じく左右に往復する。HPは 200 から変更しない。
//  A: 240フレーム間隔 (長め)
//  B:  60フレーム間隔 (短め)、Aと同時発射にならないよう 30フレームずらす
// ----------------------------------------------------------------------------
void EnemyPat_Gosoryu_MetaAI()
{
    static int muki;
    static int shot_count_A; // パターンAのセット番号 i
    static int shot_count_B; // パターンBのセット番号

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count_A = 0;
        shot_count_B = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // --- 基本パターンA: 五芒星 5way ---
    if (count % 240 == 1) {
        const double sx = enemy.x;
        const double sy = enemy.y + 10.0;
        const double aim = atan2(player.y - sy, player.x - sx);
        CreateShotSet(ShotPentagram, sx, sy, aim, shot_count_A, shot_count_A);
        shot_count_A++;
    }

    // --- 基本パターンB: 小玉全方位 ---
    if (count % 60 == 30) {
        const double sx = enemy.x;
        const double sy = enemy.y + 10.0;
        // 全方位なので muki は方向に使わないが、念のため自機狙いを入れておく
        const double aim = atan2(player.y - sy, player.x - sx);
        CreateShotSet(ShotOmniSmall, sx, sy, aim, shot_count_B, shot_count_B);
        shot_count_B++;
    }
}