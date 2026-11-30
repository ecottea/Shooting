// enemyPat_amplifyEcho.cpp
// 山彦「アンプリファイエコー」
// 72wayの鱗弾を画面外へ撃ち出し、画面外の境界で反射した弾を大玉に変化させる。
// Lunatic相当の構成（反射後は全弾が大玉）。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {
    // ============================================================
    // 調整用定数
    // ============================================================
    constexpr int    ECHO_WAY = 72-15;
    constexpr int    ECHO_INTERVAL = 270;       // 発射周期
    constexpr int    ECHO_CHARGE_TIME = 42;     // 予告から発射まで
    constexpr double ECHO_SPEED = 2.35;         // 発射時の弾速
    constexpr double ECHO_RETURN_SPEED_RATE = 1.05;
    constexpr double ECHO_REFLECT_LEFT = -32.0;
    constexpr double ECHO_REFLECT_RIGHT = 512.0;
    constexpr double ECHO_REFLECT_TOP = -32.0;
    constexpr double ECHO_REFLECT_BOTTOM = 512.0;
    constexpr double ECHO_OUTSIDE_MARGIN = 64.0;
    constexpr double ECHO_RETURN_MARGIN = 20.0;
    constexpr double ECHO_GAP_HALF_ANGLE = DX_PI / 6.0; // 自機方向に残す隙間の半角
    constexpr double ECHO_FAN_ANGLE = DX_PI * 2.0 - ECHO_GAP_HALF_ANGLE * 2.0;

    constexpr int ECHO_SCALE_COLOR = 3;          // シアンの鱗弾
    constexpr int ECHO_LARGE_BALL_COLOR = 6;     // 白い大玉

    // 角度を -PI～PI の範囲に正規化する。
    static double NormalizeAngle(double angle)
    {
        while (angle > DX_PI) angle -= DX_PI * 2.0;
        while (angle < -DX_PI) angle += DX_PI * 2.0;
        return angle;
    }

    // 1回目の画面外反射を担当する弾幕セット。
    static void ShotAmplifyEcho(sEnemyShotSet* pEnemyShotSet)
    {
        if (pEnemyShotSet->count == 0) {
            sEnemyShot* pEnemyShot;

            // 自機方向を中心に弾を撃たない60度の隙間を作り、残り300度へ72発を配置。
            // 弾は一度画面外へ出てから戻るため、発射直後は敵の真下に退避できる。
            for (int i = 0; i < ECHO_WAY; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = pEnemyShotSet->muki + ECHO_GAP_HALF_ANGLE
                    + ECHO_FAN_ANGLE * i / (ECHO_WAY - 1);
                pEnemyShot->speed = ECHO_SPEED;
                pEnemyShot->kind = img_enemyShotScale[ECHO_SCALE_COLOR];
                pEnemyShot->margin = ECHO_OUTSIDE_MARGIN;

                // param_i[0]: 左右方向で反射済み
                // param_i[1]: 上下方向で反射済み
                // param_i[2]: 大玉へ変化済み
                // param_i[3]: 画面内へ戻り、通常の削除マージンへ戻した
                pEnemyShot->param_i[0] = 0;
                pEnemyShot->param_i[1] = 0;
                pEnemyShot->param_i[2] = 0;
                pEnemyShot->param_i[3] = 0;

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

            bool reflectedThisFrame = false;

            // 左右の境界で1回だけ反射。
            if (pShot->param_i[0] == 0) {
                if (pShot->x < ECHO_REFLECT_LEFT) {
                    pShot->x = ECHO_REFLECT_LEFT * 2.0 - pShot->x;
                    pShot->muki = DX_PI - pShot->muki;
                    pShot->param_i[0] = 1;
                    reflectedThisFrame = true;
                }
                else if (pShot->x > ECHO_REFLECT_RIGHT) {
                    pShot->x = ECHO_REFLECT_RIGHT * 2.0 - pShot->x;
                    pShot->muki = DX_PI - pShot->muki;
                    pShot->param_i[0] = 1;
                    reflectedThisFrame = true;
                }
            }

            // 上下の境界で1回だけ反射。
            if (pShot->param_i[1] == 0) {
                if (pShot->y < ECHO_REFLECT_TOP) {
                    pShot->y = ECHO_REFLECT_TOP * 2.0 - pShot->y;
                    pShot->muki = -pShot->muki;
                    pShot->param_i[1] = 1;
                    reflectedThisFrame = true;
                }
                else if (pShot->y > ECHO_REFLECT_BOTTOM) {
                    pShot->y = ECHO_REFLECT_BOTTOM * 2.0 - pShot->y;
                    pShot->muki = -pShot->muki;
                    pShot->param_i[1] = 1;
                    reflectedThisFrame = true;
                }
            }

            if (reflectedThisFrame && pShot->param_i[2] == 0) {
                // 反射を山彦の「増幅」として表現。Lunatic相当なので全弾を白い大玉へ。
                pShot->kind = img_enemyShotLargeBall[ECHO_LARGE_BALL_COLOR];
                pShot->speed *= ECHO_RETURN_SPEED_RATE;
                pShot->param_i[2] = 1;

                // 1波につき最初の反射時だけ効果音を鳴らす。
                if (pEnemyShotSet->param_i[0] == 0) {
                    StopAndPlaySoundMem(sound_enemyShot_extreme);
                    pEnemyShotSet->param_i[0] = 1;
                }
            }

            // 反射直後は画面外に残るため、画面内へ戻るまでは広いmarginを維持する。
            // 画面内へ戻った後は通常のmarginへ戻し、次に画面外へ抜けたらメインルーチンに消去させる。
            if (pShot->param_i[2] != 0 && pShot->param_i[3] == 0) {
                if (pShot->x >= -ECHO_RETURN_MARGIN
                    && pShot->x <= 480.0 + ECHO_RETURN_MARGIN
                    && pShot->y >= -ECHO_RETURN_MARGIN
                    && pShot->y <= 480.0 + ECHO_RETURN_MARGIN) {
                    pShot->margin = ECHO_RETURN_MARGIN;
                    pShot->param_i[3] = 1;
                }
            }

            pShot->muki = NormalizeAngle(pShot->muki);
            pShot = pShot->next;
        }
    }

    // 1波分の弾幕セットを登録する。
    static void CreateAmplifyEchoWave(double x, double y, double gapAngle)
    {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotAmplifyEcho;
        pEnemyShotSet->x = x;
        pEnemyShotSet->y = y;
        pEnemyShotSet->muki = gapAngle;
        pEnemyShotSet->kind = 0;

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
void EnemyPat_AmplifyEcho_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 58.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else {
        // 左右へゆっくり移動。左右の画面端までの距離が変わるため、反射後の到着時刻にも差が生まれる。
        enemy.x = 240.0 + 135.0 * sin((count - 1) * 0.009);
        enemy.y = 58.0 + 8.0 * sin((count - 1) * 0.018);
    }

    const int phase = (count - 1) % ECHO_INTERVAL;

    if (phase == 0 && count != 1) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else if (phase == ECHO_CHARGE_TIME) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // 響子の真下には弾が来ないよう、画面下方向を中心に隙間を作る。
        // この隙間を利用して発射直後に接近できるが、反射後は左右・上方から弾が戻る。
        CreateAmplifyEchoWave(enemy.x, enemy.y + 8.0, DX_PI / 2.0);
    }
}
