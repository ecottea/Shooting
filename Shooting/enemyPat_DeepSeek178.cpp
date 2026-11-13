#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  万華鏡弾幕『六華反射鏡』
//  敵本体パターン: EnemyPat_Kaleidoscope_DeepSeek
//
//  既存の敵弾素材のみで
//   ・6回回転対称 + 各セクター内の鏡面対称
//   ・波ごとに基準角が回転する万華鏡
//  を表現する。導入→主奏→終幕→一斉発射 の1サイクルを
//  反復し、サイクルごとに弾速・発射間隔・層数が上がる。
//
//  役割分担:
//    大玉(白)      = 鏡の枠・六角形の頂点
//    中玉(マゼンタ) = 色ガラス片
//    小玉(シアン)   = 細かいガラス片（速度を波ごとに微変更）
//    小玉(黄)       = 外周の光片
//    銃弾(白)       = 反射線・鏡の筋（細長形状を針弾として使用）
//
//  count / pEnemyShotSet->count / pEnemyShot->count の
//  インクリメント、画面外弾の消去はメインルーチンが行う。
// ============================================================
#include "gv.h"
#include <cmath>

static const double KALEIDO_PI = 3.14159265358979323846;
static const double KALEIDO_DEG = KALEIDO_PI / 180.0;

static inline double DegToRad(double deg) { return deg * KALEIDO_DEG; }

// ------------------------------------------------------------
//  弾を1つ生成して pSet のリストに繋ぐ
// ------------------------------------------------------------
static sEnemyShot* KaleidoAddShot(sEnemyShotSet* pSet, int kind,
    double x, double y, double muki, double speed)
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
//  役割ごとの発射ヘルパ（mul はサイクルごとの速度倍率）
// ------------------------------------------------------------
static void FireMirrorFrame(sEnemyShotSet* pSet, double angle, double mul)
{
    KaleidoAddShot(pSet, img_enemyShotLargeBall[6],
        pSet->x, pSet->y, angle, 1.44 * mul);
}

static void FireGlassShard(sEnemyShotSet* pSet, double angle, double mul)
{
    KaleidoAddShot(pSet, img_enemyShotMediumBall[5],
        pSet->x, pSet->y, angle, 2.70 * mul);
}

static void FireFineShard(sEnemyShotSet* pSet, double angle,
    double baseSpeed, double mul)
{
    KaleidoAddShot(pSet, img_enemyShotSmallBall[3],
        pSet->x, pSet->y, angle, baseSpeed * mul);
}

static void FireOuterGlint(sEnemyShotSet* pSet, double angle, double mul)
{
    KaleidoAddShot(pSet, img_enemyShotSmallBall[1],
        pSet->x, pSet->y, angle, 5.40 * mul);
}

static void FireReflectLine(sEnemyShotSet* pSet, double angle, double mul)
{
    KaleidoAddShot(pSet, img_enemyShotBullet[6],
        pSet->x, pSet->y, angle, 6.84 * mul);
}

