// enemyPat_ChristmasTree.cpp
// 弾幕：聖夜のイルミネーション ～ クリスマスツリー・パニック

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {
    enum {
        CHRISTMAS_ROLE_TREE = 0,
        CHRISTMAS_ROLE_SNOW,
        CHRISTMAS_ROLE_SPARK
    };

    // 弾を EnemyShotSet のリスト末尾へ追加する。
    // count の更新や画面外判定はメインルーチンに任せる。
    static sEnemyShot* AddChristmasShot(
        sEnemyShotSet* pSet,
        double x,
        double y,
        int kind,
        int role,
        double muki = 0.0,
        double speed = 0.0)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->kind = kind;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->param_i[0] = role;
        pShot->param_i[1] = 0;
        pShot->param_i[2] = (x < pSet->x) ? -1 : 1;
        pShot->param_d[0] = x; // ツリー再形成時の目標X座標
        pShot->param_d[1] = y; // ツリー再形成時の目標Y座標
        pShot->margin = 240;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    // クリスマスツリーの葉を一段ずつ伸ばす。
    static void AddChristmasTreeRow(sEnemyShotSet* pSet, int row)
    {
        const double cx = pSet->x;
        const double top = pSet->y + 35.0;
        const double y = top + row * 13.0;
        const double halfWidth = 12.0 + row * 8.2;

        // 緑の小玉で枝葉の面を作る。
        for (double dx = -halfWidth; dx <= halfWidth; dx += 10.0) {
            AddChristmasShot(
                pSet,
                cx + dx,
                y,
                img_enemyShotSmallBall[2],
                CHRISTMAS_ROLE_TREE);
        }

        // 数段ごとに鱗弾を斜めに並べ、枝先のシルエットを強調する。
        if (row % 3 == 1) {
            for (int side = -1; side <= 1; side += 2) {
                for (int i = 1; i <= 4; i++) {
                    const double t = i / 5.0;
                    const double x = cx + side * halfWidth * t;
                    const double branchY = y + t * 7.0;
                    const double angle = (side < 0)
                        ? DX_PI * 0.72
                        : DX_PI * 0.28;
                    AddChristmasShot(
                        pSet,
                        x,
                        branchY,
                        img_enemyShotScale[2],
                        CHRISTMAS_ROLE_TREE,
                        angle);
                }
            }
        }
    }

    // 星、電飾、幹、鉢、ガーランドを追加する。
    static void AddChristmasTreeDecorations(sEnemyShotSet* pSet)
    {
        const double cx = pSet->x;
        const double top = pSet->y + 35.0;
        const double base = top + 14.0 * 13.0;

        // 頂点の星。
        AddChristmasShot(
            pSet,
            cx,
            top - 7.0,
            img_enemyShotLargeBall[1],
            CHRISTMAS_ROLE_TREE);

        for (int i = 0; i < 8; i++) {
            const double angle = DX_PI * 2.0 * i / 8.0;
            AddChristmasShot(
                pSet,
                cx + cos(angle) * 17.0,
                top - 7.0 + sin(angle) * 17.0,
                img_enemyShotDiamond[1],
                CHRISTMAS_ROLE_TREE,
                angle);
        }

        // 赤・青・シアンの中玉を飾りにする。
        for (int level = 0; level < 5; level++) {
            const double y = top + 28.0 + level * 30.0;
            const double halfWidth = 12.0 + ((y - top) / 13.0) * 8.2;
            const double offset = halfWidth * 0.48;
            const int leftColor = (level % 2 == 0) ? 0 : 4;
            const int rightColor = (level % 2 == 0) ? 3 : 0;

            AddChristmasShot(
                pSet,
                cx - offset,
                y,
                img_enemyShotMediumBall[leftColor],
                CHRISTMAS_ROLE_TREE);
            AddChristmasShot(
                pSet,
                cx + offset,
                y,
                img_enemyShotMediumBall[rightColor],
                CHRISTMAS_ROLE_TREE);
            AddChristmasShot(
                pSet,
                cx + sin(level * 1.2) * offset * 0.35,
                y + 10.0,
                img_enemyShotMediumBall[1],
                CHRISTMAS_ROLE_TREE);
        }

        // 黄色の鱗弾を螺旋状に並べ、ツリーの電飾を表現する。
        for (int i = 0; i < 28; i++) {
            const double t = i / 27.0;
            const double y = top + 10.0 + t * 165.0;
            const double halfWidth = 12.0 + ((y - top) / 13.0) * 8.2;
            const double phase = t * DX_PI * 6.0;
            const double x = cx + sin(phase) * halfWidth * 0.66;
            const double angle = atan2(7.0, cos(phase) * halfWidth * 0.66);
            AddChristmasShot(
                pSet,
                x,
                y,
                img_enemyShotScale[1],
                CHRISTMAS_ROLE_TREE,
                angle);
        }

        // 幹は橙色の中玉で縦に描く。
        for (int row = 0; row < 4; row++) {
            for (int col = -1; col <= 1; col++) {
                AddChristmasShot(
                    pSet,
                    cx + col * 8.0,
                    base + 5.0 + row * 9.0,
                    img_enemyShotMediumBall[8],
                    CHRISTMAS_ROLE_TREE);
            }
        }

        // 赤いカード弾を台形に並べて鉢にする。
        for (int row = 0; row < 3; row++) {
            const double halfWidth = 18.0 + row * 10.0;
            const double y = base + 43.0 + row * 10.0;
            for (double dx = -halfWidth; dx <= halfWidth; dx += 11.0) {
                AddChristmasShot(
                    pSet,
                    cx + dx,
                    y,
                    img_enemyShotCard[0],
                    CHRISTMAS_ROLE_TREE);
            }
        }
    }

    // 画面上部から白い雪を降らせる。
    static void AddChristmasSnow(sEnemyShotSet* pSet)
    {
        for (int i = 0; i < 3; i++) {
            const double x = -12.0 + GetRand(504);
            const double y = -10.0 - GetRand(120);
            const double muki = DX_PI / 2.0 + (GetRand(20) - 10) * 0.012;
            const double speed = 1.3 + GetRand(10) * 0.1;
            const int kind = (GetRand(1) == 0)
                ? img_enemyShotSmallBall[6]
                : img_enemyShotMediumOval[6];

            AddChristmasShot(
                pSet,
                x,
                y,
                kind,
                CHRISTMAS_ROLE_SNOW,
                muki,
                speed);
        }
    }

    // 電飾の位置から黄色い光を短く弾けさせる。
    static void AddChristmasTwinkles(sEnemyShotSet* pSet, int level)
    {
        const double cx = pSet->x;
        const double top = pSet->y + 35.0;
        const double y = top + 28.0 + level * 30.0;
        const double halfWidth = 12.0 + ((y - top) / 13.0) * 8.2;
        const double offset = halfWidth * 0.48;

        for (int side = -1; side <= 1; side += 2) {
            for (int i = 0; i < 2; i++) {
                const double angle = (side < 0)
                    ? DX_PI * (0.72 + i * 0.08)
                    : DX_PI * (0.28 - i * 0.08);
                AddChristmasShot(
                    pSet,
                    cx + side * offset,
                    y + i * 5.0,
                    img_enemyShotDiamond[1],
                    CHRISTMAS_ROLE_SPARK,
                    angle,
                    1.5 + i * 0.25);
            }
        }
    }

    // ツリーの静止弾を螺旋状に解き放ち、元の位置へ集め直す。
    static void UpdateChristmasTreeShot(sEnemyShotSet* pSet, sEnemyShot* pShot)
    {
        const double centerX = pSet->x;
        const double centerY = pSet->y + 35.0 + 91.0;

        // 2回目の崩壊。再形成されたツリーを反対向きの螺旋で解き放つ。
        if (pSet->count >= 380) {
            if (pShot->param_i[1] != 3) {
                const double dx = pShot->x - centerX;
                const double dy = pShot->y - centerY;
                const double distance = sqrt(dx * dx + dy * dy);
                double angle;
                if (distance < 8.0) {
                    angle = (pShot->param_i[2] < 0) ? -DX_PI / 2.0 : DX_PI / 2.0;
                }
                else {
                    angle = atan2(dy, dx);
                }

                pShot->muki = angle - pShot->param_i[2] * 0.68;
                pShot->speed = 1.7 + distance * 0.0035;
                pShot->param_i[1] = 3;
            }
            else {
                pShot->muki -= pShot->param_i[2] * 0.009;
                pShot->speed += 0.012;
                if (pShot->speed > 3.5) pShot->speed = 3.5;
            }

            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        // 1回目の崩壊後、保存しておいた位置へ弾を集めてツリーを再形成する。
        else if (pSet->count >= 230) {
            pShot->param_i[1] = 2;
            const double dx = pShot->param_d[0] - pShot->x;
            const double dy = pShot->param_d[1] - pShot->y;
            pShot->x += dx * 0.12;
            pShot->y += dy * 0.12;
            if (fabs(dx) < 0.5 && fabs(dy) < 0.5) {
                pShot->x = pShot->param_d[0];
                pShot->y = pShot->param_d[1];
            }
        }
        // 最初の崩壊。左右で回転方向を変えながら外側へ広がる。
        else if (pSet->count >= 150) {
            if (pShot->param_i[1] == 0) {
                const double dx = pShot->x - centerX;
                const double dy = pShot->y - centerY;
                const double distance = sqrt(dx * dx + dy * dy);
                double angle;
                if (distance < 8.0) {
                    angle = (pShot->param_i[2] < 0) ? -DX_PI / 2.0 : DX_PI / 2.0;
                }
                else {
                    angle = atan2(dy, dx);
                }

                pShot->muki = angle + pShot->param_i[2] * 0.72;
                pShot->speed = 1.45 + distance * 0.003;
                pShot->param_i[1] = 1;
            }
            else {
                pShot->muki += pShot->param_i[2] * 0.009;
                pShot->speed += 0.012;
                if (pShot->speed > 3.5) pShot->speed = 3.5;
            }
            pShot->speed *= 1.01;

            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
    }

    // クリスマスツリー弾幕の更新関数。
    static void ShotChristmasTree(sEnemyShotSet* pSet)
    {
        if (pSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyCharge);
        }

        // 先端から裾へ、緑の枝葉を段階的に成長させる。
        if (pSet->count < 60 && pSet->count % 4 == 0) {
            AddChristmasTreeRow(pSet, pSet->count / 4);
        }

        // ツリーが完成したら星・電飾・幹・鉢を出現させる。
        if (pSet->count == 60) {
            AddChristmasTreeDecorations(pSet);
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }

        // ツリー形成中から崩壊直前まで雪を降らせる。
        if (pSet->count < 150 && pSet->count % 10 == 0) {
            AddChristmasSnow(pSet);
        }

        // 完成後、枝の飾りが順番にきらめく。再形成後にももう一度点滅する。
        if (pSet->count >= 78 && pSet->count <= 132 && pSet->count % 18 == 6) {
            const int level = ((pSet->count - 78) / 18) % 5;
            AddChristmasTwinkles(pSet, level);
        }
        else if (pSet->count >= 300 && pSet->count <= 354 && pSet->count % 18 == 12) {
            const int level = ((pSet->count - 300) / 18) % 5;
            AddChristmasTwinkles(pSet, level);
        }

        if (pSet->count == 150 || pSet->count == 380) {
            StopAndPlaySoundMem(sound_enemyShot_extreme);
        }

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == CHRISTMAS_ROLE_SNOW) {
                // 雪は左右にわずかに揺れながら落下する。
                pShot->muki += pShot->param_i[2] * 0.0015;
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else if (pShot->param_i[0] == CHRISTMAS_ROLE_SPARK) {
                // 電飾のきらめきは短い軌跡を描いて飛び散る。
                pShot->muki += pShot->param_i[2] * 0.012;
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else {
                UpdateChristmasTreeShot(pSet, pShot);
            }

            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_ChristmasTree_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        enemy.x = 240.0 + 14.0 * sin(count * 0.008);
        enemy.y = 40.0;
    }

    // ツリーの形成・崩壊・再形成・再崩壊を繰り返す。
    if (count % 660 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotChristmasTree;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 18.0;
        pSet->muki = 0.0;
        pSet->kind = 0;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}
