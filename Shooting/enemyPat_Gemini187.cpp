#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：バスガス爆発（リーク＆デトネーション）
static void ShotBusGasExplosion(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    int phase = pEnemyShotSet->param_i[0]; // 0:走行・ガス漏れ, 1:予兆・充満, 2:爆発

    // フェーズ0: バス走行とガスの漏洩
    if (phase == 0) {
        if (pEnemyShotSet->count == 0) {
            // 予告音＆中ボス級の発射音
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }

        // 一定間隔でバス車体（中楕円弾）とガス（小玉）を更新・生成
        // 最初の20フレームの間、車体を形成する弾を維持・移動させる
        if (pEnemyShotSet->count < 60) {
            // 走行中のガス漏れ（毎フレーム確率で小玉を生成）
            if (pEnemyShotSet->count % 6 == 0) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + (GetRand(40) - 20);
                pEnemyShot->y = pEnemyShotSet->y + (GetRand(10) - 5);
                // ふんわり漂う遅い動き
                double leakAngle = DX_PI_F * 0.5 + (GetRand(60) - 30) / 180.0 * DX_PI;
                pEnemyShot->muki = leakAngle;
                pEnemyShot->speed = 0.8 + GetRand(50) / 100.0;
                // 色2:緑、1:黄の小玉
                int colorIdx = (GetRand(1) == 0) ? 2 : 1;
                pEnemyShot->kind = img_enemyShotSmallBall[colorIdx];

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
        else if (pEnemyShotSet->count == 60) {
            // フェーズ1へ移行（ガスの充満・点滅予兆）
            pEnemyShotSet->param_i[0] = 1;
            pEnemyShotSet->count = -1; // カウンターリセット
        }
    }
    // フェーズ1: 予兆（ガスがフワフワ漂い、車体が点滅して停止）
    else if (phase == 1) {
        // 既存のガス弾を少し揺らぎ運動させる
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            // 漂うような減速＆揺らぎ
            if (pShot->speed > 0.2) {
                pShot->speed *= 0.95;
            }
            pShot = pShot->next;
        }

        // 90フレーム経過で爆発へ
        if (pEnemyShotSet->count >= 90) {
            pEnemyShotSet->param_i[0] = 2; // フェーズ2（爆発）へ
            pEnemyShotSet->count = -1;
        }
    }
    // フェーズ2: 爆発（一斉誘爆：衝撃波と火花）
    else if (phase == 2) {
        if (pEnemyShotSet->count == 0) {
            // 爆発音
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

            // 1. 衝撃波リング（大玉・白＆橙）を全方位に高速展開
            for (int i = 0; i < 16*2; i++) for(int j=0;j<5;j++){
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = (double)(i+j*0.5) * (2.0 * DX_PI / 16.0/2);
                pEnemyShot->speed = 4.5 - j*0.5;
                // 色6:白、8:橙の大玉
                pEnemyShot->kind = img_enemyShotLargeBall[(i % 2 == 0) ? 6 : 8];

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }

            // 2. 火花・破片（鱗弾・ダイヤモンド弾：赤・黄）をランダム放射
            for (int i = 0; i < 20*3; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = (GetRand(360)) / 180.0 * DX_PI;
                pEnemyShot->speed = 2.0 + GetRand(300) / 100.0;
                // 色0:赤、1:黄のダイヤモンド弾
                pEnemyShot->kind = img_enemyShotDiamond[(i % 2 == 0) ? 0 : 1];

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 全弾の移動処理（メインルーチン側でインクリメント・画面外消去が行われます）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_BasuGasuBakuhatsu_Gemini()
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
        // 左右にゆったり移動しながらバスを召喚
        enemy.x += 1.2 * (double)muki;
        if (enemy.x < 80.0 || enemy.x > 400.0) {
            muki *= -1;
        }
    }

    // 一定周期で「バスガス爆発」のセットを発生させる
    if (count % 180 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBusGasExplosion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 20.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->param_i[0] = 0; // フェーズ初期化（0:走行・ガス漏れ）

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}