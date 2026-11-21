#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕：三枚帰刃（ブーメラン型）
//
// 構成:
//   中玉1発 → ブーメランの「関節」
//   小玉6発 → 左右の「腕」（片側3個ずつ、±35°開き）
//
// 動き:
//   往路: 線形減速しながら前進（約1.2秒）
//   頂点: 速度0付近で向きを反転
//   復路: 2次ベジェ曲線で外側に膨らみながら発射地点の
//         さらに後方へ戻る（約1.4秒）
//   編隊全体がゆっくり回転してブーメランのスピン感を出す
//
// 生成側（EnemyPat_Boomerang_DeepSeek）で param_i[1] に side(-1/0/+1) を
// 設定しておき、復路の膨らみ方向として使用する。
// ============================================================
static void ShotBoomerang(sEnemyShotSet* pEnemyShotSet)
{
    const double dt = 1.0 / 60.0;
    const double goTime = 1.2;   // 往路時間(秒)
    const double returnTime = 1.4;   // 復路時間(秒)
    const double initialSpeed = 9.0;   // 往路初速
    const double overshootDist = 100.0; // 復路ターゲットのオーバーシュート距離
    const double curveDist = 80.0;  // 復路の外側への膨らみ量
    const double armAngle = 35.0 / 180.0 * DX_PI;

    double* pd = pEnemyShotSet->param_d;
    int* pi = pEnemyShotSet->param_i;
    sEnemyShot* pEnemyShot;

    // ---------- 初回：編隊を構成 ----------
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 親の初期状態
        pd[0] = pEnemyShotSet->x;    // 現在x
        pd[1] = pEnemyShotSet->y;    // 現在y
        pd[2] = pEnemyShotSet->muki; // 発射方向
        pd[3] = 0.0;                 // 回転角
        pd[4] = initialSpeed;        // 初速
        pd[5] = 0.0;                 // フェーズ経過時間
        pd[6] = 0.0;                 // apex x
        pd[7] = 0.0;                 // apex y
        pd[8] = 0.0;                 // target x
        pd[9] = 0.0;                 // target y
        pd[10] = 0.0;                 // control x
        pd[11] = 0.0;                 // control y
        pd[12] = 0.0;                 // 復路進行度
        pd[13] = 2.0 * DX_PI / (goTime + returnTime); // 回転速度(rad/s)
        pi[0] = 0;                   // phase: 0=往路, 1=復路
        // pi[1] は EnemyPat_Boomerang_DeepSeek() で side (-1/0/+1) を設定済み

        pEnemyShotSet->alive = 200;   // 飛行時間より十分長く

        // 中央の関節（中玉・橙）
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotMediumBall[8]; // 橙
        pEnemyShot->param_d[0] = 0.0;
        pEnemyShot->param_d[1] = 0.0;
        pEnemyShot->margin = 240;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 左右の腕（小玉3個ずつ・黄）
        static const double armRadii[3+3] = { 9.0, 16.0, 23.0, 30.0, 37.0, 44.0 };
        for (int side = -1; side <= 1; side += 2) {
            for (int j = 0; j < 3+3; j++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = 0.0;
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotSmallBall[1]; // 黄
                pEnemyShot->param_d[0] = side * armAngle; // ローカル角度
                pEnemyShot->param_d[1] = armRadii[j];     // ローカル半径
                pEnemyShot->margin = 240;
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // ---------- 親（編隊中心）の更新 ----------
    pd[5] += dt;
    pd[3] += pd[13] * dt; // スピン

    if (pi[0] == 0) {
        // 往路：線形減速で前進
        double remain = 1.0 - pd[5] / goTime;
        if (remain < 0.0) remain = 0.0;
        double v = pd[4] * remain;
        pd[0] += v * cos(pd[2]);
        pd[1] += v * sin(pd[2]);

        if (pd[5] >= goTime) {
            pi[0] = 1;
            pd[5] = 0.0;

            // apex を保存
            pd[6] = pd[0];
            pd[7] = pd[1];

            // 復路ターゲット：発射地点よりさらに後方へ抜ける
            pd[8] = pEnemyShotSet->x - overshootDist * cos(pd[2]);
            pd[9] = pEnemyShotSet->y - overshootDist * sin(pd[2]);

            // 制御点：中点から外側に膨らませる（side=0で直線）
            double midX = (pd[6] + pd[8]) * 0.5;
            double midY = (pd[7] + pd[9]) * 0.5;
            double perp = pd[2] + DX_PI / 2.0;
            double offset = (double)pi[1] * curveDist;
            pd[10] = midX + offset * cos(perp);
            pd[11] = midY + offset * sin(perp);

            pd[12] = 0.0;
        }
    }
    else {
        // 復路：2次ベジェ曲線
        if (pd[12] < 1.0) {
            pd[12] += dt / returnTime;
            if (pd[12] > 1.0) pd[12] = 1.0;
            double t = pd[12];
            double mt = 1.0 - t;
            pd[0] = mt * mt * pd[6] + 2.0 * mt * t * pd[10] + t * t * pd[8];
            pd[1] = mt * mt * pd[7] + 2.0 * mt * t * pd[11] + t * t * pd[9];
        }
    }

    // ---------- 子弾を「親位置＋回転させたローカル座標」で更新 ----------
    double c = cos(pd[3]);
    double s = sin(pd[3]);
    pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
        double localX = pEnemyShot->param_d[1] * cos(pEnemyShot->param_d[0]);
        double localY = pEnemyShot->param_d[1] * sin(pEnemyShot->param_d[0]);
        pEnemyShot->x = pd[0] + localX * c - localY * s;
        pEnemyShot->y = pd[1] + localX * s + localY * c;
        pEnemyShot = pEnemyShot->next;
    }
}

// ============================================================
// 敵本体のパターン
//   1秒周期で「左(-20°)・中(0°)・右(+20°)」の3枚を
//   8フレームずつずらして発射する。
// ============================================================
void EnemyPat_Boomerang_DeepSeek()
{
    static int muki;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 60.0+50;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 三枚帰刃：1秒周期で3枚を扇状(±20°)に8フレームずつずらして発射
    if (count > 30) {
        int phase = (count - 31) % 60;
        if (phase < 40 && phase % 8 == 0) {
            int idx = phase / 8; // 0=左, 1=中, 2=右

            double baseMuki = atan2(player.y - (enemy.y + 10.0), player.x - enemy.x);
            double offsetAngle = (idx - 2) * 20.0 / 180.0 * DX_PI/2;

            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotBoomerang;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 10.0;
            pEnemyShotSet->muki = baseMuki + offsetAngle;
            pEnemyShotSet->kind = idx;
            pEnemyShotSet->param_i[1] = idx - 2; // side: -1, 0, +1

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
    }
}