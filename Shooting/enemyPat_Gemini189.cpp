#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {
    // 画面サイズ（480x480）の基準座標
    constexpr double kCenterX = 240.0;
    constexpr double kTopY = 72.0;

    // 効果音再生ヘルパー（多重再生を防止しつつ鳴らす）
    void PlayShotSE(int soundHandle) {
        if (CheckSoundMem(soundHandle)) {
            StopSoundMem(soundHandle);
        }
        PlaySoundMem(soundHandle, DX_PLAYTYPE_BACK);
    }

    // リスト末尾へ sEnemyShot を追加するヘルパー
    void AppendEnemyShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // 新しい sEnemyShotSet を生成して登録するヘルパー
    sEnemyShotSet* CreateShotSet(
        sEnemyShotSet::PatternFunc func,
        double x,
        double y,
        double muki,
        int kind,
        int alive = 120
    ) {
        auto* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = func;
        pSet->x = x;
        pSet->y = y;
        pSet->muki = muki;
        pSet->kind = kind;
        pSet->alive = alive;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
        return pSet;
    }

    // ================================================================
    // ブーバ弾幕 1: うねる渦巻弾（丸弾・有機的な曲線とふわりとした広がり）
    // param_d[0]: 基準角度, param_d[1]: 渦の回転方向符号
    // ================================================================
    static void ShotBoubaSpiral(sEnemyShotSet* pSet) {
        if (pSet->count == 0) {
            PlayShotSE(sound_enemyShot_medium);

            const int numArms = 4;
            const int colorCycle[4] = { 4, 3, 5, 6 }; // 青, シアン, マゼンタ, 白
            const double baseAngle = pSet->param_d[0];
            const double dirSign = pSet->param_d[1];

            for (int i = 0; i < numArms; ++i) {
                auto* pShot = new sEnemyShot;
                const double angle = baseAngle + (DX_PI * 2.0 / numArms) * i;
                const double spawnRadius = 14.0;

                pShot->x = pSet->x + cos(angle) * spawnRadius;
                pShot->y = pSet->y + sin(angle) * spawnRadius;
                pShot->muki = angle;
                pShot->speed = 1.65;
                pShot->kind = img_enemyShotMediumBall[colorCycle[i % 4]];

                // param_d[0]: 初期角度, param_d[1]: 渦の旋回量, param_d[2]: 呼吸位相オフセット
                pShot->param_d[0] = angle;
                pShot->param_d[1] = dirSign * 0.014;
                pShot->param_d[2] = i * 0.7;
                pShot->param_i[0] = i;

                AppendEnemyShot(pSet, pShot);
            }

            // 外周を優しく彩る小玉を少量配置
            for (int j = 0; j < 4; ++j) {
                auto* pSub = new sEnemyShot;
                const double subAngle = baseAngle + DX_PI / 4.0 + (DX_PI / 2.0) * j;
                pSub->x = pSet->x + cos(subAngle) * 22.0;
                pSub->y = pSet->y + sin(subAngle) * 22.0;
                pSub->muki = subAngle + dirSign * 0.35;
                pSub->speed = 1.25;
                pSub->kind = img_enemyShotSmallBall[3]; // シアン小玉
                pSub->param_d[0] = pSub->muki;
                pSub->param_d[1] = -dirSign * 0.010;
                pSub->param_d[2] = j * 0.5;
                pSub->param_i[0] = 100 + j;

                AppendEnemyShot(pSet, pSub);
            }
        }

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            // 序盤はうねりながら進み、後半はふわりと膨らむように速度とカーブが変化
            const double t = (double)pShot->count;
            const double waveCurve = sin(t * 0.06 + pShot->param_d[2]) * 0.018;
            pShot->muki += pShot->param_d[1] + waveCurve;

            const double breathSpeed = 1.45 + 0.65 * sin(t * 0.045 + pShot->param_d[2]);
            pShot->speed = breathSpeed;

            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }

    // ================================================================
    // ブーバ弾幕 2: 呼吸するリング弾（一度収縮してから大きく膨張・加速）
    // param_d[0]: リング基準半径, param_i[0]: 弾数
    // ================================================================
    static void ShotBoubaBreathingRing(sEnemyShotSet* pSet) {
        const int numBullets = (pSet->param_i[0] > 0) ? pSet->param_i[0] : 16;
        const double baseRadius = (pSet->param_d[0] > 0.0) ? pSet->param_d[0] : 46.0;

        if (pSet->count == 0) {
            PlayShotSE(sound_enemyShot_light);

            for (int i = 0; i < numBullets*2; ++i) {
                auto* pShot = new sEnemyShot;
                const double theta = (DX_PI * 2.0 / numBullets/2) * i + pSet->muki;
                const int colorIdx = (i % 2 == 0) ? 4 : 3; // 青とシアンの交互

                pShot->x = pSet->x + cos(theta) * baseRadius;
                pShot->y = pSet->y + sin(theta) * baseRadius;
                pShot->muki = theta;
                pShot->speed = 0.0;
                pShot->kind = (i % 4 == 0)
                    ? img_enemyShotLargeBall[5]      // アクセントのマゼンタ大玉
                    : img_enemyShotMediumBall[colorIdx];

                // param_d[0]: 中心X, param_d[1]: 中心Y, param_d[2]: 角度theta
                pShot->param_d[0] = pSet->x;
                pShot->param_d[1] = pSet->y;
                pShot->param_d[2] = theta;

                AppendEnemyShot(pSet, pShot);
            }
        }

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            const int c = pShot->count;
            const double cx = pShot->param_d[0];
            const double cy = pShot->param_d[1];
            const double theta = pShot->param_d[2];

            if (c < 25) {
                // 0〜24F: 「キュッ」と中心へ収縮しながらわずかに回転
                const double ratio = (double)c / 25.0;
                const double r = baseRadius * (1.0 - 0.52 * sin(ratio * DX_PI * 0.5));
                const double rotTheta = theta + ratio * 0.25;
                pShot->x = cx + cos(rotTheta) * r;
                pShot->y = cy + sin(rotTheta) * r;
            }
            else if (c < 55) {
                // 25〜54F: 「ボワッ」と大きく膨張
                const double ratio = (double)(c - 25) / 30.0;
                const double r = baseRadius * (0.48 + 1.35 * sin(ratio * DX_PI * 0.5));
                const double rotTheta = theta + 0.25 + ratio * 0.15;
                pShot->x = cx + cos(rotTheta) * r;
                pShot->y = cy + sin(rotTheta) * r;
                pShot->muki = rotTheta;
            }
            else {
                // 55F以降: 膨らんだ勢いのまま滑らかに外へ流れる
                const double expandSpeed = 1.85 + ((c - 55) < 40 ? ((c - 55) * 0.015) : 0.6);
                pShot->x += expandSpeed * cos(pShot->muki);
                pShot->y += expandSpeed * sin(pShot->muki);
            }

            pShot = pShot->next;
        }
    }

    // ================================================================
    // キキ弾幕 1: クリスタル・ゲイル（溜め→トゲ状の幾何学放射＋高速直進）
    // param_d[0]: 基準角, param_i[0]: 発射開始フレーム
    // ================================================================
    static void ShotKikiCrystalGale(sEnemyShotSet* pSet) {
        const int fireFrame = (pSet->param_i[0] > 0) ? pSet->param_i[0] : 18;

        if (pSet->count == 0) {
            // 発射前の鋭い緊張感を演出するチャージ音
            PlayShotSE(sound_enemyCharge);
        }

        if (pSet->count == fireFrame) {
            PlayShotSE(sound_enemyShot_extreme);

            // 8方向のトゲ（偶数方向は速く長く、奇数方向はやや短くして星形・トゲの幾何学を作る）
            const int spikes = 8;
            const int bulletsPerSpike = 4;

            for (int s = 0; s < spikes; ++s) {
                const double spikeAngle = pSet->param_d[0] + (DX_PI * 2.0 / spikes) * s;
                const bool isPrimarySpike = (s % 2 == 0);
                const double baseSpeed = isPrimarySpike ? 5.6*0.7 : 4.1*0.7;

                for (int k = 0; k < bulletsPerSpike; ++k) {
                    auto* pShot = new sEnemyShot;
                    // わずかに角度をずらして鋭い「トゲの輪郭」を形成
                    const double spreadOffset = (k - (bulletsPerSpike - 1) * 0.5) * 0.045;
                    const double speedScale = 1.0 - k * 0.11;

                    pShot->x = pSet->x + cos(spikeAngle + spreadOffset) * 10.0;
                    pShot->y = pSet->y + sin(spikeAngle + spreadOffset) * 10.0;
                    pShot->muki = spikeAngle + spreadOffset;
                    pShot->speed = baseSpeed * speedScale;

                    // 鋭角的な短レーザーと菱形弾を配置
                    if (k == 0 && isPrimarySpike) {
                        pShot->kind = img_enemyShotLaser[0];   // 赤レーザー
                    }
                    else if (k % 2 == 1) {
                        pShot->kind = img_enemyShotDiamond[1]; // 黄菱形
                    }
                    else {
                        pShot->kind = img_enemyShotDiamond[0]; // 赤菱形
                    }

                    AppendEnemyShot(pSet, pShot);
                }
            }
        }

        if (pSet->count >= fireFrame) {
            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                // 直線的かつキレのある加速で突き刺す
                const double accel = (pShot->count < fireFrame + 15) ? 0.08 : 0.0;
                pShot->speed += accel;
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);

                pShot = pShot->next;
            }
        }
    }

    // ================================================================
    // キキ弾幕 2: ジグザグの閃光（直角に近い鋭角で折れ曲がる高速弾）
    // param_d[0]: 初期角度, param_d[1]: 初回折れ曲がり方向(+1/-1)
    // ================================================================
    static void ShotKikiZigzagEdge(sEnemyShotSet* pSet) {
        if (pSet->count == 0) {
            PlayShotSE(sound_enemyShot_heavy);

            const int numStreams = 5;
            const double centerAim = pSet->muki;
            const double fanStep = 0.24; // 約13.7度刻みの鋭い扇

            for (int i = 0; i < numStreams; ++i) {
                auto* pShot = new sEnemyShot;
                const double offset = (i - (numStreams - 1) * 0.5) * fanStep;
                const double initAngle = centerAim + offset;
                const double turnSign = (i % 2 == 0) ? pSet->param_d[1] : -pSet->param_d[1];

                pShot->x = pSet->x;
                pShot->y = pSet->y;
                pShot->muki = initAngle;
                pShot->speed = 4.6;
                pShot->kind = (i == numStreams / 2)
                    ? img_enemyShotLaser[1]   // 中央は黄レーザー
                    : img_enemyShotBullet[0]; // 周囲は赤銃弾

                // param_i[0]: 折れ曲がり回数, param_d[0]: 折れ曲がり符号
                pShot->param_i[0] = 0;
                pShot->param_d[0] = turnSign;

                AppendEnemyShot(pSet, pShot);
            }
        }

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            // 18フレームごとに「カチッ」と鋭角（約82度）で折れ曲がる
            if (pShot->count > 0 && pShot->count % 18 == 0 && pShot->param_i[0] < 4) {
                const double sharpTurnAngle = (DX_PI * 0.455) * pShot->param_d[0]; // 約82度
                pShot->muki += sharpTurnAngle;
                pShot->param_d[0] *= -1.0; // 次は逆方向へジグザグ折り返し
                pShot->param_i[0] += 1;
                pShot->speed += 0.35;
            }

            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }
}

