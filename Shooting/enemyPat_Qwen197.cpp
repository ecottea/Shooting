// enemyPat_Tmp.cpp
// タンポポをモチーフにした弾幕パターン

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：風乗る蒲公英（かぜのるたんぽぽ）
static void ShotDandelion(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        int phase = pEnemyShotSet->kind;

        if (phase == 1) {
            // 【フェーズ1：茎と葉の形成】
            // 茎：下方向に緑の小玉を発射（連続発射されることで線＝茎に見える）
            sEnemyShot* pShotStem = new sEnemyShot;
            pShotStem->x = pEnemyShotSet->x;
            pShotStem->y = pEnemyShotSet->y;
            pShotStem->muki = DX_PI / 2.0; // 真下
            pShotStem->speed = 4.0;
            pShotStem->kind = img_enemyShotSmallBall[2]; // 2:緑

            pShotStem->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShotStem->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShotStem;
            pEnemyShotSet->pEnemyShotHead->prev = pShotStem;

            // 葉：斜め下に緑の菱形弾を発射（尖った形状で葉を表現）
            sEnemyShot* pShotLeafL = new sEnemyShot;
            pShotLeafL->x = pEnemyShotSet->x;
            pShotLeafL->y = pEnemyShotSet->y;
            pShotLeafL->muki = DX_PI * 0.8; // 左下
            pShotLeafL->speed = 3.0;
            pShotLeafL->kind = img_enemyShotDiamond[2]; // 2:緑

            pShotLeafL->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShotLeafL->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShotLeafL;
            pEnemyShotSet->pEnemyShotHead->prev = pShotLeafL;

            sEnemyShot* pShotLeafR = new sEnemyShot;
            pShotLeafR->x = pEnemyShotSet->x;
            pShotLeafR->y = pEnemyShotSet->y;
            pShotLeafR->muki = DX_PI * 0.2; // 右下
            pShotLeafR->speed = 3.0;
            pShotLeafR->kind = img_enemyShotDiamond[2]; // 2:緑

            pShotLeafR->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShotLeafR->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShotLeafR;
            pEnemyShotSet->pEnemyShotHead->prev = pShotLeafR;
        }
        else if (phase == 2) {
            // 【フェーズ2：開花】
            // 黄色の銃弾（米弾）を同心円状に広げ、花が咲く様子を表現
            int num = 24;
            for (int i = 0; i < num; i++) {
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pEnemyShotSet->x;
                pShot->y = pEnemyShotSet->y;
                pShot->muki = (DX_PI * 2.0 / num) * i;
                pShot->speed = 2.5;
                pShot->kind = img_enemyShotBullet[1]; // 1:黄

                pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                pEnemyShotSet->pEnemyShotHead->prev = pShot;
            }
        }
        else if (phase == 3) {
            // 【フェーズ3：綿毛の散種】
            // 白色の小玉を全方位に発射。param_d に風のパラメータを仕込む
            int num = 36/3;
            for (int i = 0; i < num; i++) {
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pEnemyShotSet->x;
                pShot->y = pEnemyShotSet->y;
                pShot->muki = (DX_PI * 2.0 / num) * i;
                pShot->speed = 1.5;
                pShot->kind = img_enemyShotSmallBall[6]; // 6:白

                // 風のパラメータ設定
                // param_d[0]: 風による加速度（個体差をつけてふわふわ感を出す）
                // GetRand(50) は 0~50 を返すので、0.05 ~ 0.10 の範囲になる
                pShot->param_d[0] = 0.05 + (GetRand(50) / 1000.0);
                // param_d[1]: 現在の風速（初期値は0）
                pShot->param_d[1] = 0.0;
                pShot->param_d[2] = 0.0;
                pShot->param_d[3] = cbrt(cos((count-420) * 0.02));
                pShot->param_d[4] = cbrt(abs(sin((count-420) * 0.02)));

                pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                pEnemyShotSet->pEnemyShotHead->prev = pShot;
            }
        }
    }

    // 弾の移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pEnemyShotSet->kind == 3) {
            // 綿毛は風の影響を受ける（右方向への加速度を加算）
            pShot->param_d[1] += pShot->param_d[0] * pShot->param_d[3];
            pShot->param_d[2] += pShot->param_d[0] * pShot->param_d[4];
            pShot->x += pShot->speed * cos(pShot->muki) + pShot->param_d[1];
            pShot->y += pShot->speed * sin(pShot->muki) + pShot->param_d[2];
        }
        else {
            // 通常の移動
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Dandelion_Qwen()
{
    static int phase = 0;

    if (count == 1) {
        // ゲーム画面は 480x480
        // 茎が下に伸びる余地を作るため、y座標を少し下げる
        enemy.x = 240.0;
        enemy.y = 120.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        phase = 1;
    }
    else {
        // 敵の動き：左右にゆっくりと大きく揺れ動き、風を受けてしなるタンポポを表現
        enemy.x = 240.0 + sin(count * 0.02) * 80.0;
    }

    // フェーズ遷移と予告音
    if (count == 120*2) {
        phase = 2;
        StopAndPlaySoundMem(sound_enemyCharge); // 開花の予告音
    }
    else if (count == 210*2) {
        phase = 3;
        StopAndPlaySoundMem(sound_enemyCharge); // 綿毛散種の予告音
    }

    // 発射トリガー
    if (phase == 1 && count % 8 == 1) {
        // 【茎と葉】を連続発射して伸びる表現にする
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotDandelion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0;
        pEnemyShotSet->kind = 1; // 1:茎と葉

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else if (phase == 2 && count % 15 == 1) {
        // 【開花】を数回パルス状に発射
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotDandelion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0;
        pEnemyShotSet->kind = 2; // 2:開花

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else if (phase == 3 && count % 6 == 1) {
        // 【綿毛】を連続して散らす
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotDandelion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0;
        pEnemyShotSet->kind = 3; // 3:綿毛

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}