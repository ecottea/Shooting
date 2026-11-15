#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 砂かけ婆モチーフ弾幕：『砂塵の舞・目潰し』
// ============================================================
static void Shot_SunakakeBabaa(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {

        if (pEnemyShotSet->kind == 0) {
            // 【砂粒】減速して重力で下に落ちる挙動
            pShot->speed *= 0.9996;       // 空気抵抗で減速
            pShot->muki += 0.025;       // 重力で下向き(ラジアン増加)に軌道が曲がる
        }
        else if (pEnemyShotSet->kind == 1) {
            // 【砂煙】画面に滞留して視界を妨げる
            pShot->speed = 0.2;         // 非常に低速
            pShot->muki += 0.01;        // ゆらゆらと少しだけ向きを変える
        }
        else if (pEnemyShotSet->kind == 2) {
            // 【砂塊】高速で直進（等速直線運動のため追加処理なし）
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン（AI作成用テンプレート）
void EnemyPat_SunakakeBaBa_Qwen()
{
    static int phase = 0;
    static int phase_timer = 0;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0;      // 砂をすくい上げるため、通常(40.0)より少し低い位置から開始
        enemy.maxHp = enemy.hp = 200;
        phase = 0;
        phase_timer = 0;
    }

    phase_timer++;

    // --------------------------------------------------------
    // Phase 0: 砂をすくい上げる（予備動作）
    // --------------------------------------------------------
    if (phase == 0) {
        // しゃがみ込むような上下動
        enemy.y = 80.0 + sin(phase_timer * 0.1) * 5.0;

        if (phase_timer == 60) {
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }

        if (phase_timer >= 90) {
            phase = 1;
            phase_timer = 0;
        }
    }
    // --------------------------------------------------------
    // Phase 1: 砂嵐を撒き散らす（メイン攻撃）
    // --------------------------------------------------------
    else if (phase == 1) {
        if (phase_timer % 4 == 1) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_SunakakeBabaa;
            pSet->x = enemy.x;
            pSet->y = enemy.y + 10.0;
            pSet->muki = DX_PI / 2; // 基準は下向き
            pSet->kind = 0;         // 0:砂粒

            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

            // 扇状にばら撒く
            int num_shots = 18;
            for (int i = 0; i < num_shots; i++) {
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pSet->x;
                pShot->y = pSet->y;

                // 下向き(DX_PI/2)を中心に、左右60度の範囲にばら撒く
                // GetRand(120)は0~120を返す。-60して -60~60 の範囲にする。
                double angle_offset = (GetRand(120) - 60) / 180.0 * DX_PI;
                pShot->muki = (DX_PI / 2) + angle_offset;

                // 初速は速めだが、Shot_SunakakeBabaa内で減速する
                pShot->speed = 3.5 + GetRand(150) / 100.0; // 3.5 ~ 5.0

                // 色: 1(黄) をメインに、8(橙) を混ぜて砂の粒子の不均一さを表現
                int color = (GetRand(10) > 3) ? 1 : 8;
                pShot->kind = img_enemyShotSmallBall[color];

                // リストに追加
                pShot->prev = pSet->pEnemyShotHead->prev;
                pShot->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = pShot;
                pSet->pEnemyShotHead->prev = pShot;
            }

            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        if (phase_timer >= 120) {
            phase = 2;
            phase_timer = 0;
        }
    }
    // --------------------------------------------------------
    // Phase 2: 視界を塞ぐ「砂煙」（妨害ギミック）
    // --------------------------------------------------------
    else if (phase == 2) {
        if (phase_timer % 3 == 1) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_SunakakeBabaa;
            pSet->kind = 1; // 1:砂煙

            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

            for (int i = 0; i < 2; i++) {
                sEnemyShot* pShot = new sEnemyShot;
                // 画面下半分（砂が落ちたあたり）にランダム発生
                while (true) {
                    pShot->x = (double)GetRand(480);
                    pShot->y = 240.0 + (double)GetRand(240);
                    if (hypot(pShot->x - player.x, pShot->y - player.y) > 30) break;
                }
                pShot->muki = (double)GetRand(360) / 180.0 * DX_PI;
                pShot->speed = 0.3; // ゆっくり漂う

                // 白(6) の中楕円弾で、モヤッとした砂煙の表現
                pShot->kind = img_enemyShotMediumOval[6];

                pShot->prev = pSet->pEnemyShotHead->prev;
                pShot->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = pShot;
                pSet->pEnemyShotHead->prev = pShot;
            }

            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        if (phase_timer >= 150) {
            phase = 3;
            phase_timer = 0;
        }
    }
    // --------------------------------------------------------
    // Phase 3: 目掛けて投げつける「砂塊」（トドメの狙い撃ち）
    // --------------------------------------------------------
    else if (phase == 3) {
        if (phase_timer == 1) {
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_SunakakeBabaa;
            pSet->x = enemy.x;
            pSet->y = enemy.y + 10.0;
            pSet->kind = 2; // 2:砂塊

            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

            // 自機を狙う基準角度
            double base_muki = atan2(player.y - pSet->y, player.x - pSet->x);
            int num_ways = 5;

            for (int i = 0; i < num_ways; i++) {
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pSet->x;
                pShot->y = pSet->y;

                // 5way (-0.2, -0.1, 0, 0.1, 0.2 ラジアンのずれ)
                double offset = (i - 2) * 0.2/4;
                pShot->muki = base_muki + offset;
                pShot->speed = 6.5; // 砂粒より明らかに高速

                // 橙(8) の中玉で、危険な「砂塊」であることを視覚的に強調
                pShot->kind = img_enemyShotMediumBall[8];

                pShot->prev = pSet->pEnemyShotHead->prev;
                pShot->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = pShot;
                pSet->pEnemyShotHead->prev = pShot;
            }

            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        if (phase_timer >= 120) {
            // パターン終了、またはループ再開
            phase = 0;
            phase_timer = 0;
            enemy.y = 80.0; // 位置を初期状態に戻す
        }
    }
}