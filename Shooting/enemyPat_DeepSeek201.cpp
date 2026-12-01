// enemyPat_bowling.cpp
// 弾幕：ボウリング「ストライク・レーン」
//
// 既存素材だけで表現するボウリング弾幕。
//   大玉           = ボウリングのボール（低速で直進）
//   中玉 + 小玉    = ピン（胴 + 頭）
//   小玉（拡散）   = 弾かれたピン／ボールの飛沫
//   小玉（低速）   = レーンのガター点線
//
// 敵本体の関数名は void EnemyPat_Bowling_DeepSeek()。
// 画面 480x480 想定。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ボウリング「ストライク・レーン」
static void ShotBowling(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    const double centerX = 240.0; // レーン中央
    const double impactY = 250.0; // ボールがピンに当たる高さ
    const int    impactFrame = 70;    // t=70 でボール y = 40 + 70*3 = 250

    // -----------------------------------------------------------------
    // 初期化（セット生成直後の1回だけ）
    // -----------------------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // ピン配置（10本の三角形）
        //   先頭1本 / 2本 / 3本 / 4本
        const double pinPos[10][2] = {
            { 240, 260 },                                           // 1本目
            { 220, 290 }, { 260, 290 },                             // 2本目
            { 200, 320 }, { 240, 320 }, { 280, 320 },               // 3本目
            { 180, 350 }, { 220, 350 }, { 260, 350 }, { 300, 350 }  // 4本目
        };

        for (int i = 0; i < 10; i++) {
            // ---- 胴（中玉・白） ----
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pinPos[i][0];
            pEnemyShot->y = pinPos[i][1];
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;                    // 停止
            pEnemyShot->kind = img_enemyShotMediumBall[6]; // 白
            pEnemyShot->param_i[0] = 1;                 // タグ:ピン胴
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

            // ---- 頭（小玉・白） ----
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pinPos[i][0];
            pEnemyShot->y = pinPos[i][1] - 6.0;     // 胴の少し上
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 白
            pEnemyShot->param_i[0] = 2;                 // タグ:ピン頭
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---- ボール（大玉・赤） ----
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = centerX;
        pEnemyShot->y = 40.0;
        pEnemyShot->muki = DX_PI / 2.0;   // 下向き
        pEnemyShot->speed = 3.0;           // 低速
        pEnemyShot->kind = img_enemyShotLargeBall[0]; // 赤
        pEnemyShot->param_i[0] = 3;        // タグ:ボール
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    // -----------------------------------------------------------------
    // レーンのガター点線（左右の小玉をゆっくり流す）
    // -----------------------------------------------------------------
    if (pEnemyShotSet->count % 40 == 20 && pEnemyShotSet->count < 160) {
        for (int side = 0; side < 2; side++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = (side == 0) ? 40.0 : 440.0;
            pEnemyShot->y = 40.0;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 1.0;
            pEnemyShot->kind = img_enemyShotSmallBall[3]; // シアン
            pEnemyShot->param_i[0] = 4;                    // タグ:ガター点線
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // -----------------------------------------------------------------
    // インパクト：ボールがピン位置に到達したらピンを散らす
    // -----------------------------------------------------------------
    if (pEnemyShotSet->count == impactFrame) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        sEnemyShot* s = pEnemyShotSet->pEnemyShotHead->next;
        while (s != pEnemyShotSet->pEnemyShotHead) {
            if (s->param_i[0] == 1) {
                // ピン胴：インパクト位置から外向き＋ランダム
                double dx = s->x - centerX;
                double dy = s->y - impactY;
                double baseAngle = (dx == 0.0 && dy == 0.0)
                    ? DX_PI / 2.0 : atan2(dy, dx);
                double spread = (GetRand(40) - 20) / 180.0 * DX_PI;
                s->muki = baseAngle + spread;
                s->speed = 1.5 + (double)GetRand(10) / 10.0; // 1.5～2.5
            }
            else if (s->param_i[0] == 2) {
                // ピン頭：少し速く、広めに散る
                double dx = s->x - centerX;
                double dy = s->y - impactY;
                double baseAngle = (dx == 0.0 && dy == 0.0)
                    ? DX_PI / 2.0 : atan2(dy, dx);
                double spread = (GetRand(60) - 30) / 180.0 * DX_PI;
                s->muki = baseAngle + spread;
                s->speed = 2.5 + (double)GetRand(15) / 10.0; // 2.5～4.0
            }
            s = s->next;
        }
    }

    // -----------------------------------------------------------------
    // 毎フレームの位置更新
    // -----------------------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Bowling_DeepSeek()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    // 5秒周期でボウリング弾幕を投げる
    if (count % 200 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBowling;
        pEnemyShotSet->x = 240.0;
        pEnemyShotSet->y = 40.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 0;
        // 弾がすべて画面外へ抜けるまで存在保証
        // （最遅のピンでも t=230 前後で消える想定。余裕を見て 260）
        pEnemyShotSet->alive = 260;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}