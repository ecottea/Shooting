// enemyPat_youkaiPolygraph.cpp
// 反応「妖怪ポリグラフ」(古明地こいし / 東方地霊殿 Extra) 風の耐久弾幕
//
// 【弾幕の概要】
//  ・こいしを中心に、長いレーザーが反時計回りに回転する。回転は最初ゆっくりで、徐々に速くなる。
//  ・一定間隔ごとに「その瞬間の自機とこいしの距離 r」を測り、レーザー上の距離 r の位置に粒弾を置く。
//    → 粒弾の軌跡は「自機の距離の履歴」を描いたグラフ（=ポリグラフの記録紙）になる。
//  ・自機が止まっていれば粒弾は同心円状の壁になり、半径方向に大きく速く動くと列に隙間ができる。
//  ・置かれた粒弾はしばらく静止し、その後ゆっくり加速してこいしから遠ざかり、画面外へ出る。
//
// 【実装メモ】
//  ・レーザーは「短レーザー」を直線状に並べて表現する（画面外へ出ても消えないよう margin を大きくしている）。
//  ・レーザー弾は ShotSet 内で param_i[0]==1 の目印を付けて毎フレーム探索し、位置を更新する。
//    （ボム等でメイン側に弾を消されてもポインタがぶら下がらないよう、ポインタは保持しない）
//  ・乱数は使用しないので、リプレイでも完全に同じ挙動になる。
//  ・count / pShot->count / pShotSet->count のインクリメントと画面外の弾の消去はメインルーチン任せ。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  調整用パラメータ
// ============================================================
// --- ボス位置 ---
static const double POLY_BOSS_X = 240.0;
static const double POLY_BOSS_Y = 150.0;

// --- 開始演出 ---
static const int POLY_CHARGE_FRAME = 30;   // 予告音を鳴らすフレーム
static const int POLY_LASER_ON_FRAME = 90;   // レーザー出現フレーム

// --- レーザーの回転（rad/frame。画面は y 下向きなので反時計回り = 角度を減らす）---
static const double POLY_OMEGA_START = 0.0060*2;  // 回転開始時の角速度
static const double POLY_OMEGA_END = 0.0160;  // 最終的な角速度
static const int    POLY_OMEGA_RAMP_FRAME = 1800;    // 加速にかけるフレーム数

// --- レーザー本体（短レーザー 64.0x4.0 を連結: 中心から先端まで 64 → 全長128）---
static const int    POLY_LASER_SEG_NUM = 4;     // 連結数
static const double POLY_LASER_SEG_FIRST = 60.0;  // 1本目の中心のこいしからの距離
static const double POLY_LASER_SEG_STEP = 120.0; // 隣り合う中心間の距離（全長128より少し短くして隙間を防ぐ）
static const int    POLY_LASER_COLOR = 6;     // 白

// --- 粒弾 ---
static const int    POLY_SPAWN_INTERVAL = 3;      // 粒弾を置く間隔（フレーム）
static const int    POLY_GRAIN_COLOR = 3;      // シアン
static const double POLY_GRAIN_R_MIN = 28.0;   // 粒弾を置く距離の下限（こいしに密着されたときの保険）
static const int    POLY_GRAIN_HOLD = 480;    // 置かれてから静止している時間（フレーム）
static const double POLY_GRAIN_ACCEL = 0.03;   // 静止後の加速度（こいしから遠ざかる向き）
static const double POLY_GRAIN_SPEED_MAX = 2.5;   // 静止後の最高速度

// --- 弾の目印（param_i[0]）---
static const int POLY_TAG_GRAIN = 0;
static const int POLY_TAG_LASER = 1;

// ============================================================
//  このファイル内だけで使う状態
// ============================================================
static bool   g_polyLaserOn;  // レーザー稼働中か
static double g_polyTheta;    // レーザーの現在角度
static double g_polyOmega;    // レーザーの現在角速度

// ============================================================
//  補助関数
// ============================================================

