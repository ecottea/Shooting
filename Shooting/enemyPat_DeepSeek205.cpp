// enemyPat_tmp_magicCircle.cpp
//
// 魔法陣モチーフ弾幕『反転詠唱・二重魔法陣』
// 既存の敵弾素材のみで、外周円・内周円・節点・ルーン風クラスタを表現する。
//
// 使用素材:
//   img_enemyShotSmallBall : 円周、螺旋、リング
//   img_enemyShotLargeBall : 外周の節点
//   img_enemyShotDiamond   : 内周のルーン風クラスタ
//   img_enemyShotBullet    : 放射線、狙い撃ち、発動リング
//
// count, pEnemyShotSet->count, pEnemyShot->count のインクリメント、
// 画面外の弾の消去はメインルーチン側で行うため、ここでは行わない。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

static const double MAGIC_R_OUT = 110.0; // 外周円半径
static const double MAGIC_R_IN = 64.0;  // 内周円半径

// 弾を1つ追加する
static sEnemyShot* AddShot(
    sEnemyShotSet* pSet,
    double x,
    double y,
    double muki,
    double speed,
    int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;

    return p;
}

// 中心(pSet->x, pSet->y)を基準に回転・固定配置する弾を追加する
// role:
//   0: 外周小丸弾
//   1: 内周小丸弾
//   2: 外周節点の大丸弾
//   3: 内周ルーン風クラスタ
//   5: 放射線用の固定弾
static void AddOrbitShot(
    sEnemyShotSet* pSet,
    int role,
    int kind,
    double radius,
    double angle,
    double omega)
{
    double x = pSet->x + radius * cos(angle);
    double y = pSet->y + radius * sin(angle);

    sEnemyShot* p = AddShot(pSet, x, y, 0.0, 0.0, kind);
    p->param_i[0] = role;
    p->muki=p->param_d[0] = angle;   // 現在角度
    p->param_d[1] = radius;  // 半径
    p->param_d[2] = omega;   // 1フレームあたりの角度変化 
}

// 魔法陣を初期生成する
static void SpawnMagicCircle(sEnemyShotSet* pSet)
{
    const double cx = pSet->x;
    const double cy = pSet->y;

    // 外周円：小丸弾を二重に配置
    for (int i = 0; i < 48*2; i++) {
        double a = 2.0 * DX_PI * i / 48.0/2;
        AddOrbitShot(pSet, 0, img_enemyShotSmallBall[3], MAGIC_R_OUT, a, 0.004);
    }
    for (int i = 0; i < 24*2; i++) {
        double a = 2.0 * DX_PI * i / 24.0/2;
        AddOrbitShot(pSet, 0, img_enemyShotSmallBall[6], MAGIC_R_OUT + 6.0, a, 0.004);
    }

    // 内周円：外周と逆回転
    for (int i = 0; i < 32*2; i++) {
        double a = 2.0 * DX_PI * i / 32.0/2;
        AddOrbitShot(pSet, 1, img_enemyShotSmallBall[5], MAGIC_R_IN, a, -0.006);
    }

    // 外周の8節点：大丸弾
    for (int i = 0; i < 8; i++) {
        double a = 2.0 * DX_PI * i / 8.0;
        AddOrbitShot(pSet, 2, img_enemyShotLargeBall[1], MAGIC_R_OUT, a, 0.004);
    }

    // 内周の6方向にルーン風クラスタを配置
    for (int i = 0; i < 6; i++) {
        double base = 2.0 * DX_PI * i / 6.0;
        for (int j = 0; j < 4; j++) {
            double off = (j - 1.5) * 0.035;
            double r = MAGIC_R_IN + ((j % 2) ? 6.0 : -6.0);
            AddOrbitShot(pSet, 3, img_enemyShotDiamond[5], r, base + off, -0.006);
        }
    }

    // 十字方向の放射線。隙間を空けて逃げ道にする
    for (int d = 0; d < 4; d++) {
        double a = d * DX_PI / 2.0;
        for (int k = 0; k < 4*2; k++) {
            double r = 25.0 + k * 20.0/2;
            AddOrbitShot(pSet, 5, img_enemyShotBullet[6], r, a, 0.0);
        }
    }
}

