// ============================================================
// 鵺符「鵺的スネークショー」
//
// 64方向に、通常進行型と折返し型の蛇行弾を交互に射出する。
// へにょりレーザー専用素材は使わず、中楕円弾を一定間隔で連続発射し、
// 各弾が同じ時間依存の軌道をたどることで一本の蛇状レーザーに見せる。
//
// 使用素材:
//   img_enemyShotMediumOval[3] : シアンの中楕円弾（通常進行型）
//   img_enemyShotMediumOval[4] : 青の中楕円弾（折返し型）
//   sound_enemyShot_heavy      : 発射効果音
//
// count / pEnemyShotSet->count / pEnemyShot->count の加算と、
// 画面外の弾の消去はメインルーチンに任せる。
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

#include <cmath>

// enemyPat_sampleForAI.cpp と同じ素材・効果音を使用する。
extern int img_enemyShotMediumOval[9];
extern int sound_enemyShot_heavy;

namespace
{
    constexpr double NUE_PI = 3.14159265358979323846;
    constexpr double NUE_TWO_PI = NUE_PI * 2.0;

    // 1回の発射で作る蛇の本数。通常型と折返し型を交互に配置する。
    constexpr int NUE_RAY_COUNT = 64;

    // 各蛇の弾列。弾の間隔は speed * emitInterval となり、
    // 中楕円弾の長径とほぼ同じになるようにしている。
    constexpr int NUE_EMIT_INTERVAL = 4;
    constexpr int NUE_EMIT_BURSTS = 10;

    // 次の64方向発射までの間隔。
    constexpr int NUE_WAVE_INTERVAL = 150;

    constexpr double NUE_BULLET_SPEED = 2.35;
    constexpr double NUE_ANGLE_STEP = NUE_TWO_PI / NUE_RAY_COUNT;

    // 0～1を滑らかに補間する。
    double NueSnake_SmoothStep(double t)
    {
        if (t < 0.0) t = 0.0;
        if (t > 1.0) t = 1.0;
        return t * t * (3.0 - 2.0 * t);
    }

    // 1個の中楕円弾を弾セットのリスト末尾へ追加する。
    void NueSnake_AppendShot(sEnemyShotSet* pSet, int rayIndex)
    {
        const int type = rayIndex & 1; // 0:通常進行型、1:折返し型
        const double baseAngle = pSet->muki + NUE_ANGLE_STEP * rayIndex;
        const double phase = rayIndex * 0.371 + (type ? 0.93 : 0.0);

        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = pSet->x;
        pShot->y = pSet->y;
        pShot->muki = baseAngle;
        pShot->speed = NUE_BULLET_SPEED;
        pShot->kind = img_enemyShotMediumOval[type ? 4 : 3];
        pShot->margin = 240;

        // param_i[0]: 蛇の種類（0:通常、1:折返し）
        pShot->param_i[0] = type;

        // param_d[0]: 基準角度
        // param_d[1]: 蛇行位相
        // param_d[2]: 蛇行振幅
        // param_d[3]: 蛇行周波数
        // param_d[4]: 折返し開始フレーム
        // param_d[5]: 折返しにかけるフレーム数
        pShot->param_d[0] = baseAngle;
        pShot->param_d[1] = phase;
        pShot->param_d[2] = type ? 0.36 : 0.48;
        pShot->param_d[3] = type ? 0.046 : 0.052;
        pShot->param_d[4] = type ? 52.0 : 0.0;
        pShot->param_d[5] = type ? 40.0 : 1.0;

        // pShot->count はメインルーチンが管理するため、ここでは変更しない。
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // 蛇行する弾列を更新する。
    // 同じrayIndexの弾は同じ軌道式を使い、発射時刻だけが異なる。
    // そのため、先に発射された弾が先端、後続弾が胴体・尾となる。
    void ShotNueSnakeShow(sEnemyShotSet* pSet)
    {
        // 一定間隔で64方向分の弾を追加する。
        // 10回の発射で各方向に10個の弾が並び、一本の蛇状の列になる。
        if (pSet->count < NUE_EMIT_INTERVAL * NUE_EMIT_BURSTS &&
            pSet->count % NUE_EMIT_INTERVAL == 0) {
            for (int i = 0; i < NUE_RAY_COUNT; i++) {
                NueSnake_AppendShot(pSet, i);
            }
        }

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            const double age = static_cast<double>(pShot->count);
            const double baseAngle = pShot->param_d[0];
            const double phase = pShot->param_d[1];
            const double amplitude = pShot->param_d[2];
            const double frequency = pShot->param_d[3];

            // 基本波に小さな副波を重ね、機械的すぎない蛇行にする。
            double angle = baseAngle
                + amplitude * std::sin(age * frequency + phase)
                + 0.085 * std::sin(age * frequency * 0.47 + phase * 1.31);

            if (pShot->param_i[0] == 1) {
                // 折返し型は一定時間進んだ後、滑らかに180度反転する。
                const double turnStart = pShot->param_d[4];
                const double turnDuration = pShot->param_d[5];
                const double turnProgress = NueSnake_SmoothStep(
                    (age - turnStart) / turnDuration);
                angle += NUE_PI * turnProgress;
            }

            // 中楕円弾の長軸も、そのフレームの進行方向へ向ける。
            pShot->muki = angle;
            pShot->x += pShot->speed * std::cos(angle);
            pShot->y += pShot->speed * std::sin(angle);

            pShot = pShot->next;
        }
    }

    // 新しい64方向の蛇行弾セットを登録する。
    void NueSnake_CreateWave(double x, double y, double rotation)
    {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotNueSnakeShow;
        pSet->x = x;
        pSet->y = y;
        pSet->muki = rotation;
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

// 敵本体の弾幕パターン
void EnemyPat_NueSnakeShow_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 162.0;
        enemy.maxHp = enemy.hp = 200; // 変更しないこと
    }
    else {
        // 発射位置がゆっくり左右・上下に動き、蛇の軌跡に変化をつける。
        enemy.x = 240.0 + 82.0 * std::sin((count - 1) * 0.0055);
        enemy.y = 162.0 + 15.0 * std::sin((count - 1) * 0.0027);
    }

    if (count % NUE_WAVE_INTERVAL == 1) {
        // 全方向弾幕の基準角度を少しずつ回転させる。
        // 自機方向を基準にすることで、波ごとに配置が変わる。
        const double originX = enemy.x;
        const double originY = enemy.y + 10.0;
        const double targetAngle = std::atan2(player.y - originY, player.x - originX);
        const double rotation = targetAngle + count * 0.0021;

        if (CheckSoundMem(sound_enemyShot_heavy)) {
            StopSoundMem(sound_enemyShot_heavy);
        }
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        NueSnake_CreateWave(originX, originY, rotation);
    }
}
