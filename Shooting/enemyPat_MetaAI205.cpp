// enemyPat_magicCircle.cpp
// 魔法陣モチーフの弾幕
// 敵本体の関数名は void EnemyPat_MagicCircle_MetaAI()

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 素材の選び方
// 外側・内側の円環 : 小玉 (2.5x2.5) 白(6) / シアン(3)
//   小さくて数が並んでも重く見えず、円の線として読みやすいため。
// 五角形 : 菱形弾 (4.5x2.5) マゼンタ(5)
//   角のある形が図形の辺として映えるため。
// 三角形 : 鱗弾 (4.0x3.0) 黄(1)
//   菱形弾と形・色を変えて、図形の層を区別するため。
// 発動の狙撃 : 銃弾 (5.0x2.0) 橙(8)
//   細くて速く見え、レーザー風の牽制として読みやすいため。
// 拡散 : 鱗弾 (4.0x3.0) シアン(3)
//   円環の上をなぞって広がる動きに合い、三角形と色で区別するため。
// ------------------------------------------------------------

// 弾セット生成の共通処理
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki, int kind, int alive)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;
    pEnemyShotSet->alive = alive;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    return pEnemyShotSet;
}

static void LinkShot(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pEnemyShot)
{
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// ------------------------------------------------------------
// 円環 : 中心の周りを回転し、一定時間後に外側へ散らばる
// pEnemyShotSet->param_i[0] : 弾数
// pEnemyShotSet->param_d[0] : 半径
// pEnemyShotSet->param_d[1] : 角速度 (+ / - で回転方向が変わる)
// pEnemyShotSet->param_i[1] : 色
// sEnemyShot->param_d[0] : 中心x (毎フレーム敵位置に更新)
// sEnemyShot->param_d[1] : 中心y
// sEnemyShot->param_d[2] : 現在の角度
// sEnemyShot->param_d[3] : 半径
// sEnemyShot->param_d[4] : 角速度
// sEnemyShot->param_i[0] : 散らばり開始済みか (0:回転中, 1:散らばり中)
// ------------------------------------------------------------
static void ShotMagicRing(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        int num = pEnemyShotSet->param_i[0]*2;
        double radius = pEnemyShotSet->param_d[0];
        double angVel = pEnemyShotSet->param_d[1];
        int color = pEnemyShotSet->param_i[1];

        for (int i = 0; i < num; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            double ang = 2.0 * DX_PI * (double)i / (double)num;
            pEnemyShot->x = pEnemyShotSet->x + radius * cos(ang);
            pEnemyShot->y = pEnemyShotSet->y + radius * sin(ang);
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.0;

            pEnemyShot->param_d[0] = pEnemyShotSet->x;
            pEnemyShot->param_d[1] = pEnemyShotSet->y;
            pEnemyShot->param_d[2] = ang;
            pEnemyShot->param_d[3] = radius;
            pEnemyShot->param_d[4] = angVel;

            pEnemyShot->kind = img_enemyShotSmallBall[color];
            LinkShot(pEnemyShotSet, pEnemyShot);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pEnemyShotSet->count < 300) {
            // 魔法陣の描画・維持中 : 敵を中心に回転
            pShot->param_d[0] = enemy.x;
            pShot->param_d[1] = enemy.y + 10.0;
            pShot->param_d[2] += pShot->param_d[4];
            pShot->x = pShot->param_d[0] + pShot->param_d[3] * cos(pShot->param_d[2]);
            pShot->y = pShot->param_d[1] + pShot->param_d[3] * sin(pShot->param_d[2]);
        }
        else {
            // 陣の崩壊 : その場の角度のまま外側へ散らばる
            if (pShot->param_i[0] == 0) {
                pShot->param_i[0] = 1;
                pShot->muki = pShot->param_d[2];
                // GetRand(x) は 0 以上 x 以下の x+1 種類を返す
                pShot->speed = 1.2 + GetRand(80) / 100.0;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 多角形 : 辺上に弾を並べ、剛体として回転させる
// pEnemyShotSet->param_i[0] : 頂点数 (3:三角形, 5:五角形)
// pEnemyShotSet->param_i[1] : 1辺あたりの分割数
// pEnemyShotSet->param_d[0] : 外接円の半径
// pEnemyShotSet->param_d[1] : 角速度
// pEnemyShotSet->param_i[2] : 弾種 (0:菱形弾, 1:鱗弾)
// pEnemyShotSet->param_i[3] : 色
// sEnemyShot の param は ShotMagicRing と同じ意味
// ------------------------------------------------------------
static void ShotMagicPolygon(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        int vertexNum = pEnemyShotSet->param_i[0];
        int divNum = pEnemyShotSet->param_i[1]*2;
        double radius = pEnemyShotSet->param_d[0];
        double angVel = pEnemyShotSet->param_d[1];
        int bulletType = pEnemyShotSet->param_i[2];
        int color = pEnemyShotSet->param_i[3];
        int total = vertexNum * divNum;

        for (int idx = 0; idx < total; idx++) {
            int edge = idx / divNum;
            int j = idx % divNum;
            double t = (double)j / (double)divNum;

            double a0 = -DX_PI / 2.0 + 2.0 * DX_PI * (double)edge / (double)vertexNum;
            double a1 = -DX_PI / 2.0 + 2.0 * DX_PI * (double)(edge + 1) / (double)vertexNum;
            double x0 = radius * cos(a0);
            double y0 = radius * sin(a0);
            double x1 = radius * cos(a1);
            double y1 = radius * sin(a1);
            double dx = x0 + (x1 - x0) * t;
            double dy = y0 + (y1 - y0) * t;
            double r = sqrt(dx * dx + dy * dy);
            double ang = atan2(dy, dx);

            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + dx;
            pEnemyShot->y = pEnemyShotSet->y + dy;
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.0;

            pEnemyShot->param_d[0] = pEnemyShotSet->x;
            pEnemyShot->param_d[1] = pEnemyShotSet->y;
            pEnemyShot->param_d[2] = ang;
            pEnemyShot->param_d[3] = r;
            pEnemyShot->param_d[4] = angVel;

            if (bulletType == 0) {
                pEnemyShot->kind = img_enemyShotDiamond[color];
            }
            else {
                pEnemyShot->kind = img_enemyShotScale[color];
            }
            LinkShot(pEnemyShotSet, pEnemyShot);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pEnemyShotSet->count < 300) {
            pShot->param_d[0] = enemy.x;
            pShot->param_d[1] = enemy.y + 10.0;
            pShot->param_d[2] += pShot->param_d[4];
            pShot->x = pShot->param_d[0] + pShot->param_d[3] * cos(pShot->param_d[2]);
            pShot->y = pShot->param_d[1] + pShot->param_d[3] * sin(pShot->param_d[2]);
        }
        else {
            if (pShot->param_i[0] == 0) {
                pShot->param_i[0] = 1;
                pShot->muki = pShot->param_d[2];
                pShot->speed = 1.2 + GetRand(80) / 100.0;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 発動 : 自機狙いの細い3方向弾
// ------------------------------------------------------------
static void ShotMagicAim(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        for (int i = -1; i <= 1; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki + (double)i * 0.12;
            pEnemyShot->speed = 2.2;

            pEnemyShot->kind = img_enemyShotBullet[8];
            LinkShot(pEnemyShotSet, pEnemyShot);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 拡散 : 中心から円環の上をなぞるように放射状に広がる
// ------------------------------------------------------------
static void ShotMagicExpand(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        int num = 24*2;
        // GetRand(x) は 0 以上 x 以下の x+1 種類を返す
        double baseAng = GetRand(360) / 180.0 * DX_PI;
        for (int i = 0; i < num; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            double ang = baseAng + 2.0 * DX_PI * (double)i / (double)num;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 1.0;

            pEnemyShot->kind = img_enemyShotScale[3];
            LinkShot(pEnemyShotSet, pEnemyShot);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体
// 1サイクル 360フレーム
//  0付近 : 外側の円環を描く
//  12付近 : 内側の円環を逆回転で描く
//  40付近 : 五角形を描く
//  52付近 : 三角形を逆回転で描く
//  150-270 : 陣完成として狙撃と拡散で攻撃
//  300以降 : 円環・多角形が崩れて外側へ散らばる
// ------------------------------------------------------------
void EnemyPat_MagicCircle_MetaAI()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+100;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += 0.35 * (double)muki;
        if (count % 180 == 90) muki *= -1;
    }

    int phase = (count - 1) % 240;
    double cx = enemy.x;
    double cy = enemy.y + 10.0;

    if (phase == 0) {
        sEnemyShotSet* pSet = CreateShotSet(ShotMagicRing, cx, cy, 0.0, 0, 380);
        pSet->param_i[0] = 36;
        pSet->param_d[0] = 115.0;
        pSet->param_d[1] = 0.008;
        pSet->param_i[1] = 6; // 白
    }

    if (phase == 12) {
        sEnemyShotSet* pSet = CreateShotSet(ShotMagicRing, cx, cy, 0.0, 0, 380);
        pSet->param_i[0] = 28;
        pSet->param_d[0] = 88.0;
        pSet->param_d[1] = -0.012;
        pSet->param_i[1] = 3; // シアン
    }

    if (phase == 40) {
        sEnemyShotSet* pSet = CreateShotSet(ShotMagicPolygon, cx, cy, 0.0, 0, 380);
        pSet->param_i[0] = 5; // 五角形
        pSet->param_i[1] = 6; // 1辺あたり6個
        pSet->param_d[0] = 68.0;
        pSet->param_d[1] = 0.015;
        pSet->param_i[2] = 0; // 菱形弾
        pSet->param_i[3] = 5; // マゼンタ
    }

    if (phase == 52) {
        sEnemyShotSet* pSet = CreateShotSet(ShotMagicPolygon, cx, cy, 0.0, 0, 380);
        pSet->param_i[0] = 3; // 三角形
        pSet->param_i[1] = 6;
        pSet->param_d[0] = 50.0;
        pSet->param_d[1] = -0.02;
        pSet->param_i[2] = 1; // 鱗弾
        pSet->param_i[3] = 1; // 黄
    }

    if (phase >= 150 && phase < 270 && phase % 20 == 0) {
        double aim = atan2(player.y - cy, player.x - cx);
        CreateShotSet(ShotMagicAim, cx, cy, aim, 0, 60);
    }

    if (phase >= 170 && phase < 270 && phase % 30 == 0) {
        CreateShotSet(ShotMagicExpand, cx, cy, 0.0, 0, 60);
    }
}