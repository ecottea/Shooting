#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：旋回帰還弾（ブーメラン・アーク）
static void ShotBoomerang(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // --- 発射フェーズ (count == 0) ---
    if (pEnemyShotSet->count == 0) {
        // 効果音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 3WAYブーメラン
        for (int i = 0; i < 3; i++) {
            pEnemyShot = new sEnemyShot;

            // 初期位置
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 初期角度（自機狙い + 広がり）
            double baseAngle = pEnemyShotSet->muki;
            pEnemyShot->muki = baseAngle + (i - 1) * 0.25; // 左・中・右へ散らす

            // 初期速度
            pEnemyShot->speed = 2.5;

            // 弾画像：鱗弾（ブーメランの翼をイメージ）
            // 色：黄緑(2)
            pEnemyShot->kind = img_enemyShotScale[2];

            // --- パラメータ設定 ---
            // param_i[0]: 旋回方向 (1:時計回り, -1:反時計回り, 0:直進)
            // 左(i=0)は反時計回り、右(i=2)は時計回りにして、外側から内側(背後)へ回り込ませる
            if (i == 0) {
                pEnemyShot->param_i[0] = -1; // 左側は左へカーブ
            }
            else if (i == 2) {
                pEnemyShot->param_i[0] = 1;  // 右側は右へカーブ
            }
            else {
                pEnemyShot->param_i[0] = 0;  // 中央は直進（牽制）
            }

            // param_d[0]: 旋回開始までの待機フレーム (ランダム幅あり)
            // GetRand(10) は 0～10 を返すので、25～35フレーム後に旋回開始
            pEnemyShot->param_d[0] = 25.0 + GetRand(10);

            // param_d[1]: 旋回レート（ラジアン/フレーム）
            // 0.10 ～ 0.15 の間でランダム
            pEnemyShot->param_d[1] = (0.10 + GetRand(5) * 0.01)/5;

            pEnemyShot->margin = 240;

            // リスト接続
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // --- 移動・挙動制御フェーズ ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 旋回開始タイミングを過ぎたら角度を更新
        // ※ count はメインルーチンで自動インクリメントされる
        if (pShot->count > (int)pShot->param_d[0]) {
            pShot->muki += pShot->param_i[0] * pShot->param_d[1]*(-1);

            // 旋回中は少しスピードを上げて勢いをつける
            if (pShot->speed < 4.5) {
                pShot->speed += 0.05;
            }
        }

        // 座標更新
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Boomerang_Qwen()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // 初期化
        enemy.x = 240.0;
        enemy.y = 60.0+100; // 少し下に配置して視認性を確保
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        shot_count = 0;
    }
    else {
        // 移動ロジック（左右往復）
        enemy.x += 1.2 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 発射間隔（120フレームごと）
    if (count % 30 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBoomerang; // 新しい関数をセット
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;

        // ダミーヘッドの初期化
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // グローバルリストへの接続
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}