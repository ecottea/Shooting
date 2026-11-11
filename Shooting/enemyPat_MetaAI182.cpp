#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ====================================================================
// 東方永夜抄 Ex 「インペリシャブルシューティング」再現
// 1ファイル完結版 / 敵本体: void EnemyPat_ImperishableShooting_MetaAI()
//
// [方針: 乱数なし・詰みなし]
//   乱数は一切使わない。全て固定テーブルで決まるため、毎回同じ手順で避けられる。
//   プレイヤー位置への追尾もしない。
//   詰みを避けるための配慮:
//   ・中心は画面上部に固定し、下部に逃げ道を残す
//   ・半径は小さめに固定し、膨張の最大到達を抑える
//   ・間隔は長めに固定し、変形中のリングが同時に増えすぎないようにする
//   ・基準角度は2種類のみに固定し、谷の位置を覚えられるようにする
//   ・短間隔は近い位置、長間隔は遠い位置と対応させ、敵の移動も予測可能にする
//
// [基本パターン 1セットの流れ] 60fps前提
//   1. 菱形 160way を高速で撃ち、減速させて半径 R で停止
//   2. 1秒待機
//   3. f(i) = 25 * abs(i % 16 - 8) で変形量を決める
//   4. 2秒かけて i番目の弾の半径を R -> R + f(i) へ
//      弾速は 0 から始めて徐々に加速 (smoothstepで加速→減速し目標で停止)
//   5. 2秒かけて 全ての弾の半径を R + f(i) -> R へ戻す
//      同じく 0 から加速して目標で停止
//   6. 0.5秒待機
//   7. 全ての弾を高速で解放し、放射状に飛ばす
//
// [繰り返し]
//   基本パターンを、固定テーブルの中心(X,Y) / 半径R / 基準角度 / 間隔で順に繰り返す。
//
// [前提・注意]
//   count, pEnemyShotSet->count, pEnemyShot->count のインクリメントや
//   画面外の弾の消去はメインルーチンで行われるため、ここでは行わない。
//   乱数は使わない。
//
// [使う素材の選定]
//   弾: 菱形弾 img_enemyShotDiamond[色] (4.5x2.5) のみを使用。
//       小玉・中玉・大玉・銃弾・鱗弾・中楕円・レーザーは使わない。
//       色は 1セット1色で統一し、セットごとに変えることで
//       重なったリングを見分けやすくする。7:黒は見えにくいので使わない。
//       色一覧: 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 8:橙
//   音: sound_enemyShot_extreme (160way の一斉射に合わせた重い音)
//       サンプルと同様に CheckSoundMem -> Stop -> Play で鳴らす。
//   敵HP: 200 から変更しない (サンプルと同一)。
// ====================================================================

// ---- 基本パターン 1セットの時間構成 ----
static const int kBulletNum = 160;
static const int kDecelFrames = 45;
static const int kWait1Frames = 60;
static const int kExpandFrames = 120;
static const int kContractFrames = 120;
static const int kWait2Frames = 30;
static const int kReleaseFrame = kDecelFrames + kWait1Frames + kExpandFrames + kContractFrames + kWait2Frames; // 375
static const double kReleaseSpeed = 3.0;

// ---- 変形量 f(i) ----
static int CalcF(int i)
{
    int m = i % 16;
    int d = m - 8;
    if (d < 0) d = -d;
    return 25 * d;
}

static double SmoothStep(double t)
{
    return t * t * (3.0 - 2.0 * t);
}

