// enemyPat_Tmp.cpp
// タンポポをモチーフにした弾幕パターン「綿毛の散華」
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：タンポポ（綿毛の散華）
static void ShotDandelion(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // -------------------------------------------------
    // 位相0：茎と花の形成
    // -------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);

        // 茎（緑色の小玉を縦に並べる）
        for (int i = 0; i < 8*2; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y + 12.0 + i * 7.0;
            pEnemyShot->muki = DX_PI / 2.0;          // 下向き
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[2]; // 緑
            pEnemyShot->param_i[0] = 0;               // 0 = 茎
            pEnemyShot->param_d[0] = 0.0;
            pEnemyShot->param_d[1] = 0.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 花びら（黄色の中玉を円形に配置）
        for (int i = 0; i < 12; i++) {
            double ang = i * (2.0 * DX_PI / 12.0);
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + 18.0 * cos(ang)*1.5;
            pEnemyShot->y = pEnemyShotSet->y + 18.0 * sin(ang)*1.5;
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotMediumBall[1]; // 黄
            pEnemyShot->param_i[0] = 1;               // 1 = 花
            pEnemyShot->param_d[0] = 0.0;
            pEnemyShot->param_d[1] = 0.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 花の中心（大きめの黄玉）
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotLargeBall[1]; // 黄
        pEnemyShot->param_i[0] = 1;                   // 花
        pEnemyShot->param_d[0] = 0.0;
        pEnemyShot->param_d[1] = 0.0;

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    // -------------------------------------------------
    // 位相1：花がゆっくり開く（膨張）
    // -------------------------------------------------
    if (pEnemyShotSet->count == 35) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 1) { // 花のみ
                pShot->speed = 0.25;
            }
            pShot = pShot->next;
        }
    }

    // -------------------------------------------------
    // 位相2：開花・綿毛の拡散
    // -------------------------------------------------
    if (pEnemyShotSet->count == 55) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 既存の花弾を綿毛（白小玉）に変化させる
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 1) {
                pShot->kind = img_enemyShotSmallBall[6]; // 白
                // 放射方向を少しランダムに
                double baseAng = atan2(pShot->y - pEnemyShotSet->y, pShot->x - pEnemyShotSet->x);
                pShot->muki = baseAng + (GetRand(60) - 30) / 180.0 * DX_PI;
                pShot->speed = 0.6 + GetRand(40) / 100.0;
                pShot->param_i[0] = 2;                 // 2 = 綿毛
                pShot->param_d[0] = 0.0;               // 下降速度
                pShot->param_d[1] = (GetRand(200) - 100) / 100.0; // 揺れ位相用
            }
            // 茎は下に落とす
            if (pShot->param_i[0] == 0) {
                pShot->speed = 1.8;
                pShot->muki = DX_PI / 2.0;
            }
            pShot = pShot->next;
        }

        // 追加の綿毛を中心から多めに放出（密度アップ）
        for (int i = 0; i < 24*3; i++) {
            pEnemyShot = new sEnemyShot;
            double ang = (i * 15/3. + GetRand(10) - 5) / 180.0 * DX_PI;
            pEnemyShot->x = pEnemyShotSet->x + (GetRand(10) - 5);
            pEnemyShot->y = pEnemyShotSet->y + (GetRand(10) - 5);
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.5 + GetRand(50) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 白
            pEnemyShot->param_i[0] = 2;                   // 綿毛
            pEnemyShot->param_d[0] = 0.0;
            pEnemyShot->param_d[1] = (GetRand(200) - 100) / 100.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // -------------------------------------------------
    // 毎フレームの移動処理
    // -------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 綿毛専用のふわふわ挙動
        if (pShot->param_i[0] == 2) {
            // 左右に揺れる
            pShot->x += sin(pShot->count * 0.12 + pShot->param_d[1] * 3.0) * 0.35;
            // 緩やかな下降加速度（重力風）
            pShot->param_d[0] += 0.012;
            pShot->y += pShot->param_d[0] * 0.6;
        }

        // 基本の直進
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Dandelion_Grok()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // ゆっくり左右に往復
        enemy.x += 0.7 * (double)muki;
        if (enemy.x < 80.0 || enemy.x > 400.0) {
            muki *= -1;
        }
    }

    // 一定間隔でタンポポ弾幕を発生
    if (count % 140 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotDandelion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 15.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 280; // 綿毛がゆっくり落ちるので長めに生存させる
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
