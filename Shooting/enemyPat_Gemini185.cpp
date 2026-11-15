#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕フェーズ1：目潰しの砂礫（高速な小玉による直撃・扇状散弾）
static void ShotSandDustBlast(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 砂の飛散を表現する複数の極小丸弾（小玉）
        for (int i = 0; i < 12; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + GetRand(60) - 30;
            pEnemyShot->y = pEnemyShotSet->y + GetRand(20) - 10;
            // 自機方向を中心に少しばらつかせる
            pEnemyShot->muki = pEnemyShotSet->muki + (GetRand(80) - 40) / 180.0 * DX_PI;
            pEnemyShot->speed = 5.0-2 + GetRand(300) / 100.0; // 高速

            // 砂・灰・土をイメージしたカラー（白:6、黄:1、橙:8）
            int colorIndex = (i % 3 == 0) ? 6 : (i % 3 == 1) ? 1 : 8;
            pEnemyShot->kind = img_enemyShotSmallBall[colorIndex];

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

// 弾幕フェーズ2：砂煙の帳（全方位に広がり、空中で減速して視界を遮る弾）
static void ShotSandCurtain(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 全方位（16方向）に中玉をばら撒く
        int way = 16;
        for (int i = 0; i < way; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = (2.0 * DX_PI / way) * i + (GetRand(20) - 10) / 180.0 * DX_PI;
            pEnemyShot->speed = 4.0 + GetRand(100) / 100.0;

            // 砂煙らしく白(6)の中玉を使用
            pEnemyShot->kind = img_enemyShotMediumBall[6];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 徐々に減速して空中に漂うような動きを再現
        if (pShot->count < 40) {
            pShot->speed *= 0.93; // 急減速
        }
        else {
            pShot->speed = 0.5;   // わずかに漂う
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 弾幕フェーズ3：竜巻状の旋風（カーブ軌道を描く小石・鱗弾）
static void ShotSandTornado(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        int dir = pEnemyShotSet->param_i[0]; // 1:右から左へ, -1:左から右へ
        for (int i = 0; i < 6; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // 旋風のカーブ軌道初期角度
            pEnemyShot->muki = (dir > 0) ? DX_PI * 0.75 : DX_PI * 0.25;
            pEnemyShot->speed = 3.0 + i * 0.3;

            // 旋回の方向をparam_d[0]に保持（正負で曲がり方を制御）
            pEnemyShot->param_d[0] = (dir > 0) ? -0.03 : 0.03;

            // 小石や飛砂をイメージした橙色の鱗弾(8)
            pEnemyShot->kind = img_enemyShotScale[8];
            pEnemyShot->margin = 240;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // カーブ軌道（向きを毎フレーム変化させる）
        pShot->muki += pShot->param_d[0];
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_SunakakeBaBa_Gemini()
{
    static int muki;
    static int timer;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0+150;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        timer = 0;
    }
    else {
        // ボスの移動（左右にゆったり移動）
        enemy.x += 1.2 * (double)muki;
        if (enemy.x < 100.0 || enemy.x > 380.0) {
            muki *= -1;
        }
        timer++;
    }

    // 一定周期で砂かけ婆の3つのフェーズ攻撃を切り替えて展開

    // フェーズ1：目潰しの砂礫（高速ショット）
    if (timer % 180 == 30) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSandDustBlast;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // フェーズ2：砂煙の帳（減速・拡散ショット）
    if (timer % 180 == 90) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSandCurtain;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // フェーズ3：竜巻状の旋風（カーブ弾・左右交互）
    if (timer % 360 == 180 || timer % 360 == 210) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSandTornado;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        // 交互に巻き方向を変える
        pEnemyShotSet->param_i[0] = ((timer / 30) % 2 == 0) ? 1 : -1;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}