// enemyPat_christmasTree.cpp
// クリスマスツリーをモチーフにした弾幕

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 素材の選び方
// 葉: 鱗弾(緑) … 葉の形に近く、小さく重ねて三角形を作りやすい
// 幹: 中楕円弾(橙) … 茶色がないため橙で幹らしさを出す
// 鉢: 中玉(赤) … 横に並べて鉢の縁にする
// オーナメント: 中玉(赤・青・黄) … 色を変えて飾りにする
// 星: 菱形弾(黄) + 中玉(黄) … 放射状に広げて星の輝きにする
// 雪: 小玉(白) … 細かく揺れながら降らせて雪に見せる
// ------------------------------------------------------------

// 弾幕: ツリーの葉 (三段の三角形)
static void ShotTreeLeaves(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 三段分を1セットで作る
        for (int tier = 0; tier < 3; tier++) {
            int num = 4 + tier * 3; // 段が下がるほど幅を広げる
            double baseY = pEnemyShotSet->y + 30.0 + tier * 34.0;
            double halfW = 18.0 + tier * 20.0;

            for (int i = -num; i <= num; i++) {
                pEnemyShot = new sEnemyShot;
                double t = (double)i / (double)num; // -1.0 .. 1.0
                // 三角形の輪郭: 中央が高く、端が低い
                pEnemyShot->x = pEnemyShotSet->x + t * halfW;
                pEnemyShot->y = baseY + fabs(t) * 14.0;
                // 下方向に少し外側へ広がりながら進む
                pEnemyShot->muki = DX_PI / 2.0 + t * 0.35;
                pEnemyShot->speed = 0.35 + tier * 0.08;
                // 葉は鱗弾(緑)
                pEnemyShot->kind = img_enemyShotScale[2];

                // 段の端だけ小玉(緑)で輪郭を強調する
                if (i == -num || i == num) {
                    pEnemyShot->kind = img_enemyShotSmallBall[2];
                }

                pEnemyShot->param_i[0] = tier;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 弾幕: 幹と鉢
static void ShotTrunkPot(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        // 幹: 中楕円弾(橙)を縦に3つ
        for (int i = 0; i < 3; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y + 138.0 + i * 12.0;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 0.30;
            pEnemyShot->kind = img_enemyShotMediumOval[8];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        // 鉢: 中玉(赤)を横に5つ
        for (int i = -2; i <= 2; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + i * 16.0;
            pEnemyShot->y = pEnemyShotSet->y + 178.0;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 0.30;
            pEnemyShot->kind = img_enemyShotMediumBall[0];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 弾幕: オーナメント (しばらく光ってから自機へ跳ねる)
static void ShotOrnament(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        // 6箇所に配置: 上段2、中段2、下段2
        const double posX[6] = { -14.0, 14.0, -32.0, 32.0, -52.0, 52.0 };
        const double posY[6] = { 38.0, 38.0, 72.0, 72.0, 106.0, 106.0 };
        const int col[6] = { 0, 4, 1, 0, 4, 1 }; // 赤・青・黄を繰り返す

        for (int i = 0; i < 6; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + posX[i];
            pEnemyShot->y = pEnemyShotSet->y + posY[i];
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 0.25;
            pEnemyShot->kind = img_enemyShotMediumBall[col[i]];
            // 段ごとに跳ねるタイミングをずらす
            pEnemyShot->param_i[0] = 50 + (i / 2) * 20;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pEnemyShotSet->count == pShot->param_i[0]) {
            // 自機方向へ短く跳ねる
            pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
            pShot->speed = 1.6;
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 弾幕: 頂点の星 (放射状)
static void ShotStar(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // 中心の星
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y + 6.0;
        pEnemyShot->muki = DX_PI / 2.0;
        pEnemyShot->speed = 0.3;
        pEnemyShot->kind = img_enemyShotMediumBall[1];
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 放射状の光: 菱形弾(黄) 12方向
        for (int i = 0; i < 12; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y + 6.0;
            pEnemyShot->muki = (double)i / 12.0 * DX_PI * 2.0;
            pEnemyShot->speed = 1.1;
            pEnemyShot->kind = img_enemyShotDiamond[1];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 弾幕: 雪 (揺れながら降る)
static void ShotSnow(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // 音は控えめに、毎回鳴らさない
        for (int i = 0; i < 8; i++) {
            pEnemyShot = new sEnemyShot;
            // GetRand(x) は 0..x を返すので、480幅に散らす
            pEnemyShot->x = pEnemyShotSet->x + GetRand(480) - 240;
            pEnemyShot->y = pEnemyShotSet->y - 10.0 + GetRand(20);
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = 0.6 + GetRand(40) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 白
            // 揺れの位相
            pEnemyShot->param_d[0] = (double)GetRand(100) / 10.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double sway = sin((pEnemyShotSet->count + pShot->param_d[0] * 10.0) * 0.05) * 0.4;
        pShot->x += sway + pShot->speed * cos(pShot->muki) * 0.2;
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_ChristmasTree_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 葉: 240フレーム周期で三段を一斉に展開
    if (count % 240 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotTreeLeaves;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 幹と鉢: 葉より少し遅れて出す
    if (count % 240 == 60) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotTrunkPot;
        pEnemyShotSet->x = enemy.x-60;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // オーナメント: 葉の展開の合間に
    if (count % 240 == 120) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotOrnament;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 星: 300フレーム周期で頂点から放射
    if (count % 300 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotStar;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 雪: 60フレーム周期で常に降らせる
    if (count % 60 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnow;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}