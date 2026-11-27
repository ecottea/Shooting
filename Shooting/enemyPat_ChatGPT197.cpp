// enemyPat_dandelion.cpp
// タンポポをモチーフにした弾幕

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

enum DandelionShotType {
    DANDELION_PETAL = 0,
    DANDELION_STEM,
    DANDELION_LEAF,
    DANDELION_SEED,
    DANDELION_CENTER
};

// 弾を弾幕セットのリスト末尾へ追加する。
// count / pEnemyShotSet->count / pEnemyShot->count はメインルーチン側で管理する。
static sEnemyShot* AddDandelionShot(
    sEnemyShotSet* pEnemyShotSet,
    double x,
    double y,
    int image,
    int type,
    double angle,
    double phase = 0.0)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = angle;
    pEnemyShot->speed = 0.0;
    pEnemyShot->kind = image;
    pEnemyShot->param_i[0] = type;
    pEnemyShot->param_d[0] = phase;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

    return pEnemyShot;
}

// 花が開き、花弁が散り、綿毛が風に流される一連の動き。
static void ShotDandelion(sEnemyShotSet* pEnemyShotSet)
{
    const double TWO_PI = DX_PI * 2.0;
    const int PETAL_COUNT = 20*2;
    const int SEED_RAY_COUNT = 24;
    const int SEED_DOT_COUNT = 4;

    const double flowerX = pEnemyShotSet->x;
    const double flowerY = pEnemyShotSet->y;
    const int age = pEnemyShotSet->count;

    if (age == 0) {
        // 黄色〜橙色の中玉で花を表現する。
        StopAndPlaySoundMem(sound_enemyShot_medium);

        for (int i = 0; i < PETAL_COUNT; i++) {
            double angle = TWO_PI * i / PETAL_COUNT;
            double radius = 19.0;
            AddDandelionShot(
                pEnemyShotSet,
                flowerX + cos(angle) * radius,
                flowerY + sin(angle) * radius,
                img_enemyShotMediumBall[1],
                DANDELION_PETAL,
                angle);
        }

        // 花の中心。
        AddDandelionShot(
            pEnemyShotSet,
            flowerX,
            flowerY,
            img_enemyShotMediumBall[8],
            DANDELION_CENTER,
            0.0);

        // 緑色の銃弾を縦につなげて茎にする。
        for (int i = 0; i < 24; i++) {
            double y = flowerY + 25.0 + i * 4.2;
            double x = flowerX + sin(i * 0.16) * 1.8;
            AddDandelionShot(
                pEnemyShotSet,
                x,
                y,
                img_enemyShotBullet[2],
                DANDELION_STEM,
                DX_PI / 2.0,
                i * 0.22);
        }

        // 緑色の中楕円弾を左右に配置して葉に見立てる。
        AddDandelionShot(
            pEnemyShotSet,
            flowerX - 12.0,
            flowerY + 76.0,
            img_enemyShotMediumOval[2],
            DANDELION_LEAF,
            -0.55,
            0.0);
        AddDandelionShot(
            pEnemyShotSet,
            flowerX + 12.0,
            flowerY + 84.0,
            img_enemyShotMediumOval[2],
            DANDELION_LEAF,
            0.55,
            1.7);
    }

    // 花弁が一斉に外側へ飛び散る。
    if (age >= 52) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == DANDELION_PETAL) {
                if (pShot->param_i[1] == 0) {
                    // 生成時に設定した muki を、そのまま花の中心からの方向として使う。
                    pShot->speed = 1.15 + 0.25 *
                        (0.5 + 0.5 * cos(pShot->muki * 5.0));
                    pShot->param_i[1] = 1;
                }
                pShot->x += cos(pShot->muki) * pShot->speed;
                pShot->y += sin(pShot->muki) * pShot->speed;
            }
            pShot = pShot->next;
        }
    }

    // 花が散ったあと、白い小玉を放射状に並べて綿毛を形成する。
    // 各方向に複数の小玉を置き、綿毛の細かな糸を表現する。
    if (age == 100) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        for (int i = 0; i < SEED_RAY_COUNT; i++) {
            double angle = TWO_PI * i / SEED_RAY_COUNT;
            for (int j = 0; j < SEED_DOT_COUNT; j++) {
                double radius = 8.0 + j * 7.2;
                AddDandelionShot(
                    pEnemyShotSet,
                    flowerX + cos(angle) * radius,
                    flowerY + sin(angle) * radius,
                    img_enemyShotSmallBall[6],
                    DANDELION_SEED,
                    angle,
                    radius);
            }
        }
    }

    // 綿毛が風に乗って漂いながら、少しずつ画面下方へ流れる。
    if (age >= 135) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == DANDELION_SEED) {
                double angle = pShot->muki;
                double wind = 0.72 * sin(age * 0.035 + angle * 2.0);
                pShot->x += wind + 0.12 * cos(angle);
                pShot->y += 0.82 + 0.10 * sin(angle * 3.0 + age * 0.02);
            }
            pShot = pShot->next;
        }
    }

    // 花が役目を終えるころ、茎と葉も風に揺られて下へ流れていく。
    if (age >= 160) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == DANDELION_STEM) {
                pShot->x += 0.22 * sin(age * 0.035 + pShot->param_d[0]);
                pShot->y += 0.85;
            }
            else if (pShot->param_i[0] == DANDELION_LEAF) {
                pShot->x += 0.42 * sin(age * 0.03 + pShot->param_d[0]);
                pShot->y += 0.68;
            }
            else if (pShot->param_i[0] == DANDELION_CENTER) {
                pShot->x += 0.25 * sin(age * 0.035);
                pShot->y += 0.78;
            }
            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_Dandelion_ChatGPT()
{
    static int direction;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 66.0;
        enemy.maxHp = enemy.hp = 200;
        direction = 1;
    }
    else {
        enemy.x += 1.2 * direction;
        if (enemy.x >= 390.0) direction = -1;
        if (enemy.x <= 90.0) direction = 1;
    }

    enemy.y = 66.0 + 8.0 * sin(count * 0.013);

    // 時間差で花を咲かせ、複数の綿毛が重なって漂うようにする。
    if (count % 90 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotDandelion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
