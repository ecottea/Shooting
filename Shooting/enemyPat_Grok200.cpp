// enemyPat_AmplifyEcho.cpp
// 山彦「アンプリファイエコー」（東方神霊廟 2面ボス 幽谷響子 Hard/Lunatic 再現）
// 真下を除く全方位に鱗弾を放射 → 画面外で増幅（大玉化）して反射して返ってくる
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 弾幕パターン：アンプリファイエコー本体
// param_i[0] : フェーズ (0=鱗弾発射待ち, 1=鱗弾飛行中, 2=反射大玉発射済み)
// param_i[1] : 発射済みフラグ
// param_d[0] : 基準角度オフセット（波ごとに少し回転）
// ------------------------------------------------------------
static void ShotAmplifyEcho(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // --- フェーズ0: 鱗弾を全方位（真下除く）に発射 ---
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        const int WAY = 36;                    // Hard/Lunatic 相当の密度
        const double EXCLUDE_HALF = 25.0 * DX_PI / 180.0; // 真下 ±25度を除外
        const double base = pEnemyShotSet->param_d[0];

        for (int i = 0; i < WAY; i++) {
            double ang = base + (DX_PI * 2.0) * i / WAY;

            // 真下（π/2 付近）を除外
            double diff = ang - DX_PI * 0.5;
            while (diff > DX_PI) diff -= DX_PI * 2.0;
            while (diff < -DX_PI) diff += DX_PI * 2.0;
            if (fabs(diff) < EXCLUDE_HALF) continue;

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 3.8 + GetRand(40) / 100.0; // 少しバラつき
            pEnemyShot->kind = img_enemyShotScale[GetRand(8)]; // 鱗弾・色ランダム
            pEnemyShot->margin = 80.0; // 少し遠くまで飛ばしてから消えるように
            // param_i[0] = 0 : まだ反射していない鱗弾
            pEnemyShot->param_i[0] = 0;
            // 反射時に使う元角度を保存
            pEnemyShot->param_d[0] = ang;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        pEnemyShotSet->param_i[0] = 1; // 次フェーズへ
        pEnemyShotSet->param_i[1] = 0;
    }

    // --- フェーズ1: 鱗弾を飛行させ、一定時間後に反射大玉を生成 ---
    // 反射タイミングは ShotSet の count で管理（約45フレーム後）
    if (pEnemyShotSet->param_i[0] == 1 && pEnemyShotSet->count == 45) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // 現存する鱗弾の情報を元に、画面外から大玉を生成する
        // （実際には元弾の角度を反転させた方向から大玉を飛ばす）
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        int generated = 0;
        while (pShot != pEnemyShotSet->pEnemyShotHead && generated < 48) {
            if (pShot->param_i[0] == 0) { // 未反射の鱗弾のみ対象
                // 元の角度の反対方向（画面外から戻ってくる）に大玉を生成
                double returnAng = pShot->param_d[0] + DX_PI; // 180度反転

                // 画面外の出現位置を計算（画面中心から外側へ）
                double spawnDist = 320.0;
                double sx = 240.0 + spawnDist * cos(returnAng);
                double sy = 240.0 + spawnDist * sin(returnAng);

                // 画面端にクランプして自然に見えるように
                if (sx < -30.0) sx = -30.0;
                if (sx > 510.0) sx = 510.0;
                if (sy < -30.0) sy = -30.0;
                if (sy > 510.0) sy = 510.0;

                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = sx;
                pEnemyShot->y = sy;
                // 中心方向（または自機寄り）へ向ける
                pEnemyShot->muki = atan2(240.0 - sy, 240.0 - sx);
                // 少し自機狙い成分を混ぜる
                double toPlayer = atan2(player.y - sy, player.x - sx);
                pEnemyShot->muki = pEnemyShot->muki * 0.55 + toPlayer * 0.45;

                pEnemyShot->speed = 2.2 + GetRand(60) / 100.0;
                pEnemyShot->kind = img_enemyShotLargeBall[GetRand(8)]; // 大玉化（増幅）
                pEnemyShot->margin = 40.0;
                pEnemyShot->param_i[0] = 1; // 反射済みフラグ

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

                generated++;
            }
            pShot = pShot->next;
        }
        pEnemyShotSet->param_i[0] = 2; // 反射フェーズ完了
    }

    // --- 毎フレーム：全弾の移動 ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体パターン
// ------------------------------------------------------------
void EnemyPat_AmplifyEcho_Grok()
{
    static int wave;          // 波数
    static int moveDir;       // 移動方向
    static double baseAngle;  // 波ごとの角度オフセット

    if (count == 1) {
        // 初期化（HPは200固定）
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200;
        wave = 0;
        moveDir = 1;
        baseAngle = 0.0;
    }
    else {
        // 緩やかな左右移動（原作の微動を再現）
        enemy.x += 0.7 * (double)moveDir;
        if (enemy.x < 100.0) { enemy.x = 100.0; moveDir = 1; }
        if (enemy.x > 380.0) { enemy.x = 380.0; moveDir = -1; }

        // 上下にもわずかに揺らす
        enemy.y = 80.0 + 12.0 * sin(count * 0.03);
    }

    // 一定間隔でアンプリファイエコーを発動
    // 最初の発動を少し遅らせ、以降は周期的に
    if (count == 40 || (count > 40 && (count - 40) % 110 == 0)) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotAmplifyEcho;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 8.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = wave;
        pEnemyShotSet->alive = 180; // 反射まで十分な寿命

        // 波ごとに少し回転させてパターンに変化を付ける
        baseAngle += 7.0 * DX_PI / 180.0;
        pEnemyShotSet->param_d[0] = baseAngle;
        pEnemyShotSet->param_i[0] = 0;
        pEnemyShotSet->param_i[1] = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        wave++;
    }
}
