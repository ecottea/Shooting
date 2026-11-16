#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  珠符「五爪龍の珠」（ダブルスポイラー）
//
//  基本パターンA：線分5本(長さ300)で出来た五芒星を、ボスから自機狙い広角5wayで発射。
//                 i セット目の j 番目の五芒星は (i+j)%2 の方向に自転する。
//                 線分は短レーザーを並べて、頂点には中玉を置く。
//  基本パターンB：ボスから小玉全方位弾を短い間隔で撃ち続ける。
//
//  使用素材：
//    弾  ：短レーザー(線分) / 中玉(五芒星の頂点) / 小玉(基本パターンB)
//    効果音：sound_enemyCharge(Aの予告音) / sound_enemyShot_heavy(A) / sound_enemyShot_light(B)
// ============================================================

// ---------------- 調整用パラメータ ----------------
// 五芒星
static const double STAR_SIDE_LENGTH = 300.0;   // 線分1本の長さ
static const double STAR_RADIUS = STAR_SIDE_LENGTH / (2.0 * sin(DX_PI * 2.0 / 5.0)); // 外接円半径（頂点を結ぶ弦が300になる半径）
static const double LASER_HALF_LENGTH = 64.0;    // 短レーザー(64.0x4.0)の長軸方向の半径
static const double STAR_MARGIN = 240.0;   // 画面外判定の余白（指定値）
static const double STAR_SPEED = 1.4;     // 五芒星の中心の移動速度
static const double STAR_SPIN = DX_PI / 360.0*1.5; // 自転の角速度（1フレームあたり 0.5度）
static const int    STAR_GROW_FRAMES = 45;      // 発射直後、五芒星が0倍から等倍まで広がるフレーム数（ボス直下での即被弾を避ける）
static const double STAR_WAY_STEP = DX_PI / 5.0; // 5wayの隣接角度差（36度 → 全体で±72度）
static const int    STAR_WAY_NUM = 5;

// 発射タイミング
static const int    A_INTERVAL = 150*5/4;     // 基本パターンAの間隔（長め）
static const int    A_FIRE_PHASE = 90;      // count % A_INTERVAL がこの値のとき発射（初弾は count=90）
static const int    A_CHARGE_LEAD = 30;      // 発射の何フレーム前に予告音を鳴らすか
static const int    B_INTERVAL = 12;      // 基本パターンBの間隔（短め）

// 基本パターンB
static const int    RING_BULLET_NUM = 32;      // 1周あたりの弾数
static const double RING_SPEED = 2.4;
static const double RING_PHASE_STEP = 0.19;    // 1周ごとに位相をずらす量[rad]（固定の放射状の隙間を作らないため）

// 色: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
// 自転方向ごとに色を分けて、回転の向きを見分けやすくする
static const int STAR_LASER_COLOR[2] = { 1, 3 };  // 方向0: 黄 / 方向1: シアン
static const int STAR_VERTEX_COLOR[2] = { 8, 4 };  // 方向0: 橙 / 方向1: 青
static const int RING_COLOR = 0;         // 小玉: 赤