// ------------------------------------------------------------
//  万華鏡パターン本体
//
//  param_i[0] : フェーズ 0=導入 / 1=主奏 / 2=終幕 / 3=終幕一斉発射
//  param_i[1] : 波番号（小弾の速度を交互に切替）
//  param_i[2] : サイクル番号（反復回数。難易度に使用）
//  param_d[0] : この波の基準角（ラジアン、照準 + 回転オフセット）
// ------------------------------------------------------------
static void ShotKaleidoscope(sEnemyShotSet* pEnemyShotSet)
{
    const int    phase = pEnemyShotSet->param_i[0];
    const double baseAngle = pEnemyShotSet->param_d[0];
    const int    waveIndex = pEnemyShotSet->param_i[1];
    const int    cycle = pEnemyShotSet->param_i[2];

    // サイクルが進むほど速くなる（上限あり）
    double speedMul = 1.0 + cycle * 0.10;
    if (speedMul > 1.4) speedMul = 1.4;

    if (pEnemyShotSet->count == 0) {
        int snd = sound_enemyShot_light;
        if (phase == 1)      snd = sound_enemyShot_medium;
        else if (phase >= 2) snd = sound_enemyShot_heavy;
        if (CheckSoundMem(snd)) StopSoundMem(snd);
        PlaySoundMem(snd, DX_PLAYTYPE_BACK);

        if (phase == 3) {
            // 終幕の一斉発射：中弾を密に配置
            for (int k = 0; k < 6; k++) {
                const double theta = baseAngle + k * (KALEIDO_PI / 3.0);
                FireGlassShard(pEnemyShotSet, theta, speedMul);
                FireGlassShard(pEnemyShotSet, theta + DegToRad(15.0), speedMul);
                FireGlassShard(pEnemyShotSet, theta + DegToRad(30.0), speedMul);
                FireGlassShard(pEnemyShotSet, theta + DegToRad(45.0), speedMul);
            }
        }
        else if (phase == 0) {
            // 導入：鏡枠 + 外周の光片
            for (int k = 0; k < 6; k++) {
                const double theta = baseAngle + k * (KALEIDO_PI / 3.0);
                FireMirrorFrame(pEnemyShotSet, theta, speedMul);
                FireOuterGlint(pEnemyShotSet, theta + DegToRad(24.0), speedMul);
                FireOuterGlint(pEnemyShotSet, theta - DegToRad(24.0), speedMul);

                // 反復で層を追加
                if (cycle >= 1) {
                    FireFineShard(pEnemyShotSet, theta + DegToRad(12.0), 3.96, speedMul);
                    FireFineShard(pEnemyShotSet, theta - DegToRad(12.0), 3.96, speedMul);
                }
            }
        }
        else if (phase == 1) {
            // 主奏：全層。± で鏡面対称に開く
            const double fineSpeed = ((waveIndex & 1) == 0) ? 3.96 : 4.68;

            for (int k = 0; k < 6; k++) {
                const double theta = baseAngle + k * (KALEIDO_PI / 3.0);

                FireMirrorFrame(pEnemyShotSet, theta, speedMul);

                FireGlassShard(pEnemyShotSet, theta + DegToRad(8.0), speedMul);
                FireGlassShard(pEnemyShotSet, theta - DegToRad(8.0), speedMul);

                FireFineShard(pEnemyShotSet, theta + DegToRad(16.0), fineSpeed, speedMul);
                FireFineShard(pEnemyShotSet, theta - DegToRad(16.0), fineSpeed, speedMul);

                FireOuterGlint(pEnemyShotSet, theta + DegToRad(24.0), speedMul);
                FireOuterGlint(pEnemyShotSet, theta - DegToRad(24.0), speedMul);

                // 反復サイクルで更に層を追加
                if (cycle >= 1) {
                    FireFineShard(pEnemyShotSet, theta + DegToRad(4.0), fineSpeed, speedMul);
                    FireFineShard(pEnemyShotSet, theta - DegToRad(4.0), fineSpeed, speedMul);
                }
                if (cycle >= 2) {
                    FireGlassShard(pEnemyShotSet, theta + DegToRad(20.0), speedMul * 0.85);
                    FireGlassShard(pEnemyShotSet, theta - DegToRad(20.0), speedMul * 0.85);
                }
            }
        }
        else { // phase == 2
            // 終幕：鏡枠 + 中弾を狭い角度で
            for (int k = 0; k < 6; k++) {
                const double theta = baseAngle + k * (KALEIDO_PI / 3.0);
                FireMirrorFrame(pEnemyShotSet, theta, speedMul);
                FireGlassShard(pEnemyShotSet, theta + DegToRad(6.0), speedMul);
                FireGlassShard(pEnemyShotSet, theta - DegToRad(6.0), speedMul);
            }
        }
    }
    else if (pEnemyShotSet->count == 6 && phase == 1) {
        // 主奏：反射線（針弾）を少し遅れて各セクター中心角へ
        for (int k = 0; k < 6; k++) {
            const double theta = baseAngle + k * (KALEIDO_PI / 3.0);
            FireReflectLine(pEnemyShotSet, theta, speedMul);

            // 反復時は反射の残像として逆回りにも薄く撃つ
            if (cycle >= 2) {
                FireReflectLine(pEnemyShotSet, theta + DegToRad(30.0), speedMul * 0.7);
                FireReflectLine(pEnemyShotSet, theta - DegToRad(30.0), speedMul * 0.7);
            }
        }
    }
    else if (pEnemyShotSet->count == 16 && phase == 3) {
        // 終幕一斉発射の第2波：小弾で花が閉じるように見せる
        const double fineSpeed = 3.96;
        for (int k = 0; k < 6; k++) {
            const double theta = baseAngle + k * (KALEIDO_PI / 3.0);
            for (int j = 0; j < 4; j++) {
                const double off = DegToRad(7.5 + j * 15.0);
                FireFineShard(pEnemyShotSet, theta + off, fineSpeed, speedMul);
                FireFineShard(pEnemyShotSet, theta - off, fineSpeed, speedMul);
            }
        }
    }

    // --- 弾の移動 ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * std::cos(pShot->muki);
        pShot->y += pShot->speed * std::sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  shotSet を1つ生成して敵弾リストに繋ぐ
// ------------------------------------------------------------
static void KaleidoCreateShotSet(int phase, double baseAngle, int waveIndex,
    double px, double py, double aim, int cycle)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = ShotKaleidoscope;
    pSet->x = px;
    pSet->y = py;
    pSet->muki = aim;
    pSet->kind = phase;
    pSet->alive = 120;
    pSet->param_i[0] = phase;
    pSet->param_i[1] = waveIndex;
    pSet->param_i[2] = cycle;
    pSet->param_d[0] = baseAngle;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
}

