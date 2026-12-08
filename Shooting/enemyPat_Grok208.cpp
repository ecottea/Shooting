// enemyPat_YoukaiPolygraph.cpp
// 反応「妖怪ポリグラフ」 (Response "Youkai Polygraph") 実装
// 東方地霊殿 Extra こいしの耐久スペルを、与えられた弾幕フレームワークで再現したもの。
//
// 使える素材（imgSoundLoad.h 想定）:
// 弾種類: img_enemyShotSmallBall[9], MediumBall, LargeBall, Bullet, Scale, Diamond, MediumOval, Laser, Card
// 色index: 0赤 1黄 2緑 3シアン 4青 5マゼンタ 6白 7黒 8橙
// 効果音: sound_enemyShot_light/medium/heavy/extreme, sound_enemyCharge
//
// 選択した素材:
// - 回転レーザー : img_enemyShotLaser (赤・ピンク系をイメージして 0 と 5 を使用)
// - ポリグラフ弾（米粒弾相当）: img_enemyShotScale および img_enemyShotSmallBall を赤(0)/青(4)で使用
// - 予告・発射音 : sound_enemyCharge / sound_enemyShot_light
//
// 仕様メモ:
// - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと画面外消去はメイン側。
// - GetRand(x) は 0〜x の整数を返す（x+1通り）。
// - 敵本体関数名は void EnemyPat_YoukaiPolygraph_Grok() とする。
//
// 修正点:
// - 自機に直接重なる弾生成を廃止。過去位置を遅延サンプリングして配置し、回避可能にした。
// - 弾の向き(muki)をレーザーは回転角、静止弾は水平（グラフの線方向）に設定。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ポリグラフ用ショットセットのパターン関数
static void ShotYoukaiPolygraph(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 初期化（最初の1フレーム）
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);

        // 回転レーザーを 8 本生成
        const int LASER_NUM = 8;
        for (int i = 0; i < LASER_NUM; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->kind = (i % 2 == 0) ? img_enemyShotLaser[0] : img_enemyShotLaser[5];
            pEnemyShot->x = enemy.x;
            pEnemyShot->y = enemy.y;
            pEnemyShot->muki = (DX_PI * 2.0 * i) / LASER_NUM;  // 向き = 回転角
            pEnemyShot->speed = 0.0;
            pEnemyShot->param_i[0] = 0;                 // 0 = レーザー
            pEnemyShot->param_i[1] = i;
            pEnemyShot->param_d[0] = pEnemyShot->muki;  // 現在角度
            pEnemyShot->margin = 40.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // パラメータ
        pEnemyShotSet->param_d[0] = 0.016;          // 基本角速度
        pEnemyShotSet->param_d[1] = player.x;       // 前回サンプリング時の自機X
        pEnemyShotSet->param_d[2] = player.y;       // 前回サンプリング時の自機Y
        pEnemyShotSet->param_i[0] = 0;
        pEnemyShotSet->alive = 99999;
    }

    // 角速度の加速
    double angSpeed = 0.016;
    if (pEnemyShotSet->count > 200) {
        angSpeed = 0.016 + (pEnemyShotSet->count - 200) * 0.00004;
        if (angSpeed > 0.055) angSpeed = 0.055;
    }
    pEnemyShotSet->param_d[0] = angSpeed;

    // 全弾更新
    pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pEnemyShot->next;

        if (pEnemyShot->param_i[0] == 0) {
            // 回転レーザー
            pEnemyShot->param_d[0] += angSpeed;
            if (pEnemyShot->param_d[0] > DX_PI * 2.0) pEnemyShot->param_d[0] -= DX_PI * 2.0;
            if (pEnemyShot->param_d[0] < 0.0)          pEnemyShot->param_d[0] += DX_PI * 2.0;

            pEnemyShot->muki = pEnemyShot->param_d[0];  // 向きを角度に合わせる

            const double halfLen = 36.0;
            pEnemyShot->x = enemy.x + halfLen * cos(pEnemyShot->muki);
            pEnemyShot->y = enemy.y + halfLen * sin(pEnemyShot->muki);
            pEnemyShot->speed = 0.0;
        }
        else if (pEnemyShot->param_i[0] == 1) {
            // 静止ポリグラフ弾の寿命管理
            if (pEnemyShot->count > pEnemyShot->param_i[2]) {
                pEnemyShot->prev->next = pEnemyShot->next;
                pEnemyShot->next->prev = pEnemyShot->prev;
                delete pEnemyShot;
                pEnemyShot = pNext;
                continue;
            }
            pEnemyShot->speed = 0.0;
        }

        pEnemyShot = pNext;
    }

    // ===== ポリグラフ弾の生成（遅延サンプリング方式） =====
    // 自機の「少し前の位置」に静止弾を置く。
    // これにより現在位置には弾が無く、動いた分だけ隙間が生まれ回避可能になる。
    // 移動量が大きいほどサンプリング点の間隔が実質的に広がり、隙間が増える。
    if (pEnemyShotSet->count % 4 == 0 && pEnemyShotSet->count > 10) {
        if (pEnemyShotSet->count % 12 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);
        }

        // 遅延位置（前回記録した位置）を使う
        double baseX = pEnemyShotSet->param_d[1];
        double baseY = pEnemyShotSet->param_d[2];

        // 現在位置との差を見て、大きく動いていれば散らしを増やす
        double dx = player.x - baseX;
        double dy = player.y - baseY;
        double moveDist = sqrt(dx * dx + dy * dy);

        // 弾数は少なめに抑え、移動が大きいほどやや減らす（隙間を作る）
        int num = 2;
        if (moveDist > 12.0) num = 1;
        if (moveDist > 25.0) num = 1;

        for (int k = 0; k < num; k++) {
            pEnemyShot = new sEnemyShot;

            int col = (GetRand(1) == 0) ? 0 : 4;  // 赤 or 青

            // 米粒弾らしい素材
            if (GetRand(1) == 0) {
                pEnemyShot->kind = img_enemyShotScale[col];
            }
            else {
                pEnemyShot->kind = img_enemyShotSmallBall[col];
            }

            // 遅延位置を中心に、グラフの線として横方向に少し伸ばす
            // 自機から十分離れた位置になるようオフセットを持たせる
            double offsetX = (GetRand(30) - 15);
            double offsetY = (GetRand(20) - 10);

            // さらに現在の自機から最低距離を確保（重なり防止）
            pEnemyShot->x = baseX + offsetX;
            pEnemyShot->y = baseY + offsetY;

            // もし生成位置が自機に近すぎる場合は外側へ押し出す
            double distToPlayer = sqrt((pEnemyShot->x - player.x) * (pEnemyShot->x - player.x) +
                (pEnemyShot->y - player.y) * (pEnemyShot->y - player.y));
            if (distToPlayer < 28.0-99999) {
                double pushAng = atan2(pEnemyShot->y - player.y, pEnemyShot->x - player.x);
                if (distToPlayer < 1.0) pushAng = GetRand(360) / 180.0 * DX_PI; // ほぼ重なった場合の保険
                pEnemyShot->x = player.x + 32.0 * cos(pushAng);
                pEnemyShot->y = player.y + 32.0 * sin(pushAng);
            }

            // 向き：グラフの線を意識してほぼ水平（右向き）に設定。
            // Scale などの指向性弾が自然に見えるようにする。
            pEnemyShot->muki = 0.0;  // 水平右向き
            // わずかに上下に振る場合
            if (GetRand(3) == 0) {
                pEnemyShot->muki = (GetRand(20) - 10) / 180.0 * DX_PI;
            }

            pEnemyShot->speed = 0.0;
            pEnemyShot->param_i[0] = 1;                      // 静止弾
            pEnemyShot->param_i[2] = 80 + GetRand(50);       // 寿命
            pEnemyShot->margin = 30.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // サンプリング位置を現在の自機位置で更新（次の遅延用）
        pEnemyShotSet->param_d[1] = player.x;
        pEnemyShotSet->param_d[2] = player.y;
    }

    // レーザーが通過した軌跡にも薄く弾を残す（自機から離れた位置のみ）
    if (pEnemyShotSet->count > 120 && pEnemyShotSet->count % 6 == 0) {
        pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
            if (pEnemyShot->param_i[0] == 0) {
                double tipX = enemy.x + 100.0 * cos(pEnemyShot->muki);
                double tipY = enemy.y + 100.0 * sin(pEnemyShot->muki);

                // 自機から十分離れている場合のみ生成
                double dist = sqrt((tipX - player.x) * (tipX - player.x) +
                    (tipY - player.y) * (tipY - player.y));
                if (dist > 40.0 && fabs(tipY - player.y) < 100.0) {
                    sEnemyShot* pNew = new sEnemyShot;
                    int col = (pEnemyShot->kind == img_enemyShotLaser[0]) ? 0 : 4;
                    pNew->kind = img_enemyShotSmallBall[col];
                    pNew->x = tipX;
                    pNew->y = tipY;
                    pNew->muki = pEnemyShot->muki;  // レーザーと同じ向き
                    pNew->speed = 0.0;
                    pNew->param_i[0] = 1;
                    pNew->param_i[2] = 55 + GetRand(35);
                    pNew->margin = 30.0;

                    pNew->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pNew->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pNew;
                    pEnemyShotSet->pEnemyShotHead->prev = pNew;
                }
            }
            pEnemyShot = pEnemyShot->next;
        }
    }
}

// 敵本体パターン
void EnemyPat_YoukaiPolygraph_Grok()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 140.0;
        enemy.maxHp = enemy.hp = 200; // 変更禁止

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotYoukaiPolygraph;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        // ほぼ固定、わずかな揺らぎ
        enemy.x = 240.0 + 2.5 * sin(count * 0.028);
        enemy.y = 140.0 + 1.8 * cos(count * 0.022);
    }
}