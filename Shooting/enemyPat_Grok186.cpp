#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  珠符「五爪龍の珠」 実装
//  基本パターンA: 長さ300の線分5本からなる五芒星を
//                 自機狙い広角5wayで撃ち、各星を回転させる
//  基本パターンB: 小玉全方位弾
// ============================================================

// 五芒星1個分の弾幕を管理するパターン
// pEnemyShotSet->param_i[0] : 回転方向 (+1 or -1)
// pEnemyShotSet->param_d[0] : 現在の回転角 (rad)
// pEnemyShotSet->param_d[1] : 回転速度 (rad/frame)
// pEnemyShotSet->param_d[2] : 中心の速度
// pEnemyShotSet->muki       : 進行方向
// 各弾の param_d[0], param_d[1] : 相対座標 (初期回転0での x,y)
// 各弾の param_d[2]          : 弾自身の向きオフセット (レーザー用)
// 各弾の param_i[0]          : 0=中玉(頂点), 1=レーザー
static void ShotPentagram(sEnemyShotSet* pEnemyShotSet)
{
    const double SEGMENT_LEN = 300.0;
    // 五芒星の頂点間距離(144°) = 2 * R * sin(72°) ≒ 1.902113 * R
    const double R = SEGMENT_LEN / (2.0 * sin(72.0 * DX_PI / 180.0));
    const int LASER_NUM_PER_SEG = 5;          // 1辺あたりの短レーザー数
    const double LASER_LEN = 64.0;

    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        // 効果音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 回転パラメータは呼び出し側でセット済み
        // 初期回転角は0
        pEnemyShotSet->param_d[0] = 0.0;

        // 頂点の初期相対座標を計算 (正五角形の頂点)
        double vx[5], vy[5];
        for (int k = 0; k < 5; k++) {
            double ang = -DX_PI / 2.0 + k * 72.0 * DX_PI / 180.0; // 上向きを0に
            vx[k] = R * cos(ang);
            vy[k] = R * sin(ang);
        }

        // 五芒星の接続順 (every second vertex)
        const int conn[5][2] = { {0,2}, {2,4}, {4,1}, {1,3}, {3,0} };

        // --- 頂点に中玉を配置 ---
        for (int k = 0; k < 5; k++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + vx[k];
            pEnemyShot->y = pEnemyShotSet->y + vy[k];
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotMediumBall[1]; // 黄
            pEnemyShot->margin = 240.0;
            pEnemyShot->param_d[0] = vx[k];
            pEnemyShot->param_d[1] = vy[k];
            pEnemyShot->param_d[2] = 0.0;
            pEnemyShot->param_i[0] = 0; // 中玉

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- 各辺に短レーザーを並べる ---
        for (int s = 0; s < 5; s++) {
            int a = conn[s][0];
            int b = conn[s][1];
            double dx = vx[b] - vx[a];
            double dy = vy[b] - vy[a];
            double segAng = atan2(dy, dx);

            for (int n = 0; n < LASER_NUM_PER_SEG; n++) {
                // 辺を等間隔に分割して中心位置を取る
                double t = (n + 0.5) / LASER_NUM_PER_SEG;
                double rx = vx[a] + dx * t;
                double ry = vy[a] + dy * t;

                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + rx;
                pEnemyShot->y = pEnemyShotSet->y + ry;
                pEnemyShot->muki = segAng;
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotLaser[3]; // シアン
                pEnemyShot->margin = 240.0;
                pEnemyShot->param_d[0] = rx;
                pEnemyShot->param_d[1] = ry;
                pEnemyShot->param_d[2] = segAng; // 初期相対向き
                pEnemyShot->param_i[0] = 1; // レーザー

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // --- 毎フレーム更新 ---
    // 中心を進行方向へ移動
    double spd = pEnemyShotSet->param_d[2];
    pEnemyShotSet->x += spd * cos(pEnemyShotSet->muki);
    pEnemyShotSet->y += spd * sin(pEnemyShotSet->muki);

    // 回転角更新
    int rotDir = pEnemyShotSet->param_i[0];
    double rotSpd = pEnemyShotSet->param_d[1];
    pEnemyShotSet->param_d[0] += rotDir * rotSpd;
    double rot = pEnemyShotSet->param_d[0];
    double c = cos(rot);
    double s = sin(rot);

    // 各弾の絶対座標・向きを再計算
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double rx = pShot->param_d[0];
        double ry = pShot->param_d[1];
        // 回転適用
        double nx = rx * c - ry * s;
        double ny = rx * s + ry * c;
        pShot->x = pEnemyShotSet->x + nx;
        pShot->y = pEnemyShotSet->y + ny;

        if (pShot->param_i[0] == 1) {
            // レーザーは向きも回転させる
            pShot->muki = pShot->param_d[2] + rot;
        }
        pShot = pShot->next;
    }
}

// 小玉全方位弾
static void ShotSmallAllRange(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        const int NUM = 16; // 全方位本数
        double base = pEnemyShotSet->muki; // 呼び出し側で少しバラけさせる用
        for (int i = 0; i < NUM; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = base + i * (2.0 * DX_PI / NUM);
            pEnemyShot->speed = 2.2;
            pEnemyShot->kind = img_enemyShotSmallBall[1]; // 黄
            pEnemyShot->margin = 20.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 単純等速直線運動
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体パターン
void EnemyPat_Gosoryu_Grok()
{
    static int set_count; // 五芒星セットの通し番号 (i)
    static int muki;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200;
        set_count = 0;
        muki = 1;
    }
    else {
        // 軽く左右に揺れる
        enemy.x += 0.6 * (double)muki;
        if (count % 180 == 90) muki *= -1;
        if (enemy.x < 120.0) { enemy.x = 120.0; muki = 1; }
        if (enemy.x > 360.0) { enemy.x = 360.0; muki = -1; }
    }

    // ---- 基本パターンA: 五芒星5way (長めの間隔) ----
    if (count >= 60 && (count - 60) % 160 == 0) {
        double aim = atan2(player.y - enemy.y, player.x - enemy.x);
        // 広角5way (合計約100°程度)
        const double spreads[5] = { -50.0, -25.0, 0.0, 25.0, 50.0 };

        for (int j = 0; j < 5; j++) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = ShotPentagram;
            pSet->x = enemy.x;
            pSet->y = enemy.y;
            pSet->muki = aim + spreads[j] * DX_PI / 180.0*1.2;
            pSet->kind = 0;
            pSet->alive = 300; // 長めに生存保証

            // 回転方向: (i + j) % 2
            pSet->param_i[0] = ((set_count + j) % 2 == 0) ? 1 : -1;
            pSet->param_d[0] = 0.0;                 // 現在回転角
            pSet->param_d[1] = 0.025/2;               // 回転速度
            pSet->param_d[2] = 1.6;                 // 進行速度

            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }
        set_count++;
    }

    // ---- 基本パターンB: 小玉全方位 (短めの間隔) ----
    if (count >= 40 && count % 28 == 0) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotSmallAllRange;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        // 少しランダムに位相をずらす
        pSet->muki = (GetRand(360) * DX_PI / 180.0);
        pSet->kind = 0;
        pSet->alive = 120;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}
