// enemyPat_Tmp_karakusa.cpp
// 唐草模様モチーフ：蔓草「絡み合う唐草」

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 蔓 + 葉：中心から渦巻き状に蔓を伸ばし、途中で葉を分岐させる
// ------------------------------------------------------------
static void ShotKarakusaVine(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        // param_d[0] : 蔓の基準向き
        // param_i[0] : 渦巻きの回転方向 (+1 / -1)
        // param_i[1] : 蔓の発射カウンタ
        pEnemyShotSet->param_d[0] = pEnemyShotSet->muki;
        pEnemyShotSet->param_i[0] = (pEnemyShotSet->kind % 2 == 0) ? 1 : -1;
        pEnemyShotSet->param_i[1] = 0;
    }

    // 蔓の本体：少しずつ向きを変えながら小玉を連続発射する。
    // 直進ではなく毎フレーム少し曲げることで、蔓のうねりを表現する。
    if (pEnemyShotSet->count % 4 == 0 && pEnemyShotSet->count < 200) {
        double cur = pEnemyShotSet->param_d[0]
            + pEnemyShotSet->param_i[0] * pEnemyShotSet->param_i[1] * 0.18;

        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = cur;
        pEnemyShot->speed = 0.85;
        // 小玉・緑：蔓
        pEnemyShot->kind = img_enemyShotSmallBall[2];
        // 蔓は進行方向にゆるやかにカーブする
        pEnemyShot->param_d[0] = 0.012 * (double)pEnemyShotSet->param_i[0]/2;
        pEnemyShot->param_i[0] = 0; // 0 = 蔓
        pEnemyShot->margin = 240;

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        pEnemyShotSet->param_i[1]++;

        // 葉：蔓の節目ごとに左右交互に分岐させる。
        // 蔓より少し遅れて開くように、節目でのみ出現させる。
        if (pEnemyShotSet->param_i[1] % 5 == 0) {
            for (int s = -1; s <= 1; s += 2) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                // 蔓に対して斜めに分岐
                pEnemyShot->muki = cur + s * 1.10;
                pEnemyShot->speed = 0.70;
                // 中楕円弾・緑：葉
                pEnemyShot->kind = img_enemyShotMediumOval[2];
                pEnemyShot->param_d[0] = 0.0; // 葉は曲がらない
                pEnemyShot->param_i[0] = 1; // 1 = 葉

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 移動更新：蔓はカーブしながら進む。葉は直進する。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot->muki += pShot->param_d[0];
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 花：中心に花芯、周囲に花弁を円形に配置してゆっくり回転させる
// ------------------------------------------------------------
static void ShotKarakusaFlower(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        // 回転速度
        pEnemyShotSet->param_d[0] = 0.020;

        // 花芯：中玉・黄
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotMediumBall[1];
        pEnemyShot->param_i[0] = 1; // 1 = 花芯

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 花弁：小玉・マゼンタを円形に 8 個
        for (int i = 0; i < 8; i++) {
            double ang = i * DX_PI / 4.0;
            double rad = 18.0;
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + rad * cos(ang);
            pEnemyShot->y = pEnemyShotSet->y + rad * sin(ang);
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[5];
            pEnemyShot->param_d[0] = ang; // 現在の角度
            pEnemyShot->param_d[1] = rad; // 中心からの距離
            pEnemyShot->param_i[0] = 0; // 0 = 花弁

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 花全体はゆっくり下降しながら、渦と連動して回る
    pEnemyShotSet->y += 0.18;

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 1) {
            // 花芯は中心に追従
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
        }
        else {
            // 花弁は中心の周りを回転
            pShot->param_d[0] += pEnemyShotSet->param_d[0];
            pShot->x = pEnemyShotSet->x + pShot->param_d[1] * cos(pShot->param_d[0]);
            pShot->y = pEnemyShotSet->y + pShot->param_d[1] * sin(pShot->param_d[0]);
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Karakusa_MetaAI()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0+150;
        enemy.maxHp = enemy.hp = 250; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.70 * (double)muki;
        if (count % 180 == 90) muki *= -1;
    }

    // 蔓：一定間隔で新しい蔓を生やす。2本が絡み合うように交互に回転方向を変える。
    if (count % 120 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKarakusaVine;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        // 下向きを基準に少しだけばらつかせる
        // GetRand(20) は 0〜20 の 21 種類を返すことに注意
        pEnemyShotSet->muki = DX_PI / 2.0 + (GetRand(20) - 10) / 180.0 * DX_PI;
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 花：蔓の合間に中心に花を咲かせる
    if (count % 360 == 180) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKarakusaFlower;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 30.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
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