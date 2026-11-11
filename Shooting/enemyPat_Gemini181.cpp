#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ダッシュ棒人間
static void ShotDashStickman(sEnemyShotSet* pEnemyShotSet)
{
    int c = pEnemyShotSet->count;

    if (c == 0) {
        // 形成時のチャージ音
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 1. 頭部パーツ（白の中玉で円形状に配置）
        for (int i = 0; i < 5; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double th = i * (DX_PI * 2 / 5);
            pShot->param_d[0] = 8.0 * cos(th);       // 相対X
            pShot->param_d[1] = -25.0 + 8.0 * sin(th); // 相対Y
            pShot->param_i[0] = 0; // 種別:頭
            pShot->kind = img_enemyShotMediumBall[6]; // 白・中玉
            pShot->speed = 0.0;
            pShot->x = pEnemyShotSet->x + pShot->param_d[0];
            pShot->y = pEnemyShotSet->y + pShot->param_d[1];
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }

        // 2. 胴体パーツ（シアンの銃弾を縦に配置）
        for (int i = 0; i < 4; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->param_d[0] = 0.0;
            pShot->param_d[1] = -12.0 + i * 8.0;
            pShot->param_i[0] = 1; // 種別:胴体
            pShot->kind = img_enemyShotBullet[3]; // シアン・銃弾
            pShot->speed = 0.0;
            pShot->x = pEnemyShotSet->x + pShot->param_d[0];
            pShot->y = pEnemyShotSet->y + pShot->param_d[1];
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }

        // 3. 四肢パーツ（黄色の小粒弾で手足を表現）
        double limbOffsets[6][2] = {
            {-12.0, -8.0},  // 左腕
            {12.0, -8.0},   // 右腕
            {-10.0, 10.0},  // 左足・上
            {-18.0, 20.0},  // 左足・下
            {10.0, 10.0},   // 右足・上
            {18.0, 20.0}    // 右足・下
        };
        for (int i = 0; i < 6; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->param_d[0] = limbOffsets[i][0];
            pShot->param_d[1] = limbOffsets[i][1];
            pShot->param_i[0] = 2; // 種別:四肢
            pShot->kind = img_enemyShotSmallBall[1]; // 黄・小粒弾
            pShot->speed = 0.0;
            pShot->x = pEnemyShotSet->x + pShot->param_d[0];
            pShot->y = pEnemyShotSet->y + pShot->param_d[1];
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // アニメーション制御（走るモーション：0〜59フレーム）
    if (c < 60) {
        int pose = (c / 15) % 2; // 15フレームごとにポーズ切り替え
        double runOffset = sin(c * 0.2) * 15.0; // 左右に疾走する揺れ

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 2) { // 四肢はポーズ毎に上下動
                double sign = (pShot->param_d[0] < 0) ? 1.0 : -1.0;
                double poseMod = (pose == 0) ? 4.0 : -4.0;
                pShot->x = pEnemyShotSet->x + pShot->param_d[0] + runOffset;
                pShot->y = pEnemyShotSet->y + pShot->param_d[1] + poseMod * sign + pEnemyShotSet->count * 2;
            }
            else {
                pShot->x = pEnemyShotSet->x + pShot->param_d[0] + runOffset;
                pShot->y = pEnemyShotSet->y + pShot->param_d[1] + pEnemyShotSet->count * 2;
            }
            pShot = pShot->next;
        }
    }
    // 弾幕展開・四散（60フレーム目）
    else if (c == 60) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            // 全方位へランダムに拡散させ、種類を鱗弾に変更
            pShot->muki = GetRand(180) / 180.0 * DX_PI * 2;
            pShot->speed = 2.2 + GetRand(150) / 100.0;
            //pShot->kind = img_enemyShotScale[GetRand(8)];
            pShot = pShot->next;
        }
    }
    else {
        // 60フレーム以降は各弾がそれぞれの速度・向きで進行（メインルーチン側で処理）
    }

    {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_Stickman_Gemini()
{
    static int muki;
    static int shot_count;
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 1.0 * (double)muki;
        if (enemy.x < 80.0 || enemy.x > 400.0) muki *= -1;
    }

    // 定期的に「ダッシュ棒人間」の弾幕セットを生成
    if (count % 120 == 30) for(int i=-2;i<=2;i++)for(int j=-1;j<=1;j++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotDashStickman;
        pEnemyShotSet->x = enemy.x + i * 100;
        pEnemyShotSet->y = enemy.y + j * 100;
        pEnemyShotSet->muki = 0.0;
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