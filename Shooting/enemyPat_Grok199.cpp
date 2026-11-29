// enemyPat_Tmp.cpp
// 唐草模様モチーフ「絡み合う唐草」
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：唐草の蔓（曲線軌道で伸び、途中で枝を出す）
static void ShotKarakusaVine(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 初回のみ効果音
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
    }

    // パラメータ説明
    // param_d[0] : 振幅（+で右寄り開始、-で左寄り開始）
    // param_d[1] : 発生原点x
    // param_d[2] : 発生原点y
    // param_d[3] : 縦方向の基本速度
    // param_i[0] : 色ベース（0=緑基調, 1=シアン基調）

    const double freq = 0.13;          // うねりの周波数
    const double tipSpeedY = pEnemyShotSet->param_d[3];
    const int   duration = 110+30;        // 蔓が伸びるフレーム数

    // 蔓の先端位置を計算（サインカーブ）
    double t = pEnemyShotSet->count * freq;
    double amp = pEnemyShotSet->param_d[0];
    double tip_x = pEnemyShotSet->param_d[1] + amp * sin(t);
    double tip_y = pEnemyShotSet->param_d[2] + tipSpeedY * pEnemyShotSet->count;

    // 一定間隔で蔓本体の弾を生成
    if (pEnemyShotSet->count < duration && pEnemyShotSet->count % 1 == 0) {
        // 接線方向を計算
        double dx = amp * freq * cos(t);
        double dy = tipSpeedY;
        double baseMuki = atan2(dy, dx);

        // 本体弾（2発少し散らして密度を出す）
        for (int i = 0; i < 2; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = tip_x + (GetRand(6) - 3)*0;
            pEnemyShot->y = tip_y + (GetRand(4) - 2)*0;
            pEnemyShot->muki = baseMuki + (GetRand(20) - 10) / 180.0 * DX_PI*0;
            pEnemyShot->speed = 1.4 + GetRand(40) / 100.0*0;

            // 色選択（緑 or シアン）
            int color = (pEnemyShotSet->param_i[0] == 0) ? 2 : 3;
            if (GetRand(5) == 0) color = 3 - (color - 2); // たまに反対色を混ぜる
            pEnemyShot->kind = img_enemyShotSmallBall[color];

            // リスト接続
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 一定間隔で枝（葉）を分岐
    if (pEnemyShotSet->count > 8 && pEnemyShotSet->count < duration - 10 &&
        pEnemyShotSet->count % 18 == 0) {

        double branchBaseMuki = atan2(tipSpeedY, amp * freq * cos(t));
        // 外側へ向かうように符号を付ける
        double side = (amp >= 0.0) ? 1.0 : -1.0;

        for (int i = 0; i < 4; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = tip_x;
            pEnemyShot->y = tip_y;
            // 枝は外側へ弧を描くように
            pEnemyShot->muki = branchBaseMuki + side * (0.6 + i * 0.25) + (GetRand(30) - 15) / 180.0 * DX_PI*0;
            pEnemyShot->speed = 1.1 + GetRand(50) / 100.0*0;

            // 枝は鱗弾＋黄色を多めに
            int color = (GetRand(3) == 0) ? 1 : ((pEnemyShotSet->param_i[0] == 0) ? 2 : 3);
            pEnemyShot->kind = img_enemyShotScale[color];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 既存弾の移動（直線移動）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Karakusa_Grok()
{
    static int muki;
    static int vine_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        vine_count = 0;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x += 0.7 * (double)muki;
        if (enemy.x < 140.0) muki = 1;
        if (enemy.x > 340.0) muki = -1;
    }

    // 一定間隔で左右対称の唐草蔓を発生
    if (count % 100 == 1) {
        // ----- 右側の蔓 -----
        {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotKarakusaVine;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 8.0;
            pEnemyShotSet->muki = DX_PI / 2.0;
            pEnemyShotSet->kind = vine_count;
            pEnemyShotSet->alive = 140;

            // パラメータ設定
            pEnemyShotSet->param_d[0] = 55.0 + GetRand(15);          // 振幅（正）
            pEnemyShotSet->param_d[1] = enemy.x + 10.0;               // 原点x
            pEnemyShotSet->param_d[2] = enemy.y + 8.0;                // 原点y
            pEnemyShotSet->param_d[3] = 1.55 + GetRand(20) / 100.0;   // 縦速度
            pEnemyShotSet->param_i[0] = (vine_count % 2);             // 色基調

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }

        // ----- 左側の蔓（逆位相で絡み合わせる） -----
        {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotKarakusaVine;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 8.0;
            pEnemyShotSet->muki = DX_PI / 2.0;
            pEnemyShotSet->kind = vine_count;
            pEnemyShotSet->alive = 140;

            pEnemyShotSet->param_d[0] = -(55.0 + GetRand(15));        // 振幅（負）
            pEnemyShotSet->param_d[1] = enemy.x - 10.0;
            pEnemyShotSet->param_d[2] = enemy.y + 8.0;
            pEnemyShotSet->param_d[3] = 1.55 + GetRand(20) / 100.0;
            pEnemyShotSet->param_i[0] = 1 - (vine_count % 2);         // 反対の色基調

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }

        vine_count++;
    }
}