#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;

    // param_i[0] の役割
    constexpr int ROLE_TRAIL = 0; // 軌跡弾
    constexpr int ROLE_CORE = 1; // ブーメラン核弾

    // pEnemyShotSet->param_i[0] : カーブの向き（+1: 右旋回系、-1: 左旋回系）
    // pEnemyShotSet->param_i[1] : 帰還フェーズ突入済みフラグ（0: 往路/折り返し前、1: 復路）
    // pEnemyShotSet->param_d[0] : 現在の進行角度（ラジアン）
    // pEnemyShotSet->param_d[1] : 現在の速さ
    // pEnemyShotSet->param_d[2] : 帰還目標X
    // pEnemyShotSet->param_d[3] : 帰還目標Y

    static void LinkShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    static void SpawnTrailShot(
        sEnemyShotSet* pSet,
        double x,
        double y,
        double muki,
        double speed,
        int kind,
        int role
    ) {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->kind = kind;
        pShot->param_i[0] = role;
        LinkShot(pSet, pShot);
    }

    static double NormalizeAngle(double rad) {
        while (rad > DX_PI)  rad -= DX_TWO_PI;
        while (rad < -DX_PI) rad += DX_TWO_PI;
        return rad;
    }
}

// 弾幕：旋回投擲「ブーメラン・リターン」
static void ShotBoomerangReturn(sEnemyShotSet* pEnemyShotSet) {
    const double turnSign = (pEnemyShotSet->param_i[0] >= 0) ? 1.0 : -1.0;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) {
            StopSoundMem(sound_enemyShot_medium);
        }
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 核弾（ブーメラン本体：橙の中玉）を生成
        sEnemyShot* pCore = new sEnemyShot;
        pCore->x = pEnemyShotSet->x;
        pCore->y = pEnemyShotSet->y;
        pCore->muki = pEnemyShotSet->muki;
        pCore->speed = 5.4;
        pCore->kind = img_enemyShotMediumBall[8];
        pCore->param_i[0] = ROLE_CORE;
        LinkShot(pEnemyShotSet, pCore);

        pEnemyShotSet->param_i[1] = 0;
        pEnemyShotSet->param_d[0] = pEnemyShotSet->muki;
        pEnemyShotSet->param_d[1] = 5.4;
        // 帰還先はボスの現在位置付近（少し手前・ばらつきを持たせる）
        pEnemyShotSet->param_d[2] = enemy.x + (GetRand(60) - 30);
        pEnemyShotSet->param_d[3] = enemy.y + 15.0 + GetRand(30);
    }

    sEnemyShot* pCore = nullptr;
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == ROLE_CORE) {
            pCore = pShot;
            break;
        }
        pShot = pShot->next;
    }

    if (pCore != nullptr) {
        double& angle = pEnemyShotSet->param_d[0];
        double& speed = pEnemyShotSet->param_d[1];
        int& returning = pEnemyShotSet->param_i[1];

        // 1. 投擲フェーズ（飛び出し〜減速〜折り返し）
        if (returning == 0) {
            // 横方向へ弧を描きながら進み、徐々に減速して頂点で一瞬溜める
            angle = NormalizeAngle(angle + turnSign * 0.032/2);
            speed -= 0.085/2;

            if (speed <= 0.65) {
                returning = 1;
                speed = 1.1;
                // 帰還目標を少し更新し、自機ラインを横切るような弧を作る
                pEnemyShotSet->param_d[2] = enemy.x + (GetRand(80) - 40);
                pEnemyShotSet->param_d[3] = enemy.y + 20.0 + GetRand(40);
            }
        }
        // 2. 帰還フェーズ（戻り・加速・往路との交差）
        else {
            const double toTargetAngle = atan2(
                pEnemyShotSet->param_d[3] - pCore->y,
                pEnemyShotSet->param_d[2] - pCore->x
            );
            const double diff = NormalizeAngle(toTargetAngle - angle);

            // 目標方向へ旋回しつつ加速（最大速度に制限）
            angle = NormalizeAngle(angle + diff * 0.08 + turnSign * 0.015);
            speed += 0.11;
            if (speed > 5.2) {
                //speed = 5.2;
            }
        }

        pCore->muki = angle;
        pCore->speed = speed;
        pCore->x += pCore->speed * cos(pCore->muki);
        pCore->y += pCore->speed * sin(pCore->muki);

        // 往路は黄の菱形弾、復路は橙の小玉で軌跡を残す
        if (returning == 0 && (pEnemyShotSet->count % 5 == 1)) {
            SpawnTrailShot(
                pEnemyShotSet,
                pCore->x,
                pCore->y,
                angle + turnSign * (DX_PI * 0.5),
                0.35*1.5,
                img_enemyShotDiamond[1],
                ROLE_TRAIL
            );
        }
        else if (returning == 1 && (pEnemyShotSet->count % 7 == 0)) {
            SpawnTrailShot(
                pEnemyShotSet,
                pCore->x,
                pCore->y,
                angle - turnSign * (DX_PI * 0.5),
                0.25,
                img_enemyShotSmallBall[8],
                ROLE_TRAIL
            );
        }
    }

    // 軌跡弾はゆっくり漂わせ、核弾と交差する「線」として残す
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == ROLE_TRAIL) {
            pShot->x += pShot->speed * cos(pShot->muki)*(-1);
            pShot->y += pShot->speed * sin(pShot->muki)*(-1);
            //pShot->speed *= 0.96;
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Boomerang_Gemini() {
    static int moveDir = 1;
    static int throwIndex = 0;

    if (count == 1) {
        enemy.x = SCREEN_W * 0.5;
        enemy.y = 64.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        throwIndex = 0;
    }
    else {
        // 緩やかな横移動で帰還位置と投擲基準点に変化をつける
        enemy.x += 0.85 * static_cast<double>(moveDir);
        if (enemy.x < 120.0) {
            enemy.x = 120.0;
            moveDir = 1;
        }
        else if (enemy.x > SCREEN_W - 120.0) {
            enemy.x = SCREEN_W - 120.0;
            moveDir = -1;
        }
    }

    // 36フレームごとにブーメランを1本投擲（「右旋回 → 左旋回」を交互に展開）
    if (count % 36 == 1) {
        const double baseAim = atan2(player.y - (enemy.y + 12.0), player.x - enemy.x);
        const int sign = (throwIndex % 2 == 0) ? 1 : -1;
        // 投擲直後は少し外角へ振って弧を描きやすくする
        const double launchAngle = baseAim - sign * 0.42 + (GetRand(20) - 10) / 180.0 * DX_PI;

        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotBoomerangReturn;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 12.0;
        pSet->muki = launchAngle;
        pSet->kind = throwIndex;
        pSet->param_i[0] = sign;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;

        throwIndex++;
    }
}