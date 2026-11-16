#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾セットを新規作成してリンクリストへ追加
static sEnemyShotSet* NewEnemyShotSet(double x, double y, double muki, sEnemyShotSet::PatternFunc func)
{
    sEnemyShotSet* p = new sEnemyShotSet;

    p->count = 0;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->patternFunc = func;
    p->alive = 60;

    p->pEnemyShotHead = new sEnemyShot;
    p->pEnemyShotHead->prev = p->pEnemyShotHead;
    p->pEnemyShotHead->next = p->pEnemyShotHead;

    p->prev = enemyShotSetHead.prev;
    p->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = p;
    enemyShotSetHead.prev = p;

    return p;
}

// 弾を1個追加
static sEnemyShot* AddEnemyShot(
    sEnemyShotSet* set,
    double x,
    double y,
    double muki,
    double speed,
    int kind,
    double margin)
{
    sEnemyShot* p = new sEnemyShot;

    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->margin = margin;
    p->count = 0;

    p->prev = set->pEnemyShotHead->prev;
    p->next = set->pEnemyShotHead;
    set->pEnemyShotHead->prev->next = p;
    set->pEnemyShotHead->prev = p;

    return p;
}

// 基本パターンA：五芒星
// 1つの sEnemyShotSet が1つの五芒星を担当する
static void ShotFiveStar(sEnemyShotSet* pEnemyShotSet)
{
    const double PI = DX_PI;
    const double LINE_LEN = 300.0;
    const int LASER_NUM = 6;
    const int LASER_COLOR = 3; // シアン
    const int BALL_COLOR = 1;  // 黄

    // 五芒星の線分長が約300になる外接円半径
    const double R = LINE_LEN / (2.0 * sin(2.0 * PI / 5.0));

    if (pEnemyShotSet->count == 0) {
        double vx[5], vy[5];

        // 五芒星の5頂点
        for (int k = 0; k < 5; k++) {
            double ang = pEnemyShotSet->muki + k * 2.0 * PI / 5.0;
            vx[k] = R * cos(ang);
            vy[k] = R * sin(ang);
        }

        // 5本の線分をレーザーで構成
        for (int k = 0; k < 5; k++) {
            int k2 = (k + 2) % 5;

            double ax = vx[k];
            double ay = vy[k];
            double bx = vx[k2];
            double by = vy[k2];

            double segMuki = atan2(by - ay, bx - ax);

            for (int s = 0; s < LASER_NUM; s++) {
                double t = (s + 0.5) / (double)LASER_NUM;
                double lx = ax + (bx - ax) * t;
                double ly = ay + (by - ay) * t;

                sEnemyShot* shot = AddEnemyShot(
                    pEnemyShotSet,
                    pEnemyShotSet->x + lx,
                    pEnemyShotSet->y + ly,
                    segMuki,
                    0.0,
                    img_enemyShotLaser[LASER_COLOR],
                    240.0);

                // 五芒星中心からの局所座標と線分角度を保存
                shot->param_d[0] = lx;
                shot->param_d[1] = ly;
                shot->param_d[2] = segMuki;
                shot->param_i[0] = 0; // レーザー
            }
        }

        // 頂点に中玉
        for (int k = 0; k < 5; k++) {
            sEnemyShot* shot = AddEnemyShot(
                pEnemyShotSet,
                pEnemyShotSet->x + vx[k],
                pEnemyShotSet->y + vy[k],
                0.0,
                0.0,
                img_enemyShotMediumBall[BALL_COLOR],
                240.0);

            shot->param_d[0] = vx[k];
            shot->param_d[1] = vy[k];
            shot->param_d[2] = 0.0;
            shot->param_i[0] = 1; // 中玉
        }
    }

    // 五芒星全体の自転
    pEnemyShotSet->param_d[0] += pEnemyShotSet->param_d[1];

    // 五芒星中心の移動
    pEnemyShotSet->x += pEnemyShotSet->param_d[3];
    pEnemyShotSet->y += pEnemyShotSet->param_d[4];

    double rot = pEnemyShotSet->param_d[0];
    double ca = cos(rot);
    double sa = sin(rot);

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double lx = pShot->param_d[0];
        double ly = pShot->param_d[1];

        pShot->x = pEnemyShotSet->x + lx * ca - ly * sa;
        pShot->y = pEnemyShotSet->y + lx * sa + ly * ca;
        pShot->muki = pShot->param_d[2] + rot;
        pShot->speed = 0.0;

        pShot = pShot->next;
    }
}

// 基本パターンB：小玉全方位弾
static void ShotOmniSmall(sEnemyShotSet* pEnemyShotSet)
{
    const double PI = DX_PI;
    const int NUM = 24;
    const int COLOR = 4; // 青

    if (pEnemyShotSet->count == 0) {
        for (int k = 0; k < NUM; k++) {
            double ang = 2.0 * PI * k / (double)NUM;
            double speed = 1.6 + GetRand(80) / 100.0; // 1.6～2.4

            AddEnemyShot(
                pEnemyShotSet,
                pEnemyShotSet->x,
                pEnemyShotSet->y,
                ang,
                speed,
                img_enemyShotSmallBall[COLOR],
                20.0);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Gosoryu_DeepSeek()
{
    static int moveDir;
    static int pentagramGroup;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しない

        moveDir = 1;
        pentagramGroup = 0;
    }
    else {
        enemy.x += 0.98 * (double)moveDir;
        if (count % 120 == 60) {
            moveDir *= -1;
        }
    }

    // 基本パターンA：長めの間隔で五芒星を自機狙い5way
    if (count % 200 == 1) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        double baseAim = atan2(
            player.y - (enemy.y + 10.0),
            player.x - enemy.x);

        // 5wayの広角：-40°, -20°, 0°, +20°, +40°
        const double SPREAD = 20.0 / 180.0 * DX_PI*2;

        for (int j = 0; j < 5; j++) {
            double ang = baseAim + (j - 2) * SPREAD;

            sEnemyShotSet* set = NewEnemyShotSet(
                enemy.x,
                enemy.y + 10.0,
                ang,
                ShotFiveStar);

            set->alive = 360;

            // param_d[0] : 自転角
            // param_d[1] : 自転速度
            // param_d[3] : 中心移動vx
            // param_d[4] : 中心移動vy
            set->param_d[0] = 0.0;

            double dir = ((pentagramGroup + j) % 2 == 0) ? 1.0 : -1.0;
            set->param_d[1] = dir * 0.018;

            set->param_d[3] = cos(ang) * 1.2*1.5;
            set->param_d[4] = sin(ang) * 1.2*1.5;

            set->param_i[0] = pentagramGroup;
            set->param_i[1] = j;
        }

        pentagramGroup++;
    }

    // 基本パターンB：短めの間隔で小玉全方位弾
    if (count % 15 == 1) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        sEnemyShotSet* set = NewEnemyShotSet(
            enemy.x,
            enemy.y + 10.0,
            0.0,
            ShotOmniSmall);

        set->alive = 300;
    }
}