// ====================================================================
// 基本パターン 1セット分の弾幕
// ====================================================================
static void ShotImperishable(sEnemyShotSet* pEnemyShotSet)
{
    const double cx = pEnemyShotSet->x;
    const double cy = pEnemyShotSet->y;
    const double R = pEnemyShotSet->param_d[0];
    const int c = pEnemyShotSet->count;

    if (c == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        int color = pEnemyShotSet->kind;
        if (color < 0) color = 0;
        if (color > 8) color %= 9;
        if (color == 7) color = 6;
        for (int i = 0; i < kBulletNum; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = cx;
            pEnemyShot->y = cy;
            pEnemyShot->muki = pEnemyShotSet->muki + 2.0 * DX_PI * (double)i / (double)kBulletNum;
            pEnemyShot->speed = 2.0 * R / (double)kDecelFrames;
            pEnemyShot->kind = img_enemyShotDiamond[color];
            pEnemyShot->margin = 240.0;
            pEnemyShot->param_i[0] = i;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        return;
    }

    if (c <= kDecelFrames) {
        double t = (double)c / (double)kDecelFrames;
        double ease = 1.0 - (1.0 - t) * (1.0 - t);
        double radius = R * ease;
        double speed = 2.0 * R * (1.0 - t) / (double)kDecelFrames;
        if (c == kDecelFrames) speed = 0.0;
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            double ang = pShot->muki;
            pShot->x = cx + radius * cos(ang);
            pShot->y = cy + radius * sin(ang);
            pShot->speed = speed;
            pShot = pShot->next;
        }
        return;
    }

    if (c <= kDecelFrames + kWait1Frames) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            double ang = pShot->muki;
            pShot->x = cx + R * cos(ang);
            pShot->y = cy + R * sin(ang);
            pShot->speed = 0.0;
            pShot = pShot->next;
        }
        return;
    }

    if (c <= kDecelFrames + kWait1Frames + kExpandFrames) {
        int local = c - (kDecelFrames + kWait1Frames);
        double t = (double)local / (double)kExpandFrames;
        double ease = SmoothStep(t);
        double dEase = 6.0 * t * (1.0 - t) / (double)kExpandFrames;
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            int f = CalcF(pShot->param_i[0]);
            double radius = R + (double)f * ease;
            double ang = pShot->muki;
            pShot->x = cx + radius * cos(ang);
            pShot->y = cy + radius * sin(ang);
            pShot->speed = (double)f * dEase;
            pShot = pShot->next;
        }
        return;
    }

    if (c <= kDecelFrames + kWait1Frames + kExpandFrames + kContractFrames) {
        int local = c - (kDecelFrames + kWait1Frames + kExpandFrames);
        double t = (double)local / (double)kContractFrames;
        double ease = SmoothStep(t);
        double dEase = 6.0 * t * (1.0 - t) / (double)kContractFrames;
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            int f = CalcF(pShot->param_i[0]);
            double radius = R + (double)f * (1.0 - ease);
            double ang = pShot->muki;
            pShot->x = cx + radius * cos(ang);
            pShot->y = cy + radius * sin(ang);
            pShot->speed = -(double)f * dEase;
            pShot = pShot->next;
        }
        return;
    }

    if (c <= kReleaseFrame) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            double ang = pShot->muki;
            pShot->x = cx + R * cos(ang);
            pShot->y = cy + R * sin(ang);
            pShot->speed = 0.0;
            pShot = pShot->next;
        }
        return;
    }

    if (c == kReleaseFrame + 1) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->speed = kReleaseSpeed;
            pShot = pShot->next;
        }
    }
    {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }
}

// ====================================================================
// 固定テーブル: [中心X, 中心Y, 半径R, 基準角度(度), 次までの間隔, 色]
// 短間隔は近い位置、長間隔は遠い位置。中心は全て上部で下部に逃げ道を残す。
// 基準角度は 0度と 11.25度の2種類のみで、谷の位置を覚えられる。
// 0度のとき真下は谷 (f=0) になり、真下のプレイヤーが膨張で詰むことがない。
// 間隔 240 / 330 に固定し、変形中のリングは最大で2セット程度に収まる。
// ====================================================================
static const double kPatX[6] = { 160.0, 220.0, 320.0, 260.0, 140.0, 240.0 };
static const double kPatY[6] = { 90.0, 110.0, 90.0, 130.0, 130.0, 80.0 };
static const double kPatR[6] = { 100.0, 100.0, 120.0, 120.0, 110.0, 110.0 };
static const double kPatAngleDeg[6] = { 0.0, 11.25, 0.0, 11.25, 0.0, 0.0 };
static const int kPatInterval[6] = { 240, 240, 330, 240, 330, 330 };
static const int kPatColor[6] = { 4, 3, 5, 1, 0, 6 };
static const int kPatCount = 6;

// ====================================================================
// 敵本体: 基本パターンを固定順で繰り返し撃つ
// ====================================================================
void EnemyPat_ImperishableShooting_MetaAI()
{
    static int nextSpawnCount;
    static int patternIndex;
    static double targetX, targetY;
    static double nextR;
    static double nextBaseAngle;
    static int nextColor;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200;
        patternIndex = 0;
        targetX = kPatX[0];
        targetY = kPatY[0];
        nextR = kPatR[0];
        nextBaseAngle = kPatAngleDeg[0] * DX_PI / 180.0;
        nextColor = kPatColor[0];
        nextSpawnCount = 90;
        return;
    }

    if (count < nextSpawnCount) {
        int remain = nextSpawnCount - count;
        if (remain > 0) {
            enemy.x += (targetX - enemy.x) / (double)remain;
            enemy.y += (targetY - enemy.y) / (double)remain;
        }
        return;
    }

    {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotImperishable;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y+100;
        pEnemyShotSet->muki = nextBaseAngle;
        pEnemyShotSet->kind = nextColor;
        pEnemyShotSet->alive = 900;
        pEnemyShotSet->param_d[0] = nextR;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    int interval = kPatInterval[patternIndex];
    patternIndex = (patternIndex + 1) % kPatCount;
    targetX = kPatX[patternIndex];
    targetY = kPatY[patternIndex];
    nextR = kPatR[patternIndex];
    nextBaseAngle = kPatAngleDeg[patternIndex] * DX_PI / 180.0;
    nextColor = kPatColor[patternIndex];
    nextSpawnCount = count + interval;
}