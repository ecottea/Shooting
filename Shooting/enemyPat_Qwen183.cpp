#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：ナックルボール（漂う縫い目）
static void ShotKnuckleBall(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 発射予告・効果音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // ---------------------------------------------------------
        // 1. 親弾（ナックルボール本体）の生成
        // ---------------------------------------------------------
        sEnemyShot* pParent = new sEnemyShot;
        pParent->x = pEnemyShotSet->x;
        pParent->y = pEnemyShotSet->y;
        pParent->muki = pEnemyShotSet->muki;
        pParent->speed = 0.5+ pEnemyShotSet->param_i[15]*0.5; // 初速は遅め（フォークのような滞空感）
        pParent->kind = img_enemyShotMediumBall[6]; // 白・中玉
        pParent->param_i[0] = 1; // 親弾識別フラグ

        // 速度ベクトルを param_d に保存して、以降の揺れ計算に使用する
        pParent->param_d[0] = cos(pEnemyShotSet->muki) * pParent->speed;
        pParent->param_d[1] = sin(pEnemyShotSet->muki) * pParent->speed;

        // リストに追加
        pParent->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pParent->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pParent;
        pEnemyShotSet->pEnemyShotHead->prev = pParent;

        // ---------------------------------------------------------
        // 2. 子弾（縫い目）の生成
        // ---------------------------------------------------------
        for (int i = 0; i < 3; i++) {
            sEnemyShot* pChild = new sEnemyShot;
            pChild->kind = img_enemyShotSmallBall[0]; // 赤・小玉
            pChild->param_i[0] = 0; // 子弾識別フラグ

            // 初期配置：進行方向に対して「左(-90度)」「正面(0度)」「右(+90度)」のCの字配置
            double base_angle = pEnemyShotSet->muki + (-DX_PI / 2.0) + (DX_PI / 2.0) * (double)i;
            pChild->param_d[0] = 10.0;   // 親弾からの距離
            pChild->param_d[1] = base_angle; // 現在の角度

            // 回転速度：不規則にするためランダムな速さと向きを与える
            // GetRand(10) は 0〜10 を返す -> 0.03 〜 0.13 の範囲
            double rot_speed = 0.03 + GetRand(10) / 100.0;
            if (GetRand(1) == 0) {
                rot_speed *= -1.0; // 50%の確率で逆回転
            }
            pChild->param_d[2] = rot_speed;

            // リストに追加
            pChild->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pChild->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pChild;
            pEnemyShotSet->pEnemyShotHead->prev = pChild;
        }
    }

    // ---------------------------------------------------------
    // 3. 弾の更新処理
    // ---------------------------------------------------------
    sEnemyShot* pParent = nullptr;
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;

    // まず親弾を探す（param_i[0] == 1 のもの）
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 1) {
            pParent = pShot;
            break;
        }
        pShot = pShot->next;
    }

    // 親弾の更新（ナックル揺れ）
    if (pParent != nullptr) {
        double current_speed = sqrt(pParent->param_d[0] * pParent->param_d[0] + pParent->param_d[1] * pParent->param_d[1]);

        if (current_speed > 0.1) {
            // 進行方向の単位ベクトル
            double nx = pParent->param_d[0] / current_speed;
            double ny = pParent->param_d[1] / current_speed;

            // ランダムな横揺れを与える (GetRand(4)は0〜4を返すので、-2 〜 2 になる)
            double force = (GetRand(4) - 2) / 25.0;

            // 垂直方向に力を加えて軌道をずらす
            pParent->param_d[0] += -ny * force;
            pParent->param_d[1] += nx * force;
        }

        // 速度が低下しすぎて画面に届かなくならないよう、最低速度を補正
        current_speed = sqrt(pParent->param_d[0] * pParent->param_d[0] + pParent->param_d[1] * pParent->param_d[1]);
        if (current_speed < 1.0) {
            double scale = 1.0 / current_speed;
            pParent->param_d[0] *= scale;
            pParent->param_d[1] *= scale;
            current_speed = 1.0;
        }

        pParent->x += pParent->param_d[0];
        pParent->y += pParent->param_d[1];
        pParent->muki = atan2(pParent->param_d[1], pParent->param_d[0]);
        pParent->speed = current_speed;
    }

    // 子弾の更新（親弾の周りを回転）
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0 && pParent != nullptr) {
            // 角度を更新
            pShot->param_d[1] += pShot->param_d[2];

            // 親弾を基準に相対座標を計算
            pShot->x = pParent->x + cos(pShot->param_d[1]) * pShot->param_d[0];
            pShot->y = pParent->y + sin(pShot->param_d[1]) * pShot->param_d[0];

            // 見た目の向き（回転の接線方向に見えるとそれっぽい）
            pShot->muki = pShot->param_d[1] + DX_PI / 2.0;
            pShot->speed = 0.0; // 相対座標で管理するため絶対速度は0扱い
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_KnuckleBall_Qwen()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 敵本体の移動（左右にゆっくり往復）
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 60フレーム(約1秒)ごとに弾幕セットを生成
    if (count % 60 == 1) for(int i=0;i<7;i++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKnuckleBall;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->param_i[15] = i;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}