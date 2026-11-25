// enemyPat_YamatoTorus.cpp
// 神秘「ヤマトトーラス」実装ファイル

#include <cmath>
#include "gv.h"

namespace {

    constexpr double kScreenWidth = 480.0;
    constexpr double kScreenHeight = 480.0;
    constexpr double kTwoPi = DX_PI * 2.0;
    constexpr int    kMaxWrapCount = 2; // トーラス折り返しの上限回数

    void AppendEnemyShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    sEnemyShotSet* CreateEnemyShotSet(
        sEnemyShotSet::PatternFunc func,
        double x,
        double y,
        double muki,
        int kind,
        int aliveFrames
    ) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->x = x;
        pSet->y = y;
        pSet->muki = muki;
        pSet->patternFunc = func;
        pSet->count = 0;
        pSet->kind = kind;
        pSet->alive = aliveFrames;

        for (int i = 0; i < 16; ++i) {
            pSet->param_i[i] = 0;
            pSet->param_d[i] = 0.0;
        }

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;

        return pSet;
    }

    sEnemyShot* CreateEnemyShot(
        double x,
        double y,
        double muki,
        double speed,
        int kind,
        double margin = 20.0
    ) {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->count = 0;
        pShot->kind = kind;
        pShot->margin = margin;

        for (int i = 0; i < 16; ++i) {
            pShot->param_i[i] = 0;
            pShot->param_d[i] = 0.0;
        }

        return pShot;
    }

    // 画面端を越えた弾をトーラス状に反対側へ折り返す（上限回数に達したらそのまま画面外へ抜ける）
    // param_i[1]: これまでの折り返し回数
    void ApplyToroidalWrap(sEnemyShot* pShot, bool wrapX, bool wrapY) {
        if (pShot->param_i[1] >= kMaxWrapCount) {
            return;
        }

        bool wrapped = false;

        if (wrapX) {
            if (pShot->x < 0.0) {
                pShot->x += kScreenWidth;
                wrapped = true;
            }
            else if (pShot->x > kScreenWidth) {
                pShot->x -= kScreenWidth;
                wrapped = true;
            }
        }

        if (wrapY) {
            if (pShot->y < 0.0) {
                pShot->y += kScreenHeight;
                wrapped = true;
            }
            else if (pShot->y > kScreenHeight) {
                pShot->y -= kScreenHeight;
                wrapped = true;
            }
        }

        if (wrapped) {
            pShot->param_i[1] += 1;
        }
    }

    // ============================================================
    // 弾幕1：トーラス環状弾（二重リング＋左右/下端の空間折り返し）
    // param_i[0]: 1リングあたりの弾数
    // param_d[0]: 緩やかな角速度（rad/frame）
    // param_d[1]: 基準弾速
    // ============================================================
    static void ShotTorusRing(sEnemyShotSet* pEnemyShotSet) {
        const int ways = (pEnemyShotSet->param_i[0] > 0) ? pEnemyShotSet->param_i[0] : 16;
        const double angularVel = pEnemyShotSet->param_d[0];
        const double baseSpeed = (pEnemyShotSet->param_d[1] > 0.0) ? pEnemyShotSet->param_d[1] : 2.0;

        static constexpr int kMainColors[4] = { 0, 5, 4, 1 }; // 0:赤, 5:マゼンタ, 4:青, 1:黄
        const int colorA = kMainColors[pEnemyShotSet->kind % 4];
        const int colorB = kMainColors[(pEnemyShotSet->kind + 1) % 4];

        if (pEnemyShotSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_medium);

            for (int ring = 0; ring < 2; ++ring) {
                const double phase = (ring == 0) ? 0.0 : (DX_PI / ways);
                const double speedScale = (ring == 0) ? 1.0 : 0.82;
                const int img = (ring == 0)
                    ? img_enemyShotMediumBall[colorA]
                    : img_enemyShotMediumBall[colorB];

                for (int i = 0; i < ways; ++i) {
                    const double angle = pEnemyShotSet->muki + phase + (kTwoPi * i) / ways;
                    sEnemyShot* pShot = CreateEnemyShot(
                        pEnemyShotSet->x,
                        pEnemyShotSet->y,
                        angle,
                        baseSpeed * speedScale,
                        img,
                        20.0
                    );
                    pShot->param_d[0] = (ring == 0) ? angularVel : -angularVel * 0.8;
                    pShot->param_i[0] = ring;
                    AppendEnemyShot(pEnemyShotSet, pShot);
                }
            }
        }

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->count < 70) {
                pShot->muki += pShot->param_d[0];
            }

            pShot->x += pShot->speed * std::cos(pShot->muki);
            pShot->y += pShot->speed * std::sin(pShot->muki);

            // 左右と下端でトーラス折り返し（上端は抜けた際にそのまま消去させる）
            ApplyToroidalWrap(pShot, true, (pShot->y > kScreenHeight));

            pShot = pShot->next;
        }
    }

    // ============================================================
    // 弾幕2：横方向飛来弾（左右端付近から内側へ流れつつ折り返す菱形弾）
    // param_i[0]: 弾数
    // param_d[0]: 進行角度（rad）
    // param_d[1]: 弾速
    // ============================================================
    static void ShotSideFlankDiamond(sEnemyShotSet* pEnemyShotSet) {
        const int countPerWave = (pEnemyShotSet->param_i[0] > 0) ? pEnemyShotSet->param_i[0] : 5;
        const double dirAngle = pEnemyShotSet->param_d[0];
        const double speed = (pEnemyShotSet->param_d[1] > 0.0) ? pEnemyShotSet->param_d[1] : 2.2;

        const int colorIdx = (pEnemyShotSet->kind % 2 == 0) ? 6 : 8; // 6:白, 8:橙

        if (pEnemyShotSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);

            for (int i = 0; i < countPerWave; ++i) {
                const double offsetY = (i - countPerWave * 0.5) * 22.0;
                const double spreadAngle = dirAngle + (i - countPerWave * 0.5) * 0.045;

                sEnemyShot* pShot = CreateEnemyShot(
                    pEnemyShotSet->x,
                    pEnemyShotSet->y + offsetY,
                    spreadAngle,
                    speed,
                    img_enemyShotDiamond[colorIdx],
                    20.0
                );
                AppendEnemyShot(pEnemyShotSet, pShot);
            }
        }

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * std::cos(pShot->muki);
            pShot->y += pShot->speed * std::sin(pShot->muki);

            // 横方向飛来弾は左右端で折り返し、上下は画面外へ抜ける
            ApplyToroidalWrap(pShot, true, false);

            pShot = pShot->next;
        }
    }

    // ============================================================
    // 弾幕3：重なり合う鱗弾リング（主環と交差して抜け道の形を変化させる）
    // param_i[0]: 弾数
    // param_d[0]: 基準弾速
    // ============================================================
    static void ShotOverlayScaleRing(sEnemyShotSet* pEnemyShotSet) {
        const int ways = (pEnemyShotSet->param_i[0] > 0) ? pEnemyShotSet->param_i[0] : 14;
        const double speed = (pEnemyShotSet->param_d[0] > 0.0) ? pEnemyShotSet->param_d[0] : 1.75;

        const int colorIdx = (pEnemyShotSet->kind % 2 == 0) ? 3 : 2; // 3:シアン, 2:緑

        if (pEnemyShotSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);

            for (int i = 0; i < ways; ++i) {
                const double angle = pEnemyShotSet->muki + (kTwoPi * i) / ways;
                sEnemyShot* pShot = CreateEnemyShot(
                    pEnemyShotSet->x,
                    pEnemyShotSet->y,
                    angle,
                    speed,
                    img_enemyShotScale[colorIdx],
                    20.0
                );
                AppendEnemyShot(pEnemyShotSet, pShot);
            }
        }

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * std::cos(pShot->muki);
            pShot->y += pShot->speed * std::sin(pShot->muki);

            // 折り返した弾群と交差しやすいよう左右折り返しを適用
            ApplyToroidalWrap(pShot, true, false);

            pShot = pShot->next;
        }
    }

} // namespace

