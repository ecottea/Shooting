#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 音を単発で鳴らす補助
static void PlayEnemySoundOnce(int sound)
{
    if (CheckSoundMem(sound)) {
        StopSoundMem(sound);
    }
    PlaySoundMem(sound, DX_PLAYTYPE_BACK);
}

// 敵弾を1つ追加する補助
static void AddEnemyShot(
    sEnemyShotSet* pEnemyShotSet,
    double x,
    double y,
    double muki,
    double speed,
    int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;

    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// 弾幕セットを1つ追加する補助
static sEnemyShotSet* CreateEnemyShotSet(
    double x,
    double y,
    double muki,
    sEnemyShotSet::PatternFunc patternFunc,
    int kind,
    int alive)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;

    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->count = 0;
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

// 基本パターンA：
// 自機狙いの極太レーザー風弾幕。
// 大玉を自機狙い方向に対して垂直方向へ並べ、複数波で撃ち出す。
// 大玉[6] = 白、大玉[1] = 黄を使用。
static void ShotMasterSpark(sEnemyShotSet* pEnemyShotSet)
{
    // 予告音
    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->muki = atan2(
            player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x
        );

        PlayEnemySoundOnce(sound_enemyCharge);
    }

    // 発射直前にボス位置と自機狙い角度を更新
    if (pEnemyShotSet->count == 30) {
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        //pEnemyShotSet->muki = atan2(
        //    player.y - pEnemyShotSet->y,
        //    player.x - pEnemyShotSet->x
        //);

        PlayEnemySoundOnce(sound_enemyShot_extreme);
    }

    const int startFrame = 30;
    const int waveNum = 8*4;
    const int waveInterval = 5/2;

    // 30フレーム目から5フレーム間隔で8波、
    // 幅約360px（大玉の直径を含めると画面半分超え）の弾列を撃つ。
    if (pEnemyShotSet->count >= startFrame &&
        pEnemyShotSet->count < startFrame + waveNum * waveInterval &&
        (pEnemyShotSet->count - startFrame) % waveInterval == 0)
    {
        const double angle = pEnemyShotSet->muki;

        // 進行方向に対して垂直な方向
        const double perpX = -sin(angle);
        const double perpY = cos(angle);

        // -12～12列、間隔15px。幅は約360px。
        for (int i = -12; i <= 12; i++) {
            const double offset = i * 15.0;

            // 中心は白、外側は黄色にして極太レーザーらしく見せる
            const int color = (i >= -4 && i <= 4) ? 6 : 1;

            const double shotX = pEnemyShotSet->x + perpX * offset;
            const double shotY = pEnemyShotSet->y + perpY * offset;

            AddEnemyShot(
                pEnemyShotSet,
                shotX,
                shotY,
                angle,
                14.0,
                img_enemyShotLargeBall[color]
            );
        }
    }

    {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }
}

// 基本パターンB：
// ボス位置中心の遅め中玉全方位弾。
// 中玉[3] = シアンを使用。
static void ShotMediumRingSlow(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {

        PlayEnemySoundOnce(sound_enemyShot_medium);

        const int shotNum = 24;
        for (int i = 0; i < shotNum; i++) {
            const double angle = 2.0 * DX_PI * i / shotNum;
            AddEnemyShot(
                pEnemyShotSet,
                pEnemyShotSet->x,
                pEnemyShotSet->y,
                angle,
                1.6,
                img_enemyShotMediumBall[3]
            );
        }
    }

    {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }
}

// 基本パターンC：
// ボス位置中心の速め中玉全方位弾。
// 中玉[0] = 赤を使用。
static void ShotMediumRingFast(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {

        PlayEnemySoundOnce(sound_enemyShot_heavy);

        const int shotNum = 36;
        for (int i = 0; i < shotNum; i++) {
            const double angle = 2.0 * DX_PI * i / shotNum;
            AddEnemyShot(
                pEnemyShotSet,
                pEnemyShotSet->x,
                pEnemyShotSet->y,
                angle,
                4.2,
                img_enemyShotMediumBall[0]
            );
        }
    }

    {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_MasterSpark_DeepSeek()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しない
        muki = 1;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 基本パターンA：かなり長めの間隔
    // 360フレームごとに極太レーザー風弾幕
    if (count % 360 == 1) {
        const double angle = atan2(
            player.y - (enemy.y + 10.0),
            player.x - enemy.x
        );

        CreateEnemyShotSet(
            enemy.x,
            enemy.y + 10.0,
            angle,
            ShotMasterSpark,
            0,
            260
        );
    }

    // 基本パターンB：短めの間隔
    // 90フレームごとに遅め中玉全方位弾
    if (count % 90 == 31) {
        CreateEnemyShotSet(
            enemy.x,
            enemy.y + 10.0,
            0.0,
            ShotMediumRingSlow,
            1,
            420
        );
    }

    // 基本パターンC：長めの間隔
    // 180フレームごとに速め中玉全方位弾
    if (count % 180 == 91) {
        CreateEnemyShotSet(
            enemy.x,
            enemy.y + 10.0,
            0.0,
            ShotMediumRingFast,
            2,
            220
        );
    }
}