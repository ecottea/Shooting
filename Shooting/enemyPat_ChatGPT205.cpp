// enemyPat_HexagramSanctuary.cpp
// 魔法陣「ヘキサグラム・サンクチュアリ」

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 魔法陣を構成する弾を追加する。
// group: 0=外周、1=六芒星の辺、2=中円、3=頂点、4=内円
static void MagicCircle_AddShot(
    sEnemyShotSet* pEnemyShotSet,
    int kind,
    double x,
    double y,
    int group,
    int index,
    double direction)
{
    sEnemyShot* pShot = new sEnemyShot;

    pShot->x = x;
    pShot->y = y;
    pShot->muki = direction;
    pShot->speed = 0.0;
    pShot->kind = kind;

    pShot->param_i[0] = group;
    pShot->param_i[1] = index;
    pShot->param_i[2] = 0; // 0=魔法陣上、1=射出済み
    pShot->param_i[3] = 0; // 射出したときの EnemyShotSet の count
    pShot->param_i[4] = 0; // 移動段階

    // 魔法陣の中心からの相対座標を保存する。
    pShot->param_d[0] = x - pEnemyShotSet->x;
    pShot->param_d[1] = y - pEnemyShotSet->y;
    pShot->param_d[2] = direction;

    pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
    pEnemyShotSet->pEnemyShotHead->prev = pShot;
}