// ------------------------------------------------------------
//  敵本体のパターン
//
//  1サイクル 600 フレーム
//    導入   : 0  〜100  （鏡枠形成）
//    主奏   : 100〜440  （万華鏡展開）
//    終幕   : 440〜540  （逆回転で収束）
//    一斉   : 540〜     （花が閉じる一斉発射）
//  以後、同サイクルを繰り返し、サイクルごとに難易度上昇
// ------------------------------------------------------------
void EnemyPat_Kaleidoscope_DeepSeek()
{
    static int    muki;
    static double phiDeg;
    static int    waveCounter;
    static int    nextWaveLocal;
    static bool   burstFired;

    const int CYCLE_LEN = 600;
    const int INTRO_END = 100;
    const int MAIN_END = 440;
    const int FINALE_END = 540;
    const int BURST_FRAME = 540;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 140.0;
        enemy.maxHp = enemy.hp = 200; // 200 から変更しないこと
        muki = 1;
        phiDeg = 0.0;
        waveCounter = 0;
        nextWaveLocal = 1;
        burstFired = false;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }
    if (enemy.x < 60.0) { enemy.x = 60.0; muki = 1; }
    if (enemy.x > 420.0) { enemy.x = 420.0; muki = -1; }

    const int localFrame = (count - 1) % CYCLE_LEN;
    const int cycle = (count - 1) / CYCLE_LEN;

    // サイクル先頭で波スケジューラをリセット
    if (localFrame == 0 && count > 1) {
        nextWaveLocal = 1;
        burstFired = false;
    }

    // --- フェーズと発射間隔・回転量の決定（サイクルで難化） ---
    int    phase = -1;
    int    interval = 0;
    double dPhi = 0.0;

    if (localFrame < INTRO_END) {
        phase = 0;
        interval = 48 - cycle * 2;  if (interval < 36) interval = 36;
        dPhi = 5.0;
    }
    else if (localFrame < MAIN_END) {
        phase = 1;
        interval = 40 - cycle * 2;  if (interval < 28) interval = 28;
        dPhi = 7.0;
    }
    else if (localFrame < FINALE_END) {
        phase = 2;
        interval = 48 - cycle * 2;  if (interval < 36) interval = 36;
        dPhi = -9.0; // 逆回転で収束
    }

    // --- 通常の波を発射 ---
    if (phase >= 0 && localFrame >= nextWaveLocal) {
        const double px = enemy.x;
        const double py = enemy.y + 10.0;
        const double aim = std::atan2(player.y - py, player.x - px);
        const double base = aim + DegToRad(phiDeg);

        KaleidoCreateShotSet(phase, base, waveCounter, px, py, aim, cycle);

        phiDeg += dPhi;
        if (phiDeg > 360.0) phiDeg -= 360.0;
        if (phiDeg < -360.0) phiDeg += 360.0;

        waveCounter++;
        nextWaveLocal = localFrame + interval;
    }

    // --- 一斉発射（1サイクルに1度） ---
    if (!burstFired && localFrame == BURST_FRAME) {
        const double px = enemy.x;
        const double py = enemy.y + 10.0;
        const double aim = std::atan2(player.y - py, player.x - px);
        const double base = aim + DegToRad(phiDeg);

        KaleidoCreateShotSet(3, base, waveCounter, px, py, aim, cycle);
        burstFired = true;
    }
}