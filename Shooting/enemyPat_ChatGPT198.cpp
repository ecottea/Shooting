// enemyPat_cardShuffle.cpp
// 弾幕：カードシャッフル ～天地反転の配札～

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// カード弾の矩形隊列を射出し、湾曲・反転させながら格子状に交差させる。
static void ShotCardShuffle(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        const int family = pEnemyShotSet->param_i[0] & 1;
        const double curveSign = (family == 0) ? 1.0 : -1.0;
        const int color = (family == 0) ? 0 : 3; // 赤とシアン

        StopAndPlaySoundMem((family == 0) ? sound_enemyShot_medium : sound_enemyShot_heavy);

        // 2列のカードを交互にずらし、配札のような矩形隊列を作る。
        for (int row = 0; row < 2; row++) {
            for (int i = -8; i <= 8; i++) {
                sEnemyShot* pEnemyShot = new sEnemyShot;
                const double side = i / 8.0;
                const double rowOffset = (family == 0) ? row * 15.0 : (1 - row) * 15.0;

                pEnemyShot->x = pEnemyShotSet->x + i * 30.0 + rowOffset;
                pEnemyShot->y = pEnemyShotSet->y + row * 12.0;

                // 左右のカードほど射出角をずらし、列全体を扇状に広げる。
                pEnemyShot->muki = DX_PI * 0.5 + curveSign * side * 0.19;
                pEnemyShot->speed = 2.45 + row * 0.15 + ((i+8) % 3) * 0.08;
                pEnemyShot->kind = img_enemyShotCard[color];

                // 一定時間ごとに旋回方向を反転させ、カードの向きと隙間を揺り戻す。
                pEnemyShot->param_d[0] = curveSign * (0.0060 + (side + 0.0) * 0.00075);

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // muki は弾の進行方向兼カードの向き。旋回によってカード自体も滑らかに回転する。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double turn = pShot->param_d[0];
        if ((pShot->count / 64) % 2 != 0) turn = -turn;

        pShot->muki += turn;
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_CardOnly_ChatGPT()
{
    static int shot_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        shot_count = 0;
    }
    else {
        // 中央付近を往復し、矩形隊列の発射位置を少しずつ変える。
        enemy.x = 240.0 + 70.0 * sin(count * 0.008);
        enemy.y = 48.0 + 8.0 * sin(count * 0.014);
    }

    // 交互に逆向きへ湾曲する隊列を時間差で射出する。
    if (count % 96 == 1 || count % 96 == 49) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotCardShuffle;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 14.0;
        pEnemyShotSet->muki = DX_PI * 0.5;
        pEnemyShotSet->param_i[0] = shot_count & 1;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        shot_count++;
    }
}
