#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕：スティックマン・ランニング・ラッシュ
// ============================================================
static void ShotStickman(sEnemyShotSet* pSet)
{
    // --- 初期化フェーズ (count == 0) ---
    if (pSet->count == 0) {
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 頭 (param_i[0] = 1)
        sEnemyShot* shot = new sEnemyShot;
        shot->kind = img_enemyShotLargeBall[0]; // 赤
        shot->param_i[0] = 1;
        shot->speed = 0.0;
        shot->prev = pSet->pEnemyShotHead->prev;
        shot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = shot;
        pSet->pEnemyShotHead->prev = shot;

        // 体 (param_i[0] = 2) - 2セグメントで表現
        for (int i = 0; i < 2; ++i) {
            shot = new sEnemyShot;
            shot->kind = img_enemyShotLaser[6]; // 白
            shot->param_i[0] = 2;
            shot->param_d[0] = i * 32.0; // 縦方向のオフセット
            shot->speed = 0.0;
            shot->prev = pSet->pEnemyShotHead->prev;
            shot->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = shot;
            pSet->pEnemyShotHead->prev = shot;
        }

        // 腕 (3:左腕, 4:右腕)
        for (int i = 3; i <= 4; ++i) {
            shot = new sEnemyShot;
            shot->kind = img_enemyShotLaser[6]; // 白
            shot->param_i[0] = i;
            shot->speed = 0.0;
            shot->prev = pSet->pEnemyShotHead->prev;
            shot->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = shot;
            pSet->pEnemyShotHead->prev = shot;
        }

        // 脚 (5:左脚, 6:右脚)
        for (int i = 5; i <= 6; ++i) {
            shot = new sEnemyShot;
            shot->kind = img_enemyShotLaser[6]; // 白
            shot->param_i[0] = i;
            shot->speed = 0.0;
            shot->prev = pSet->pEnemyShotHead->prev;
            shot->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = shot;
            pSet->pEnemyShotHead->prev = shot;
        }
    }

    // ベースとなる位置（敵本体から少し下に降りてくる動き）
    double baseX = enemy.x;
    double baseY = enemy.y + (pSet->count * 1.2);
    double bounce = sin(pSet->count * 0.3) * 8.0; // 走っている時の上下バウンド

    // --- 毎フレームの更新処理 ---
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        int part = pShot->param_i[0];

        // すでに発射済み（速度がある）の弾は通常の移動処理
        if (pShot->speed > 0.1) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
            continue;
        }

        // 構形成分（速度0）の位置と向きを更新
        if (part == 1) { // 頭
            pShot->x = baseX;
            pShot->y = baseY - 40.0 + bounce;
            pShot->muki = DX_PI / 2.0;
        }
        else if (part == 2) { // 体
            pShot->x = baseX;
            pShot->y = baseY - 20.0 + pShot->param_d[0] + bounce;
            pShot->muki = DX_PI / 2.0;
        }
        else if (part == 3) { // 左腕
            double angle = (pSet->count / 10 % 2 == 0) ? DX_PI * 0.75 : DX_PI * 0.25;
            pShot->x = baseX - cos(angle) * 20.0;
            pShot->y = baseY - 10.0 + sin(angle) * 20.0 + bounce;
            pShot->muki = angle;
        }
        else if (part == 4) { // 右腕
            double angle = (pSet->count / 10 % 2 == 0) ? DX_PI * 0.25 : DX_PI * 0.75;
            pShot->x = baseX + cos(angle) * 20.0;
            pShot->y = baseY - 10.0 + sin(angle) * 20.0 + bounce;
            pShot->muki = angle;
        }
        else if (part == 5) { // 左脚
            double angle = (pSet->count / 10 % 2 == 0) ? DX_PI * 0.75 : DX_PI * 1.25;
            pShot->x = baseX - cos(angle) * 20.0;
            pShot->y = baseY + 20.0 + sin(angle) * 20.0 + bounce;
            pShot->muki = angle;
        }
        else if (part == 6) { // 右脚
            double angle = (pSet->count / 10 % 2 == 0) ? DX_PI * 1.25 : DX_PI * 0.75;
            pShot->x = baseX + cos(angle) * 20.0;
            pShot->y = baseY + 20.0 + sin(angle) * 20.0 + bounce;
            pShot->muki = angle;
        }
        else if (part == 7) { // 土煙・残像
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot->speed *= 0.90; // 減速してフェードアウト的な挙動に
        }

        pShot = pShot->next;
    }

    // --- イベントトリガー ---

    // 1. 走行時の土煙発生 (count < 120)
    if (pSet->count < 120 && pSet->count % 4 == 0) {
        sEnemyShot* dust = new sEnemyShot;
        dust->kind = img_enemyShotSmallBall[4]; // 青
        dust->param_i[0] = 7;
        dust->x = baseX + GetRand(20) - 10;
        dust->y = baseY + 30.0 + bounce;
        dust->muki = DX_PI + (GetRand(60) - 30) / 180.0 * DX_PI; // 後方へ広がる
        dust->speed = 1.5 + GetRand(100) / 100.0;
        dust->prev = pSet->pEnemyShotHead->prev;
        dust->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = dust;
        pSet->pEnemyShotHead->prev = dust;
    }

    // 2. ストレートパンチ攻撃 (count == 120)
    if (pSet->count == 120) {
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
        pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 4) { // 右腕
                pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                pShot->speed = 10.0; // 前方へ発射

                // 腕の先端に判定の大きい拳（中玉）を添える
                sEnemyShot* fist = new sEnemyShot;
                fist->kind = img_enemyShotMediumBall[0]; // 赤
                fist->x = pShot->x;
                fist->y = pShot->y;
                fist->muki = pShot->muki;
                fist->speed = 10.0;
                fist->prev = pSet->pEnemyShotHead->prev;
                fist->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = fist;
                pSet->pEnemyShotHead->prev = fist;
            }
            pShot = pShot->next;
        }
    }

    // 3. 回転キック (count == 180)
    if (pSet->count == 180) {
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] >= 3 && pShot->param_i[0] <= 6) {
                pShot->speed = 0.0; // 一旦停止
                // 回転開始用の初期角度をランダムに付与
                pShot->param_d[1] = GetRand(360) / 180.0 * DX_PI;
            }
            pShot = pShot->next;
        }
    }

    // 回転キックの継続とばら撒き (180 < count < 240)
    if (pSet->count > 180 && pSet->count < 240) {
        int spinFrame = pSet->count - 180;
        pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] >= 3 && pShot->param_i[0] <= 6) {
                double angle = pShot->param_d[1] + spinFrame * 0.3;
                pShot->x = baseX + cos(angle) * 40.0;
                pShot->y = baseY + sin(angle) * 40.0;
                pShot->muki = angle + DX_PI / 2.0; // 接線方向

                // 回転に合わせて黄弾をばら撒く
                if (spinFrame % 3 == 0) {
                    sEnemyShot* spray = new sEnemyShot;
                    spray->kind = img_enemyShotMediumBall[1]; // 黄
                    spray->x = pShot->x;
                    spray->y = pShot->y;
                    spray->muki = angle + (GetRand(40) - 20) / 180.0 * DX_PI;
                    spray->speed = 3.0 + GetRand(100) / 100.0;
                    spray->prev = pSet->pEnemyShotHead->prev;
                    spray->next = pSet->pEnemyShotHead;
                    pSet->pEnemyShotHead->prev->next = spray;
                    pSet->pEnemyShotHead->prev = spray;
                }
            }
            pShot = pShot->next;
        }
    }

    // 4. 崩壊・散り散りになる (count == 260)
    if (pSet->count == 260) {
        pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] >= 1 && pShot->param_i[0] <= 6) {
                pShot->muki = GetRand(360) / 180.0 * DX_PI;
                pShot->speed = 4.0 + GetRand(300) / 100.0;
            }
            pShot = pShot->next;
        }
    }
}

// ============================================================
// 敵本体のパターン：Tmp
// ============================================================
void EnemyPat_Stickman_Qwen()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        // 敵本体の簡単な左右移動（棒人間が画面内を走り回る演出）
        enemy.x += 0.8 * (double)muki;
        if (count % 150 == 75) muki *= -1;
    }

    if (count % 200 == 1) {
        // 棒人間弾幕セットの生成
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotStickman;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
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
}