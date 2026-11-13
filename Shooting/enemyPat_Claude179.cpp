#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 鵺符「鵺的スネークショー」(東方星蓮船 Extra / 封獣ぬえ 第3スペルカード)
//
// 【再現している挙動】
//  ・ボスの位置から64way(32レーン x 2種類)の「へにょりレーザー」を全方位に撃つ。
//  ・通常蛇(緑)  : 各レーンをそのまま直進して来る。(1波目)
//  ・戻り蛇(青緑): 通常蛇と重なって発射され、途中で一度引き返し、
//                   通常蛇のレーンの「ちょうど中間」を通って再び外へ向かう。(2波目)
//    → 1波目が通ったレーンを2波目は絶対に通らない(=1波目を避けたらそのレーンへ移動すれば安全)。
//  ・蛇の速さは自機の低速移動程度。
//
// 【へにょりレーザーの再現方法】
//  専用素材が無いので、発射位置から一定間隔で弾を連射し、
//  「全ての弾が、発射からの経過フレーム(pShot->count)だけで決まる同一の経路」を辿るようにした。
//  これにより弾の列が曲がった経路をなぞり、蛇(へにょりレーザー)に見える。
//  経路は純関数なので、履歴バッファ不要・リプレイ(決定論)安全。
//
// 【仕様メモ】
//  ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと画面外弾の消去はメインルーチン側。
//  ・GetRand(x) は 0〜x の x+1 通り。
//  ・同時存在弾数の目安は 1000〜2500発程度 (sEnemyShot のプールは4096)。
//    kBodyLen, kLaneNum, kVolleyPeriod を増やす場合はプール枯渇に注意。

#include <cmath>

// ============================================================
//  調整用定数
// ============================================================
static const double kSnakeSpeed = 1.7;                         // 蛇の速さ(px/frame) ≒ 自機の低速移動
static const int    kLaneNum = 32;                          // 1種類あたりのレーン数(2種類で64way)
static const double kLaneStep = DX_PI * 2.0 / kLaneNum;      // レーン間の角度

static const int    kBodyLen = 14;                          // 蛇の体を構成する弾の数
static const int    kBodyInterval = 3;                           // 体の弾を射出する間隔(frame)
static const int    kBodyThinFrom = 9;                           // 体のこの番号以降(尻尾側)は小玉にして細くする

static const int    kFirstVolley = 60-30;                          // 最初の発射フレーム
static const int    kVolleyPeriod = 200-50;                         // 発射周期(frame)
static const int    kChargeLead = 25;                          // 予告音を発射の何フレーム前に鳴らすか

// 戻り蛇の折り返し設定
static const double kTurnOuterR = 120.0+100;                       // 折り返す地点(ボスからの距離)
static const double kTurnInnerR = 30.0+150;                        // 戻ってくる最小距離
static const double kTurnOutFrame = kTurnOuterR / kSnakeSpeed;   // 外向きに進む時間(frame)
static const double kTurnInFrame = (kTurnOuterR - kTurnInnerR) / kSnakeSpeed; // 内向きに戻る時間(frame)
static const double kTurnShiftLane = 3.5;                         // 戻る間に横へ振れるレーン数(端数0.5で必ず中間レーンになる)

// 蛇のくねり(角度の揺らぎ。小さいのでレーン間の安全地帯は崩れない)
static const double kWiggleAmp = 0.012*2;                       // 揺らぎの振幅(rad)
static const double kWiggleFreq = DX_PI * 2.0 / 70.0;          // 揺らぎの空間周波数(距離70pxで1周期)

// 弾の色 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
static const int    kColorNormal = 2;                           // 通常蛇: 緑
static const int    kColorReturn = 3;                           // 戻り蛇: シアン(微妙に違う色で見分けられる)

// ============================================================
//  蛇の頭が、発射から age フレーム後にいる位置(発射点からの相対座標)
//    type 0: 通常蛇 (直進)
//    type 1: 戻り蛇 (外へ → 内へ戻りつつ横へ → 中間レーンを外へ)
//    theta : レーンの基準角
//    shift : 戻り蛇が最終的に横へずれる角度(符号付き)
// ============================================================
static void SnakePos(int type, double age, double theta, double shift, double* pDx, double* pDy)
{
    double r = kSnakeSpeed * age;   // 発射点からの距離
    double phi = theta;             // 発射点から見た角度

    if (type == 1) {
        if (age < kTurnOutFrame) {
            // 外向きに直進(通常蛇と完全に重なる)
        }
        else if (age < kTurnOutFrame + kTurnInFrame) {
            // 折り返して内向きに戻る。同時にスムーズに横へ振れる
            double u = (age - kTurnOutFrame) / kTurnInFrame;
            r = kTurnOuterR - kSnakeSpeed * (age - kTurnOutFrame);
            phi = theta + shift * u * u * (3.0 - 2.0 * u);
        }
        else {
            // 中間レーンを再び外向きに直進
            r = kTurnInnerR + kSnakeSpeed * (age - kTurnOutFrame - kTurnInFrame);
            phi = theta + shift;
        }
    }

    // くねり(全蛇で同じ関数なので、レーン同士の相対位置は保たれる)
    phi += kWiggleAmp * sin(r * kWiggleFreq);

    *pDx = r * cos(phi);
    *pDy = r * sin(phi);
}

