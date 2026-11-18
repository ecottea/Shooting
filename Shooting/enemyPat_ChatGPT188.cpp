#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 観覧車「終わらない空中遊覧」
// 白い二重円周、シアンのスポーク、水平を保つゴンドラを敵弾で構成する。
// 構造部分は毎フレーム座標を再計算して回転させ、ゴンドラから扇状弾を発射する。

namespace {

    constexpr double WHEEL_CENTER_X = 240.0;
    constexpr double WHEEL_CENTER_Y = 240.0;
    constexpr double WHEEL_ROTATION_SPEED = 0.008;
    constexpr double TWO_PI = DX_PI * 2.0;
    constexpr int GONDOLA_COUNT = 12;

    // param_i[0] : 0 = 観覧車の構造弾、1 = 発射後に直進する攻撃弾
    // 構造弾の param_d : [0] = 基準角度、[1] = 半径、[2] = 水平オフセット、[3] = 垂直オフセット
    static void AddWheelPart(sEnemyShotSet* pSet, double angle, double radius,
        double offsetX, double offsetY, int kind)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = WHEEL_CENTER_X + radius * cos(angle) + offsetX;
        pShot->y = WHEEL_CENTER_Y + radius * sin(angle) + offsetY;
        pShot->muki = 0.0;
        pShot->speed = 0.0;
        pShot->kind = kind;
        pShot->param_i[0] = 0;
        pShot->param_d[0] = angle;
        pShot->param_d[1] = radius;
        pShot->param_d[2] = offsetX;
        pShot->param_d[3] = offsetY;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    static void AddMovingShot(sEnemyShotSet* pSet, double x, double y,
        double angle, double speed)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = angle;
        pShot->speed = speed;
        pShot->kind = img_enemyShotSmallBall[5]; // マゼンタの小玉
        pShot->param_i[0] = 1;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    static void BuildFerrisWheel(sEnemyShotSet* pSet)
    {
        // 二重の円周。少しずらした白い弾列で太いフレームに見せる。
        constexpr int RIM_DOT_COUNT = 160;
        for (int i = 0; i < RIM_DOT_COUNT; i++) {
            const double angle = TWO_PI * i / RIM_DOT_COUNT;
            AddWheelPart(pSet, angle, 200.0, 0.0, 0.0, img_enemyShotMediumBall[6]);
            AddWheelPart(pSet, angle, 208.0, 0.0, 0.0, img_enemyShotMediumBall[6]);
        }

        // 中心から外周へ伸びる12本のスポーク。
        constexpr int SPOKE_COUNT = 12;
        constexpr int SPOKE_DOT_COUNT = 24;
        for (int i = 0; i < SPOKE_COUNT; i++) {
            const double angle = TWO_PI * i / SPOKE_COUNT;
            for (int j = 0; j < SPOKE_DOT_COUNT; j++) {
                const double radius = 16.0 + j * 8.0;
                AddWheelPart(pSet, angle, radius, 0.0, 0.0, img_enemyShotMediumBall[3]);
            }
        }

        // ゴンドラは車輪の回転位置に追従するが、箱の部分は画面に対して常に水平。
        // 吊り材3個 + 箱の上辺3個・側面2個・底辺3個で小さなゴンドラを表現する。
        for (int i = 0; i < GONDOLA_COUNT; i++) {
            const double angle = -DX_PI / 2.0 + TWO_PI * i / GONDOLA_COUNT;

            AddWheelPart(pSet, angle, 208.0, 0.0, 3.0, img_enemyShotSmallBall[6]);
            AddWheelPart(pSet, angle, 208.0, 0.0, 6.0, img_enemyShotSmallBall[6]);
            AddWheelPart(pSet, angle, 208.0, 0.0, 9.0, img_enemyShotSmallBall[6]);

            // 上辺
            AddWheelPart(pSet, angle, 208.0, -10.0, 12.0, img_enemyShotMediumBall[1]);
            AddWheelPart(pSet, angle, 208.0, 0.0, 12.0, img_enemyShotMediumBall[1]);
            AddWheelPart(pSet, angle, 208.0, 10.0, 12.0, img_enemyShotMediumBall[1]);
            // 側面
            AddWheelPart(pSet, angle, 208.0, -10.0, 18.0, img_enemyShotMediumBall[1]);
            AddWheelPart(pSet, angle, 208.0, 10.0, 18.0, img_enemyShotMediumBall[1]);
            // 底辺
            AddWheelPart(pSet, angle, 208.0, -7.0, 24.0, img_enemyShotMediumBall[8]);
            AddWheelPart(pSet, angle, 208.0, 0.0, 24.0, img_enemyShotMediumBall[8]);
            AddWheelPart(pSet, angle, 208.0, 7.0, 24.0, img_enemyShotMediumBall[8]);
        }

        // 中央の軸受け。
        AddWheelPart(pSet, 0.0, 0.0, 0.0, 0.0, img_enemyShotLargeBall[3]);
    }

    static void FerrisWheelPattern(sEnemyShotSet* pSet)
    {
        if (pSet->count == 0) {
            BuildFerrisWheel(pSet);
        }

        const double rotation = pSet->count * WHEEL_ROTATION_SPEED;

        // 構造弾は車輪の回転に合わせて配置し直し、攻撃弾は一定速度で直進させる。
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                const double angle = pShot->param_d[0] + rotation;
                const double radius = pShot->param_d[1];
                pShot->x = WHEEL_CENTER_X + radius * cos(angle) + pShot->param_d[2];
                pShot->y = WHEEL_CENTER_Y + radius * sin(angle) + pShot->param_d[3];
            }
            else {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            pShot = pShot->next;
        }

        // 42フレームごとに発射担当のゴンドラを切り替える。
        // それぞれのゴンドラから、プレイヤーの現在位置を狙った扇状弾を放つ。
        if (pSet->count > 0 && pSet->count % 42 == 0) {
            const int gondolaIndex = (pSet->count / 42 - 1) % GONDOLA_COUNT;
            const double gondolaAngle = -DX_PI / 2.0
                + TWO_PI * gondolaIndex / GONDOLA_COUNT + rotation;
            const double originX = WHEEL_CENTER_X + 208.0 * cos(gondolaAngle);
            const double originY = WHEEL_CENTER_Y + 208.0 * sin(gondolaAngle) + 12.0;
            const double targetAngle = atan2(player.y - originY, player.x - originX);

            if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
            PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

            constexpr int FAN_SHOT_COUNT = 7;
            constexpr double FAN_SPREAD = 0.48;
            for (int i = 0; i < FAN_SHOT_COUNT; i++) {
                const double offset = -FAN_SPREAD / 2.0
                    + FAN_SPREAD * i / (FAN_SHOT_COUNT - 1);
                AddMovingShot(pSet, originX, originY, targetAngle + offset, 3.4);
            }
        }
    }

} // namespace

// 敵本体のパターン
void EnemyPat_FerrisWheel_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 100; // 変更しないこと

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = FerrisWheelPattern;
        pEnemyShotSet->x = WHEEL_CENTER_X;
        pEnemyShotSet->y = WHEEL_CENTER_Y;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->count = -15;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
