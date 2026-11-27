// enemyPat_Tmp.cpp
// 蒲公英符『綿毛の風渡り』
// 敵本体の関数名: void EnemyPat_Dandelion_DeepSeek()

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾を1つ追加するヘルパー
static sEnemyShot* AddEnemyShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->count = 0;
    p->margin = 20.0;
    for (int i = 0; i < 16; i++) {
        p->param_i[i] = 0;
        p->param_d[i] = 0.0;
    }
    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// タンポポ弾幕本体
static void ShotDandelion(sEnemyShotSet* pSet)
{
    const int CYCLE = 720/2; // 12秒周期
    int t = pSet->count % CYCLE;

    // ループごとに花の回転オフセットを30°ずらす
    if (t == 0 && pSet->count > 0) {
        pSet->param_d[0] += DX_PI / 6.0;
    }

    // ============================================================
    // 弾の生成
    // ============================================================

    // ---- 茎（0～150フレーム） ----
    if (t < 150 && t % 5 == 0) {
        double x = enemy.x + sin(t * 0.1) * 6.0;
        double y = enemy.y + 10.0;
        sEnemyShot* p = AddEnemyShot(pSet, x, y, DX_PI / 2.0, 1.2, img_enemyShotSmallBall[2]); // 緑の小玉
        p->param_i[0] = 0; // 茎
        if (t == 0) StopAndPlaySoundMem(sound_enemyShot_light);
    }

    // ---- 葉（t == 60 で一度だけ） ----
    if (t == 60/2) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        double baseX = enemy.x;
        double baseY = enemy.y + 90.0;
        for (int side = -1; side <= 1; side += 2) {
            for (int i = 0; i < 6; i++) {
                double angleDeg = 35.0 + i * 7.0; // 35°～70°
                double muki = DX_PI / 2.0 + side * (angleDeg * DX_PI / 180.0);
                sEnemyShot* p = AddEnemyShot(pSet, baseX, baseY, muki, 1.0, img_enemyShotLaser[2]); // 緑の短レーザー
                p->param_i[0] = 1; // 葉
                p->param_d[0] = side * 0.005; // 角速度
                p->param_d[1] = 0.985;        // 減速係数
            }
        }
    }

    // ---- 花（t == 150 で一度だけ） ----
    if (t == 150/2) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        // 花の中心
        sEnemyShot* center = AddEnemyShot(pSet, enemy.x, enemy.y, 0.0, 0.0, img_enemyShotLargeBall[1]); // 黄色の大玉
        center->param_i[0] = 2; // 花の中心
        // 花びら12枚
        for (int i = 0; i < 12; i++) {
            sEnemyShot* p = AddEnemyShot(pSet, enemy.x, enemy.y, 0.0, 0.0, img_enemyShotLargeBall[1]);
            p->param_i[0] = 3; // 花びら
            p->param_i[1] = i;
            p->param_d[0] = 40.0; // 半径
            p->param_d[1] = 0.01; // 角速度
        }
    }

    // ---- 綿毛（300～540フレーム、24フレームごと） ----
    if (t >= 300/2 && t < 540/2 && (t - 300/2) % (24/2) == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        int n = (t - 300) / 24;
        double offset = (n % 2) * (15.0 * DX_PI / 180.0);
        for (int i = 0; i < 12*2; i++) {
            double angle = i * (DX_PI / 6.0/2) + offset + pSet->param_d[0] + (t - 150) * 0.01;
            double px = enemy.x + cos(angle) * 40.0;
            double py = enemy.y + sin(angle) * 40.0;
            sEnemyShot* p = AddEnemyShot(pSet, px, py, angle, 2.2, img_enemyShotSmallBall[6]); // 白の小玉
            p->param_i[0] = 4; // 綿毛
            // 角速度 ±0.2～0.4 rad/s → rad/frame
            double angular = (0.2 + GetRand(200) / 1000.0) / 60.0;
            if (GetRand(1) == 0) angular = -angular;
            p->param_d[0] = angular;
        }
    }

    // ---- プレイヤー狙いの針弾（300～540フレーム、72フレームごと） ----
    if (t >= 300/2 && t < 540/2 && (t - 300/2) % (72/2) == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        int num = GetRand(2) + 1; // 1～3本
        for (int i = 0; i < num; i++) {
            double baseAngle = atan2(player.y - enemy.y, player.x - enemy.x);
            double muki = baseAngle + (GetRand(20) - 10) * 0.01;
            sEnemyShot* p = AddEnemyShot(pSet, enemy.x, enemy.y, muki, 2.5, img_enemyShotLaser[6]); // 白の短レーザー
            p->param_i[0] = 5; // 狙い針
            p->margin = 80;
        }
    }

    // ---- 風渡り（t == 540 で花を放出、綿毛を加速） ----
    if (t == 540/2) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);
        sEnemyShot* p = pSet->pEnemyShotHead->next;
        while (p != pSet->pEnemyShotHead) {
            if (p->param_i[0] == 2 || p->param_i[0] == 3) {
                // 花の弾
                if (p->param_i[0] == 3) {
                    // 花びら：現在の角度を計算して外側へ
                    double angle = p->param_i[1] * (DX_PI / 6.0) + pSet->param_d[0] + (t - 150) * p->param_d[1];
                    p->muki = angle;
                    p->speed = 1.5;
                }
                else {
                    // 中心
                    p->muki = (GetRand(359) / 180.0) * DX_PI;
                    p->speed = 0.5;
                }
                p->param_i[0] = 6; // 放出花
            }
            else if (p->param_i[0] == 4) {
                // 綿毛を加速モードに
                p->param_i[2] = 1;
            }
            p = p->next;
        }
    }

    // ---- 短い茎の再生成（600～660フレーム） ----
    if (t >= 600/2 && t < 660/2 && t % 5 == 0) {
        double x = enemy.x + sin(t * 0.1) * 6.0;
        double y = enemy.y + 10.0;
        sEnemyShot* p = AddEnemyShot(pSet, x, y, DX_PI / 2.0, 1.2, img_enemyShotSmallBall[2]);
        p->param_i[0] = 0;
    }

    // ============================================================
    // 弾の移動更新
    // ============================================================
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        switch (p->param_i[0]) {
        case 0: // 茎
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            break;

        case 1: // 葉
            p->speed *= p->param_d[1];
            p->muki += p->param_d[0];
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            break;

        case 2: // 花の中心（敵に追従）
            p->x = enemy.x;
            p->y = enemy.y;
            break;

        case 3: { // 花びら
            double radius = 40.0;
            if (t >= 150 && t < 300) {
                radius += 10.0 * sin((t - 150) / 150.0 * DX_PI);
            }
            double angle = p->param_i[1] * (DX_PI / 6.0) + pSet->param_d[0] + (t - 150) * p->param_d[1];
            p->x = enemy.x + cos(angle) * radius;
            p->y = enemy.y + sin(angle) * radius;
            break;
        }

        case 4: // 綿毛
            if (p->count >= 30) {
                p->speed *= 0.97;
                if (p->speed < 0.5) p->speed = 0.5;
            }
            if (p->param_i[2] == 1) {
                p->speed += 0.05; // 風渡りで加速
            }
            p->muki += p->param_d[0];
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            break;

        case 5: // 狙い針
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            break;

        case 6: // 放出花
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            break;
        }
        p = p->next;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_Dandelion_DeepSeek()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+50;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }

    // 敵の左右移動
    enemy.x += 0.98 * (double)muki;
    if (count % 120 == 60) muki *= -1;

    // 弾幕セットを1つだけ生成（永続）
    if (count == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotDandelion;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0.0;
        pSet->kind = 0;
        pSet->alive = 1000000; // 実質永続
        pSet->param_i[0] = 0;
        pSet->param_d[0] = 0.0; // 花の回転オフセット

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}