// 魔法陣弾幕本体
static void ShotMagicCircle(sEnemyShotSet* pSet)
{
    const double cx = pSet->x;
    const double cy = pSet->y;
    const int t = pSet->count;
    const int cyc = t % 480; // 8秒周期（60fps想定）

    // 0.0～2.0秒：魔法陣描画。周期ごとに再生成する
    if (cyc == 0) {
        SpawnMagicCircle(pSet);
    }

    // 2.0～6.0秒：詠唱フェーズ
    if (cyc >= 120 && cyc < 360) {
        // 節点からプレイヤー狙いの3Way
        if ((cyc - 120) % 30 == 0) {
            int idx = pSet->param_i[0]++ % 8;
            double a = 2.0 * DX_PI * idx / 8.0 + 0.004 * t;
            double sx = cx + MAGIC_R_OUT * cos(a);
            double sy = cy + MAGIC_R_OUT * sin(a);
            double base = atan2(player.y - sy, player.x - sx);

            for (int i = -1; i <= 1; i++) {
                sEnemyShot* p = AddShot(
                    pSet,
                    sx,
                    sy,
                    base + i * 0.15,
                    2.0,
                    img_enemyShotBullet[1]);
                p->param_i[0] = 4; // 通常移動
            }
            StopAndPlaySoundMem(sound_enemyShot_light);
        }

        // ルーン風クラスタから12Wayリング
        if ((cyc - 120) % 60 == 0) {
            double base = (pSet->param_i[1]++) * (DX_PI / 12.0);
            for (int i = 0; i < 12; i++) {
                double a = base + 2.0 * DX_PI * i / 12.0;
                sEnemyShot* p = AddShot(
                    pSet,
                    cx,
                    cy,
                    a,
                    1.1,
                    img_enemyShotSmallBall[5]);
                p->param_i[0] = 4;
            }
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }

        // 中央から低速スパイラル
        if ((cyc - 120) % 4 == 0) {
            double a = (pSet->param_i[2]++) * 0.37;
            sEnemyShot* p = AddShot(
                pSet,
                cx,
                cy,
                a,
                0.75,
                img_enemyShotSmallBall[4]);
            p->param_i[0] = 4;
        }
    }

    // 6.0秒：発動。外周を外へ、内周を内へ動かす
    if (cyc == 360) {
        sEnemyShot* q = pSet->pEnemyShotHead->next;
        while (q != pSet->pEnemyShotHead) {
            int role = q->param_i[0];

            if (role == 0 || role == 2) {
                // 外周・節点を外向きに展開
                q->param_i[0] = 6;
                q->muki = atan2(q->y - cy, q->x - cx);
                q->speed = (role == 2) ? 2.2 : 1.9;
            }
            else if (role == 1 || role == 3 || role == 5) {
                // 内周・ルーン・放射線を中心へ収縮
                q->param_i[0] = 8;
                q->muki = atan2(cy - q->y, cx - q->x);
                q->speed = 1.3;
            }

            q = q->next;
        }

        // 発動時の放射リング
        for (int i = 0; i < 24; i++) {
            double a = 2.0 * DX_PI * i / 24.0;
            sEnemyShot* p = AddShot(
                pSet,
                cx,
                cy,
                a,
                1.25,
                img_enemyShotBullet[5]);
            p->param_i[0] = 4;
        }

        StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    // 7.0秒：発動の余韻リング
    if (cyc == 420) {
        for (int i = 0; i < 16; i++) {
            double a = 2.0 * DX_PI * i / 16.0 + 0.1;
            sEnemyShot* p = AddShot(
                pSet,
                cx,
                cy,
                a,
                1.6,
                img_enemyShotSmallBall[1]);
            p->param_i[0] = 4;
        }
    }

    // 全弾更新
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        int role = p->param_i[0];

        if (role == 0 || role == 1 || role == 2 || role == 3 || role == 5) {
            // 魔法陣の円周上を回転、または固定配置
            p->param_d[0] += p->param_d[2];
            double a = p->param_d[0];
            double r = p->param_d[1];
            p->x = cx + r * cos(a);
            p->y = cy + r * sin(a);
        }
        else {
            // 通常移動
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
        }

        p = p->next;
    }
}

// 敵本体のパターン
void EnemyPat_MagicCircle_DeepSeek()
{
    static sEnemyShotSet* pMagicSet = nullptr;

    if (count == 1) {
        // 魔法陣全体が見えるように中央寄りへ配置
        enemy.x = 240.0;
        enemy.y = 150.0+50;
        enemy.maxHp = enemy.hp = 200;

        pMagicSet = new sEnemyShotSet;
        pMagicSet->count = 0;
        pMagicSet->patternFunc = ShotMagicCircle;
        pMagicSet->x = enemy.x;
        pMagicSet->y = enemy.y;
        pMagicSet->muki = 0.0;
        pMagicSet->kind = 0;
        pMagicSet->alive = 1000000; // 長期間動作させる

        pMagicSet->pEnemyShotHead = new sEnemyShot;
        pMagicSet->pEnemyShotHead->prev = pMagicSet->pEnemyShotHead;
        pMagicSet->pEnemyShotHead->next = pMagicSet->pEnemyShotHead;

        pMagicSet->prev = enemyShotSetHead.prev;
        pMagicSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pMagicSet;
        enemyShotSetHead.prev = pMagicSet;

        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else {
        // 敵が動く場合は魔法陣の中心も追従させる
        if (pMagicSet != nullptr) {
            pMagicSet->x = enemy.x;
            pMagicSet->y = enemy.y;
        }
    }
}