#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ブーメラン（往復の刃）
// 既存の中玉を横一列に並べ、前方へ投げた後に弧を描いてUターンして戻ってくる
static void ShotBoomerang(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // 投げ出し音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        const int num = 7;                  // 刃を構成する弾数
        const double spacing = 7.5;         // 弾同士の間隔
        const double base_muki = pEnemyShotSet->muki;
        const double perp = base_muki + DX_PI * 0.5;  // 進行方向に対して垂直

        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;

            // 進行方向に垂直な方向へオフセットして「刃」の形を作る
            double offset = (i - (num - 1) * 0.5) * spacing;
            pEnemyShot->x = pEnemyShotSet->x + offset * cos(perp);
            pEnemyShot->y = pEnemyShotSet->y + offset * sin(perp);

            pEnemyShot->muki = base_muki;
            pEnemyShot->speed = 3.8+3;        // 初速

            // 中玉を使用（視認性が高く、刃としてまとまりやすい）
            // 色: 3=シアン（クールなブーメラン感）
            pEnemyShot->kind = img_enemyShotMediumBall[3];
            pEnemyShot->margin = 240;

            // パラメータ
            // param_i[0] : 折り返し開始フレーム
            // param_d[0] : 発射時の向き（戻り目標の基準）
            // param_d[1] : 旋回速度（rad/frame）
            // param_d[2] : 現在の目標向きとの差分管理用（初期0）
            pEnemyShot->param_i[0] = 38;    // 約145px進んだあたりで旋回開始
            pEnemyShot->param_d[0] = base_muki;
            pEnemyShot->param_d[1] = 0.065; // 旋回の速さ（180度を約48フレームで回る）
            pEnemyShot->param_d[2] = 0.0;

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 全弾の更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // 折り返し処理
        if (pShot->count >= pShot->param_i[0]) {
            // 目標向き = 発射向きの真逆
            double target = pShot->param_d[0] + DX_PI;

            // 角度差を -π ～ +π に正規化
            double diff = target - pShot->muki;
            while (diff > DX_PI) diff -= DX_PI * 2.0;
            while (diff < -DX_PI) diff += DX_PI * 2.0;

            // 目標に向かって徐々に旋回（ブーメランらしい弧を描く）
            if (fabs(diff) > 0.02) {
                double turn = pShot->param_d[1];
                if (diff < 0.0) turn = -turn;
                pShot->muki += turn;

                // 旋回中は少し減速して「向きを変える瞬間」を強調
                if (pShot->speed > 2.4) {
                    pShot->speed -= 0.035;
                }
            }
            else {
                // ほぼ逆向きになったら固定し、戻り速度を上げる
                pShot->muki = target;
                if (pShot->speed < 4.5) {
                    pShot->speed += 0.06;
                }
            }
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Boomerang_Grok()
{
    static int move_dir = 1;
    static int shot_count = 0;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0+50;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        move_dir = 1;
        shot_count = 0;
    }
    else {
        // 緩やかな左右移動
        enemy.x += 0.75 * (double)move_dir;
        if (enemy.x > 360.0) {
            enemy.x = 360.0;
            move_dir = -1;
        }
        else if (enemy.x < 120.0) {
            enemy.x = 120.0;
            move_dir = 1;
        }
    }

    // 一定間隔でブーメランを投げる
    if (count % 50 == 1) for(int i=-1;i<=1;i++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBoomerang;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;

        // プレイヤー方向へ投げる（戻り軌道もプレイヤーを意識したものになる）
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->x = enemy.x + 100 * i;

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