// ============================================================
// 敵本体パターン：神秘「ヤマトトーラス」
// ============================================================
void EnemyPat_YamatoTorras_Gemini() {
    static int moveDir = 1;
    static double ringAngle = 0.0;
    static int waveNo = 0;

    if (count == 1) {
        enemy.x = kScreenWidth * 0.5; // 240.0
        enemy.y = 74.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        ringAngle = DX_PI * 0.5;
        waveNo = 0;
    }
    else {
        // 画面上部をゆったり左右往復
        enemy.x += 0.85 * static_cast<double>(moveDir);
        enemy.y = 74.0 + 8.0 * std::sin(count * 0.03);

        if (enemy.x < 120.0) {
            enemy.x = 120.0;
            moveDir = 1;
        }
        else if (enemy.x > kScreenWidth - 120.0) {
            enemy.x = kScreenWidth - 120.0;
            moveDir = -1;
        }
        else if (count % 160 == 0) {
            moveDir *= -1;
        }
    }

    // 時間経過に応じて発射テンポをわずかに詰める（42 -> 30 フレーム）
    const double progress = (count < 1800) ? (static_cast<double>(count) / 1800.0) : 1.0;
    const int ringInterval = static_cast<int>(42.0 - 12.0 * progress)*2;

    // 1. トーラス環状弾群
    if (count == 1 || (count > 1 && count % ringInterval == 0)) {
        const int jitter = GetRand(4) - 2; // -2..+2 の微小な揺らぎ
        const double spin = (waveNo % 2 == 0) ? 0.0055 : -0.0055;

        sEnemyShotSet* pRing = CreateEnemyShotSet(
            ShotTorusRing,
            enemy.x,
            enemy.y + 8.0,
            ringAngle,
            waveNo,
            120
        );
        pRing->param_i[0] = 16;
        pRing->param_d[0] = spin;
        pRing->param_d[1] = 1.95 + 0.30 * progress + jitter * 0.01;

        ringAngle += (DX_PI / 16.0) * 0.75;
        ++waveNo;
    }

    // 2. 横方向から飛来する弾群（左右交互に展開）
    if (count >= 60 && count % 75 == 0) {
        const int sideIndex = (count / 75) % 2; // 0:左端から右へ, 1:右端から左へ
        const double spawnX = (sideIndex == 0) ? 12.0 : (kScreenWidth - 12.0);
        const double spawnY = 170.0 + static_cast<double>(GetRand(120)); // 170..290
        const double dirAngle = (sideIndex == 0) ? 0.0 : DX_PI;

        sEnemyShotSet* pSide = CreateEnemyShotSet(
            ShotSideFlankDiamond,
            spawnX,
            spawnY,
            dirAngle,
            sideIndex,
            120
        );
        pSide->param_i[0] = 5;
        pSide->param_d[0] = dirAngle;
        pSide->param_d[1] = 2.15 + 0.25 * progress;
    }

    // 3. 弾群の重なりを作る鱗弾リング
    if (count >= 90 && count % 64 == 0) {
        sEnemyShotSet* pOverlay = CreateEnemyShotSet(
            ShotOverlayScaleRing,
            enemy.x,
            enemy.y + 8.0,
            -ringAngle * 0.5,
            count / 64,
            120
        );
        pOverlay->param_i[0] = 14;
        pOverlay->param_d[0] = 1.70 + 0.20 * progress;
    }
}