// enemyPat_polygraph.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  反応「妖怪ポリグラフ」
//  8本のレーザーを回転させ、レーザー線上に自機依存の弾を配置する。
//  自機の移動速度が速いほど弾の配置間隔が開く（避けやすくなる）。
// ============================================================

// レーザーの本数
#define POLYGRAPH_LASER_COUNT 8

// 弾幕パターン関数
static void ShotPolygraph(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 初回のみ：効果音とレーザー弾の生成
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);

        // 8本のレーザーを sEnemyShot として生成し、リストに追加する。
        // レーザーは speed = 0 でその場に留まり、muki を毎フレーム更新して回転させる。
        for (int i = 0; i < POLYGRAPH_LASER_COUNT; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = (2.0 * DX_PI / POLYGRAPH_LASER_COUNT) * i;
            pEnemyShot->speed = 0.0;

            // レーザー画像（短レーザー）。色は白（6）を使用。
            pEnemyShot->kind = img_enemyShotLaser[6];

            // レーザーは画面外に出ても消えないよう margin を大きくする
            pEnemyShot->margin = 10000.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 前フレームの自機位置を初期化
        pEnemyShotSet->param_d[0] = player.x;
        pEnemyShotSet->param_d[1] = player.y;
    }

    // --------------------------------------------------------
    //  レーザーの回転
    // --------------------------------------------------------
    // レーザー弾（speed == 0 かつ kind == img_enemyShotLaser[6]）の muki を更新する。
    // ここではレーザー弾を識別するために param_i[0] にフラグを立てておく方法もあるが、
    // 生成時にリストの先頭から POLYGRAPH_LASER_COUNT 個がレーザーであると決め打ちできる。
    // ただし、弾が追加されても先頭のレーザー群は変わらないため、
    // リストの先頭から順にレーザーとして扱う。
    {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        int laserIndex = 0;
        while (pShot != pEnemyShotSet->pEnemyShotHead && laserIndex < POLYGRAPH_LASER_COUNT) {
            // レーザーの回転速度（ラジアン/フレーム）
            pShot->muki += 0.02;
            // レーザーの中心は敵の位置に固定
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot = pShot->next;
            laserIndex++;
        }
    }

    // --------------------------------------------------------
    //  自機の移動速度を計算
    // --------------------------------------------------------
    double prevPlayerX = pEnemyShotSet->param_d[0];
    double prevPlayerY = pEnemyShotSet->param_d[1];
    double dx = player.x - prevPlayerX;
    double dy = player.y - prevPlayerY;
    double playerSpeed = sqrt(dx * dx + dy * dy);

    // 前フレームの自機位置を更新
    pEnemyShotSet->param_d[0] = player.x;
    pEnemyShotSet->param_d[1] = player.y;

    // --------------------------------------------------------
    //  自機依存の弾配置
    // --------------------------------------------------------
    // 移動速度が速いほど弾の生成頻度を下げる（間隔を開ける）。
    // ここでは「生成をスキップする確率」で調整する。
    // playerSpeed が大きいほど skipProbability が高くなる。
    double skipProbability = 0.0;
    if (playerSpeed > 0.0) {
        // 例：速度 5.0 で約 50% スキップ、速度 10.0 で約 75% スキップ
        skipProbability = playerSpeed / (playerSpeed + 5.0);
    }

    // 毎フレーム弾を生成するのではなく、数フレームおきに生成する。
    // さらに skipProbability に応じて生成をスキップする。
    if (pEnemyShotSet->count % 3 == 0) {
        // GetRand(100) は 0〜100 の 101 種類の整数を返す。
        // skipProbability * 100 と比較してスキップする。
        if (GetRand(100) > (int)(skipProbability * 100.0)) {
            // レーザーリストの先頭から POLYGRAPH_LASER_COUNT 本について、
            // 自機の位置をレーザー方向に射影した距離に弾を配置する。
            sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
            int laserIndex = 0;
            while (pShot != pEnemyShotSet->pEnemyShotHead && laserIndex < POLYGRAPH_LASER_COUNT) {
                double laserAngle = pShot->muki;

                // 自機の相対座標をレーザー方向に射影
                double rx = player.x - pEnemyShotSet->x;
                double ry = player.y - pEnemyShotSet->y;
                double projectedDist = rx * cos(laserAngle) + ry * sin(laserAngle);

                // 射影距離が正（レーザーの前方）の場合のみ弾を配置
                if (projectedDist > 0.0) {
                    pEnemyShot = new sEnemyShot;

                    // レーザー線上の射影位置に弾を置く
                    pEnemyShot->x = pEnemyShotSet->x + projectedDist * cos(laserAngle);
                    pEnemyShot->y = pEnemyShotSet->y + projectedDist * sin(laserAngle);

                    // 弾はその場に留まる（米粒弾）
                    pEnemyShot->muki = laserAngle;
                    pEnemyShot->speed = 0.0;

                    // 弾の種類：鱗弾（米粒に近い形）。色は白（6）。
                    pEnemyShot->kind = img_enemyShotScale[6];

                    // 弾の寿命を長めに設定（画面外消去はメインルーチンが行う）
                    pEnemyShot->margin = 100.0;

                    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
                }

                pShot = pShot->next;
                laserIndex++;
            }
        }
    }

    // --------------------------------------------------------
    //  レーザーの当たり判定（オプション）
    // --------------------------------------------------------
    // レーザー本体にも当たり判定を持たせたい場合は、ここで自機と各レーザー線分との
    // 距離を計算し、一定以下なら被弾処理を行う。
    // ただし、このサンプルの枠組みでは被弾処理のインターフェースが不明なため、
    // 必要に応じてメインルーチン側で実装すること。
    //
    // 例：
    // sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    // int laserIndex = 0;
    // while (pShot != pEnemyShotSet->pEnemyShotHead && laserIndex < POLYGRAPH_LASER_COUNT) {
    //     double dist = DistancePointToLine(player.x, player.y,
    //                                       pEnemyShotSet->x, pEnemyShotSet->y,
    //                                       pShot->muki);
    //     if (dist < 10.0) {
    //         // 被弾処理
    //     }
    //     pShot = pShot->next;
    //     laserIndex++;
    // }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_YoukaiPolygraph_DeepSeek()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 120.0 - 30; // 画面上部中央付近
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    // スペルカード開始時（count == 1）に弾幕セットを生成
    if (count == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPolygraph;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;

        // スペルカードが続く限り存在させる（十分に大きな値）
        pEnemyShotSet->alive = 999999;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}