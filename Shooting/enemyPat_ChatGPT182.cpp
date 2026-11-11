#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// インペリシャブルシューティングの基本パターン。
// 160way弾を半径Rまで減速させ、番号に応じた半径差を付けてからRへ戻し、最後に再加速する。
static void ShotImperishableShooting(sEnemyShotSet* pEnemyShotSet)
{
    const int INITIAL_FRAMES = 24;  // 初期の減速時間
    const int FIRST_WAIT = 60;  // 1秒待機
    const int EXPAND_FRAMES = 120; // 2秒かけて外側へ移動
    const int RETURN_FRAMES = 120; // 2秒かけて半径Rへ戻る
    const int SECOND_WAIT = 30;  // 0.5秒待機
    const int BURST_START = INITIAL_FRAMES + FIRST_WAIT
        + EXPAND_FRAMES + RETURN_FRAMES + SECOND_WAIT;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) {
            StopSoundMem(sound_enemyShot_extreme);
        }
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        for (int i = 0; i < 160; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki
                + 2.0 * DX_PI * i / 160.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->margin = 240.0;
            pEnemyShot->param_i[0] = i;

            // 16発ごとの帯をマゼンタとシアンで交互にする。
            pEnemyShot->kind = img_enemyShotDiamond[(i / 16) % 2 == 0 ? 5 : 3];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    const int t = pEnemyShotSet->count;
    const double R = pEnemyShotSet->param_d[0];

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (t < BURST_START) {
            const int i = pShot->param_i[0];
            const int wave = i % 16 - 8;
            const double extra = 25.0 * (wave < 0 ? -wave : wave);
            double radius = R;

            if (t < INITIAL_FRAMES) {
                // 半径Rへ向けて進みながら、弾速を徐々にゼロにする。
                const double previousU = (double)t / INITIAL_FRAMES;
                const double u = (double)(t + 1) / INITIAL_FRAMES;
                const double previousRadius = R * (2.0 * previousU - previousU * previousU);
                radius = R * (2.0 * u - u * u);
                pShot->speed = radius - previousRadius;
            }
            else if (t < INITIAL_FRAMES + FIRST_WAIT) {
                radius = R;
                pShot->speed = 0.0;
            }
            else if (t < INITIAL_FRAMES + FIRST_WAIT + EXPAND_FRAMES) {
                // f(i) = 25 * abs(i % 16 - 8)。加速しながら外側へ広がる。
                const int elapsed = t - (INITIAL_FRAMES + FIRST_WAIT);
                const double previousU = (double)elapsed / EXPAND_FRAMES;
                const double u = (double)(elapsed + 1) / EXPAND_FRAMES;
                radius = R + extra * u * u;
                pShot->speed = extra * (u * u - previousU * previousU);
            }
            else if (t < INITIAL_FRAMES + FIRST_WAIT + EXPAND_FRAMES + RETURN_FRAMES) {
                // 半径Rへ戻る。戻り始めの弾速はゼロで、徐々に速くなる。
                const int elapsed = t - (INITIAL_FRAMES + FIRST_WAIT + EXPAND_FRAMES);
                const double previousU = (double)elapsed / RETURN_FRAMES;
                const double u = (double)(elapsed + 1) / RETURN_FRAMES;
                const double previousRadius = R + extra * (1.0 - previousU * previousU);
                radius = R + extra * (1.0 - u * u);
                pShot->speed = previousRadius - radius;
            }
            else {
                radius = R;
                pShot->speed = 0.0;
            }

            pShot->x = pEnemyShotSet->x + radius * cos(pShot->muki);
            pShot->y = pEnemyShotSet->y + radius * sin(pShot->muki);
        }
        else {
            // 0.5秒の停止後、全弾を同じ高速で外向きに飛ばす。
            if (t == BURST_START) {
                pShot->speed = 13.0;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_ImperishableShooting_ChatGPT()
{
    static int shotNo;
    static int nextShotCount;
    static double targetX;
    static double targetY;
    static double baseAngle;

    // 位置・半径・発射間隔を固定の周期で変化させる。
    // 発射間隔は基本パターンの動作時間より長くし、別の160way弾幕が重なり続けないようにする。
    static const double patternX[8] = {
        170.0, 310.0, 280.0, 190.0, 240.0, 310.0, 170.0, 240.0
    };
    static const double patternY[8] = {
         90.0, 115.0,  90.0, 120.0,  90.0, 110.0, 110.0, 125.0
    };
    static const double patternRadius[8] = {
        90.0, 105.0, 95.0, 110.0, 100.0, 90.0, 110.0, 95.0
    };
    static const int patternInterval[8] = {
        420, 450/10, 435, 465/10, 420/10, 450, 480/10, 435
    };

    if (count == 1) {
        enemy.x = patternX[0];
        enemy.y = patternY[0];
        enemy.maxHp = enemy.hp = 200;

        shotNo = 0;
        nextShotCount = 1;
        targetX = patternX[0];
        targetY = patternY[0]+100;
        baseAngle = 0.0;
    }
    else {
        // 次の発射位置へ滑らかに移動する。
        const double dx = targetX - enemy.x;
        const double dy = targetY - enemy.y;
        const double distance = sqrt(dx * dx + dy * dy);
        const double moveSpeed = 2.4;

        if (distance <= moveSpeed) {
            enemy.x = targetX;
            enemy.y = targetY;
        }
        else if (distance > 0.0) {
            enemy.x += dx / distance * moveSpeed;
            enemy.y += dy / distance * moveSpeed;
        }
    }

    if (count >= nextShotCount) {
        const int index = shotNo % 8;

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotImperishableShooting;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = baseAngle;
        pEnemyShotSet->kind = shotNo;
        pEnemyShotSet->param_d[0] = patternRadius[index];

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        shotNo++;
        baseAngle += 13.0 * DX_PI / 180.0;

        // 次の発射位置と間隔も固定周期で決定する。
        const int nextIndex = shotNo % 8;
        targetX = patternX[nextIndex];
        targetY = patternY[nextIndex]+100;
        nextShotCount = count + patternInterval[index];
    }
}
