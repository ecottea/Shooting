// enemyPat_polygraph.cpp
// 反応「妖怪ポリグラフ」
//
// こいしを中心に8本のレーザーを反時計回りに回転させ、
// そのレーザー上の「こいしと自機の距離」に相当する位置へ米粒弾を設置する。
// 自機が内外へ大きく移動すると、設置弾の軌跡に隙間が生まれる。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：反応「妖怪ポリグラフ」
static void ShotPolygraph(sEnemyShotSet* pEnemyShotSet)
{
    const int LASER_COUNT = 8;
    const int LASER_SEGMENTS = 2+5;
    const int LASER_SHOT_COUNT = LASER_COUNT * LASER_SEGMENTS;

    const double LASER_SEGMENT_LENGTH = 64.0;
    const double BULLET_INTERVAL = 6.0;
    const int START_DELAY = 40-40;
    const int ROTATION_DURATION = 500;

    sEnemyShot* pEnemyShot;

    // 最初の呼び出しで、8方向×2本の短レーザーを生成する。
    // 64x4の短レーザーを連結し、各方向に約128pxのレーザーを作る。
    if (pEnemyShotSet->count == 0) {
        for (int i = 0; i < LASER_SHOT_COUNT; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotLaser[0]; // 赤色の短レーザー
            pEnemyShot->param_i[0] = 1;               // レーザー識別用
            pEnemyShot->param_i[1] = i / LASER_SEGMENTS; // 方向番号
            pEnemyShot->param_i[2] = i % LASER_SEGMENTS; // 中心からの段数

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // レーザーを反時計回りに回転させる。
    // DXLibの画面座標はY軸が下向きなので、角度を減らすと反時計回りになる。
    int rotationFrame = pEnemyShotSet->count - START_DELAY;
    if (rotationFrame < 0) rotationFrame = 0;
    if (rotationFrame > ROTATION_DURATION) rotationFrame = ROTATION_DURATION;

    // 徐々に加速する。2周程度で十分な設置弾の軌跡ができる速度にする。
    double rotateSpeed = 0.008 + 0.000068 * rotationFrame;
    if (rotateSpeed > 0.042) rotateSpeed = 0.042;
    pEnemyShotSet->param_d[0] -= rotateSpeed/3;

    // 先頭の16個はレーザーとして使い、毎フレーム位置と向きを更新する。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 1) {
            int direction = pShot->param_i[1];
            int segment = pShot->param_i[2];
            double angle = pEnemyShotSet->param_d[0] + direction * DX_PI / 4.0;
            double distance = LASER_SEGMENT_LENGTH * (segment + 0.5);

            pShot->x = pEnemyShotSet->x + distance * cos(angle);
            pShot->y = pEnemyShotSet->y + distance * sin(angle);
            pShot->muki = angle;
        }
        pShot = pShot->next;
    }

    // 開始直後は予告時間を設け、その後は約2周分だけ設置弾を生成する。
    // 自機とボスの距離を半径として、8本のレーザー上に停止弾を置く。
    if (pEnemyShotSet->count >= START_DELAY &&
        rotationFrame < ROTATION_DURATION &&
        pEnemyShotSet->count % (int)BULLET_INTERVAL == 0) {

        double dx = player.x - pEnemyShotSet->x;
        double dy = player.y - pEnemyShotSet->y;
        double radius = sqrt(dx * dx + dy * dy);

        if (pEnemyShotSet->count == START_DELAY + 2) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }

        for (int i = 0; i < LASER_COUNT; i++) {
            double angle = pEnemyShotSet->param_d[0] + i * DX_PI / 4.0;

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + radius * cos(angle);
            pEnemyShot->y = pEnemyShotSet->y + radius * sin(angle);
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 0.0; // 設置弾なので移動させない
            pEnemyShot->kind = img_enemyShotBullet[0]; // 赤色の細い米粒弾

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }
}

// 敵本体のパターン
void EnemyPat_YoukaiPolygraph_ChatGPT()
{
    if (count == 1) {
        // ゲーム画面は480x480
        enemy.x = 240.0;
        enemy.y = 80.0+150;
        enemy.maxHp = enemy.hp = 200-50; // 200から変更しないこと

        StopAndPlaySoundMem(sound_enemyCharge);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPolygraph;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->param_d[0] = -DX_PI / 16.0; // 初期角度を少しずらす
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
