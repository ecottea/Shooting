// ============================================================
//  弾幕：ナックルボール
//
//  ・ボール本体 ：大玉(白) 1発
//  ・縫い目     ：菱形弾(赤) 8発。向きは固定（回転しない球）
//  ・乱流の尾   ：中楕円弾(シアン/白)。ボールの後ろに置かれ、横へ広がりながら消えていく
//
//  ボールの軌道は「直進＋横ぶれ」を ShotSet のパラメータから毎フレーム解析的に計算する。
//  横ぶれ = 周期の異なる2つのサイン波(徐々に振幅増加) ＋ 急ブレ(短時間で横にずれる)
//  乱数は ShotSet 生成時と尾の生成時のみ使用（GetRand はリプレイ再現性あり）。
// ============================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {

    // ------------------------------------------------------------
    //  調整用定数
    // ------------------------------------------------------------
    const int    kCycleFrames = 960;   // パターン全体のループ長
    const int    kTrailInterval = 5*3;     // 乱流の尾を置く間隔(フレーム)
    const double kTrailBack = 13.0;  // 尾を置く位置（ボール中心から後方へ何px）
    const double kRampFrames = 85.0;  // 横ぶれの振幅が最大になるまでのフレーム数
    const double kJoltFrames = 10.0;  // 急ブレにかけるフレーム数
    const int    kBurstTime = 930;   // 決め球で尾が一斉に外へ加速する時刻（サイクル内）
    const double kBurstAccel = 0.07;  // 加速度
    const double kBurstMaxSpeed = 4.5;   // 最高速度
    const double kScreenCenterX = 240.0; // 画面中心（尾が外向きに加速する際の基準）
    const double kScreenCenterY = 240.0;

    // 弾の色
    const int kColorRed = 0;
    const int kColorCyan = 3;
    const int kColorWhite = 6;

    // 弾の役割 (shot->param_i[KNK_SI_ROLE])
    const int kRoleCore = 0;
    const int kRoleSeam = 1;
    const int kRoleTrail = 2;

    // ShotSet の param_d の使い道
    enum {
        KNK_PD_V_START = 0,  // 初速
        KNK_PD_V_END,        // 失速後の速さ
        KNK_PD_DECEL,        // 初速から失速速度まで減速するフレーム数
        KNK_PD_AMP1,         // ゆっくりした横ぶれ：振幅
        KNK_PD_OMEGA1,       //                   ：角速度
        KNK_PD_PHASE1,       //                   ：位相
        KNK_PD_AMP2,         // 細かい横ぶれ      ：振幅
        KNK_PD_OMEGA2,
        KNK_PD_PHASE2,
        KNK_PD_JOLT1_T,      // 急ブレ1：時刻
        KNK_PD_JOLT1_M,      //          横ずれ量(符号付き)
        KNK_PD_JOLT2_T,
        KNK_PD_JOLT2_M,
        KNK_PD_RAMP          // 振幅が最大になるまでのフレーム数
    };

    // ShotSet の param_i の使い道
    enum {
        KNK_PI_ACTIVE = 0,   // 1: ボールがまだ画面内にいる（尾を置いてよい）
        KNK_PI_BURST_FRAME,  // 尾が外向きに加速し始める ShotSet の count（0なら加速しない）
        KNK_PI_TRAIL_NO      // 置いた尾の通し番号
    };

    // 弾の param_i / param_d の使い道
    enum { KNK_SI_ROLE = 0, KNK_SI_INDEX = 1, KNK_SI_BURSTED = 2 };
    enum { KNK_SD_UX = 0, KNK_SD_UY = 1, KNK_SD_ACCEL = 2 };

    // 縫い目の相対位置（ボール中心からのオフセット）。0〜3:左の弧 "(" 、4〜7:右の弧 ")"
    const int    kSeamCount = 8;
    const double kSeamDx[kSeamCount] = { -5.5, -7.0, -7.0, -5.5,   5.5, 7.0, 7.0, 5.5 };
    const double kSeamDy[kSeamCount] = { -5.0, -1.7,  1.7,  5.0,  -5.0, -1.7, 1.7, 5.0 };

    // ------------------------------------------------------------
    //  ボールの軌道計算
    // ------------------------------------------------------------
    struct KnkBall {
        double x, y;      // 中心位置
        double heading;   // 実際の進行方向（横ぶれ込み）
        double speed;     // 1フレームあたりの移動量
    };

    double KnkSmoothStep(double u)
    {
        if (u <= 0.0) return 0.0;
        if (u >= 1.0) return 1.0;
        return u * u * (3.0 - 2.0 * u);
    }

    // 進行方向に沿った移動距離（初速から失速速度へ線形に減速）
    double KnkAlongDist(const sEnemyShotSet* pSet, double t)
    {
        const double v0 = pSet->param_d[KNK_PD_V_START];
        const double v1 = pSet->param_d[KNK_PD_V_END];
        const double td = pSet->param_d[KNK_PD_DECEL];
        if (t <= td) return v0 * t - (v0 - v1) * t * t / (2.0 * td);
        return td * (v0 + v1) / 2.0 + v1 * (t - td);
    }

    // 進行方向に垂直な横ずれ量
    double KnkLateral(const sEnemyShotSet* pSet, double t)
    {
        const double env = KnkSmoothStep(t / pSet->param_d[KNK_PD_RAMP]);
        const double wave =
            pSet->param_d[KNK_PD_AMP1] * sin(pSet->param_d[KNK_PD_OMEGA1] * t + pSet->param_d[KNK_PD_PHASE1]) +
            pSet->param_d[KNK_PD_AMP2] * sin(pSet->param_d[KNK_PD_OMEGA2] * t + pSet->param_d[KNK_PD_PHASE2]);
        const double jolt =
            pSet->param_d[KNK_PD_JOLT1_M] * KnkSmoothStep((t - pSet->param_d[KNK_PD_JOLT1_T]) / kJoltFrames) +
            pSet->param_d[KNK_PD_JOLT2_M] * KnkSmoothStep((t - pSet->param_d[KNK_PD_JOLT2_T]) / kJoltFrames);
        return env * wave + jolt;
    }

    void KnkBallPos(const sEnemyShotSet* pSet, double t, double* px, double* py)
    {
        const double along = KnkAlongDist(pSet, t);
        const double lat = KnkLateral(pSet, t);
        const double c = cos(pSet->muki);
        const double s = sin(pSet->muki);
        *px = pSet->x + along * c - lat * s;
        *py = pSet->y + along * s + lat * c;
    }

    KnkBall KnkBallAt(const sEnemyShotSet* pSet, int t)
    {
        KnkBall ball;
        KnkBallPos(pSet, (double)t, &ball.x, &ball.y);
        if (t > 0) {
            double px, py;
            KnkBallPos(pSet, (double)(t - 1), &px, &py);
            const double dx = ball.x - px;
            const double dy = ball.y - py;
            ball.speed = sqrt(dx * dx + dy * dy);
            ball.heading = atan2(dy, dx);
        }
        else {
            ball.speed = pSet->param_d[KNK_PD_V_START];
            ball.heading = pSet->muki;
        }
        return ball;
    }

    // ------------------------------------------------------------
    //  弾の追加（リスト末尾へ）
    // ------------------------------------------------------------
    sEnemyShot* KnkAddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->kind = kind;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    // ------------------------------------------------------------
    //  ボール1球分のパターン（ShotSet 1つ = ボール1球）
    // ------------------------------------------------------------
    void KnkBallPattern(sEnemyShotSet* pSet)
    {
        const int t = pSet->count;
        sEnemyShot* pHead = pSet->pEnemyShotHead;
        const KnkBall ball = KnkBallAt(pSet, t);

        // ---- 生成：本体を先に、縫い目を後に作る（縫い目が手前に描画される） ----
        if (t == 0) {
            sEnemyShot* pCore = KnkAddShot(pSet, ball.x, ball.y, ball.heading, ball.speed,
                img_enemyShotLargeBall[kColorWhite]);
            pCore->param_i[KNK_SI_ROLE] = kRoleCore;

            for (int i = 0; i < kSeamCount; i++) {
                // 弧に沿った接線方向を muki にする（以後ボールが回転しないので固定のまま）
                const int arc = i / 4;
                const int k = i % 4;
                const int a = arc * 4 + ((k > 0) ? k - 1 : 0);
                const int b = arc * 4 + ((k < 3) ? k + 1 : 3);
                const double tangent = atan2(kSeamDy[b] - kSeamDy[a], kSeamDx[b] - kSeamDx[a]);

                sEnemyShot* pSeam = KnkAddShot(pSet, ball.x + kSeamDx[i], ball.y + kSeamDy[i], tangent, ball.speed,
                    img_enemyShotDiamond[kColorRed]);
                pSeam->param_i[KNK_SI_ROLE] = kRoleSeam;
                pSeam->param_i[KNK_SI_INDEX] = i;
            }
        }

        // ボールが画面外に出たら尾の生成を終了（画面外の弾の削除はメインルーチン側で行われる）
        if (ball.x < -10.0 || ball.x > 490.0 || ball.y < -10.0 || ball.y > 490.0) {
            pSet->param_i[KNK_PI_ACTIVE] = 0;
        }

        // ---- 更新 ----
        const int burstFrame = pSet->param_i[KNK_PI_BURST_FRAME];
        sEnemyShot* pShot = pHead->next;
        while (pShot != pHead) {
            switch (pShot->param_i[KNK_SI_ROLE]) {
            case kRoleCore:
                pShot->x = ball.x;
                pShot->y = ball.y;
                pShot->muki = ball.heading;
                pShot->speed = ball.speed;
                break;

            case kRoleSeam: {
                const int idx = pShot->param_i[KNK_SI_INDEX];
                pShot->x = ball.x + kSeamDx[idx];
                pShot->y = ball.y + kSeamDy[idx];
                pShot->speed = ball.speed;   // muki は生成時の値のまま（回転しない）
                break;
            }

            case kRoleTrail:
                // 決め球：尾が一斉に画面中心から外向きへ加速し始める
                if (burstFrame > 0 && t >= burstFrame && pShot->param_i[KNK_SI_BURSTED] == 0) {
                    double dx = pShot->x - kScreenCenterX;
                    double dy = pShot->y - kScreenCenterY;
                    double d = sqrt(dx * dx + dy * dy);
                    if (d < 0.001) { dx = 0.0; dy = 1.0; d = 1.0; }
                    pShot->param_d[KNK_SD_UX] = dx / d;
                    pShot->param_d[KNK_SD_UY] = dy / d;
                    pShot->param_d[KNK_SD_ACCEL] = kBurstAccel;
                    pShot->muki = atan2(dy, dx);
                    pShot->param_i[KNK_SI_BURSTED] = 1;
                }
                pShot->speed += pShot->param_d[KNK_SD_ACCEL];
                if (pShot->param_i[KNK_SI_BURSTED] != 0 && pShot->speed > kBurstMaxSpeed) {
                    pShot->speed = kBurstMaxSpeed;
                }
                pShot->x += pShot->speed * pShot->param_d[KNK_SD_UX];
                pShot->y += pShot->speed * pShot->param_d[KNK_SD_UY];
                break;
            }
            pShot = pShot->next;
        }

        // ---- 乱流の尾：ボールの後ろに置く（更新後に追加するので、置いたフレームは動かない） ----
        if (pSet->param_i[KNK_PI_ACTIVE] != 0 && t >= 6 && t % kTrailInterval == 0) {
            const int no = pSet->param_i[KNK_PI_TRAIL_NO]++;
            const int color = (no % 3 == 2) ? kColorWhite : kColorCyan;

            // 進行方向に垂直な向き(左右ランダム)へ、少しだけ角度をばらして漂わせる
            const int side = GetRand(1) * 2 - 1;
            const double driftAngle = ball.heading + side * DX_PI / 2.0 + (GetRand(50) - 25) / 100.0;
            const double v0 = 0.05 + GetRand(25) / 100.0;
            const double accel = 0.006 + GetRand(40) / 10000.0;

            sEnemyShot* pTrail = KnkAddShot(pSet,
                ball.x - kTrailBack * cos(ball.heading),
                ball.y - kTrailBack * sin(ball.heading),
                ball.heading, v0, img_enemyShotDiamond[color]);
            pTrail->param_i[KNK_SI_ROLE] = kRoleTrail;
            pTrail->param_d[KNK_SD_UX] = cos(driftAngle);
            pTrail->param_d[KNK_SD_UY] = sin(driftAngle);
            pTrail->param_d[KNK_SD_ACCEL] = accel;
        }
    }

    // ------------------------------------------------------------
    //  ボールを1球投げる
    //    wild      : ぶれの大きさの倍率（1.0 が標準）
    //    useJolt   : 急ブレを入れるか
    //    burstFrame: この ShotSet の count に達したら尾が外向きに加速する（0なら加速しない）
    // ------------------------------------------------------------
    void KnkThrow(double ox, double oy, double aim, double wild, bool useJolt, double vStart, int burstFrame)
    {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = KnkBallPattern;
        pSet->x = ox;
        pSet->y = oy;
        pSet->muki = aim;

        pSet->param_d[KNK_PD_V_START] = vStart;
        pSet->param_d[KNK_PD_V_END] = 2.5 + GetRand(40) / 100.0;
        pSet->param_d[KNK_PD_DECEL] = 50.0 + GetRand(20);

        // ゆっくりした大きな横ぶれ（周期40〜63フレーム）
        pSet->param_d[KNK_PD_AMP1] = (14.0 + GetRand(12)) * wild;
        pSet->param_d[KNK_PD_OMEGA1] = 2.0 * DX_PI / (40.0 + GetRand(23));
        pSet->param_d[KNK_PD_PHASE1] = GetRand(628) / 100.0;

        // 細かい横ぶれ（周期16〜25フレーム）
        pSet->param_d[KNK_PD_AMP2] = (5.0 + GetRand(5)) * wild;
        pSet->param_d[KNK_PD_OMEGA2] = 2.0 * DX_PI / (16.0 + GetRand(9));
        pSet->param_d[KNK_PD_PHASE2] = GetRand(628) / 100.0;

        // 急ブレ
        if (useJolt) {
            pSet->param_d[KNK_PD_JOLT1_T] = 50.0 + GetRand(30);
            pSet->param_d[KNK_PD_JOLT1_M] = (14.0 + GetRand(16)) * wild * (GetRand(1) * 2 - 1);
            pSet->param_d[KNK_PD_JOLT2_T] = 95.0 + GetRand(30);
            pSet->param_d[KNK_PD_JOLT2_M] = (14.0 + GetRand(16)) * wild * (GetRand(1) * 2 - 1);
        }
        pSet->param_d[KNK_PD_RAMP] = kRampFrames;

        pSet->param_i[KNK_PI_ACTIVE] = 1;
        pSet->param_i[KNK_PI_BURST_FRAME] = burstFrame;
        pSet->param_i[KNK_PI_TRAIL_NO] = 0;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // 効果音（鳴っていれば止めてから鳴らし直す）
    void KnkPlaySound(int soundHandle)
    {
        if (CheckSoundMem(soundHandle)) StopSoundMem(soundHandle);
        PlaySoundMem(soundHandle, DX_PLAYTYPE_BACK);
    }

} // namespace

