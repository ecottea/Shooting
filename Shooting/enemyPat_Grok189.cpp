#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  ブーバ弾幕：やわらかな泡の呼吸
//  大玉・中玉・中楕円を使い、低速で外側に膨らむような動き
// ============================================================
static void ShotBouba(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 発射タイミング（count はメイン側で毎フレーム +1 される）
    if (pEnemyShotSet->count == 0) {
        // 柔らかい発射音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 円形に大玉を配置（8方向）
        const int num = 8*2;
        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = pEnemyShotSet->muki + (DX_PI * 2.0 * i) / num;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 1.2;                    // かなり遅め
            pEnemyShot->kind = img_enemyShotLargeBall[3 + (i % 2)]; // シアン or 青の大玉
            pEnemyShot->param_d[0] = 0.012;             // 外側への加速度

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 少し遅れて中楕円を内側から湧かせる用にパラメータを残す
        pEnemyShotSet->param_i[0] = 1;  // フェーズ管理
    }

    // 一定フレーム後に中楕円を追加で放出（ふわっと湧く感じ）
    if (pEnemyShotSet->count == 18 && pEnemyShotSet->param_i[0] == 1) {
        const int num = 6;
        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = pEnemyShotSet->muki + (DX_PI * 2.0 * i) / num + DX_PI / num;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 0.9;
            pEnemyShot->kind = img_enemyShotMediumOval[6]; // 白の中楕円
            pEnemyShot->param_d[0] = 0.008;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        pEnemyShotSet->param_i[0] = 2;
    }

    // さらに遅れて中玉を追加
    if (pEnemyShotSet->count == 36 && pEnemyShotSet->param_i[0] == 2) {
        const int num = 10;
        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = pEnemyShotSet->muki + (DX_PI * 2.0 * i) / num;

            pEnemyShot->x = pEnemyShotSet->x + cos(angle) * 12.0;
            pEnemyShot->y = pEnemyShotSet->y + sin(angle) * 12.0;
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 1.5;
            pEnemyShot->kind = img_enemyShotMediumBall[4]; // 青の中玉
            pEnemyShot->param_d[0] = 0.006;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        pEnemyShotSet->param_i[0] = 3;
    }

    // 弾の移動（外側へゆっくり加速）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 加速度を適用して「膨らむ」動きを表現
        pShot->speed += pShot->param_d[0];
        if (pShot->speed > 3.2) pShot->speed = 3.2; // 上限

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  キキ弾幕：鋭い棘の連射
//  レーザー・菱形弾・銃弾を使い、高速で直線的に突き刺す
// ============================================================
static void ShotKiki(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 発射（count == 0 で一度に複数波を仕込む）
    if (pEnemyShotSet->count == 0) {
        // 鋭い発射音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // プレイヤー方向の基準角度
        double baseAngle = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        // 1. 細いレーザーをプレイヤーに向けて鋭く3本
        for (int i = -1; i <= 1; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = baseAngle + i * 0.08;   // わずかな扇
            pEnemyShot->speed = 5.5;                   // 高速
            pEnemyShot->kind = img_enemyShotLaser[0];  // 赤の短レーザー
            pEnemyShot->param_d[0] = 0.0;              // 加速なし（直線）
            pEnemyShot->margin = 80;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 2. 左右斜めに菱形弾を高速で扇状に
        for (int i = 0; i < 7; i++) {
            pEnemyShot = new sEnemyShot;
            double spread = (i - 3) * 0.22;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = baseAngle + spread;
            pEnemyShot->speed = 4.2 + GetRand(80) / 100.0;
            pEnemyShot->kind = img_enemyShotDiamond[5]; // マゼンタの菱形
            pEnemyShot->param_d[0] = 0.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        pEnemyShotSet->param_i[0] = 1;
    }

    // 少し遅れて銃弾を追加連射（突き刺さる感じを強調）
    if (pEnemyShotSet->count == 8 && pEnemyShotSet->param_i[0] == 1) {
        double baseAngle = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        for (int i = 0; i < 5; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = baseAngle + (i - 2) * 0.12;
            pEnemyShot->speed = 6.0;
            pEnemyShot->kind = img_enemyShotBullet[0]; // 赤の銃弾
            pEnemyShot->param_d[0] = 0.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        pEnemyShotSet->param_i[0] = 2;
    }

    // さらに短い間隔で鱗弾を高速放射
    if (pEnemyShotSet->count == 16 && pEnemyShotSet->param_i[0] == 2) {
        for (int i = 0; i < 12; i++) {
            pEnemyShot = new sEnemyShot;
            double angle = pEnemyShotSet->muki + (DX_PI * 2.0 * i) / 12.0;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 5.0 + GetRand(50) / 100.0;
            pEnemyShot->kind = img_enemyShotScale[8]; // 橙の鱗弾
            pEnemyShot->param_d[0] = 0.0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        pEnemyShotSet->param_i[0] = 3;
    }

    // 弾の移動（ほぼ等速直線運動。鋭さを維持）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体パターン
//  HP が高いうちはブーバ、半分以下でキキに切り替わる
// ============================================================
void EnemyPat_BoubaKikiEffect_Grok()
{
    static int moveDir;
    static int phase;          // 0:ブーバ期  1:キキ期
    static int shotTimer;

    if (count == 1) {
        // 初期化（画面は 480x480）
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.x2 = 999.0;
        enemy.y2 = 999.0;
        enemy.maxHp = enemy.hp = 200;   // 200固定
        moveDir = 1;
        phase = 0;
        shotTimer = 0;
    }
    else {
        // 左右にゆっくり移動
        enemy.x += 0.7 * (double)moveDir;
        enemy.x2 += 0.7 * (double)moveDir;
        if (enemy.x < 80.0) {
            enemy.x = 80.0;
            moveDir = 1;
        }
        else if (enemy.x > 400.0) {
            enemy.x = 400.0;
            moveDir = -1;
        }

        // たまに上下にもわずかに動く
        if (count % 180 < 90) {
            enemy.y += 0.25;
            enemy.y2 += 0.25;
        }
        else {
            enemy.y -= 0.25;
            enemy.y2 -= 0.25;
        }
        if (enemy.y < 40.0) enemy.y = 40.0;
        if (enemy.y > 120.0) enemy.y = 120.0;
    }

    // HP でフェーズ切り替え
    if (enemy.hp > 100) {
        phase = 0;  // ブーバ
    }
    else {
        if (enemy.x < -100) {
            std::swap(enemy.x, enemy.x2);
            std::swap(enemy.y, enemy.y2);
        }
        phase = 1;  // キキ
    }

    // 発射間隔
    int interval = (phase == 0) ? 55 : 28;  // ブーバはゆったり、キキは速い

    if (count % interval == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->x = enemy.x > -100 ? enemy.x : enemy.x2;
        pEnemyShotSet->y = (enemy.y > -100 ? enemy.y : enemy.y2) + 12.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shotTimer++;
        pEnemyShotSet->alive = 90;

        // 弾リストのダミーヘッド
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // フェーズに応じてパターンを選択
        if (phase == 0) {
            pEnemyShotSet->patternFunc = ShotBouba;
        }
        else {
            pEnemyShotSet->patternFunc = ShotKiki;
        }

        // リストに追加
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
