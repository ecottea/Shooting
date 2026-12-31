#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

#include "gv.h"

static double enemy_param_d[2];

// ============================================================
// 弾幕パターン関数群
// ============================================================

// フェーズ1：大雪玉転がし
static void Shot_Snowman_Rolling(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 左右から大雪玉を発射
        for (int i = 0; i < 2; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = (i == 0) ? -30.0 : 510.0;
            pShot->y = pEnemyShotSet->y + GetRand(40) - 20;
            pShot->muki = (i == 0) ? 0.0 : DX_PI;
            pShot->speed = 2.5 + GetRand(100) / 100.0;
            // 白(6) の 大玉(20.0x20.0)
            pShot->kind = img_enemyShotLargeBall[6];
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // 軌跡に雪の欠片を確率で生成
        if (GetRand(100) < 20 && pShot->kind == img_enemyShotLargeBall[6]) {
            sEnemyShot* pSnow = new sEnemyShot;
            pSnow->x = pShot->x;
            pSnow->y = pShot->y;
            pSnow->muki = DX_PI / 2.0 + (GetRand(120) - 60) / 180.0 * DX_PI;
            pSnow->speed = 1.0 + GetRand(100) / 100.0;
            // 白(6) の 小玉(2.5x2.5)
            pSnow->kind = img_enemyShotSmallBall[6];
            pSnow->margin = 240;

            pSnow->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pSnow->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pSnow;
            pEnemyShotSet->pEnemyShotHead->prev = pSnow;
        }

        pShot = pShot->next;
    }
}

// フェーズ2：雪だるまの組装
static void Shot_Snowman_Assembly(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // 雪だるまのパーツを円形に配置
        for (int i = 0; i < 12; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double angle = i * (DX_PI * 2.0 / 12.0);
            pShot->x = pEnemyShotSet->x + cos(angle) * 80.0;
            pShot->y = pEnemyShotSet->y + sin(angle) * 80.0;
            pShot->muki = angle + DX_PI;
            pShot->speed = 0.5;

            // 黒(7)楕円、白(6)大玉、シアン(3)中玉を交互に配置
            if (i % 3 == 0)      pShot->kind = img_enemyShotMediumOval[7];
            else if (i % 3 == 1) pShot->kind = img_enemyShotLargeBall[6];
            else                 pShot->kind = img_enemyShotMediumBall[3];

            pShot->param_d[0] = angle; // 回転角度を保持
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 回転しながらゆっくり外側へ拡大
        pShot->param_d[0] += 0.02;
        double r = 80.0 + pEnemyShotSet->count * 0.2;
        pShot->x = pEnemyShotSet->x + cos(pShot->param_d[0]) * r;
        pShot->y = pEnemyShotSet->y + sin(pShot->param_d[0]) * r;

        pShot = pShot->next;
    }

    // 人参の鼻：プレイヤー狙いの狙い撃ち
    if (pEnemyShotSet->count % 30 == 0) {
        sEnemyShot* pNose = new sEnemyShot;
        pNose->x = pEnemyShotSet->x;
        pNose->y = pEnemyShotSet->y;
        pNose->muki = atan2(player.y - pNose->y, player.x - pNose->x);
        pNose->speed = 4.0;
        // 橙(8) の 菱形弾(4.5x2.5)
        pNose->kind = img_enemyShotDiamond[8];
        pNose->margin = 240;

        pNose->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pNose->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pNose;
        pEnemyShotSet->pEnemyShotHead->prev = pNose;
    }
}

