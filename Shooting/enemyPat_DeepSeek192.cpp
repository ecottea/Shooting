#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ---- 螺旋丸の定数 ----
static const double SPIRAL_C_X = 240.0; // 螺旋丸の中心X
static const double SPIRAL_C_Y = 120.0; // 螺旋丸の中心Y
static const double SPIRAL_R = 56.0;  // 外殻の基本半径
static const double SPIRAL_R_MIN = 44.0;  // 溜め中の縮小半径

// 弾の色（img_enemyShotSmallBall[色] 等で指定）
static const int COLOR_CYAN = 3; // シアン
static const int COLOR_BLUE = 4; // 青

// 弾タイプ識別（param_i[0] に格納）
static const int TYPE_SHELL = 1; // 外殻の大玉
static const int TYPE_SPIRAL = 2; // 内部螺旋の小玉
static const int TYPE_WIND = 3; // 風切りの銃弾
static const int TYPE_RING = 4; // 炸裂リングの中玉

// ---- 螺旋丸パターン関数 ----
static void ShotRasengan(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    int t = pEnemyShotSet->count; // セット経過フレーム
    double cx = pEnemyShotSet->x;
    double cy = pEnemyShotSet->y;

    pEnemyShotSet->y+=1;

    // === 1. 外殻形成（大玉）: 最初の1回だけ ===
    if (t == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        for (int i = 0; i < 10; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = i * 2.0 * DX_PI / 10.0;
            pEnemyShot->x = cx + SPIRAL_R * cos(angle);
            pEnemyShot->y = cy + SPIRAL_R * sin(angle);
            pEnemyShot->muki = angle + DX_PI / 2.0; // 接線方向（時計回り）
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotLargeBall[COLOR_CYAN];

            pEnemyShot->param_i[0] = TYPE_SHELL;
            pEnemyShot->param_d[0] = angle;      // 現在角度
            pEnemyShot->param_d[1] = SPIRAL_R;   // 基本半径（平滑化用）
            pEnemyShot->param_d[4] = 1.8;        // 角速度 rad/s

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // === 2. 内部螺旋（小玉）: 3本の腕を2フレーム間隔で ===
    if (t % 2 == 0) {
        double time_sec = t / 60.0;
        for (int arm = 0; arm < 3; arm++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = cx;
            pEnemyShot->y = cy;
            double theta = time_sec * 2.4 + arm * 2.0 * DX_PI / 3.0;
            pEnemyShot->muki = theta;
            pEnemyShot->speed = 0.8; // 約48px/s（外殻内に収まる速度）
            pEnemyShot->kind = img_enemyShotSmallBall[COLOR_BLUE];

            pEnemyShot->param_i[0] = TYPE_SPIRAL;
            pEnemyShot->param_d[0] = theta; // 旋回用角度

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // === 3. 風切り（銃弾）: 外殻付近から接線方向へ ===
    if (t > 0 && t % 7 == 0) {
        double time_sec = t / 60.0;
        for (int i = 0; i < 4; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = time_sec * 1.8 + i * DX_PI / 2.0
                + (GetRand(20) - 10) * 0.01; // 微小な揺らぎ
            pEnemyShot->x = cx + SPIRAL_R * cos(angle);
            pEnemyShot->y = cy + SPIRAL_R * sin(angle);
            pEnemyShot->muki = angle + DX_PI / 2.0; // 接線方向
            pEnemyShot->speed = 2.33; // 約140px/s
            pEnemyShot->kind = img_enemyShotBullet[COLOR_CYAN];

            pEnemyShot->param_i[0] = TYPE_WIND;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // === 4. 収束→炸裂 ===
    int  cycle = t % 84;          // 1.4秒周期
    bool charging = (cycle >= 75);   // 最後の9フレームが溜め
    bool burst = (t > 0 && t % 84 == 0);

    if (cycle == 75) {
        //if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        //PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }
    if (burst) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        for (int i = 0; i < 16; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = i * 2.0 * DX_PI / 16.0;
            pEnemyShot->x = cx + 30.0 * cos(angle);
            pEnemyShot->y = cy + 30.0 * sin(angle);
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 1.17 + (GetRand(10) - 5) * 0.02; // 約70px/s
            pEnemyShot->kind = img_enemyShotMediumBall[COLOR_CYAN];

            pEnemyShot->param_i[0] = TYPE_RING;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // === 全弾の更新 ===
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int type = pShot->param_i[0];

        if (type == TYPE_SHELL) {
            // --- 外殻の大玉: 円運動＋脈動＋収束 ---
            double base_r = pShot->param_d[1];
            double target_r = charging ? SPIRAL_R_MIN : SPIRAL_R;
            base_r += (target_r - base_r) * 0.05; // 滑らかに半径変化
            pShot->param_d[1] = base_r;

            double display_r = base_r + sin(t * 0.1) * 3.0; // 脈動

            double angle = pShot->param_d[0];
            angle += pShot->param_d[4] / 60.0; // 角速度をフレーム更新
            pShot->param_d[0] = angle;

            pShot->x = cx + display_r * cos(angle);
            pShot->y = cy + display_r * sin(angle);
            pShot->muki = angle + DX_PI / 2.0;
            // 大玉は寿命なし（メインルーチンの画面外消去のみ）
        }
        else if (type == TYPE_SPIRAL) {
            // --- 内部螺旋の小玉: 微弱旋回＋溜め中は減速 ---
            double theta = pShot->param_d[0];
            double turn_rate = charging ? 0.2 : 0.5;
            theta += turn_rate / 60.0;
            pShot->param_d[0] = theta;
            pShot->muki = theta;

            double spd = pShot->speed;
            if (charging) spd *= 0.5;
            pShot->x += spd * cos(pShot->muki);
            pShot->y += spd * sin(pShot->muki)+1.0;

            if (pShot->count >= 105) { // 約1.75秒
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                sEnemyShot* toDelete = pShot;
                pShot = pShot->next;
                delete toDelete;
                continue;
            }
        }
        else if (type == TYPE_WIND) {
            // --- 風切りの銃弾: 直進 ---
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            if (pShot->count >= 35) { // 約0.58秒
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                sEnemyShot* toDelete = pShot;
                pShot = pShot->next;
                delete toDelete;
                continue;
            }
        }
        else {
            // --- リング弾など: 直進（画面外はメインルーチンが消去） ---
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// ---- 敵本体のパターン ----
void EnemyPat_Rasengan_DeepSeek()
{
    static int muki;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
    }

    enemy.x += 1.98 * (double)muki;
    if (count % 120 == 60) muki *= -1;

    // 螺旋丸セットを1回だけ生成（以後は patternFunc が全制御）
    if (count % 120 == 60) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotRasengan;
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