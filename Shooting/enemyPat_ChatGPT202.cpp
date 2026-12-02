// enemyPat_penrose.cpp
// ペンローズ・タイルをモチーフにした非周期・五回対称弾幕

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

static constexpr double PENROSE_PI = 3.14159265358979323846;
static constexpr double PENROSE_GOLDEN_ANGLE = 2.39996322972865332;
static constexpr double PENROSE_PHI = 1.61803398874989485;

// 弾を弾セットの末尾へ追加する。
static void PenroseAppendShot(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    pShot->margin = 240;
    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// タイル模様用の弾。param_d[0],[1] にセット中心からの相対座標を保存する。
static void PenroseAddLocalPoint(sEnemyShotSet* pSet, double x, double y, int image)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = pSet->param_d[2] + x;
    pShot->y = pSet->param_d[3] + y;
    pShot->muki = 0.0;
    pShot->speed = 0.0;
    pShot->kind = image;
    pShot->param_i[0] = 0; // 0: 回転・移動するタイル弾
    pShot->param_d[0] = x;
    pShot->param_d[1] = y;
    PenroseAppendShot(pSet, pShot);
}

// タイルの辺を小玉の連なりとして描く。終点は次の辺の始点に任せて重複を抑える。
static void PenroseAddLine(sEnemyShotSet* pSet,
    double x1, double y1, double x2, double y2,
    int image, double spacing)
{
    double dx = x2 - x1;
    double dy = y2 - y1;
    double length = sqrt(dx * dx + dy * dy);
    int steps = (int)(length / spacing);
    if (steps < 1) steps = 1;

    for (int i = 0; i < steps; i++) {
        double t = (double)i / (double)steps;
        PenroseAddLocalPoint(pSet, x1 + dx * t, y1 + dy * t, image);
    }
}

// 発射された後は独立して直進する弾。
static void PenroseAddMovingShot(sEnemyShotSet* pSet,
    double x, double y, double angle, double speed, int image)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = angle;
    pShot->speed = speed;
    pShot->kind = image;
    pShot->param_i[0] = 1; // 1: 独立して直進する弾
    PenroseAppendShot(pSet, pShot);
}

// level ごとに大きさと角度の異なる菱形タイルを作る。
// level 0,2 は太い菱形、level 1 は細い菱形。
static void PenroseGetTile(int level, int sector, double phase,
    double& x0, double& y0, double& x1, double& y1,
    double& x2, double& y2, double& x3, double& y3)
{
    static const double radius[3] = { 0.0, 88.0, 150.0 };
    static const double side[3] = { 68.0, 68.0 / PENROSE_PHI, 68.0 / (PENROSE_PHI * PENROSE_PHI) };
    static const double alpha[3] = { 72.0, 36.0, 72.0 };

    double theta = sector * (2.0 * PENROSE_PI / 5.0)
        + phase + level * PENROSE_GOLDEN_ANGLE;
    double half = alpha[level] * PENROSE_PI / 360.0;

    x0 = radius[level] * cos(theta + half);
    y0 = radius[level] * sin(theta + half);

    double ax = side[level] * cos(theta - half);
    double ay = side[level] * sin(theta - half);
    double bx = side[level] * cos(theta + half);
    double by = side[level] * sin(theta + half);

    x1 = x0 + ax;
    y1 = y0 + ay;
    x3 = x0 + bx;
    y3 = y0 + by;
    x2 = x1 + bx;
    y2 = y1 + by;
}

// 五回対称の菱形タイル群と、タイル同士を結ぶ星形の辺を生成する。
static void PenroseBuildTiles(sEnemyShotSet* pSet, double phase)
{
    double tile[3][5][4][2]{};

    for (int level = 0; level < 3; level++) {
        int edgeImage = (level == 1) ? img_enemyShotSmallBall[3] : img_enemyShotSmallBall[5];
        int vertexImage = (level == 1) ? img_enemyShotDiamond[3] : img_enemyShotDiamond[8];
        double spacing = (level == 0) ? 12.0 : ((level == 1) ? 10.0 : 9.0);
        spacing /= 2;

        for (int sector = 0; sector < 5; sector++) {
            double x0, y0, x1, y1, x2, y2, x3, y3;
            PenroseGetTile(level, sector, phase,
                x0, y0, x1, y1, x2, y2, x3, y3);

            tile[level][sector][0][0] = x0; tile[level][sector][0][1] = y0;
            tile[level][sector][1][0] = x1; tile[level][sector][1][1] = y1;
            tile[level][sector][2][0] = x2; tile[level][sector][2][1] = y2;
            tile[level][sector][3][0] = x3; tile[level][sector][3][1] = y3;

            PenroseAddLine(pSet, x0, y0, x1, y1, edgeImage, spacing);
            PenroseAddLine(pSet, x1, y1, x2, y2, edgeImage, spacing);
            PenroseAddLine(pSet, x2, y2, x3, y3, edgeImage, spacing);
            PenroseAddLine(pSet, x3, y3, x0, y0, edgeImage, spacing);

            // 菱形の頂点を菱形弾で強調する。
            PenroseAddLocalPoint(pSet, x0, y0, vertexImage);
            PenroseAddLocalPoint(pSet, x1, y1, vertexImage);
            PenroseAddLocalPoint(pSet, x2, y2, vertexImage);
            PenroseAddLocalPoint(pSet, x3, y3, vertexImage);
        }
    }

    // 黄金角だけ位相をずらしたタイル層同士を結び、規則的な格子にならない連結模様にする。
    for (int level = 0; level < 2; level++) {
        for (int sector = 0; sector < 5; sector++) {
            int nextSector = (sector + 1) % 5;
            PenroseAddLine(pSet,
                tile[level][sector][2][0], tile[level][sector][2][1],
                tile[level + 1][nextSector][0][0], tile[level + 1][nextSector][0][1],
                img_enemyShotSmallBall[8], 15.0);
        }
    }

    // 外周に五芒星を重ね、五回対称性を視認しやすくする。
    for (int sector = 0; sector < 5; sector++) {
        int nextSector = (sector + 2) % 5;
        PenroseAddLine(pSet,
            tile[2][sector][2][0], tile[2][sector][2][1],
            tile[2][nextSector][2][0], tile[2][nextSector][2][1],
            img_enemyShotSmallBall[8], 21.0);
    }
}

