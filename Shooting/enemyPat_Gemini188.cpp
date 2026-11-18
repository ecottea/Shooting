#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕パターン：大輪廻「グランド・フェリス・ホイール」
static void ShotFerrisWheel(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 存在開始時の初期化とサウンド再生
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // --- 1. 観覧車の構造（ハブ、フレーム、外周、ゴンドラ）の静的生成 ---
        // ハブ（中心軸）
        {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotLargeBall[0]; // 赤の大玉で中心を強調
            pEnemyShot->margin = 240;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // スポーク（8本の骨組み）と外周・ゴンドラ
        int spokes = 8*2;
        int length = 180; // 観覧車の半径（画面いっぱいのダイナミックな大きさ）

        for (int i = 0; i < spokes; i++) {
            double base_angle = (2.0 * DX_PI / spokes) * i;

            // スポーク上のパーツ（短レーザーを並べて骨組みを表現）
            for (int r = 30; r <= length; r += 20) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + r * cos(base_angle);
                pEnemyShot->y = pEnemyShotSet->y + r * sin(base_angle);
                pEnemyShot->speed = 0.0;
                // パラメータに初期角度と半径を保持させ、毎フレーム回転させる
                pEnemyShot->param_d[0] = base_angle; // 基準角度
                pEnemyShot->param_d[1] = (double)r;  // 中心からの距離
                pEnemyShot->kind = img_enemyShotLaser[4]; // 青系の短レーザー
                pEnemyShot->margin = 240;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }

            // ゴンドラ（最外周の先端に配置する目立つ弾）
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + length * cos(base_angle);
            pEnemyShot->y = pEnemyShotSet->y + length * sin(base_angle);
            pEnemyShot->speed = 0.0;
            pEnemyShot->param_d[0] = base_angle;
            pEnemyShot->param_d[1] = (double)length;
            pEnemyShot->kind = img_enemyShotDiamond[2]; // 緑色の菱形弾（ゴンドラ）
            pEnemyShot->margin = 240;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // --- 2. 毎フレームの更新処理（観覧車自体の回転と、ゴンドラからの弾放出） ---
    // 回転速度（フレームごとに少しずつ角度を増やす）
    double omega = (double)pEnemyShotSet->count * 0.005;

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[15] == 0) {
            // 固定配置ではなく、保存した基準角度に回転角を加算して再計算することで綺麗に回転させる
            double current_angle = pShot->param_d[0] + omega;
            double r = pShot->param_d[1];

            // 中心位置からの座標を更新
            pShot->x = pEnemyShotSet->x + r * cos(current_angle);
            pShot->y = pEnemyShotSet->y + r * sin(current_angle);
            pShot->muki = current_angle + DX_PI/2;
        }
        else{
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }

    // ゴンドラ（一定周期）から下方向や自機方向へ緩やかな弾をポロッと投下する演出
    if (pEnemyShotSet->count % 20 == 0) {
        // 効果音
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        int spokes = 8*2;
        int length = 180;
        for (int i = 0; i < spokes; i++) {
            double current_angle = (2.0 * DX_PI / spokes) * i + omega;

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + length * cos(current_angle);
            pEnemyShot->y = pEnemyShotSet->y + length * sin(current_angle);

            // ゴンドラから放たれる緩やかな小弾（下方向へ広がる）
            pEnemyShot->muki = DX_PI_2 + (GetRand(60) - 30) / 180.0 * DX_PI; // 下向き基準
            pEnemyShot->speed = 1.2;
            pEnemyShot->kind = img_enemyShotSmallBall[1]; // 黄色的小玉
            pEnemyShot->param_i[15] = 1;
            pEnemyShot->margin = 240;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }
}

// 敵本体のパターン
void EnemyPat_FerrisWheel_Gemini() // 指定通り void EnemyPat_FerrisWheel_Gemini() に設定
{
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480、観覧車の中央を画面上部中央に配置
        enemy.x = 240.0;
        enemy.y = 100.0+50;
        enemy.maxHp = enemy.hp = 200; // 200から変更しない
        shot_count = 0;
    }
    else {
        // ボス本体はゆっくり左右に移動（または定点でも可）
        enemy.x = 240.0 + 60.0 * sin((double)count / 180.0);
    }

    // 弾幕セットの生成（ゲーム開始直後に1回生成し、巨大観覧車を維持する）
    if (count == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotFerrisWheel;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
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
    else {
        // 弾幕セットの中心座標をボスの動きに追従させる
        sEnemyShotSet* pSet = enemyShotSetHead.next;
        while (pSet != &enemyShotSetHead) {
            pSet->x = enemy.x;
            pSet->y = enemy.y;
            pSet = pSet->next;
        }
    }
}