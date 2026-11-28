// EnemyPat_CardOnly_Gemini.cpp
// 弾幕名：「走馬灯の断片（カーテンの向こう側）」
// カード弾(7.0x5.0)のみを使用

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {
    // カード弾の半幅・半長（短辺7.0, 長辺5.0）
    constexpr double CARD_SHORT_HALF = 7.0;
    constexpr double CARD_LONG_HALF = 5.0;

    // 画面サイズ（480x480）基準の領域
    constexpr double PLAY_W = 480.0;
    constexpr double PLAY_H = 480.0;

    // param_i / param_d の用途定義（sEnemyShotSet）
    // param_i[0]: 波の種別 (0: 暖色第1波, 1: 寒色/鮮色第2波)
    // param_i[1]: 基準色インデックス
    // param_i[2]: 加速開始フレーム
    // param_i[3]: 姿勢切替フレーム（短辺向き -> 長辺向き）
    // param_d[0]: 目標進行角度 (rad)
    // param_d[1]: 巡航速度

    // param_i / param_d の用途定義（sEnemyShot）
    // param_i[0]: グループ内インデックス (0..N-1)
    // param_i[1]: 回転方向 (+1 / -1)
    // param_d[0]: 展開目標X
    // param_d[1]: 展開目標Y
    // param_d[2]: 初期姿勢角 muki
    // param_d[3]: 目標姿勢角（90度回転後）
    // param_d[4]: 現在の角速度 (rad/frame)

    double ClampDouble(double v, double lo, double hi) {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    double LerpDouble(double a, double b, double t) {
        return a + (b - a) * t;
    }

    double SmoothStep(double edge0, double edge1, double x) {
        if (edge1 <= edge0) return (x >= edge1) ? 1.0 : 0.0;
        double t = ClampDouble((x - edge0) / (edge1 - edge0), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }

    int PickWarmCardColor(int idx) {
        // 0:赤, 8:橙, 1:黄
        static const int colors[3] = { 0, 8, 1 };
        return colors[idx % 3];
    }

    int PickCoolCardColor(int idx) {
        // 3:シアン, 4:青, 5:マゼンタ
        static const int colors[3] = { 3, 4, 5 };
        return colors[idx % 3];
    }
}

// カーテン・短冊状に展開し、減速整列 -> 加速＆90度姿勢反転を行うセット挙動
static void ShotLanternCurtain(sEnemyShotSet* pSet)
{
    const int waveType = pSet->param_i[0];
    const int baseColorIdx = pSet->param_i[1];
    const int accelFrame = pSet->param_i[2];
    const int flipFrame = pSet->param_i[3];
    const double moveAngle = pSet->param_d[0];
    const double maxSpeed = pSet->param_d[1];

    if (pSet->count == 0) {
        //StopAndPlaySoundMem(sound_enemyCharge);

        // 1セットあたりのカード枚数（レーン間隔を確保するため9枚）
        constexpr int CARD_COUNT = 9*2;
        // 扇・カーテン幅（中央に逃げ道を作りやすい配置）
        const double spanW = 250.0*2.2;
        const double startX = ClampDouble(pSet->x - spanW * 0.5, 50.0, PLAY_W - 50.0 - spanW);
        const double targetYBase = ClampDouble(pSet->y + 55.0 + GetRand(30), 85.0, 210.0);

        for (int i = 0; i < CARD_COUNT; ++i) {
            sEnemyShot* pShot = new sEnemyShot;

            double rate = (CARD_COUNT > 1) ? (double)i / (double)(CARD_COUNT - 1) : 0.5;
            double tx = startX + spanW * rate;
            // 中央付近をわずかに手前（下側）へアーチ状に湾曲させてレーン視認性を高める
            double arch = sin(rate * DX_PI) * 18.0;
            double ty = targetYBase + arch + (GetRand(13) - 6);

            pShot->x = pSet->x + (GetRand(21) - 10) * 0.5;
            pShot->y = pSet->y + (GetRand(11) - 5) * 0.5;

            // 初期は「短辺(7.0)を進行方向へ向けた縦長・スリム姿勢」に近づける
            // moveAngle に対して短辺が沿う角度を基準とし、微差をつける
            double baseOrient = moveAngle + (rate - 0.5) * 0.35;
            double flippedOrient = baseOrient + (DX_PI * 0.5) * ((i % 2 == 0) ? 1.0 : -1.0);

            pShot->muki = baseOrient;
            pShot->speed = 2.6;

            int colorId = (waveType == 0)
                ? PickWarmCardColor(baseColorIdx + i)
                : PickCoolCardColor(baseColorIdx + i);
            pShot->kind = img_enemyShotCard[colorId];

            pShot->param_i[0] = i;
            pShot->param_i[1] = (i % 2 == 0) ? 1 : -1;
            pShot->param_d[0] = tx;
            pShot->param_d[1] = ty;
            pShot->param_d[2] = baseOrient;
            pShot->param_d[3] = flippedOrient;
            pShot->param_d[4] = 0.015 * ((i % 2 == 0) ? 1.0 : -1.0);

            pShot->prev = pSet->pEnemyShotHead->prev;
            pShot->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pShot;
            pSet->pEnemyShotHead->prev = pShot;
        }
    }

    if (pSet->count == accelFrame) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
    }
    if (pSet->count == flipFrame) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        const double tx = pShot->param_d[0];
        const double ty = pShot->param_d[1];
        const double orient0 = pShot->param_d[2];
        const double orient1 = pShot->param_d[3];
        const double spin = pShot->param_d[4];

        if (pSet->count < accelFrame) {
            // フェーズ1（展開・整列）：目標座標へなめらかに引き寄せつつ微旋回
            double tAlign = SmoothStep(0.0, (double)accelFrame, (double)pSet->count);
            double desiredX = LerpDouble(pShot->x, tx, 0.12 + 0.08 * tAlign);
            double desiredY = LerpDouble(pShot->y, ty, 0.12 + 0.08 * tAlign);
            pShot->x = desiredX;
            pShot->y = desiredY;
            pShot->muki = orient0 + sin(pShot->count * 0.08) * 0.12;
        }
        else {
            // フェーズ2（加速・反転）：設定した進行角へ加速し、途中で90度姿勢反転
            double tAccel = SmoothStep((double)accelFrame, (double)(accelFrame + 35), (double)pSet->count);
            double curSpeed = LerpDouble(0.25, maxSpeed, tAccel);

            // わずかな横揺れ（カーテン揺らぎ）を加えて菱形・平行四辺形の隙間を変化させる
            double swayAngle = moveAngle + sin(pShot->count * 0.05 + pShot->param_i[0] * 0.6) * 0.08;
            pShot->x += curSpeed * cos(swayAngle);
            pShot->y += curSpeed * sin(swayAngle);

            double tFlip = SmoothStep((double)flipFrame, (double)(flipFrame + 24), (double)pSet->count);
            double baseAngle = LerpDouble(orient0, orient1, tFlip);
            pShot->muki = baseAngle + spin * (double)(pShot->count - accelFrame);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_CardOnly_Gemini()
{
    static int dirX;
    static int waveStep;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 56.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        dirX = 1;
        waveStep = 0;
    }
    else {
        // 画面上部でゆったり往復し、端に近づいたら反転
        enemy.x += 1.15 * (double)dirX;
        if (enemy.x < 90.0) {
            enemy.x = 90.0;
            dirX = 1;
        }
        else if (enemy.x > PLAY_W - 90.0) {
            enemy.x = PLAY_W - 90.0;
            dirX = -1;
        }
        enemy.y = 56.0 + sin(count * 0.025) * 10.0;
    }

    // 45フレームごとに波状展開（第1波：右下/左下寄りの斜め降下、第2波：交差角度で降下）
    if (count % 45 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotLanternCurtain;

        int isSecondWave = (waveStep % 2 == 1) ? 1 : 0;
        if (isSecondWave == 0) {
            // 第1波：敵位置付近から斜め下へ
            pSet->x = enemy.x;
            pSet->y = enemy.y + 12.0;
            double toPlayer = atan2(player.y - pSet->y, player.x - pSet->x);
            // 自機狙いに寄せすぎず、斜め降下角（約65〜115度）に制限してレーンを保つ
            pSet->muki = ClampDouble(toPlayer, DX_PI * 0.36, DX_PI * 0.64);
            pSet->param_d[1] = 2.55;
        }
        else {
            // 第2波：左右どちらかの高所から斜め交差方向に流し込む
            int fromLeft = (GetRand(1) == 0) ? 1 : 0;
            pSet->x = fromLeft ? (85.0 + GetRand(60)) : (PLAY_W - 145.0 + GetRand(60));
            pSet->y = 42.0 + GetRand(24);
            pSet->muki = fromLeft ? (DX_PI * 0.38) : (DX_PI * 0.62);
            pSet->param_d[1] = 2.35;
        }

        pSet->kind = 8; // カード弾識別用（画像割当は ShotLanternCurtain 内で img_enemyShotCard を使用）
        pSet->param_i[0] = isSecondWave;
        pSet->param_i[1] = GetRand(2);
        pSet->param_i[2] = 42; // 加速開始フレーム
        pSet->param_i[3] = 72; // 姿勢反転開始フレーム
        pSet->param_d[0] = pSet->muki;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;

        waveStep++;
    }
}