// ============================================================
//  弾幕：へにょり蛇
//    pEnemyShotSet->param_d[0] : 基準角 theta0
//    pEnemyShotSet->param_d[1] : 戻り蛇の横ずれ角(符号付き)
// ============================================================
static void ShotSnake(sEnemyShotSet* pEnemyShotSet)
{
    // --- 蛇の体を一定間隔で射出(発射点から全レーン同時) ---
    if (pEnemyShotSet->count % kBodyInterval == 0) {
        int bodyIdx = pEnemyShotSet->count / kBodyInterval;
        if (bodyIdx < kBodyLen) {
            if (bodyIdx == 0) {
                if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
                PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
            }

            // 戻り蛇(type 1)を先に生成し、通常蛇(type 0)を後にする
            // → 重なっている区間では通常蛇(緑)が手前に描画される
            for (int type = 1; type >= 0; type--) {
                for (int lane = 0; lane < kLaneNum; lane++) {
                    sEnemyShot* pEnemyShot = new sEnemyShot;

                    double laneAngle = pEnemyShotSet->param_d[0] + lane * kLaneStep;

                    pEnemyShot->x = pEnemyShotSet->x;
                    pEnemyShot->y = pEnemyShotSet->y;
                    pEnemyShot->muki = laneAngle;          // 初期向き(毎フレーム進行方向で上書きされる)
                    pEnemyShot->speed = kSnakeSpeed;
                    pEnemyShot->param_i[0] = type;         // 0:通常蛇 1:戻り蛇
                    pEnemyShot->param_d[0] = laneAngle;    // この蛇のレーン角
                    pEnemyShot->margin = 240;

                    // 頭〜胴は中玉、尻尾側は小玉にして蛇らしく細くする
                    int color = (type == 0) ? kColorNormal : kColorReturn;
                    if (bodyIdx < kBodyThinFrom) {
                        pEnemyShot->kind = img_enemyShotMediumBall[color];
                    }
                    else {
                        pEnemyShot->kind = img_enemyShotSmallBall[color];
                    }

                    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
                }
            }
        }
    }

    // --- 全ての弾を「自分の経過フレーム」から決まる経路上に置く ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double dx, dy, dx2, dy2;
        double theta = pShot->param_d[0];
        double shift = pEnemyShotSet->param_d[1];
        int    type = pShot->param_i[0];

        SnakePos(type, (double)pShot->count, theta, shift, &dx, &dy);
        SnakePos(type, (double)(pShot->count + 1), theta, shift, &dx2, &dy2);

        pShot->x = pEnemyShotSet->x + dx;
        pShot->y = pEnemyShotSet->y + dy;
        // 向きは「次フレームへ進む方向」(折り返し・くねりにも追従する)
        pShot->muki = atan2(dy2 - dy, dx2 - dx);

        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_NueSnakeShow_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480。ボスは上部中央に固定(蛇の発射点が動かないため)
        enemy.x = 240.0;
        enemy.y = 190.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    int t = count - kFirstVolley;

    // 予告音
    if (t >= -kChargeLead && (t + kChargeLead) % kVolleyPeriod == 0) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    // 蛇の発射
    if (t >= 0 && t % kVolleyPeriod == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnake;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->alive = kBodyLen * kBodyInterval + 60; // 射出中にセットが消えないように

        // 基準角: 毎回レーンの位置が1レーン分の範囲でずれる(GetRandはseed固定でリプレイ再現可)
        pEnemyShotSet->param_d[0] = DX_PI / 2.0 + GetRand(1000) / 1000.0 * kLaneStep;
        // 戻り蛇の横ずれ方向は毎回ランダム(符号付き)。端数0.5レーン → 通常蛇のレーンの中間に来る
        double sign = (GetRand(1) == 0) ? 1.0 : -1.0;
        pEnemyShotSet->param_d[1] = sign * kTurnShiftLane * kLaneStep;
        pEnemyShotSet->muki = pEnemyShotSet->param_d[0];

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}