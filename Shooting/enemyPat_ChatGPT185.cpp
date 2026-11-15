#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
//  砂かけ婆「砂塵旋風・目潰し地獄」
//  小玉・鱗弾で砂粒、中玉・大玉で砂塊、螺旋移動で砂嵐を表現する。
// ------------------------------------------------------------

static void PlaySandSound(int sound)
{
    if (CheckSoundMem(sound)) StopSoundMem(sound);
    PlaySoundMem(sound, DX_PLAYTYPE_BACK);
}

// 弾セットを作成して、メインルーチンが管理するリストへ追加する。
static sEnemyShotSet* CreateSandShotSet(
    sEnemyShotSet::PatternFunc patternFunc,
    double x, double y,
    int kind = 0,
    int alive = 180)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = patternFunc;
    pSet->x = x;
    pSet->y = y;
    pSet->kind = kind;
    pSet->alive = alive;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;

    return pSet;
}

// 弾をセット内のリストへ追加する。
// count のインクリメントや画面外弾の削除はメインルーチンに任せる。
static sEnemyShot* AddSandShot(
    sEnemyShotSet* pSet,
    double x, double y,
    double muki, double speed,
    int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->margin = 240;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;

    return pShot;
}

// 砂粒を扇状にばらまく。わずかな旋回を加えて、砂嵐らしい広がりにする。
static void ShotSandFan(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        PlaySandSound(sound_enemyShot_medium);

        const double baseAngle = atan2(player.y - pSet->y, player.x - pSet->x);
        for (int i = -10; i <= 10; i++) {
            const double angle = baseAngle + i * 0.065;
            const int color = (i % 2 == 0) ? 8 : 1; // 橙・黄
            const int absIndex = (i < 0) ? -i : i;
            const double speed = 2.0 + (10 - absIndex) * 0.055;

            int image;
            if (i % 5 == 0) {
                image = img_enemyShotScale[color];
            }
            else {
                image = img_enemyShotSmallBall[color];
            }

            sEnemyShot* pShot = AddSandShot(
                pSet, pSet->x, pSet->y,
                angle, speed, image);

            // 左右で逆向きに少しだけ曲げる。
            pShot->param_d[0] = (i < 0) ? -0.0018 : 0.0018;
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->muki += pShot->param_d[0];
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 砂の塊をプレイヤー方向へ投げつける。中央には大きな砂塊を混ぜる。
static void ShotSandClump(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        PlaySandSound(sound_enemyShot_heavy);

        const double baseAngle = atan2(player.y - pSet->y, player.x - pSet->x);
        for (int i = -3; i <= 3; i++) {
            const double angle = baseAngle + i * 0.095;
            const int absIndex = (i < 0) ? -i : i;
            const double speed = 2.5 + (3 - absIndex) * 0.12;
            int image;

            if (i == 0) {
                image = img_enemyShotLargeBall[8]; // 大きな橙色の砂塊
            }
            else if (i % 2 == 0) {
                image = img_enemyShotMediumOval[1]; // 黄土色の楕円状の塊
            }
            else {
                image = img_enemyShotMediumBall[8];
            }

            sEnemyShot* pShot = AddSandShot(
                pSet, pSet->x, pSet->y,
                angle, speed, image);
            // 楕円弾の向きを進行方向に合わせる。
            pShot->muki = angle;
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 固定された渦の中心を軸に、砂粒が螺旋を描きながら外側へ広がる。
// pSet->kind が正なら時計回り、負なら反時計回り。
static void ShotSandVortex(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        if (pSet->kind > 0) PlaySandSound(sound_enemyShot_extreme);

        const double spin = (pSet->kind >= 0) ? 0.047 : -0.047;
        for (int i = 0; i < 20; i++) {
            const double angle = DX_PI * 2.0 * i / 20.0;
            const int color = (i % 2 == 0) ? 8 : 1;
            const int image = (i % 4 == 0)
                ? img_enemyShotScale[color]
                : img_enemyShotSmallBall[color];

            const double radius = 7.0;
            sEnemyShot* pShot = AddSandShot(
                pSet,
                pSet->x + radius * cos(angle),
                pSet->y + radius * sin(angle),
                angle, 0.0, image);

            // param_d: 渦の中心X/Y、初期角度、回転速度、初期半径、半径の増加量
            pShot->param_d[0] = pSet->x;
            pShot->param_d[1] = pSet->y;
            pShot->param_d[2] = angle;
            pShot->param_d[3] = spin/3;
            pShot->param_d[4] = radius;
            pShot->param_d[5] = 1.15;
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const double age = (double)pShot->count;
        const double angle = pShot->param_d[2] + pShot->param_d[3] * age;
        const double radius = pShot->param_d[4] + pShot->param_d[5] * age;
        const double spin = pShot->param_d[3];

        pShot->x = pShot->param_d[0] + radius * cos(angle);
        pShot->y = pShot->param_d[1] + radius * sin(angle);
        // 鱗弾の長軸を螺旋の接線方向へ向ける。
        pShot->muki = angle + ((spin >= 0.0) ? DX_PI * 0.5 : -DX_PI * 0.5);

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  敵本体の弾幕パターン
// ------------------------------------------------------------
void EnemyPat_SunakakeBaBa_ChatGPT()
{
    static int moveDirection;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 42.0;
        enemy.maxHp = enemy.hp = 200; // 変更しないこと
        moveDirection = 1;
    }
    else {
        enemy.x += 0.82 * (double)moveDirection;
        if (count % 150 == 75) moveDirection *= -1;
    }

    // 600フレーム周期で、砂嵐・砂塊・複数の渦を繰り返す。
    const int phase = count % 600;

    // 前半と後半は、プレイヤーを狙った砂粒の扇状散布。
    if ((phase < 240 || phase >= 390) && phase % 24 == 1) {
        CreateSandShotSet(ShotSandFan, enemy.x, enemy.y + 10.0, 0, 180);
    }

    // 扇状弾幕に大きな砂塊を混ぜ、プレイヤー周辺へ圧力をかける。
    if ((phase < 240 && phase % 72 == 13) ||
        (phase >= 390 && phase % 96 == 13)) {
        CreateSandShotSet(ShotSandClump, enemy.x, enemy.y + 10.0, 0, 180);
    }

    // 渦の発生を予告してから、画面内に3つの砂嵐を作る。
    if (phase == 240) {
        PlaySandSound(sound_enemyCharge);
    }
    if (phase == 270) {
        CreateSandShotSet(ShotSandVortex, 90.0, 185.0, 1, 300);
    }
    if (phase == 288) {
        CreateSandShotSet(ShotSandVortex, 240.0, 235.0, -1, 300);
    }
    if (phase == 306) {
        CreateSandShotSet(ShotSandVortex, 390.0, 185.0, 1, 300);
    }
}
