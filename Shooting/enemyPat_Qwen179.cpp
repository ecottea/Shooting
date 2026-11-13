#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 鵺符「鵺的スネークショー」 実装
// ============================================================

static void ShotSnake(sEnemyShotSet* pEnemyShotSet)
{
    // 初回のみ効果音を再生
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    // へにょりレーザーを再現するため、高い頻度で弾を生成して隙間なく並べる
    // 原作通り「そのまま向かってくる弾」と「一度引き返してから向かってくる弾」の2種類を扱う
    if (pEnemyShotSet->count % 2 == 0) {

        // ---------------------------------------------------------
        // 1. 直進型：そのままプレイヤーへ向かってくるへにょり弾
        // ---------------------------------------------------------
        sEnemyShot* pShotA = new sEnemyShot;
        pShotA->x = pEnemyShotSet->x;
        pShotA->y = pEnemyShotSet->y;

        // 基準角度は EnemyPat_NueSnakeShow_Qwen 側で毎フレームプレイヤー方向へ更新されているものを使用
        double base_angle_A = pEnemyShotSet->muki;

        // サイン波でうねり（時計回り・逆時計回りの振動）を生成
        // count * 0.15 で振動させ、25.0度の振幅でラジアンに変換して加算
        double wave_A = sin(pEnemyShotSet->count * 0.15) * 25.0 * (DX_PI / 180.0);
        pShotA->muki = base_angle_A + wave_A;

        pShotA->speed = 2.5;
        pShotA->kind = img_enemyShotScale[2]; // 緑色の鱗弾(4.0x3.0)
        pShotA->param_i[0] = 0; // 0: 直進型マーカー
        pShotA->margin = 240;

        pShotA->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShotA->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShotA;
        pEnemyShotSet->pEnemyShotHead->prev = pShotA;

        // ---------------------------------------------------------
        // 2. 引き返し型：一度反対方向へ発射され、後からプレイヤーへ向かってくるへにょり弾
        // ---------------------------------------------------------
        // 密度調整のため、直進型の半分くらいの頻度で発射する（毎フレーム両方出すと濃すぎるため）
        if (pEnemyShotSet->count % 2 == 0) {
            sEnemyShot* pShotB = new sEnemyShot;
            pShotB->x = pEnemyShotSet->x;
            pShotB->y = pEnemyShotSet->y;

            // 最初はプレイヤーの反対方向（+DX_PI）へ発射
            double base_angle_B = pEnemyShotSet->muki + DX_PI;
            // 位相をずらしてうねりを出す
            double wave_B = sin(pEnemyShotSet->count * 0.15 + 1.5) * 25.0 * (DX_PI / 180.0);
            pShotB->muki = base_angle_B + wave_B;

            pShotB->speed = 2.5;
            pShotB->kind = img_enemyShotScale[2]; // 緑色の鱗弾(4.0x3.0)
            pShotB->param_i[0] = 1; // 1: 引き返し型マーカー
            pShotB->margin = 240;

            pShotB->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShotB->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShotB;
            pEnemyShotSet->pEnemyShotHead->prev = pShotB;
        }
    }

    // ---------------------------------------------------------
    // 既存の弾の移動処理
    // (countのインクリメントや画面外判定はメインルーチンで行われる仕様)
    // ---------------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {

        // 【引き返し型の挙動変更】
        // 発射後一定フレーム(例: 45フレーム)経過したら、プレイヤー方向へ向きを反転させる
        if (pShot->param_i[0] == 1 && pShot->count > 45) {
            double target_angle = atan2(player.y - pShot->y, player.x - pShot->x);
            double turn_wave = sin(pShot->count * 0.15) * 25.0 * (DX_PI / 180.0);

            // 向きをプレイヤー方向＋うねりに補正
            pShot->muki = target_angle + turn_wave;
            pShot->param_i[0] = 2; // 2: 向き変更済みマーカー（再判定防止）
        }

        // 速度と向きに基づいて座標を更新
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン (AI作成用テンプレート名)
void EnemyPat_NueSnakeShow_Qwen()
{
    static sEnemyShotSet* pSnakeSet = nullptr;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 90.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        pSnakeSet = nullptr;
    }
    else {
        // 敵の移動：鵺らしく、ゆっくりと左右に動きつつ、少し上下も不規則に揺らす
        enemy.x = 240.0 + sin(count * 0.025) * 160.0;
        enemy.y = 90.0 + cos(count * 0.04) * 30.0;

        // スネークショーの開始 (count 60 から)
        if (count == 60) {
            pSnakeSet = new sEnemyShotSet;
            pSnakeSet->count = 0;
            pSnakeSet->patternFunc = ShotSnake;
            pSnakeSet->x = enemy.x;
            pSnakeSet->y = enemy.y + 10.0;
            // 初期の基準角度を設定
            pSnakeSet->muki = atan2(player.y - pSnakeSet->y, player.x - pSnakeSet->x);
            pSnakeSet->kind = 0;
            pSnakeSet->alive = 1000; // 長時間生かして蛇の列を維持する

            pSnakeSet->pEnemyShotHead = new sEnemyShot;
            pSnakeSet->pEnemyShotHead->prev = pSnakeSet->pEnemyShotHead;
            pSnakeSet->pEnemyShotHead->next = pSnakeSet->pEnemyShotHead;

            pSnakeSet->prev = enemyShotSetHead.prev;
            pSnakeSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSnakeSet;
            enemyShotSetHead.prev = pSnakeSet;

            // スペルカード予告音
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }

        // 蛇の根元の位置と向きを毎フレーム更新し、プレイヤーを追いかけるようにする
        if (pSnakeSet != nullptr && count >= 60) {
            pSnakeSet->x = enemy.x;
            pSnakeSet->y = enemy.y + 10.0;
            // 基準角度を毎フレームプレイヤー方向に更新することで、
            // 新しく生成される弾の基準角度が変わり、蛇が「ぐにゃり」とカーブして追尾する
            pSnakeSet->muki = atan2(player.y - pSnakeSet->y, player.x - pSnakeSet->x);
        }
    }
}