// フェーズ3：吹雪ダンス
static void Shot_Snowman_Blizzard(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 降る雪（画面上部から）
        for (int i = 0; i < 15; i++) {
            sEnemyShot* pSnow = new sEnemyShot;
            pSnow->x = GetRand(480);
            pSnow->y = -20.0 - GetRand(100);
            pSnow->muki = DX_PI / 2.0;
            pSnow->speed = 2.0 + GetRand(100) / 100.0;
            // 白(6) または シアン(3) の 鱗弾(4.0x3.0)
            pSnow->kind = (GetRand(1) == 0) ? img_enemyShotScale[6] : img_enemyShotScale[3];
            pSnow->param_d[0] = (GetRand(100) - 50) / 50.0; // 横風 -1.0 ~ 1.0
            pSnow->margin = 240;

            pSnow->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pSnow->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pSnow;
            pEnemyShotSet->pEnemyShotHead->prev = pSnow;
        }

        // ほうきの枝（左右からカーブ）
        for (int i = 0; i < 2; i++) {
            sEnemyShot* pBroom = new sEnemyShot;
            pBroom->x = (i == 0) ? -20.0 : 500.0;
            pBroom->y = pEnemyShotSet->y + GetRand(100) - 50;
            pBroom->muki = (i == 0) ? 0.0 : DX_PI;
            pBroom->speed = 3.0;
            // 黄(1) の 銃弾(5.0x2.0) ※枝の色として代用
            pBroom->kind = img_enemyShotBullet[1];
            pBroom->param_d[0] = (i == 0) ? 0.01 : -0.01; // カーブ方向
            pBroom->margin = 240;

            pBroom->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pBroom->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pBroom;
            pEnemyShotSet->pEnemyShotHead->prev = pBroom;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->kind == img_enemyShotBullet[1]) {
            // ほうきはカーブさせる
            pShot->muki += pShot->param_d[0];
        }
        else {
            // 雪は横風で流される
            pShot->x += pShot->param_d[0];
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// フェーズ4：雪崩れ
static void Shot_Snowman_Avalanche(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        for (int i = 0; i < 8; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = 40.0 + GetRand(400);
            pShot->y = -30.0 - GetRand(50);
            pShot->muki = DX_PI / 2.0 + (GetRand(60) - 30) / 180.0 * DX_PI;
            pShot->speed = 3.0 + GetRand(150) / 100.0;
            // シアン(3) の 中玉(7.0x7.0)
            pShot->kind = img_enemyShotMediumBall[3];
            pShot->param_i[0] = 0; // 跳ね返りフラグ
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // 画面下端で跳ね返り
        if (pShot->y > 460.0 && pShot->param_i[0] == 0) {
            pShot->muki = -pShot->muki;       // Y方向速度反転
            pShot->speed *= 0.7;              // エネルギー損失
            pShot->param_i[0] = 1;            // 跳ね返り済みフラグ

            // 跳ね返り時に粉雪を散らす
            for (int j = 0; j < 3; j++) {
                sEnemyShot* pSnow = new sEnemyShot;
                pSnow->x = pShot->x;
                pSnow->y = pShot->y;
                pSnow->muki = -DX_PI / 2.0 + (GetRand(120) - 60) / 180.0 * DX_PI;
                pSnow->speed = 2.0 + GetRand(100) / 100.0;
                pSnow->kind = img_enemyShotSmallBall[6]; // 白 小玉
                pSnow->margin = 240;

                pSnow->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pSnow->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pSnow;
                pEnemyShotSet->pEnemyShotHead->prev = pSnow;
            }
        }

        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_Snowman_Qwen()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 100.0;
        enemy.maxHp = enemy.hp = 200;
    }

    const int T = 1200;
    int countT = count % T;

    // 敵の移動制御
    if (countT >= 1 && countT <= 300) {
        // フェーズ1: 左右移動
        enemy.x = 240.0 + 160.0 * sin(countT / 60.0 * DX_PI);
    }
    else if (countT > 300 && countT <= 600) {
        // フェーズ2: 中央へ寄る
        enemy.x += (240.0 - enemy.x) * 0.05;
        enemy.y += (150.0 - enemy.y) * 0.05;
    }
    else if (countT > 600 && countT <= 900) {
        // フェーズ3: 吹雪ダンス（ランダム移動）
        if (countT % 60 == 1) {
            enemy_param_d[0] = 100.0 + GetRand(280);
            enemy_param_d[1] = 80.0 + GetRand(100);
        }
        enemy.x += (enemy_param_d[0] - enemy.x) * 0.05;
        enemy.y += (enemy_param_d[1] - enemy.y) * 0.05;
    }
    else {
        // フェーズ4: 雪崩れ中は上部中央で微動
        enemy.x += (240.0 - enemy.x) * 0.05;
        enemy.y += (80.0 - enemy.y) * 0.05;
    }

    // 弾幕セットの生成管理
    if (countT >= 1 && countT <= 300 && countT % 60 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = Shot_Snowman_Rolling;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->alive = 120;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
    else if (countT == 301) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = Shot_Snowman_Assembly;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->alive = 300;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
    else if (countT > 600 && countT <= 900 && countT % 40 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = Shot_Snowman_Blizzard;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->alive = 150;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
    else if (countT > 900 && countT <= 1200 && countT % 30 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = Shot_Snowman_Avalanche;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0;
        pSet->kind = 0;
        pSet->alive = 200;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}