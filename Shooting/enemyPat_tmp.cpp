// enemyPat_ScarletNightmare.cpp
// 夢符「緋色の圧迫悪夢」の実装

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：夢符「緋色の圧迫悪夢」
static void ShotScarletNightmare(sEnemyShotSet* pEnemyShotSet)
{
    // 【初期化】円環状に弾を配置する
    if (pEnemyShotSet->count == 0) {
        // 重い圧迫感のある発射音を使用
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        int bulletCount = 36; // 36方向の円環

        for (int i = 0; i < bulletCount; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // 基本角度と初期半径(200)を設定
            double angle = (360.0 / bulletCount) * i * DX_PI / 180.0;
            double radius = 200.0*1.5;

            pEnemyShot->x = pEnemyShotSet->x + cos(angle) * radius;
            pEnemyShot->y = pEnemyShotSet->y + sin(angle) * radius;

            // 弾の挙動制御用パラメータを初期化
            pEnemyShot->param_d[0] = angle;       // 基本角度
            pEnemyShot->param_d[1] = radius;      // 現在の半径
            pEnemyShot->param_d[2] = 0.0;         // 経過フレーム数

            // 緋色の演出：赤(0)と橙(8)の中楕円弾を交互に配置
            // 中楕円弾は縦長のため、円環にした際の視認性と「壁」のような圧迫感が高い
            int color = (i % 2 == 0) ? 0 : 8;
            pEnemyShot->kind = img_enemyShotMediumOval[color];
            pEnemyShot->margin = 240;

            // 双方向リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 【更新処理】
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->param_d[2] += 1.0; // 経過フレーム数を加算

        double angle = pShot->param_d[0];
        double radius = pShot->param_d[1];

        if (pEnemyShotSet->count < 120) {
            // --- フェーズ1：【圧迫】 ---
            // 半径を毎フレーム 1.5 ずつ縮める
            radius -= 1.5;
            if (radius < 40.0) radius = 40.0; // 最小半径で制限

            // 【悪夢】の予兆：サイン波による不気味な揺らぎを加える
            double wave = sin(pShot->param_d[2] * 0.2) * 15.0;

            pShot->x = pEnemyShotSet->x + cos(angle + wave * DX_PI / 180.0) * radius;
            pShot->y = pEnemyShotSet->y + sin(angle + wave * DX_PI / 180.0) * radius;

            pShot->param_d[1] = radius; // 半径を更新して保持
        }
        else {
            // --- フェーズ2：【悪夢】 ---
            // 一定半径まで縮まった瞬間、プレイヤーに向かって急加速する
            // 方向確定は 120 フレーム経過した直後の 1 回だけ行う
            if (pShot->param_d[2] == 121.0) {
                pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x) + (GetRand(100) - 50) / 500.0;

                // 4.0 〜 6.0 の範囲でランダムな速度を持たせ、回避を難しくする
                // GetRand(20) は 0〜20 を返すため、/10.0 で 0.0〜2.0 になる
                pShot->speed = 4.0 + GetRand(20) / 10.0;

                // 悪夢の演出：中楕円弾から「赤い銃弾」に変化させ、殺意と速度感を視覚的に強調
                pShot->kind = img_enemyShotBullet[0];
            }

            // 確定した向きと速度で直進
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Tmp()
{
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0; // 画面中央上部に配置
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        shot_count = 0;

        // スペルカード発動予告音
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else {
        // 敵の移動：左右にゆっくりとサイン波で揺れ動きながら、悪夢のような不規則さを演出
        enemy.x = 240.0 + sin(count * 0.02) * 120.0;
        enemy.y = 80.0 + sin(count * 0.03) * 30.0;
    }

    // 60フレーム(約1秒)ごとに新たな「圧迫悪夢」の円環を生成し、連続して圧力をかける
    if (count % 60 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotScarletNightmare;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0; // 円環のため向きは不使用だが初期化
        pEnemyShotSet->kind = shot_count++;

        // 弾リストのヘッダ初期化
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // セットリストに追加
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}