// 魔法陣の展開・回転・発動を管理する。
static void ShotMagicCircle(sEnemyShotSet* pEnemyShotSet)
{
    const double PI = DX_PI;
    const double centerX = pEnemyShotSet->x;
    const double centerY = pEnemyShotSet->y;

    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);

        // 外周の円。シアンの小玉で円環を描く。
        for (int i = 0; i < 48*2; i++) {
            double angle = 2.0 * PI * i / 48.0/2;
            double x = centerX + cos(angle) * 145.0;
            double y = centerY + sin(angle) * 145.0;
            MagicCircle_AddShot(pEnemyShotSet, img_enemyShotSmallBall[3],
                x, y, 0, i, angle);
        }

        // 六芒星を囲む中円。マゼンタの小玉を使用する。
        for (int i = 0; i < 36*2; i++) {
            double angle = 2.0 * PI * i / 36.0/2;
            double x = centerX + cos(angle) * 96.0;
            double y = centerY + sin(angle) * 96.0;
            MagicCircle_AddShot(pEnemyShotSet, img_enemyShotSmallBall[5],
                x, y, 2, i, angle);
        }

        // 中心の内円。白い小玉で細い円環を作る。
        for (int i = 0; i < 18*2; i++) {
            double angle = 2.0 * PI * i / 18.0/2;
            double x = centerX + cos(angle) * 46.0;
            double y = centerY + sin(angle) * 46.0;
            MagicCircle_AddShot(pEnemyShotSet, img_enemyShotSmallBall[6],
                x, y, 4, i, angle);
        }

        // 2つの正三角形を重ね、六芒星の6本の辺を菱形弾で描く。
        // 辺の両端は頂点用の中玉で表現する。
        int edgeIndex = 0;
        for (int triangle = 0; triangle < 2; triangle++) {
            double baseAngle = -PI / 2.0 + triangle * PI / 3.0;

            for (int edge = 0; edge < 3; edge++) {
                double angleA = baseAngle + edge * 2.0 * PI / 3.0;
                double angleB = baseAngle + (edge + 1) * 2.0 * PI / 3.0;

                double ax = centerX + cos(angleA) * 118.0;
                double ay = centerY + sin(angleA) * 118.0;
                double bx = centerX + cos(angleB) * 118.0;
                double by = centerY + sin(angleB) * 118.0;
                double edgeAngle = atan2(by - ay, bx - ax);

                for (int point = 1; point <= 12*2+1; point++) {
                    double t = point / 13.0/2;
                    double x = ax + (bx - ax) * t;
                    double y = ay + (by - ay) * t;

                    MagicCircle_AddShot(pEnemyShotSet, img_enemyShotDiamond[5],
                        x, y, 1, edgeIndex++, edgeAngle);
                }
            }
        }

        // 六芒星の頂点を黄色の中玉で強調する。
        for (int i = 0; i < 6; i++) {
            double angle = -PI / 2.0 + i * PI / 3.0;
            double x = centerX + cos(angle) * 118.0;
            double y = centerY + sin(angle) * 118.0;
            MagicCircle_AddShot(pEnemyShotSet, img_enemyShotMediumBall[1],
                x, y, 3, i, angle);
        }
    }

    // 魔法陣が完成した後、全体をゆっくり回転させる。
    double rotation = 0.0;
    if (pEnemyShotSet->count > 65) {
        rotation = (pEnemyShotSet->count - 65) * 0.012;
    }
    double c = cos(rotation);
    double s = sin(rotation);

    if (pEnemyShotSet->count == 80) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
    }
    if (pEnemyShotSet->count == 170) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int group = pShot->param_i[0];
        int index = pShot->param_i[1];

        if (pShot->param_i[2] == 0) {
            // まだ魔法陣上にある弾は、中心を基準に回転させる。
            double baseX = pShot->param_d[0];
            double baseY = pShot->param_d[1];
            double offsetX = baseX * c - baseY * s;
            double offsetY = baseX * s + baseY * c;

            pShot->x = centerX + offsetX;
            pShot->y = centerY + offsetY;
            pShot->muki = pShot->param_d[2] + rotation;

            int launchFrame = 0;
            switch (group) {
            case 0: // 外周から順番に放射
                launchFrame = 170 + index;
                break;
            case 1: // 六芒星の辺を滑ってから外へ飛び出す
                launchFrame = 205 + (int)(index * 1.25);
                break;
            case 2: // 中円から接線方向へ放出
                launchFrame = 310 + (int)(index * 1.5);
                break;
            case 4: // 内円から交互に内向き・外向きへ放出
                launchFrame = 385 + index * 2;
                break;
            case 3: // 頂点から自機狙い
                launchFrame = 455 + index * 4;
                break;
            }

            if (pEnemyShotSet->count >= launchFrame) {
                double radialAngle = atan2(offsetY, offsetX);

                pShot->param_i[2] = 1;
                pShot->param_i[3] = pEnemyShotSet->count;
                pShot->param_i[4] = 0;

                switch (group) {
                case 0:
                    pShot->muki = radialAngle;
                    pShot->speed = 2.25;
                    break;

                case 1:
                    // 菱形弾が六芒星の辺に沿って滑る。
                    pShot->muki = pShot->param_d[2] + rotation;
                    pShot->speed = 1.45;
                    break;

                case 2:
                    // 中円の弾は左右交互に接線方向へ進む。
                    pShot->muki = radialAngle + (index % 2 == 0 ? PI / 2.0 : -PI / 2.0);
                    pShot->speed = 1.65;
                    break;

                case 4:
                    // 内円は交互に内側と外側へ向かう。
                    pShot->muki = radialAngle + (index % 2 == 0 ? 0.0 : PI);
                    pShot->speed = 2.05;
                    break;

                case 3:
                    // 最後に六芒星の頂点から自機を狙う。
                    pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->speed = 3.1;
                    break;
                }
            }
        }
        else {
            int elapsed = pEnemyShotSet->count - pShot->param_i[3];

            // 辺を滑っている菱形弾は、一定時間後に中心から外向きへ分岐する。
            if (group == 1 && pShot->param_i[4] == 0 && elapsed >= 24) {
                pShot->muki = atan2(pShot->y - centerY, pShot->x - centerX);
                pShot->speed = 2.55;
                pShot->param_i[4] = 1;
            }

            // 中円の弾は接線方向に進んだ後、放射状に飛び出す。
            if (group == 2 && pShot->param_i[4] == 0 && elapsed >= 28) {
                pShot->muki = atan2(pShot->y - centerY, pShot->x - centerX);
                pShot->speed = 2.4;
                pShot->param_i[4] = 1;
            }

            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_MagicCircle_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 65.0+50;
        enemy.maxHp = enemy.hp = 200;
    }
    else {
        // 敵は中央付近を緩やかに移動する。
        enemy.x = 240.0 + 48.0 * sin(count * 0.0035);
        enemy.y = 65.0+50 + 7.0 * sin(count * 0.0025);
    }

    // 魔法陣の展開から崩壊までを1セットとして繰り返す。
    if (count % 500 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMagicCircle;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 105.0;
        pEnemyShotSet->alive = 700;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