// ---------------- 共通ヘルパー ----------------
// 弾を1個生成して ShotSet の弾リストに追加する
static sEnemyShot* AddShot(sEnemyShotSet* pEnemyShotSet, int kind, double x, double y, double muki, double speed)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// ShotSet を1個生成して ShotSet リストに追加する
static void AddShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki, int kind)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// ---------------- 基本パターンA：五芒星 ----------------
// ShotSet の使い方:
//   x, y   : 発射位置（ボスの位置）
//   muki   : 五芒星の進行方向（= 発射時の五芒星の向き。頂点の1つが進行方向を向く）
//   kind   : 自転方向 (i+j)%2   0:画面上で時計回り(角度増加) / 1:反時計回り
// 弾のパラメータ:
//   param_i[0] : 1ならレーザー、0なら中玉
//   param_d[0] : 五芒星の中心からの距離
//   param_d[1] : 五芒星の中心から見た角度（五芒星ローカル座標）
//   param_d[2] : （レーザーのみ）線分の向き（五芒星ローカル座標）
static void ShotPentagram(sEnemyShotSet* pEnemyShotSet)
{
    const int dir = pEnemyShotSet->kind;
    const int t = pEnemyShotSet->count;

    // 生成（五芒星の弾を全て作る）
    if (t == 0) {
        // 頂点座標（ローカル座標）。頂点0が角度0（進行方向）
        double vx[5], vy[5];
        for (int k = 0; k < 5; k++) {
            const double a = DX_PI * 2.0 * k / 5.0;
            vx[k] = STAR_RADIUS * cos(a);
            vy[k] = STAR_RADIUS * sin(a);
        }

        // 線分：頂点k → 頂点k+2 を結ぶ（これで五芒星になる）
        // レーザーの両端が頂点にぴったり合うように、中心を [半長, L-半長] に等間隔で並べる
        const int laserNum = (int)ceil(STAR_SIDE_LENGTH / (LASER_HALF_LENGTH * 2.0));
        for (int k = 0; k < 5; k++) {
            const double ax = vx[k], ay = vy[k];
            const double bx = vx[(k + 2) % 5], by = vy[(k + 2) % 5];
            const double segMuki = atan2(by - ay, bx - ax);

            for (int m = 0; m < laserNum; m++) {
                double ratio;
                if (laserNum == 1) {
                    ratio = 0.5;
                }
                else {
                    ratio = (LASER_HALF_LENGTH + (STAR_SIDE_LENGTH - LASER_HALF_LENGTH * 2.0) * m / (laserNum - 1)) / STAR_SIDE_LENGTH;
                }
                const double lx = ax + (bx - ax) * ratio;
                const double ly = ay + (by - ay) * ratio;

                sEnemyShot* pLaser = AddShot(pEnemyShotSet, img_enemyShotLaser[STAR_LASER_COLOR[dir]],
                    pEnemyShotSet->x, pEnemyShotSet->y, pEnemyShotSet->muki + segMuki, 0.0);
                pLaser->margin = STAR_MARGIN;
                pLaser->param_i[0] = 1;
                pLaser->param_d[0] = sqrt(lx * lx + ly * ly);
                pLaser->param_d[1] = atan2(ly, lx);
                pLaser->param_d[2] = segMuki;
            }
        }

        // 頂点の中玉（レーザーより後に追加して手前に描画させる）
        for (int k = 0; k < 5; k++) {
            sEnemyShot* pBall = AddShot(pEnemyShotSet, img_enemyShotMediumBall[STAR_VERTEX_COLOR[dir]],
                pEnemyShotSet->x, pEnemyShotSet->y, pEnemyShotSet->muki, 0.0);
            pBall->margin = STAR_MARGIN;
            pBall->param_i[0] = 0;
            pBall->param_d[0] = STAR_RADIUS;
            pBall->param_d[1] = DX_PI * 2.0 * k / 5.0;
        }
    }

    // 五芒星全体の状態（count から直接計算するので誤差が溜まらない）
    const double scale = (t >= STAR_GROW_FRAMES) ? 1.0 : (double)t / STAR_GROW_FRAMES;
    const double spinSign = (dir == 0) ? 1.0 : -1.0;
    const double theta = pEnemyShotSet->muki + spinSign * STAR_SPIN * t;            // 現在の向き
    const double cx = pEnemyShotSet->x + STAR_SPEED * t * cos(pEnemyShotSet->muki); // 現在の中心
    const double cy = pEnemyShotSet->y + STAR_SPEED * t * sin(pEnemyShotSet->muki);

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const double rho = pShot->param_d[0] * scale;
        const double a = theta + pShot->param_d[1];
        const double nx = cx + rho * cos(a);
        const double ny = cy + rho * sin(a);
        const double dx = nx - pShot->x;
        const double dy = ny - pShot->y;

        // speed: 実際の移動量
        pShot->speed = sqrt(dx * dx + dy * dy);
        // muki: レーザーは線分の向き（描画の向き）、中玉は実際の進行方向
        if (pShot->param_i[0] == 1) {
            pShot->muki = theta + pShot->param_d[2];
        }
        else if (pShot->speed > 1.0e-9) {
            pShot->muki = atan2(dy, dx);
        }
        pShot->x = nx;
        pShot->y = ny;

        pShot = pShot->next;
    }
}

// ---------------- 基本パターンB：小玉全方位弾 ----------------
// ShotSet の muki: 1周の位相（最初の弾の向き）
static void ShotRing(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        for (int i = 0; i < RING_BULLET_NUM; i++) {
            const double muki = pEnemyShotSet->muki + DX_PI * 2.0 * i / RING_BULLET_NUM;
            AddShot(pEnemyShotSet, img_enemyShotSmallBall[RING_COLOR],
                pEnemyShotSet->x, pEnemyShotSet->y, muki, RING_SPEED);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// ---------------- 敵本体のパターン ----------------
void EnemyPat_Gosoryu_Claude()
{
    static int volleyCount; // 基本パターンAを撃った回数 (= i)
    static int ringCount;   // 基本パターンBを撃った回数

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        volleyCount = 0;
        ringCount = 0;
    }

    // 基本パターンA：予告音
    if (count % A_INTERVAL == A_FIRE_PHASE - A_CHARGE_LEAD) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    // 基本パターンA：自機狙い広角5way の五芒星
    if (count % A_INTERVAL == A_FIRE_PHASE) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        const int i = volleyCount;
        const double aim = atan2(player.y - enemy.y, player.x - enemy.x);
        for (int j = 0; j < STAR_WAY_NUM; j++) {
            const double muki = aim + (j - (STAR_WAY_NUM - 1) / 2.0) * STAR_WAY_STEP;
            AddShotSet(ShotPentagram, enemy.x, enemy.y, muki, (i + j) % 2);
        }
        volleyCount++;
    }

    // 基本パターンB：小玉全方位弾
    if (count % B_INTERVAL == 1) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        AddShotSet(ShotRing, enemy.x, enemy.y, ringCount * RING_PHASE_STEP, 0);
        ringCount++;
    }
}