// enemyPat_ScarletOppression.cpp
// 夢符「緋色の圧迫悪夢」 実装 (修正版)
// 参考: 東方紺珠伝 3面道中 ドレミー・スイート Hard/Lunatic

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 難易度設定 (0:Easy/Normal, 1:Hard, 2:Lunatic)
// ============================================================
#define DIFFICULTY 2

// ============================================================
// 弾幕パターン関数: 自機を囲む収束弾 + 下方圧迫弾
// ============================================================
static void ShotScarletOppression(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // ---- 弾の初回生成 ----
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        int wayCount = (DIFFICULTY >= 2) ? 12 : 10;

        // 自機の周囲に描く円の半径(px)
        // 小さすぎると弾が重なり、大きすぎると囲みが緩む。40～80程度が目安
        double ringRadius = 55.0;

        // 円周上の開始角度をランダムにずらして配置パターンに変化を付ける
        double baseAngle = 2.0 * DX_PI * GetRand(360) / 360.0;

        // ---- 自機を囲む収束弾の生成 ----
        for (int i = 0; i < wayCount; i++) {
            pEnemyShot = new sEnemyShot;

            // 自機を中心とした円周上の目標点
            double theta = baseAngle + 2.0 * DX_PI * i / wayCount;
            double targetX = player.x + ringRadius * cos(theta);
            double targetY = player.y + ringRadius * sin(theta);

            // 敵から目標点への方向を計算して発射
            double angle = atan2(targetY - pEnemyShotSet->y,
                targetX - pEnemyShotSet->x);

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 2.5;

            // 赤い小玉(米粒弾に近い見た目)
            pEnemyShot->kind = img_enemyShotSmallBall[0];

            // リスト挿入
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---- 下方からの圧迫弾 (Hard/Lunatic の「圧迫」要素) ----
        // 画面下から上へ撃ち上げ、上方に居座ると被弾する状況を作る
        if (DIFFICULTY >= 1) {
            int bottomShots = (DIFFICULTY >= 2) ? 6 : 4;
            for (int i = 0; i < bottomShots; i++) {
                pEnemyShot = new sEnemyShot;

                // 画面幅480を均等に分割して配置(端は少し内側に)
                double px = 40.0 + (400.0 * i / (bottomShots - 1 > 0 ? bottomShots - 1 : 1));

                pEnemyShot->x = px;
                pEnemyShot->y = 480.0 + 10.0; // 画面下端の外側から
                pEnemyShot->muki = -DX_PI / 2.0; // 上向き
                pEnemyShot->speed = 1.6;
                pEnemyShot->kind = img_enemyShotSmallBall[0];

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // ---- 弾の移動処理 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン関数
// ============================================================
void EnemyPat_AppakuAkumu_DeepSeek()
{
    static int moveDirection;
    static int shotSetCounter;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDirection = 1;
        shotSetCounter = 0;
    }
    else {
        enemy.x += 0.98 * (double)moveDirection;
        if (count % 120 == 60) moveDirection *= -1;
    }

    // 発射間隔: Hard 45F / Lunatic 35F
    int interval = (DIFFICULTY >= 2) ? 35 : 45;

    if (count % interval == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotScarletOppression;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // 現時点の自機方向(この向きは「囲みの中心」ではなく、目標点計算の基準に使う)
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x);

        pEnemyShotSet->kind = shotSetCounter++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}