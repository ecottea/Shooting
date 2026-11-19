#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// ブーバ（Bouba）パターン：丸み・遅さ・曲線・包囲
// ============================================================

// 1. 呼吸する円環（ブーバの吐息）
static void Shot_BoubaRing(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        int num = 24; // 円周上の弾数
        for (int i = 0; i < num; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double angle = (DX_PI * 2.0 / num) * i;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = angle;
            pShot->speed = 1.5; // 基本速度は遅め
            // 白(6)または橙(8)の中楕円弾で柔らかい印象に
            pShot->kind = img_enemyShotMediumOval[GetRand(1) == 0 ? 6 : 8];
            pShot->param_d[0] = angle; // 初期角度を保存
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
        pEnemyShotSet->alive = 300; // 遅いので長めに生存させる
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 速度を正弦波で変化させて「呼吸」しているように見せる
        double breathe = sin(pEnemyShotSet->count * 0.08) * 0.8;
        double current_speed = pShot->speed + breathe;

        pShot->x += current_speed * cos(pShot->muki);
        pShot->y += current_speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 2. 転がる巨大軟玉（ローリング・ブーバ）
static void Shot_BoubaRolling(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = pEnemyShotSet->x;
        pShot->y = pEnemyShotSet->y;
        pShot->muki = DX_PI / 2.0; // 下向き
        pShot->speed = 1.2; // とても遅い
        pShot->kind = img_enemyShotLargeBall[8]; // 橙の大玉
        pShot->margin = 240;

        // パラメータに初期X位置とサイン波の位相を保存
        pShot->param_d[0] = pShot->x;
        pShot->param_d[1] = 0.0;

        pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
        pEnemyShotSet->pEnemyShotHead->prev = pShot;

        pEnemyShotSet->alive = 400;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->y += pShot->speed;
        pShot->param_d[1] += 0.04; // 位相を進める
        // X座標をサインカーブで揺らして「転がる」動きを表現
        pShot->x = pShot->param_d[0] + sin(pShot->param_d[1]) * 120.0;
        pShot = pShot->next;
    }
}

// 3. 包囲するアーム（優しさの抱擁）
static void Shot_BoubaArm(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        int num = 15;
        for (int i = 0; i < num; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            // 扇状にばら撒く
            pShot->muki = pEnemyShotSet->muki + (i - num / 2) * 0.15;
            pShot->speed = 2.0;
            // シアン(3)の鱗弾で、滑らかで少し不気味な包囲網を表現
            pShot->kind = img_enemyShotScale[3];
            // 左回りか右回りかをランダムに割り当て (0.015 または -0.015)
            pShot->param_d[0] = (GetRand(1) == 0 ? 1.0 : -1.0) * 0.015;
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
        pEnemyShotSet->alive = 250;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 毎フレーム向きを変えてカーブ（U字型）を描かせる
        pShot->muki += pShot->param_d[0];
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}


// ============================================================
// キキ（Kiki）パターン：鋭角・速さ・直線・突き刺す
// ============================================================

// 1. 砕けたプリズム（キキの破片）
static void Shot_KikiPrism(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        int num = 32;
        for (int i = 0; i < num; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;

            // あえて均等ではなく、鋭角に偏った角度を作る
            double base_angle = (DX_PI * 2.0 / num) * i;
            double offset = sin(base_angle * 3.0) * 0.3; // 歪み
            pShot->muki = base_angle + offset;

            pShot->speed = 4.5 + GetRand(200) / 100.0; // 高速

            // 青(4)の銃弾またはマゼンタ(5)の菱形弾で鋭い印象に
            if (GetRand(1) == 0) {
                pShot->kind = img_enemyShotBullet[4];
            }
            else {
                pShot->kind = img_enemyShotDiamond[5];
            }
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
        pEnemyShotSet->alive = 150;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 2. ジグザグ・ライトニング（稲妻の檻）
static void Shot_KikiLightning(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        int num = 6;
        for (int i = 0; i < num; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            // プレイヤー方向＋少しズラして発射
            pShot->muki = pEnemyShotSet->muki + (i - num / 2) * 0.2;
            pShot->speed = 6.0; // 非常に速い
            // 赤(0)または橙(8)の短レーザーで稲妻を表現
            pShot->kind = img_enemyShotLaser[GetRand(1) == 0 ? 0 : 8];
            pShot->margin = 240;

            // param_i[0]: 曲がりまでのカウント, param_d[0]: 曲がり角度(ラジアン)
            pShot->param_i[0] = 0;
            pShot->param_d[0] = (GetRand(1) == 0 ? 1.0 : -1.0) * (DX_PI / 4.0); // 45度または-45度

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
        pEnemyShotSet->alive = 200;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->param_i[0]++;
        // 30フレーム後に鋭角に折れ曲がる
        if (pShot->param_i[0] == 30) {
            pShot->muki += pShot->param_d[0];
            if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
            PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK); // 曲がる時に音
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 3. 交差する矢印の雨（クロス・キキ）
static void Shot_KikiRain(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        int num = 12;
        for (int i = 0; i < num; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            // 画面外から出現させるため、基準位置から少しズラす
            pShot->x = pEnemyShotSet->x + cos(pEnemyShotSet->muki) * (-50.0);
            pShot->y = pEnemyShotSet->y + sin(pEnemyShotSet->muki) * (-50.0);

            pShot->muki = pEnemyShotSet->muki;
            pShot->speed = 5.0 + GetRand(100) / 100.0;
            // 緑(2)または白(6)の菱形弾で鋭い矢印を表現
            pShot->kind = img_enemyShotDiamond[GetRand(1) == 0 ? 2 : 6];
            pShot->margin = 240;

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
        pEnemyShotSet->alive = 150;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}


// ============================================================
// 敵本体のパターン制御
// ============================================================
void EnemyPat_BoubaKikiEffect_Qwen()
{
    static int phase = 1; // 1: ブーバフェーズ, 2: キキフェーズ
    static int shot_count = 0;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.x2 = -9999;
        enemy.y2 = -9999;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        phase = 1;
        shot_count = 0;
    }
    else {
        // フェーズごとの移動パターン
        if (phase == 1) {
            // ブーバ：ゆっくりと大きく左右に往復（波に乗るような動き）
            enemy.x = 240.0 + sin(count * 0.02) * 160.0;
            enemy.y = 80.0 + cos(count * 0.03) * 30.0;

            // 30秒(1800フレーム)経過後にキキフェーズへ移行
            if (enemy.hp <= 100) {
                phase = 2;
                shot_count = 0;
                // フェーズ移行時の演出（必要に応じて効果音など）
                PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
                std::swap(enemy.x, enemy.x2);
                std::swap(enemy.y, enemy.y2);
            }
        }
        else {
            // キキ：高速で細かくジグザグに動き回る（神経質な動き）
            enemy.x2 = 240.0 + cos(count * 0.12) * 180.0;
            enemy.y2 = 100.0 + sin(count * 0.18) * 50.0;
        }
    }

    // --------------------------------------------------------
    // ブーバフェーズの攻撃 (count 1 ~ 1800)
    // --------------------------------------------------------
    if (phase == 1) {
        // 呼吸する円環 (60フレーム周期)
        if (count % 60 == 1) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_BoubaRing;
            pSet->x = enemy.x;
            pSet->y = enemy.y;
            pSet->muki = 0;
            pSet->kind = shot_count++;
            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        // 転がる巨大軟玉 (180フレーム周期)
        if (count % 180 == 90) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_BoubaRolling;
            // 画面左上または右上から転がし始める
            pSet->x = GetRand(1) == 0 ? 40.0 : 440.0;
            pSet->y = -20.0;
            pSet->muki = DX_PI / 2.0;
            pSet->kind = shot_count++;
            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        // 包囲するアーム (240フレーム周期)
        if (count % 240 == 180) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_BoubaArm;
            pSet->x = enemy.x;
            pSet->y = enemy.y;
            // プレイヤー方向を向く
            pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
            pSet->kind = shot_count++;
            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }
    }
    // --------------------------------------------------------
    // キキフェーズの攻撃 (count 1801 ~ )
    // --------------------------------------------------------
    else if (phase == 2) {
        // 砕けたプリズム (45フレーム周期、高密度)
        if (count % 45 == 1) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_KikiPrism;
            pSet->x = enemy.x2;
            pSet->y = enemy.y2;
            pSet->muki = 0;
            pSet->kind = shot_count++;
            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        // ジグザグ・ライトニング (120フレーム周期)
        if (count % 120 == 60) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_KikiLightning;
            pSet->x = enemy.x2;
            pSet->y = enemy.y2;
            pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
            pSet->kind = shot_count++;
            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        // 交差する矢印の雨 (90フレーム周期)
        if (count % 90 == 30) {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = Shot_KikiRain;
            // プレイヤーの少し背後を狙うようにして、通過経路に鋭角の交差を作る
            pSet->x = player.x;
            pSet->y = player.y - 100.0;
            pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
            pSet->kind = shot_count++;
            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }
    }
}