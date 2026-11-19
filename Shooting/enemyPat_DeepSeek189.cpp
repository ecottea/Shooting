#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾を弾幕セットに追加する共通ヘルパー
// ============================================================
static sEnemyShot* AddEnemyShot(sEnemyShotSet* pEnemyShotSet, double x, double y,
    double muki, double speed, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

    return pEnemyShot;
}

// ============================================================
// ブーバ：丸い弾だけを使った「ふにゃっと膨らむ渦」
// 大玉・中玉・小玉のみ。sin波で左右に揺れ、泡のように広がる。
// ============================================================
static void ShotBuba(sEnemyShotSet* pEnemyShotSet)
{
    const double base = pEnemyShotSet->muki;
    const double cx = pEnemyShotSet->x;
    const double cy = pEnemyShotSet->y;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    // ① 16方向に大玉（ふにゃっと膨らむ）
    if (pEnemyShotSet->count == 1) {
        for (int i = 0; i < 16*2; i++) {
            double ang = base + i * DX_PI / 8.0/2;
            sEnemyShot* p = AddEnemyShot(pEnemyShotSet, cx, cy, ang, 2.0,
                img_enemyShotLargeBall[0]);
            p->param_d[0] = 1.0;                 // sin揺れフラグ
            p->param_d[1] = (double)GetRand(10); // 位相ばらし
        }
    }
    // ② 内側に中玉リング（隙間が丸く開く）
    if (pEnemyShotSet->count == 25) {
        for (int i = 0; i < 12; i++) {
            double ang = base + (i + 0.5) * 2.0 * DX_PI / 12.0;
            sEnemyShot* p = AddEnemyShot(pEnemyShotSet, cx, cy, ang, 1.4,
                img_enemyShotMediumBall[8]);
            p->param_d[0] = 1.0;
            p->param_d[1] = (double)GetRand(10);
        }
    }
    // ③ 小玉の外向き
    if (pEnemyShotSet->count == 55) {
        for (int i = 0; i < 8; i++) {
            double ang = base + i * 2.0 * DX_PI / 8.0;
            AddEnemyShot(pEnemyShotSet, cx, cy, ang, 2.8,
                img_enemyShotSmallBall[1]);
        }
    }
    // ④ 小玉を角度ずらして重ねる
    if (pEnemyShotSet->count == 85) {
        for (int i = 0; i < 8; i++) {
            double ang = base + i * 2.0 * DX_PI / 8.0 + DX_PI / 16.0;
            AddEnemyShot(pEnemyShotSet, cx, cy, ang, 1.8,
                img_enemyShotSmallBall[1]);
        }
    }

    // 移動：ふにゃっと膨らむ（進行方向に対して左右にsin揺れ）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double move_x = 0.0;
        double move_y = 0.0;
        if (pShot->param_d[0] > 0.5) {
            double perp = pShot->muki + DX_PI / 2.0;
            double amp = sin(pShot->count * 0.12 + pShot->param_d[1]) * 0.8;
            move_x += cos(perp) * amp;
            move_y += sin(perp) * amp;
        }
        pShot->x += move_x + pShot->speed * cos(pShot->muki);
        pShot->y += move_y + pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// キキ：尖った弾だけを使った「ギザギザ放射」
// 銃弾・鱗弾・菱形弾・短レーザー。直線・高速・カクカクの階段。
// ============================================================
static void ShotKiki(sEnemyShotSet* pEnemyShotSet)
{
    const double base = pEnemyShotSet->muki;
    const double cx = pEnemyShotSet->x;
    const double cy = pEnemyShotSet->y;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
    }

    // ① 高速針弾を16方向・二重扇（鋭いトゲの輪郭）
    if (pEnemyShotSet->count == 1) {
        for (int i = 0; i < 16; i++) {
            double ang = base + i * DX_PI / 8.0;
            AddEnemyShot(pEnemyShotSet, cx, cy, ang, 4.5,
                img_enemyShotBullet[3]);
            AddEnemyShot(pEnemyShotSet, cx, cy, ang + DX_PI / 16.0, 3.8,
                img_enemyShotBullet[4]);
        }
    }
    // ② 外側に鱗弾をギザギザに配置
    if (pEnemyShotSet->count == 12) {
        for (int i = 0; i < 24; i++) {
            double ang = base + i * 2.0 * DX_PI / 24.0;
            AddEnemyShot(pEnemyShotSet, cx, cy, ang, 2.6,
                img_enemyShotScale[5]);
        }
    }
    // ③ 階段状の角度送り（カクカク切り替わる）
    if (pEnemyShotSet->count >= 30 && pEnemyShotSet->count < 70) {
        if ((pEnemyShotSet->count - 30) % 2 == 0) {
            int k = (pEnemyShotSet->count - 30) / 2; // 0..19
            double ang = base - DX_PI / 3.0
                + k * (2.0 * DX_PI / 3.0) / 19.0;
            AddEnemyShot(pEnemyShotSet, cx, cy, ang, 5.5,
                img_enemyShotBullet[3]);
        }
    }
    // ④ 短レーザーでV字（予告付きの直線交差）
    if (pEnemyShotSet->count == 90) {
        double offx = cos(base + DX_PI / 2.0) * 15.0;
        double offy = sin(base + DX_PI / 2.0) * 15.0;
        AddEnemyShot(pEnemyShotSet, cx + offx, cy + offy,
            base - DX_PI / 6.0, 4.0, img_enemyShotLaser[3]);
        AddEnemyShot(pEnemyShotSet, cx - offx, cy - offy,
            base + DX_PI / 6.0, 4.0, img_enemyShotLaser[3]);
    }
    // ⑤ 仕上げの3連針弾（スタッカート）
    if (pEnemyShotSet->count == 120) {
        const double offsets[3] = { -0.08, 0.0, 0.08 };
        for (int i = 0; i < 3; i++) {
            AddEnemyShot(pEnemyShotSet, cx, cy, base + offsets[i], 6.0,
                img_enemyShotDiamond[6]);
        }
    }

    // 移動：直線
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン
// phase 0 = ブーバ（HP>100）、phase 1 = キキ（HP<=100）
// 1体の敵で2ボス分の対比を表現
// ============================================================
void EnemyPat_BoubaKikiEffect_DeepSeek()
{
    static int muki;
    static int shot_count;
    static int phase;
    static int phase_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 140.0;
        enemy.x2 = -9999;
        enemy.y2 = -9999;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        shot_count = 0;
        phase = 0;
        phase_count = 0;
    }
    else {
        // フェーズ切り替え：HPが半分以下になったら「ブーバ→キキ」
        if (phase == 0 && enemy.hp <= 100) {
            phase = 1;
            phase_count = 0;
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
            std::swap(enemy.x, enemy.x2);
            std::swap(enemy.y, enemy.y2);
        }
        phase_count++;
        enemy.x += 0.98 * (double)muki;
        enemy.x2 += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 発射間隔：ブーバはゆったり、キキはせわしなく
    int interval = (phase == 0) ? 180/2 : 150/2;

    if (phase_count > 0 && phase_count % interval == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = (phase == 0) ? ShotBuba : ShotKiki;
        pEnemyShotSet->x = enemy.x > -100 ? enemy.x : enemy.x2;
        pEnemyShotSet->y = (enemy.y > -100 ? enemy.y : enemy.y2) + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 400;  // 弾が画面外に出るまで余裕を持たせる

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}