// ShotSet の末尾に弾を追加する（sampleForAI と同じ連結手順）
static void PolyAddShot(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pEnemyShot)
{
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// レーザーの i 本目の位置と向きを設定する
static void PolySetLaserSeg(sEnemyShot* pShot, int i, double bx, double by)
{
    double d = POLY_LASER_SEG_FIRST + POLY_LASER_SEG_STEP * i;
    pShot->x = bx + d * cos(g_polyTheta);
    pShot->y = by + d * sin(g_polyTheta);
    pShot->muki = g_polyTheta;
}

// ============================================================
//  弾幕：妖怪ポリグラフ（ShotSet 側。1つだけ常駐させる）
// ============================================================
static void ShotYoukaiPolygraph(sEnemyShotSet* pEnemyShotSet)
{
    const double bx = enemy.x;
    const double by = enemy.y;

    bool laserFound[POLY_LASER_SEG_NUM];
    for (int i = 0; i < POLY_LASER_SEG_NUM; i++) laserFound[i] = false;

    // ---- 既存の弾を更新 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == POLY_TAG_LASER) {
            // レーザー: 現在のレーザー角度に合わせて配置し直す
            int i = pShot->param_i[1];
            if (0 <= i && i < POLY_LASER_SEG_NUM) {
                laserFound[i] = true;
                PolySetLaserSeg(pShot, i, bx, by);
            }
        }
        else {
            // 粒弾: 一定時間静止 → こいしから遠ざかる向き(muki)へ加速
            if (pShot->count >= POLY_GRAIN_HOLD) {
                pShot->speed += POLY_GRAIN_ACCEL;
                if (pShot->speed > POLY_GRAIN_SPEED_MAX) pShot->speed = POLY_GRAIN_SPEED_MAX;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }

    if (!g_polyLaserOn) return;

    // ---- レーザーが足りなければ生成（出現時・弾消し後の復帰用）----
    for (int i = 0; i < POLY_LASER_SEG_NUM; i++) {
        if (laserFound[i]) continue;
        sEnemyShot* pLaser = new sEnemyShot;
        pLaser->kind = img_enemyShotLaser[POLY_LASER_COLOR];
        pLaser->speed = 0.0;
        pLaser->margin = 1000.0; // 中心が画面外に出ても消されないようにする（レーザー専用）
        pLaser->param_i[0] = POLY_TAG_LASER;
        pLaser->param_i[1] = i;
        PolySetLaserSeg(pLaser, i, bx, by);
        PolyAddShot(pEnemyShotSet, pLaser);
    }

    // ---- 一定間隔で、自機との距離 r の位置に粒弾を置く ----
    int t = count - POLY_LASER_ON_FRAME;
    if (t >= 0 && t % POLY_SPAWN_INTERVAL == 0) {
        double dx = player.x - bx;
        double dy = player.y - by;
        double r = sqrt(dx * dx + dy * dy);
        if (r < POLY_GRAIN_R_MIN) r = POLY_GRAIN_R_MIN;

        double gx = bx + r * cos(g_polyTheta);
        double gy = by + r * sin(g_polyTheta);

        // 画面外に置いても無駄にプールを消費するだけなので置かない
        if (-10.0 <= gx && gx <= 490.0 && -10.0 <= gy && gy <= 490.0) {
            sEnemyShot* pGrain = new sEnemyShot;
            pGrain->x = gx;
            pGrain->y = gy;
            pGrain->muki = g_polyTheta; // こいしから見て外向き。静止後はこの向きへ飛ぶ
            pGrain->speed = 0.0;
            pGrain->kind = img_enemyShotSmallBall[POLY_GRAIN_COLOR];
            pGrain->param_i[0] = POLY_TAG_GRAIN;
            PolyAddShot(pEnemyShotSet, pGrain);

            if ((t / POLY_SPAWN_INTERVAL) % 4 == 0) {
                StopAndPlaySoundMem(sound_enemyShot_light);
            }
        }
    }
}

// 妖怪ポリグラフ用の ShotSet が存在するか調べる
static bool PolyShotSetExists()
{
    sEnemyShotSet* p = enemyShotSetHead.next;
    while (p != &enemyShotSetHead) {
        if (p->patternFunc == ShotYoukaiPolygraph) return true;
        p = p->next;
    }
    return false;
}

// 妖怪ポリグラフ用の ShotSet を1つ生成する
static void PolyCreateShotSet()
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = ShotYoukaiPolygraph;
    pEnemyShotSet->x = enemy.x;
    pEnemyShotSet->y = enemy.y;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = 0;
    pEnemyShotSet->alive = 99999; // 弾が0になっても消されないようにする

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_YoukaiPolygraph_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        g_polyLaserOn = false;
        g_polyTheta = 0.0;
        g_polyOmega = 0.0;
    }

    // ボスを所定位置へなめらかに移動
    enemy.x += (POLY_BOSS_X - enemy.x) * 0.08;
    enemy.y += (POLY_BOSS_Y - enemy.y) * 0.08;

    // 予告音
    if (count == POLY_CHARGE_FRAME) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // レーザー出現: 自機の方向から90度「手前」(回転方向の先)から始めて、いきなり当たらないようにする
    if (count == POLY_LASER_ON_FRAME) {
        g_polyLaserOn = true;
        g_polyTheta = atan2(player.y - enemy.y, player.x - enemy.x) + DX_PI / 2.0;
        g_polyOmega = POLY_OMEGA_START;
    }

    // レーザーの回転（反時計回り）。角速度は滑らかに増加させる
    if (g_polyLaserOn) {
        double u = (double)(count - POLY_LASER_ON_FRAME) / (double)POLY_OMEGA_RAMP_FRAME;
        if (u > 1.0) u = 1.0;
        double s = u * u * (3.0 - 2.0 * u); // smoothstep
        g_polyOmega = POLY_OMEGA_START + (POLY_OMEGA_END - POLY_OMEGA_START) * s;

        g_polyTheta -= g_polyOmega;
        if (g_polyTheta < -DX_PI) g_polyTheta += 2.0 * DX_PI;
    }

    // 弾幕本体（ShotSet）は常に1つだけ存在させる
    if (!PolyShotSetExists()) {
        PolyCreateShotSet();
    }
}