// タイル外周の五つの頂点から、現在の自機位置を狙う三方向弾を発射する。
static void PenroseEmitVolley(sEnemyShotSet* pSet, double phase,
    double rotation, double scale, double centerX, double centerY)
{
    for (int sector = 0; sector < 5; sector++) {
        double x0, y0, x1, y1, x2, y2, x3, y3;
        PenroseGetTile(2, sector, phase,
            x0, y0, x1, y1, x2, y2, x3, y3);

        double localX = x2 * scale;
        double localY = y2 * scale;
        double c = cos(rotation);
        double s = sin(rotation);
        double x = centerX + localX * c - localY * s;
        double y = centerY + localX * s + localY * c;

        double aim = atan2(player.y - y, player.x - x);
        double fan = 0.115;

        PenroseAddMovingShot(pSet, x, y, aim - fan, 2.85, img_enemyShotBullet[8]);
        PenroseAddMovingShot(pSet, x, y, aim, 2.45, img_enemyShotMediumOval[3]);
        PenroseAddMovingShot(pSet, x, y, aim + fan, 2.85, img_enemyShotBullet[8]);
    }
}

// タイル弾幕の更新関数。
static void ShotPenrose(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        int generation = pEnemyShotSet->kind;
        double phase = fmod(generation * PENROSE_GOLDEN_ANGLE, 2.0 * PENROSE_PI);

        pEnemyShotSet->param_d[0] = phase;                         // 初期位相
        pEnemyShotSet->param_d[1] = (generation % 2 == 0) ? 0.0065 : -0.0055; // 回転速度
        pEnemyShotSet->param_d[2] = pEnemyShotSet->x;              // 初期中心 X
        pEnemyShotSet->param_d[3] = pEnemyShotSet->y;              // 初期中心 Y
        pEnemyShotSet->param_d[4] = 0.72 + (generation % 3) * 0.04; // 下降速度

        PenroseBuildTiles(pEnemyShotSet, phase);
    }

    double phase = pEnemyShotSet->param_d[0];
    double rotation = phase + pEnemyShotSet->count * pEnemyShotSet->param_d[1];
    double scale = 1.0 + 0.035 * sin(pEnemyShotSet->count * 0.035);
    double centerX = pEnemyShotSet->param_d[2]
        + 15.0 * sin(pEnemyShotSet->count * 0.009 + phase);
    double centerY = pEnemyShotSet->param_d[3]
        + pEnemyShotSet->count * pEnemyShotSet->param_d[4];

    // タイル頂点から一定間隔で扇状弾を放ち、模様の隙間を狭める。
    if (pEnemyShotSet->count > 0 &&
        pEnemyShotSet->count <= 182 &&
        pEnemyShotSet->count % 52 == 26) {
        PenroseEmitVolley(pEnemyShotSet, phase, rotation, scale, centerX, centerY);
    }

    double c = cos(rotation);
    double s = sin(rotation);
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // タイル全体を回転・拡大縮小させながら下降させる。
            double localX = pShot->param_d[0] * scale;
            double localY = pShot->param_d[1] * scale;
            pShot->x = centerX + localX * c - localY * s;
            pShot->y = centerY + localX * s + localY * c;
        }
        else {
            // タイルから放たれた弾は独立して直進する。
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_PenroseTile_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 52.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        enemy.x = 240.0 + 105.0 * sin(count * 0.006);
        enemy.y = 52.0 + 8.0 * sin(count * 0.012);
    }

    // 新しいタイル群を重ねて発生させる。世代ごとに黄金角で位相をずらす。
    const int T = 125 * 4;
    if (count % T == 1) {
        StopAndPlaySoundMem(sound_enemyCharge);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPenrose;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 24.0;
        pEnemyShotSet->kind = (count - 1) / 125;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    if (count % T == 27) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);
    }
}
