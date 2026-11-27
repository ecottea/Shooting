// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ばら撒き
static void ShotScatter(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        StopAndPlaySoundMem(sound_enemyShot_medium);
        
        for (int i = 0; i < 9; i++) {
            pEnemyShot = new sEnemyShot;

            // GetRand(x) は 0 から x までの x+1 種類の整数をランダムに返す関数なので注意！
            // リプレイファイルにseed値を保存するので再現性あり。
            pEnemyShot->x = pEnemyShotSet->x + GetRand(480) - 240;
            pEnemyShot->y = pEnemyShotSet->y + GetRand(40) - 20;
            pEnemyShot->muki = pEnemyShotSet->muki + (GetRand(120) - 60) / 180.0 * DX_PI;
            pEnemyShot->speed = 0.5 + GetRand(200) / 100.0;

            // 弾の種類と半径一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)、カード弾(7.0x5.0)
            // 弾の色一覧:   0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
            // 実際には全て使うのではなく必要なものを抜粋して使用すること。
            switch (pEnemyShotSet->kind % 9) {
            case 0:
                pEnemyShot->kind = img_enemyShotSmallBall[i];
                break;
            case 1:
                pEnemyShot->kind = img_enemyShotMediumBall[i];
                break;
            case 2:
                pEnemyShot->kind = img_enemyShotLargeBall[i];
                break;
            case 3:
                pEnemyShot->kind = img_enemyShotBullet[i];
                break;
            case 4:
                pEnemyShot->kind = img_enemyShotScale[i];
                break;
            case 5:
                pEnemyShot->kind = img_enemyShotDiamond[i];
                break;
            case 6:
                pEnemyShot->kind = img_enemyShotMediumOval[i];
                break;
            case 7:
                pEnemyShot->kind = img_enemyShotLaser[i];
                break;
            case 8:
                pEnemyShot->kind = img_enemyShotCard[i];
                break;
            }

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_SampleForAI() // AI が作成する場合、名前は void EnemyPat_Tmp() にすること。
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    if (count % 20 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotScatter;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
