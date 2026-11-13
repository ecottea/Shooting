#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ナックル・フラッター（ナックルボール風の不規則変位弾幕）
static void ShotKnuckleBall(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 自機狙いを含む3WAYのナックル弾を発射
        for (int i = 0; i < 3; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 自機方向を基準に少し左右に散らす（-0.25, 0, 0.25 ラジアン）
            double baseMuki = pEnemyShotSet->muki;
            double spread = (i - 1) * 0.25;
            pEnemyShot->muki = baseMuki + spread;
            pEnemyShot->speed = 2.8;

            // 弾の種類一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
            // 弾の色一覧: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
            // シアン(3)の中玉を採用
            pEnemyShot->kind = img_enemyShotLargeBall[3];

            // GetRand(x) は 0 から x までの x+1 種類の整数を返す関数
            // param_i[0] に「次に横方向へ不規則なジャンプ（揺れ）を起こすタイミング」を設定
            pEnemyShot->param_i[0] = 25 + GetRand(15); // 25〜40フレームの間隔

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // pShot->count はメインルーチンで毎フレーム自動インクリメントされる
        // 一定間隔ごとに、進行方向に対して垂直な方向へ瞬間的な位置変位（ナックルジャンプ）を起こす
        if (pShot->count > 0 && pShot->count % pShot->param_i[0] == 0) {
            // 進行方向の垂直ベクトルを算出
            double perpMuki = pShot->muki + DX_PI/2;
            // 左右どちらかに 8〜14 ピクセルほどパッと位置をずらす（ワープ的挙動）
            double jumpDist = (GetRand(1) == 0 ? 1.0 : -1.0) * (8.0 + GetRand(6))*2;

            pShot->x += jumpDist * cos(perpMuki);
            pShot->y += jumpDist * sin(perpMuki);

            // 次のジャンプまでの間隔をランダムに再設定して不規則性を高める
            pShot->param_i[0] = 20 + GetRand(20);
        }

        // 基本の直進移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_KnuckleBall_Gemini()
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
        enemy.x += 0.8 * (double)muki;
        if (count % 160 == 80) muki *= -1;
    }

    // 一定周期でナックル弾幕セットを生成
    if (count % 50 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKnuckleBall;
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