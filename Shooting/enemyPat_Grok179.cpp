#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 鵺符「鵺的スネークショー」再現
// 通常弾を複数並べてへにょりレーザー（蛇状曲線）を表現

// へにょりスネークの1セットを生成・更新するパターン
static void ShotNueSnakeShow(sEnemyShotSet * pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 発射タイミング（count==0 で一斉生成）
    if (pEnemyShotSet->count == 0) {
        // 発射音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 方向数（多すぎるとプールと見た目が過密になるため調整）
        // 原作イメージの64Wayに近づけつつ、隙間を確保するため実質的に半分前後
        const int way = 36/4;
        const double baseAngle = pEnemyShotSet->muki; // ボス正面基準
        const double twoPi = DX_PI * 2.0;

        for (int i = 0; i < way; i++) {
            double ang = baseAngle + twoPi * i / way;

            // ---- 1波目：明るい系（素直に外へ進みつつ波打つ） ----
            // 複数セグメントを少しずらして並べ、連続した蛇に見せる
            for (int seg = 0; seg < 7; seg++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + cos(ang) * (seg * 6.0);
                pEnemyShot->y = pEnemyShotSet->y + sin(ang) * (seg * 6.0);
                pEnemyShot->muki = ang;
                pEnemyShot->speed = 1.65 + (seg % 3) * 0.05; // 低速移動相当
                pEnemyShot->kind = img_enemyShotLaser[2];     // 緑短レーザー
                pEnemyShot->margin = 80;

                // param_d でへにょり制御
                // [0] 基本角速度振幅
                // [1] 波の周波数
                // [2] 位相オフセット
                // [3] 戻り成分の強さ（1波目は弱め）
                pEnemyShot->param_d[0] = 0.018 + (i % 5) * 0.0015;
                pEnemyShot->param_d[1] = 0.075 + (seg % 4) * 0.008;
                pEnemyShot->param_d[2] = (double)i * 0.4 + seg * 0.35;
                pEnemyShot->param_d[3] = 0.35; // 戻り弱め

                // リストに挿入
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }

            // ---- 2波目：暗い系（一度外へ出てから戻り気味） ----
            // 1波目と位相・振幅をずらして「通った道を通らない」感じを出す
            for (int seg = 0; seg < 6; seg++) {
                pEnemyShot = new sEnemyShot;
                // 少し内側から開始して時間差を出す
                pEnemyShot->x = pEnemyShotSet->x + cos(ang) * (seg * 5.5 - 4.0);
                pEnemyShot->y = pEnemyShotSet->y + sin(ang) * (seg * 5.5 - 4.0);
                pEnemyShot->muki = ang + (i % 2 == 0 ? 0.08 : -0.08); // わずかにオフセット
                pEnemyShot->speed = 1.55 + (seg % 2) * 0.06;
                // 見た目を少し変えて「暗い蛇」に近づける（鱗弾緑）
                pEnemyShot->kind = img_enemyShotScale[2];

                pEnemyShot->param_d[0] = 0.022 + (i % 4) * 0.002;
                pEnemyShot->param_d[1] = 0.055 + (seg % 3) * 0.01;
                pEnemyShot->param_d[2] = (double)i * 0.55 + seg * 0.5 + 1.8; // 位相をずらす
                pEnemyShot->param_d[3] = 0.85; // 戻り強め

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 毎フレームの更新（へにょり軌道）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 時間経過で角速度を変化させてへにょりさせる
        double t = (double)pShot->count;
        double amp = pShot->param_d[0];
        double freq = pShot->param_d[1];
        double phase = pShot->param_d[2];
        double returnFactor = pShot->param_d[3];

        // 基本の波打ち
        double angVel = amp * sin(t * freq + phase);

        // 「一回戻る」成分：中盤以降に逆方向の成分を強くする
        if (t > 35.0) {
            double turn = sin((t - 35.0) * 0.04) * amp * returnFactor;
            angVel -= turn;
        }

        pShot->muki += angVel;

        // 移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体
void EnemyPat_NueSnakeShow_Grok()
{
    static int moveDir;
    static int waveCount;

    if (count == 1) {
        // 初期配置（画面上部中央付近）
        enemy.x = 240.0;
        enemy.y = 70.0;
        enemy.maxHp = enemy.hp = 200; // 変更禁止
        moveDir = 1;
        waveCount = 0;
    }
    else {
        // 小さく左右に揺れる
        enemy.x += 0.55 * (double)moveDir;
        if (enemy.x < 160.0) moveDir = 1;
        if (enemy.x > 320.0) moveDir = -1;
        // 上下にもわずかに
        enemy.y = 70.0 + sin((double)count * 0.03) * 8.0;
    }

    // 一定間隔で波を発射（原作の波感を意識）
    // 最初の発射を少し遅らせ、以降は間隔を空ける
    if (count == 40 || (count > 40 && (count - 40) % 95 == 0)) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotNueSnakeShow;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        // 自機方向を基準に全体の向きを少し傾ける
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = waveCount++;
        pEnemyShotSet->alive = 180; // 存在保証を長めに

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
