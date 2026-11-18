#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 観覧車弾幕パターン
// 画面中央を軸に巨大な観覧車を敵弾で構成し、ゆっくり回転させながらゴンドラから弾を発射する
static void ShotFerrisWheel(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 初回のみ構造体を生成
    if (pEnemyShotSet->count == 0) {
        // 予告音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // 中心座標をセット
        pEnemyShotSet->x = 240.0;
        pEnemyShotSet->y = 240.0;
        pEnemyShotSet->param_d[0] = 0.0;   // 現在の回転角度
        pEnemyShotSet->param_i[0] = 0;     // 予備

        const int   NUM_SPOKES = 10;     // スポーク本数
        const double RADIUS = 210.0;  // リム半径（画面ほぼいっぱい）
        const int   BULLETS_PER_SPOKE = 11;    // 1スポークあたりの弾数
        const int   RIM_BULLETS = 40;     // 外周の弾数
        const int   GONDOLA_BULLETS = 4;      // 1ゴンドラの弾数（密集で表現）

        // ----- スポーク生成 -----
        for (int s = 0; s < NUM_SPOKES; s++) {
            double baseAng = s * (2.0 * DX_PI / NUM_SPOKES);

            for (int i = 1; i <= BULLETS_PER_SPOKE; i++) {
                double r = (RADIUS / BULLETS_PER_SPOKE) * i;

                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + r * cos(baseAng);
                pEnemyShot->y = pEnemyShotSet->y + r * sin(baseAng);
                pEnemyShot->muki = 0.0;
                pEnemyShot->speed = 0.0;                    // 構造弾は速度0（位置を毎フレーム更新）
                pEnemyShot->kind = img_enemyShotMediumBall[3]; // シアン中玉
                pEnemyShot->param_d[0] = baseAng;           // 基準角度
                pEnemyShot->param_d[1] = r;                 // 半径
                pEnemyShot->param_i[0] = 0;                 // 種類: 0=スポーク

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }

            // ----- ゴンドラ（先端に密集弾） -----
            for (int g = 0; g < GONDOLA_BULLETS; g++) {
                // 少し位置をずらして塊に見せる
                double gr = RADIUS + (GetRand(8) - 4);
                double ga = baseAng + (GetRand(10) - 5) * 0.008;

                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + gr * cos(ga);
                pEnemyShot->y = pEnemyShotSet->y + gr * sin(ga);
                pEnemyShot->muki = DX_PI/2;
                pEnemyShot->speed = 0.0;
                // ゴンドラは中楕円弾（マゼンタ）で存在感を出す
                pEnemyShot->kind = img_enemyShotMediumOval[5];
                pEnemyShot->param_d[0] = ga;
                pEnemyShot->param_d[1] = gr;
                pEnemyShot->param_i[0] = 2;                 // 種類: 2=ゴンドラ

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        // ----- リム（外周）生成 -----
        for (int i = 0; i < RIM_BULLETS; i++) {
            double ang = i * (2.0 * DX_PI / RIM_BULLETS);

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + RADIUS * cos(ang);
            pEnemyShot->y = pEnemyShotSet->y + RADIUS * sin(ang);
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[4];   // 青小玉
            pEnemyShot->param_d[0] = ang;
            pEnemyShot->param_d[1] = RADIUS;
            pEnemyShot->param_i[0] = 1;                     // 種類: 1=リム

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 中心ハブ
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotLargeBall[6];       // 白大玉
        pEnemyShot->param_d[0] = 0.0;
        pEnemyShot->param_d[1] = 0.0;
        pEnemyShot->param_i[0] = 3;                         // 種類: 3=ハブ

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    // ===== 毎フレーム処理 =====

    // 回転角度を更新（約13秒で1周程度のゆっくりした速度）
    pEnemyShotSet->param_d[0] += 0.008;
    double rot = pEnemyShotSet->param_d[0];

    // 全弾の位置更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->speed == 0.0) {
            // 構造弾：回転位置を再計算
            double ang = pShot->param_d[0] + rot;
            double r = pShot->param_d[1];
            pShot->x = pEnemyShotSet->x + r * cos(ang);
            pShot->y = pEnemyShotSet->y + r * sin(ang);
        }
        else {
            // 発射済み弾：通常移動
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }

    // ゴンドラからの弾発射（一定間隔）
    if (pEnemyShotSet->count > 30 && pEnemyShotSet->count % 48 == 0) {
        // 発射音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            // ゴンドラ弾だけを発射源にする（同じゴンドラの複数弾から重複発射しないよう、簡易的に1つだけ使う）
            if (pShot->param_i[0] == 2 && pShot->param_i[1] == 0) {
                // このゴンドラグループで発射済みフラグを立てる（簡易）
                // 実際には同じ角度付近をまとめて扱うため、角度で間引く
                double gondolaAng = pShot->param_d[0] + rot;

                // 同じゴンドラとみなす弾にフラグを付ける
                sEnemyShot* pCheck = pEnemyShotSet->pEnemyShotHead->next;
                while (pCheck != pEnemyShotSet->pEnemyShotHead) {
                    if (pCheck->param_i[0] == 2) {
                        double diff = fabs(pCheck->param_d[0] - pShot->param_d[0]);
                        if (diff < 0.05 || diff >(2.0 * DX_PI - 0.05)) {
                            pCheck->param_i[1] = 1; // 発射済み
                        }
                    }
                    pCheck = pCheck->next;
                }

                // 外側へ扇状に弾を出す
                for (int k = -2; k <= 2; k++) {
                    sEnemyShot* pNew = new sEnemyShot;
                    pNew->x = pShot->x;
                    pNew->y = pShot->y;
                    // 放射方向 + 広がり
                    pNew->muki = gondolaAng + k * 0.18;
                    pNew->speed = 2.2 + GetRand(80) / 100.0;
                    // 鱗弾（黄）で飛ばす
                    pNew->kind = img_enemyShotScale[1];
                    pNew->param_i[0] = 4; // 種類: 4=発射弾（区別用）

                    pNew->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pNew->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pNew;
                    pEnemyShotSet->pEnemyShotHead->prev = pNew;
                }
            }
            pShot = pShot->next;
        }

        // 次の発射に備えてフラグをリセット
        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 2) {
                pShot->param_i[1] = 0;
            }
            pShot = pShot->next;
        }
    }
}

// 敵本体パターン
void EnemyPat_FerrisWheel_Grok()
{
    if (count == 1) {
        // ゲーム画面は 480x480。観覧車を画面いっぱいにするため中央配置
        enemy.x = 240.0;
        enemy.y = 240.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと

        // 観覧車用の弾幕セットを1つだけ生成（長寿命）
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotFerrisWheel;
        pEnemyShotSet->x = 240.0;
        pEnemyShotSet->y = 240.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 99999;   // 十分長く存在させる
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    // 敵本体は中央で静止（観覧車の軸として機能）
}