// ====================================================================
// 敵本体パターン：前半＝ブーバ（HP > 100）、後半＝キキ（HP <= 100）
// ====================================================================
void EnemyPat_BoubaKikiEffect_Gemini() {
    static int phase;        // 1: ブーバ, 2: キキ
    static int phaseStartF;  // フェーズ開始時の count
    static int moveDir;      // 移動方向
    static int spiralSign;   // 渦の向き

    if (count == 1) {
        enemy.x = kCenterX;
        enemy.y = kTopY;
        enemy.x2 = 999;
        enemy.y2 = 999;
        enemy.maxHp = enemy.hp = 200; // 200から変更しない
        phase = 1;
        phaseStartF = 1;
        moveDir = 1;
        spiralSign = 1;
    }

    // HP半分以下でブーバ -> キキへ切り替え
    if (phase == 1 && enemy.hp <= enemy.maxHp / 2) {
        phase = 2;
        phaseStartF = count;
        moveDir = (enemy.x < kCenterX) ? 1 : -1;
        std::swap(enemy.x, enemy.x2);
        std::swap(enemy.y, enemy.y2);
    }

    const int localCount = count - phaseStartF;

    if (phase == 1) {
        // ------------------------------------------------------------
        // ボス1（ブーバ）：なめらかなサイン波移動と呼吸・うねり弾幕
        // ------------------------------------------------------------
        enemy.x = kCenterX + sin(localCount * 0.022) * 115.0;
        enemy.y = kTopY + sin(localCount * 0.044) * 18.0;

        // 24Fごとにうねる渦巻弾
        if (localCount % 24 == 0) {
            if (localCount % 96 == 0) {
                spiralSign *= -1;
            }
            const double baseAngle = localCount * 0.08 * spiralSign;
            auto* pSet = CreateShotSet(ShotBoubaSpiral, enemy.x, enemy.y + 8.0, baseAngle, 0, 180);
            pSet->param_d[0] = baseAngle;
            pSet->param_d[1] = (double)spiralSign;
        }

        // 72Fごとに呼吸するリング弾
        if (localCount > 15 && localCount % 72 == 0) {
            const double aimAngle = atan2(player.y - enemy.y, player.x - enemy.x);
            auto* pSet = CreateShotSet(ShotBoubaBreathingRing, enemy.x, enemy.y + 8.0, aimAngle, 0, 180);
            pSet->param_d[0] = 44.0;
            pSet->param_i[0] = 16;
        }
    }
    else {
        // ------------------------------------------------------------
        // ボス2（キキ）：直線的・鋭角的なステップ移動と刺さる幾何学弾幕
        // ------------------------------------------------------------
        if (localCount % 45 == 0 && localCount > 0) {
            moveDir *= -1;
        }
        // カチッとした一定速度の横移動（画面端 90〜390 の範囲）
        const double nextX = enemy.x2 + moveDir * 2.2;
        if (nextX < 90.0) {
            enemy.x2 = 90.0;
            moveDir = 1;
        }
        else if (nextX > 390.0) {
            enemy.x2 = 390.0;
            moveDir = -1;
        }
        else {
            enemy.x2 = nextX;
        }
        enemy.y2 = kTopY + ((localCount / 45) % 2 == 0 ? 0.0 : 16.0);

        // 54Fごとにクリスタル・ゲイル（溜め16F → トゲ状高速放射）
        if (localCount % 54 == 6) {
            const double aimAngle = atan2(player.y - enemy.y2, player.x - enemy.x2);
            auto* pSet = CreateShotSet(ShotKikiCrystalGale, enemy.x2, enemy.y2 + 10.0, aimAngle, 0, 150);
            pSet->param_d[0] = aimAngle;
            pSet->param_i[0] = 16;
        }

        // 36Fごとにジグザグの閃光（鋭角折れ曲がり弾）
        if (localCount % 36 == 24) {
            const double aimAngle = atan2(player.y - enemy.y2, player.x - enemy.x2);
            const double turnDir = ((localCount / 36) % 2 == 0) ? 1.0 : -1.0;
            auto* pSet = CreateShotSet(ShotKikiZigzagEdge, enemy.x2, enemy.y2 + 10.0, aimAngle, 0, 150);
            pSet->param_d[0] = aimAngle;
            pSet->param_d[1] = turnDir;
        }
    }
}