// enemyPat_yamatoTorus.cpp
// 神秘「ヤマトトーラス」
// 左右の画面端から自機位置を基準にした角度でナイフ弾を撃ち込み、
// 発射後は方向転換させず、画面を横断する交差弾幕を形成する。

#include "gv.h"
#include <cmath>

// enemyPat_sampleForAI.cpp と同じ共有素材・サウンド関数を参照する。
extern int img_enemyShotBullet[];
extern int sound_enemyCharge;
extern int sound_enemyShot_medium;
extern void StopAndPlaySoundMem(int soundHandle);

namespace {

    // ============================================================
    // 調整用定数
    // ============================================================
    constexpr int    YT_WARNING_FRAMES = 55;   // 開始から初弾までの予告時間
    constexpr int    YT_VOLLEY_INTERVAL = 12*2;  // 発射セットの間隔
    constexpr int    YT_KNIFE_PER_SIDE = 6;   // 片側から1回に発射する弾数
    constexpr double YT_KNIFE_SPEED = 5.0/2;     // ナイフ弾の基本速度
    constexpr double YT_START_LEFT_X = -18.0;
    constexpr double YT_START_RIGHT_X = 498.0;
    constexpr double YT_START_TOP_Y = 48.0;
    constexpr double YT_START_BOTTOM_Y = 432.0;
    constexpr double YT_AIM_Y_SPREAD = 22.0;  // 自機周辺に作る狙いの縦幅
    constexpr double YT_AIM_X_SPREAD = 9.0;   // 自機周辺に作る狙いの横幅

    // 波ごとに狙いの高さをずらし、同じ場所に隙間が固定されるのを防ぐ。
    constexpr double YT_PHASE_SHIFT[4] = { -18.0, 8.0, 18.0, -8.0 };

    static double ClampYamato(double value, double minValue, double maxValue)
    {
        if (value < minValue) return minValue;
        if (value > maxValue) return maxValue;
        return value;
    }

    // 弾を弾セットの双方向リスト末尾に追加する。
    // count はメインルーチン側で管理するため、この関数では変更しない。
    static void AddYamatoKnife(
        sEnemyShotSet* pEnemyShotSet,
        double x,
        double y,
        double targetX,
        double targetY,
        double speed,
        int colorIndex)
    {
        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = x;
        pEnemyShot->y = y;
        pEnemyShot->muki = atan2(targetY - y, targetX - x);
        pEnemyShot->speed = speed;
        pEnemyShot->kind = img_enemyShotBullet[colorIndex];
        pEnemyShot->margin = 20.0;

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    // 1セット分のナイフ弾を生成し、生成済みの弾を直進させる。
    static void ShotYamatoTorus(sEnemyShotSet* pEnemyShotSet)
    {
        if (pEnemyShotSet->count == 0) {
            const int wave = pEnemyShotSet->kind;
            const double phaseShift = YT_PHASE_SHIFT[wave % 4];
            const double aimBaseY = ClampYamato(player.y, 90.0, 410.0);

            for (int i = 0; i < YT_KNIFE_PER_SIDE; i++) {
                const double t = static_cast<double>(i) /
                    static_cast<double>(YT_KNIFE_PER_SIDE - 1);

                // 左から右へ：発射位置のY順と狙い位置のY順を逆にして交差させる。
                const double leftY = YT_START_TOP_Y +
                    (YT_START_BOTTOM_Y - YT_START_TOP_Y) * t;
                const double leftTargetX = ClampYamato(
                    player.x + (i - 2.5) * YT_AIM_X_SPREAD, 35.0, 445.0);
                const double leftTargetY = ClampYamato(
                    aimBaseY + (2.5 - i) * YT_AIM_Y_SPREAD + phaseShift,
                    35.0, 445.0);

                AddYamatoKnife(
                    pEnemyShotSet,
                    YT_START_LEFT_X,
                    leftY,
                    leftTargetX,
                    leftTargetY,
                    YT_KNIFE_SPEED + (i % 3) * 0.15,
                    5); // マゼンタ

                // 右から左へ：左側とは逆順の狙いを与え、反対向きの交差列を作る。
                const double rightY = YT_START_BOTTOM_Y -
                    (YT_START_BOTTOM_Y - YT_START_TOP_Y) * t;
                const double rightTargetX = ClampYamato(
                    player.x - (i - 2.5) * YT_AIM_X_SPREAD, 35.0, 445.0);
                const double rightTargetY = ClampYamato(
                    aimBaseY + (i - 2.5) * YT_AIM_Y_SPREAD - phaseShift,
                    35.0, 445.0);

                AddYamatoKnife(
                    pEnemyShotSet,
                    YT_START_RIGHT_X,
                    rightY,
                    rightTargetX,
                    rightTargetY,
                    YT_KNIFE_SPEED + ((i + 1) % 3) * 0.15,
                    3); // シアン
            }
        }

        // 発射後は角度を変えずに直進させる。
        // pEnemyShot->count の更新と画面外弾の消去はメインルーチンに任せる。
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }

    // 弾セットを登録する。
    // pEnemyShotSet->count はメインルーチン側で更新する。
    static void CreateYamatoTorusVolley(int wave)
    {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotYamatoTorus;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = wave;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}

// 敵本体のパターン
void EnemyPat_YamatoTorras_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 70.0;
        enemy.maxHp = enemy.hp = 200; // 変更しないこと
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else {
        // ボスは上部でゆっくり左右に移動する。
        const double t = static_cast<double>(count - 1);
        enemy.x = 240.0 + 52.0 * sin(t * 0.008);
        enemy.y = 70.0 + 6.0 * sin(t * 0.016);
    }

    // 予告後、左右から交互ではなく同時にナイフ弾の列を流し込む。
    // 発射位置・狙い位置・角度は発射時に確定し、飛翔中は追尾しない。
    if (count >= YT_WARNING_FRAMES &&
        (count - YT_WARNING_FRAMES) % YT_VOLLEY_INTERVAL == 0) {
        const int wave = (count - YT_WARNING_FRAMES) / YT_VOLLEY_INTERVAL;
        CreateYamatoTorusVolley(wave);

        // 発射音の連打を避け、数セットごとに鳴らす。
        if (wave % 4 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }
    }
}
