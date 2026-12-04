// enemyPat_hiiro_no_akumu.cpp
// 夢符「緋色の圧迫悪夢」

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 難易度設定
// Hard   : 10 way
// Lunatic: 12 way
// このファイルは Lunatic 相当を初期設定としている。
// Hard 相当にする場合は 12 を 10 に変更する。
// ------------------------------------------------------------
static constexpr int SHOT_WAY = 12;
static constexpr int SHOT_INTERVAL = 26+13;
static constexpr double SHOT_RADIUS = 112.0;
static constexpr double SHOT_SPEED = 2.15;

// 自機の周囲に米粒弾を配置し、発射時点の自機位置へ向けて飛ばす。
// 画面外に生成された弾の消去はメインルーチンに任せる。
static void ShotHiiroPressure(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        const int way = pEnemyShotSet->param_i[0];
        const double radius = pEnemyShotSet->param_d[0];
        const double baseAngle = pEnemyShotSet->muki;

        for (int i = 0; i < way; i++) {
            const double spawnAngle = baseAngle + 2.0 * DX_PI * i / way;

            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + radius * cos(spawnAngle);
            pEnemyShot->y = pEnemyShotSet->y + radius * sin(spawnAngle);
            pEnemyShot->muki = atan2(
                pEnemyShotSet->y - pEnemyShot->y,
                pEnemyShotSet->x - pEnemyShot->x
            );
            pEnemyShot->speed = SHOT_SPEED;
            pEnemyShot->kind = img_enemyShotBullet[0]; // 赤色の米粒弾

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // このセットに属する弾を移動する。
    // count のインクリメントはメインルーチン側で行う。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_AppakuAkumu_ChatGPT()
{
    static int shotCount;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 68.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        shotCount = 0;
    }

    // ドレミーは画面上部に留まり、自機との位置関係を弾幕の向きに反映する。
    if (count % SHOT_INTERVAL == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotHiiroPressure;

        // 弾幕の中心を発射時点の自機位置に固定する。
        // 周囲から中心へ向かう弾となり、移動すれば狙いを外せる。
        pEnemyShotSet->x = player.x;
        pEnemyShotSet->y = player.y;

        // ドレミーから自機を見た方向を、全方位配置の基準角度にする。
        pEnemyShotSet->muki = atan2(
            player.y - enemy.y,
            player.x - enemy.x
        );
        pEnemyShotSet->kind = shotCount++;
        pEnemyShotSet->param_i[0] = SHOT_WAY;
        pEnemyShotSet->param_d[0] = SHOT_RADIUS;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
