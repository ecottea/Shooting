#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾を弾セットのリストへ追加する。
// count の更新や画面外の弾の削除はメインルーチン側に任せる。
static void AddMasterSparkShot(sEnemyShotSet* pSet,
    double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->margin = 80;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// 弾セットを作成して、敵弾セットのリストへ追加する。
static sEnemyShotSet* CreateMasterSparkShotSet(
    double x, double y, double muki,
    sEnemyShotSet::PatternFunc patternFunc, int kind)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = muki;
    pSet->patternFunc = patternFunc;
    pSet->kind = kind;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;

    return pSet;
}

static void PlayMasterSparkSound(int sound)
{
    if (CheckSoundMem(sound)) StopSoundMem(sound);
    PlaySoundMem(sound, DX_PLAYTYPE_BACK);
}

// 基本パターンA：短レーザー弾を敷き詰めた極太レーザー。
// レーザー弾を進行方向と垂直な方向へ並べ、さらに進行方向にも重ねることで、
// 専用素材を使わずに幅の広い帯状のレーザーを再現する。
static void ShotMasterSparkLaser(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        const double forwardX = cos(pSet->muki);
        const double forwardY = sin(pSet->muki);
        const double sideX = -forwardY;
        const double sideY = forwardX;

        const int laneCount = 65;
        const int rowCount = 9;
        const double lanePitch = 4.0;
        const double rowPitch = 48.0;
        const double speed = 3.2;

        for (int row = 0; row < rowCount; row++) {
            const double longitudinal = 24.0 + row * rowPitch;

            for (int lane = 0; lane < laneCount; lane++) {
                const double lateral = (lane - (laneCount - 1) * 0.5) * lanePitch;
                const double x = pSet->x + forwardX * longitudinal + sideX * lateral;
                const double y = pSet->y + forwardY * longitudinal + sideY * lateral;

                AddMasterSparkShot(pSet, x, y, pSet->muki,
                    speed, img_enemyShotLaser[1]); // 黄色の短レーザー弾
            }
        }
    }
    else {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }
}

// 基本パターンB/C：ボスを中心とする全方位中玉弾。
// kind が 0 なら低速・橙色、1 なら高速・マゼンタ色。
static void ShotMasterSparkRadial(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        const bool fast = (pSet->kind == 1);
        const int bulletCount = fast ? 32 : 24;
        const double speed = fast ? 4.8 : 1.65;
        const int color = fast ? 5 : 8;
        const double rotation = count * (fast ? 0.013 : 0.004);
        const int image = img_enemyShotMediumBall[color];

        for (int i = 0; i < bulletCount; i++) {
            const double angle = 2.0 * DX_PI * i / bulletCount + rotation;
            AddMasterSparkShot(pSet, pSet->x, pSet->y,
                angle, speed, image);
        }
    }
    else {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }
}

// 恋符「マスタースパーク」
void EnemyPat_MasterSpark_ChatGPT()
{
    static double muki;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200;
    }
    else {
        // ゆっくり左右へ移動し、レーザーの狙い方向に変化を付ける。
        enemy.x = 240.0 + 55.0 * sin(count * 0.008);
    }

    // 基本パターンA：長い予告の後、自機狙いの極太レーザーを発射。
    if (count % 360 == 90-20) {
        PlayMasterSparkSound(sound_enemyCharge);
        const double x = enemy.x;
        const double y = enemy.y + 10.0;
        muki = atan2(player.y - y, player.x - x);
    }
    if (count % 360 == 120) {
        const double x = enemy.x;
        const double y = enemy.y + 10.0;
        //const double muki = atan2(player.y - y, player.x - x);

        PlayMasterSparkSound(sound_enemyShot_extreme);
        CreateMasterSparkShotSet(x, y, muki, ShotMasterSparkLaser, 0);
    }

    // 基本パターンB：短い間隔で低速の全方位弾を撃ち続ける。
    if (count % 42 == 1) {
        const double x = enemy.x;
        const double y = enemy.y + 10.0;

        PlayMasterSparkSound(sound_enemyShot_medium);
        CreateMasterSparkShotSet(x, y, 0.0, ShotMasterSparkRadial, 0);
    }

    // 基本パターンC：長めの間隔で高速の全方位弾を撃つ。
    if (count % 150 == 76) {
        const double x = enemy.x;
        const double y = enemy.y + 10.0;

        PlayMasterSparkSound(sound_enemyShot_heavy);
        CreateMasterSparkShotSet(x, y, 0.0, ShotMasterSparkRadial, 1);
    }
}
