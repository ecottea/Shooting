#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 螺旋丸モチーフ弾幕 : 螺旋丸 -渦巻螺旋弾-
// ------------------------------------------------------------
// 使う素材は3種類だけ (専用素材なし)
//
//  [1] 小玉 (2.5x2.5)  : 螺旋の本体。色は青(4)/白(6)/シアン(3)を交互に使い、
//                        回転しているように見せる。細かいので隙間が作れる。
//  [2] 中玉 (7.0x7.0)  : 渦の核。シアン(3)で中央に留まり続ける。
//                        大玉(20x20)は大きすぎて隙間を潰すので使わない。
//  [3] 銃弾 (5.0x2.0)  : 飛沫・針。細長く速いので、螺旋の隙間を埋める
//                        「回転の勢い・乱れ」を表現する。短レーザー(64x4)は
//                        長すぎて避けられなくなるので使わない。
//
// 仕様メモ:
//  - count, pEnemyShotSet->count, pEnemyShot->count のインクリメントや
//    画面外の弾の消去はメインルーチン側で行うため、ここでは行わない。
//  - GetRand(x) は 0 以上 x 以下の x+1 種類を返すことに注意。
// ============================================================

// 弾1発をセットのリスト末尾に追加するヘルパー
// type: 0=核, 1=螺旋, 2=飛沫
static void AddRasenganShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind, int type)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->param_i[0] = type;
    pShot->margin = 240;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// 螺旋丸の弾幕本体
static void ShotRasengan(sEnemyShotSet* pEnemyShotSet)
{
    // pEnemyShotSet->param_i[0] : 回転方向  1=時計回り, -1=反時計回り
    // pEnemyShotSet->param_i[1] : 最終バースト済みフラグ
    // pEnemyShotSet->param_d[0] : 螺旋の放出角度 (回転していく)
    // pEnemyShot->param_i[0]    : 弾の役割 0=核, 1=螺旋, 2=飛沫

    // ---- 生成時 : 核 + 初期の螺旋の種 ----
    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->param_i[0] = 1;
        pEnemyShotSet->param_i[1] = 0;
        pEnemyShotSet->param_d[0] = 0.0;

        // 核 : 中玉・シアン。速度0で中心に留まる (更新ループで中心に吸着させる)
        AddRasenganShot(pEnemyShotSet,
            pEnemyShotSet->x, pEnemyShotSet->y,
            0.0, 0.0,
            img_enemyShotMediumBall[3], 0);

        // 初期の螺旋の種 : 中心から渦巻き状に12発配置
        // 半径を少しずつ広げて、最初から渦巻きに見せる
        for (int k = 0; k < 12; k++) {
            double ang = k * (DX_PI / 6.0); // 30度ずつ
            double radius = 8.0 + k * 3.0;
            double sx = pEnemyShotSet->x + radius * cos(ang);
            double sy = pEnemyShotSet->y + radius * sin(ang);
            // 接線方向に少し傾けて発射 = 渦を巻く
            double muki = ang + 0.75;
            double speed = 1.0 + GetRand(30) / 100.0; // 1.0〜1.3
            int color = (k % 2 == 0) ? 4 : 6; // 青 / 白を交互
            AddRasenganShot(pEnemyShotSet, sx, sy, muki, speed, img_enemyShotSmallBall[color], 1);
        }
    }

    // ---- フェーズ1〜2 : 螺旋の放出 (count 0〜169) ----
    if (pEnemyShotSet->count < 170) {
        // 90フレームで回転反転 : 時計回り -> 反時計回り
        if (pEnemyShotSet->count == 90) {
            pEnemyShotSet->param_i[0] = -1;
        }

        // 螺旋の放出 : 2フレームに1回、3方向アームから同時に1発ずつ
        // 放出角度を少しずつずらすことで、3本の渦巻きの帯になる
        if (pEnemyShotSet->count % 2 == 0) {
            for (int arm = 0; arm < 3; arm++) {
                double ang = pEnemyShotSet->param_d[0] + arm * (2.0 * DX_PI / 3.0);
                double sx = pEnemyShotSet->x + 10.0 * cos(ang);
                double sy = pEnemyShotSet->y + 10.0 * sin(ang);
                double muki = ang + 0.75; // 接線寄り
                double speed = 1.05 + GetRand(30) / 100.0; // 1.05〜1.35
                // 青と白を交互にして回転を強調
                int color = ((pEnemyShotSet->count / 2) % 2 == 0) ? 4 : 6;
                AddRasenganShot(pEnemyShotSet, sx, sy, muki, speed, img_enemyShotSmallBall[color], 1);
            }
            // 放出角度を回転させる
            pEnemyShotSet->param_d[0] += 0.18 * (double)pEnemyShotSet->param_i[0];
        }

        // 飛沫 : 18フレームに1回、ランダム方向に銃弾を1発
        // 螺旋の隙間を埋めて「回転の勢い・乱れ」を出す
        if (pEnemyShotSet->count % 18 == 0 && pEnemyShotSet->count > 10) {
            double muki = GetRand(360) / 180.0 * DX_PI; // GetRand(360)=0〜360
            double speed = 2.6 + GetRand(80) / 100.0; // 2.6〜3.4
            AddRasenganShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                muki, speed,
                img_enemyShotBullet[6], 2); // 白の銃弾
        }
    }

    // ---- フィニッシュ : 最終バースト (count 180) ----
    if (pEnemyShotSet->count == 180 && pEnemyShotSet->param_i[1] == 0) {
        pEnemyShotSet->param_i[1] = 1;

        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 核の破裂として、小玉・シアンを放射状に24発一斉放出
        for (int i = 0; i < 24; i++) {
            double ang = i * (DX_PI / 12.0); // 15度ずつ
            AddRasenganShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                ang, 2.2,
                img_enemyShotSmallBall[3], 1);
        }
    }

    // ---- 中心をプレイヤー方向へゆっくり移動 (投げられた螺旋丸らしく) ----
    if (pEnemyShotSet->count < 180) {
        pEnemyShotSet->x += 0.30 * cos(pEnemyShotSet->muki);
        pEnemyShotSet->y += 0.30 * sin(pEnemyShotSet->muki);
    }

    // ---- 全弾の更新 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int type = pShot->param_i[0];

        if (type == 0) {
            // 核 : バースト前は中心に吸着、バースト後はプレイヤー方向へ飛ばす
            if (pEnemyShotSet->count >= 180) {
                pShot->muki = pEnemyShotSet->muki;
                pShot->speed = 2.0;
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else {
                pShot->x = pEnemyShotSet->x;
                pShot->y = pEnemyShotSet->y;
            }
        }
        else if (type == 1) {
            // 螺旋 : 少しずつ向きを曲げて渦を巻かせ、外側へ加速
            pShot->muki += 0.018 * (double)pEnemyShotSet->param_i[0];
            pShot->speed += 0.006;
            if (pShot->speed > 2.2) pShot->speed = 2.2;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            if (pShot->count > 360) pShot->margin = -9999;
        }
        else {
            // 飛沫 : 直進のみ
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Rasengan_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+100;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 240フレーム周期で螺旋丸を1発投げる
    // 10フレーム前に予告音 (count % 240 == 50 で鳴らし、60で発射)
    if (count % 240 == 60) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    if (count % 240 == 120) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotRasengan;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 30.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}