// ============================================================
//  敵本体のパターン
//
//   t(サイクル内の時刻) 0〜 89 : ① 予告（予告音。中央へ戻る）
//                       90     : ② ストレート（ぶれ小の球を1球）
//                      210〜390: ③ 連投（5球の扇を60フレーム間隔で4回）
//                      450〜630: ④ 乱れ打ち（3球を20フレーム間隔で10回。敵が大きく左右に動く）
//                      720〜888: ⑤ 決め球（左右へ走りながら2球ずつ24フレーム間隔で8回）
//                      930     : ⑤ の尾が一斉に外向きへ加速
// ============================================================
void EnemyPat_KnuckleBall_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 100; // 200から変更しないこと
    }

    const int t = (count - 1) % kCycleFrames;

    // ---- 敵の移動 ----
    double targetX = 240.0;
    double rate = 0.06;
    if (t >= 210 && t < 450) {
        targetX = 240.0 + 70.0 * sin((t - 210) * 0.035);
        rate = 0.10;
    }
    else if (t >= 450 && t < 696) {
        targetX = 240.0 + 150.0 * sin((t - 450) * 0.05);
        rate = 0.10;
    }
    else if (t >= 696 && t < 912) {
        // 左右へ走る。投球(t=720+24k)の直前には、k が偶数なら左端・奇数なら右端付近にいる
        const int j = (t - 696) / 24;
        targetX = (j % 2 == 0) ? 90.0 : 390.0;
        rate = 0.08;
    }
    enemy.x += (targetX - enemy.x) * rate;

    // ---- 投球 ----
    const double ox = enemy.x;
    const double oy = enemy.y + 10.0;
    const double aim = atan2(player.y - oy, player.x - ox);

    // ① 予告
    if (t == 0) KnkPlaySound(sound_enemyCharge);

    // ② ストレート：ぶれ小
    if (t == 90) {
        KnkPlaySound(sound_enemyShot_medium);
        KnkThrow(ox, oy, aim, 0.25, false, 4.4, 0);
    }

    // ③ 連投：5球の扇
    if (t >= 210 && t <= 390 && (t - 210) % 60 == 0) {
        KnkPlaySound(sound_enemyShot_medium);
        for (int i = 0; i < 5; i++) {
            KnkThrow(ox, oy, aim + (i - 2) * 0.16, 1.0, true, 4.2 + GetRand(80) / 100.0, 0);
        }
    }

    // ④ 乱れ打ち：3球を短い間隔で。ぶれ・急ブレとも大きめ
    if (t >= 450 && t <= 630 && (t - 450) % 20 == 0) {
        KnkPlaySound(sound_enemyShot_light);
        for (int i = 0; i < 3; i++) {
            const double offset = (i - 1) * 0.30 + (GetRand(12) - 6) / 100.0;
            KnkThrow(ox, oy, aim + offset, 1.3, true, 4.4 + GetRand(80) / 100.0, 0);
        }
    }

    // ⑤ 決め球：左右から交互に投げ合う。尾は全て kBurstTime に一斉に外向きへ加速
    if (t >= 720 && t <= 888 && (t - 720) % 24 == 0) {
        KnkPlaySound(sound_enemyShot_medium);
        for (int i = 0; i < 2; i++) {
            KnkThrow(ox, oy, aim + (i * 2 - 1) * 0.11, 1.2, true, 5.0 + GetRand(60) / 100.0, kBurstTime - t);
        }
    }
    if (t == kBurstTime) KnkPlaySound(sound_enemyShot_heavy);
}