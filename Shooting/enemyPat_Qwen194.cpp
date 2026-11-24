#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：応力解放・硝子の涙雨 (オランダの涙モチーフ)
static void ShotTearOfPrinceRupert(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 予告音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // 涙弾の生成 (親：中楕円弾)
        sEnemyShot* pTear = new sEnemyShot;
        pTear->x = pEnemyShotSet->x;
        pTear->y = pEnemyShotSet->y;
        pTear->muki = DX_PI / 2.0; // 下向き
        pTear->speed = 1.2;
        pTear->kind = img_enemyShotMediumOval[3]; // シアンの中楕円弾 (透明な涙の形状)
        pTear->param_i[0] = 0; // 状態: 0=落下中, 1=粉砕済み

        pTear->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pTear->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pTear;
        pEnemyShotSet->pEnemyShotHead->prev = pTear;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 【フェーズ1: 落下中の涙】
            pShot->y += pShot->speed;
            pShot->x += sin(pShot->y * 0.05) * 0.8; // ゆらゆらと蛇行落下

            // 【フェーズ2: ヒビの入るガラス】時間経過で状態を変化させてヒビを表現
            if (pShot->count == 60) {
                pShot->kind = img_enemyShotMediumOval[6]; // 白く白濁 (応力蓄積)
            }
            if (pShot->count == 90) {
                pShot->kind = img_enemyShotDiamond[6]; // 菱形弾に変化 (ヒビが走って歪んだ表現)
            }

            // 画面下部に到達、または一定時間経過で粉砕
            if (pShot->y > 380 || pShot->count > 150) {
                pShot->param_i[0] = 1; // 粉砕フラグ
            }
        }
        else if (pShot->param_i[0] == 1) {
            // 【フェーズ3: 応力の解放 (粉砕)】初回のみ実行
            if (pShot->param_i[1] == 0) {
                pShot->param_i[1] = 1;

                // 粉砕音 (重い発射音を流用)
                if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
                PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

                // ガラス片 (鱗弾) を放射状に 24 発ばら撒く
                for (int i = 0; i < 24; i++) {
                    sEnemyShot* pGlass = new sEnemyShot;
                    pGlass->x = pShot->x;
                    pGlass->y = pShot->y;
                    pGlass->muki = (DX_PI * 2.0 / 24.0) * i + (GetRand(20) - 10) / 100.0; // 少しばらつきを
                    pGlass->speed = 2.5 + GetRand(150) / 100.0;
                    pGlass->kind = img_enemyShotScale[6]; // 白の鱗弾 (鋭利なガラス片)
                    pGlass->param_i[0] = 2; // ガラス片状態
                    pGlass->param_i[1] = 0; // 二次爆散用フラグ

                    pGlass->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pGlass->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pGlass;
                    pEnemyShotSet->pEnemyShotHead->prev = pGlass;
                }

                // 硝子の粉 (小玉) をさらにばら撒く
                for (int i = 0; i < 12; i++) {
                    sEnemyShot* pDust = new sEnemyShot;
                    pDust->x = pShot->x;
                    pDust->y = pShot->y;
                    pDust->muki = (DX_PI * 2.0 / 12.0) * i;
                    pDust->speed = 1.0 + GetRand(100) / 100.0;
                    pDust->kind = img_enemyShotSmallBall[3]; // シアンの小玉
                    pDust->param_i[0] = 2;
                    pDust->param_i[1] = 1; // 粉は二次爆散しない

                    pDust->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pDust->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pDust;
                    pEnemyShotSet->pEnemyShotHead->prev = pDust;
                }
            }

            // 元の涙弾は画面外へ高速で移動させて、メインルーチンの消去対象にする
            pShot->y = -1000.0;
        }
        else if (pShot->param_i[0] == 2) {
            // 【フェーズ4: 硝子の雨】ガラス片・粉の動き
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot->speed *= 0.996; // 空気抵抗で減速

            // 二次爆散 (ガラス片がさらに細かくなる)
            if (pShot->param_i[1] == 0 && pShot->count > 40) {
                pShot->param_i[1] = 1;
                sEnemyShot* pFineDust = new sEnemyShot;
                pFineDust->x = pShot->x;
                pFineDust->y = pShot->y;
                pFineDust->muki = GetRand(360) / 180.0 * DX_PI;
                pFineDust->speed = 0.5 + GetRand(50) / 100.0;
                pFineDust->kind = img_enemyShotSmallBall[6]; // 白の小玉 (細かい粉)
                pFineDust->param_i[0] = 2;
                pFineDust->param_i[1] = 1;

                pFineDust->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pFineDust->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pFineDust;
                pEnemyShotSet->pEnemyShotHead->prev = pFineDust;
            }
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン (AI作成用テンポラリ関数)
void EnemyPat_PrinceRupertsDrop_Qwen()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 左右にゆっくりと移動
        enemy.x += 0.8 * (double)muki;
        if (count % 180 == 90) muki *= -1;
    }

    // 90フレームごとに「オランダの涙」を生成
    if (count % 90 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotTearOfPrinceRupert;

        // 発射位置を敵の中心から少しずらし、左右にばらけさせる
        pEnemyShotSet->x = enemy.x + (GetRand(100) - 50);
        pEnemyShotSet->y = enemy.y + 15.0;
        pEnemyShotSet->muki = DX_PI / 2.0; // 基本は下向き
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