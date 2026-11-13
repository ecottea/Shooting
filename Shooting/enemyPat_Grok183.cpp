#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ナックルボール弾幕：無回転で不規則に揺れる弾
// 既存の小玉・中玉を組み合わせて表現
static void ShotKnuckle(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        // 軽めの発射音（ナックルらしい控えめな感じ）
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        const int num = 11;  // 弾数
        double base_muki = pEnemyShotSet->muki;

        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;

            // 発射位置は敵の少し下
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // やや広がりを持たせつつ、中央寄りに集中
            double spread = (i - (num - 1) / 2.0) * 0.065;
            // ごく小さなランダムを加えて完全に揃わないようにする
            spread += (GetRand(16) - 8) / 180.0 * DX_PI;

            pEnemyShot->muki = base_muki + spread;
            // 初速は低め（ナックルボールの「遅い」特性）
            pEnemyShot->speed = 1.35 + GetRand(40) / 100.0;

            // 素材選択：基本は小玉、ところどころ中玉を混ぜて存在感を出す
            // 色は 3:シアン / 4:青 / 6:白 を中心に「浮遊・空気」のイメージ
            int color;
            if (i % 5 == 0) {
                // 中玉を少し混ぜる
                color = (i % 3 == 0) ? 3 : 4;  // シアン or 青
                pEnemyShot->kind = img_enemyShotMediumBall[color];
            }
            else {
                // 小玉主体
                int r = GetRand(2);
                if (r == 0) color = 3;       // シアン
                else if (r == 1) color = 4;  // 青
                else color = 6;              // 白
                pEnemyShot->kind = img_enemyShotSmallBall[color];
            }

            // パラメータ設定（揺れ用）
            // param_d[0] : 基準方向（base_muki）
            // param_d[1] : 現在の位相
            // param_d[2] : 位相の進む速さ
            // param_d[3] : 揺れ振幅
            // param_d[4] : 基準速度
            // param_i[0] : 揺れ開始フレーム
            pEnemyShot->param_d[0] = pEnemyShot->muki;
            pEnemyShot->param_d[1] = GetRand(628) / 100.0;          // 初期位相をバラバラに
            pEnemyShot->param_d[2] = 0.028 + GetRand(25) / 1000.0;  // 位相速度
            pEnemyShot->param_d[3] = 0.012 + GetRand(18) / 1000.0;  // 振幅
            pEnemyShot->param_d[4] = pEnemyShot->speed;
            pEnemyShot->param_i[0] = 22 + GetRand(25);               // 揺れ開始までの遅延

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 毎フレームの更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 揺れ開始後
        if (pShot->count > pShot->param_i[0]) {
            // 位相を進める
            pShot->param_d[1] += pShot->param_d[2];

            // 基本の正弦波揺れ
            double wobble = sin(pShot->param_d[1]) * pShot->param_d[3];

            // さらに不規則さを加えるため、低周波の二次揺れを重ねる
            wobble += sin(pShot->param_d[1] * 0.37) * pShot->param_d[3] * 0.55;

            // 振幅をゆっくり変化させて「空気に揉まれる」感じを出す
            if (pShot->count % 18 == 0) {
                pShot->param_d[3] += (GetRand(12) - 6) / 1000.0;
                if (pShot->param_d[3] < 0.006) pShot->param_d[3] = 0.006;
                if (pShot->param_d[3] > 0.038) pShot->param_d[3] = 0.038;
            }

            // ごく稀に基準方向自体を微小にずらす（予測不能性の強化）
            if (pShot->count % 37 == 0) {
                pShot->param_d[0] += (GetRand(8) - 4) / 180.0 * DX_PI;
            }

            // 向きを更新
            pShot->muki = pShot->param_d[0] + wobble*5;

            // 速度にもわずかな揺らぎを与える
            pShot->speed = pShot->param_d[4] + sin(pShot->param_d[1] * 0.61) * 0.28*5;
            if (pShot->speed < 0.9) pShot->speed = 0.9;
        }

        // 移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン（関数名は指定通り EnemyPat_KnuckleBall_Grok）
void EnemyPat_KnuckleBall_Grok()
{
    static int move_dir;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200;  // 200から変更しないこと
        move_dir = 1;
        shot_count = 0;
    }
    else {
        // ゆっくり左右に移動
        enemy.x += 0.72 * (double)move_dir;
        if (count % 150 == 75) {
            move_dir *= -1;
        }
        // 画面端で折り返し
        if (enemy.x < 60.0) {
            enemy.x = 60.0;
            move_dir = 1;
        }
        if (enemy.x > 420.0) {
            enemy.x = 420.0;
            move_dir = -1;
        }
    }

    // 一定間隔でナックルボール弾幕を発射
    if (count % 28 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKnuckle;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        // プレイヤー方向を基準に
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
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
