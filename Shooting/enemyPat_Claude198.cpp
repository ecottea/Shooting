// enemyPat_Tmp.cpp
// 弾幕：カード弾オンリー「千枚通し・花札の舞」
//
//  フェーズ1（配る）  : 敵を中心に、カードを放射状に射出し、三重の輪の位置で減速・停止する
//  フェーズ2（並べる）: 停止したカードがその場で90度回転し、長辺が円周方向に揃う（輪の完成）
//  フェーズ3（投げる）: 輪のカードが自機狙いの方向へ、時計回りの順に加速しながら回転して飛び出す
//
//  ・自機方向の1スロットはカードを置かず、輪に広めの隙間を空ける
//  ・pShot->muki は「カードの向き（描画・当たり判定の向き）」として使い、
//    実際の進行方向は param_d[1] に別途持つ（回転しながら直進させるため）

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  調整用パラメータ
// ============================================================
static const int    CARDPAT_LOOP_FRAMES = 240;    // 弾幕の発動間隔（フレーム）
static const int    CARDPAT_FIRST_FRAME = 60;     // count % CARDPAT_LOOP_FRAMES がこの値のとき発動
static const int    CARDPAT_APPROACH = 60;     // 敵が定位置へ降りてくるまでのフレーム数
static const double CARDPAT_ENEMY_X = 240.0;  // 敵の定位置
static const double CARDPAT_ENEMY_Y = 150.0;

// 輪の構成（内側から順に）
static const int    CARDPAT_RING_NUM = 3;
static const double CARDPAT_RING_RADIUS[CARDPAT_RING_NUM] = { 60.0*2, 95.0*2, 130.0*2 };  // 輪の半径
static const int    CARDPAT_RING_SLOTS[CARDPAT_RING_NUM] = { 16+8, 26+13, 36+18 };         // 輪のスロット数（自機方向の1枠は空ける）

// フェーズの長さ（フレーム）
static const int    CARDPAT_PHASE1_FRAMES = 90;    // 配る　　（約1.5秒）
static const int    CARDPAT_PHASE2_FRAMES = 60;    // 並べる　（約1秒）
static const int    CARDPAT_LAUNCH_START = CARDPAT_PHASE1_FRAMES + CARDPAT_PHASE2_FRAMES;
static const int    CARDPAT_LAUNCH_SPAN = 60;    // 輪を一周ぶん発射し終えるまでのフレーム数（時計回りに掃引）

// 発射後の動き
static const double CARDPAT_SPEED_START = 0.6;     // 発射直後の速さ
static const double CARDPAT_SPEED_ACCEL = 0.045;   // 1フレームあたりの加速量
static const double CARDPAT_SPEED_MAX = 3.4;     // 最高速度
static const double CARDPAT_SPIN = 2.0 * 2.0 * DX_PI / 60.0;  // 回転速度（2回転/秒）

// スート色（赤・黄・緑・青）。色番号：0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
static const int    CARDPAT_SUIT_COLOR[4] = { 0, 1, 2, 4 };

// ============================================================
//  弾幕本体：カードの輪
//    param_i[0] : 発射フレーム（ShotSetのcountで数える）
//    param_d[0] : 輪の上での角度（放射方向）
//    param_d[1] : 発射後の進行方向
//    param_d[2] : 輪の半径
// ============================================================
static void ShotCardRing(sEnemyShotSet* pEnemyShotSet)
{
    const int t = pEnemyShotSet->count;
    sEnemyShot* pHead = pEnemyShotSet->pEnemyShotHead;

    // ---------- 生成 ----------
    if (t == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        for (int ring = 0; ring < CARDPAT_RING_NUM; ring++) {
            const int slots = CARDPAT_RING_SLOTS[ring];

            // slot 0 は自機方向なので置かない（広めの隙間）
            for (int slot = 1; slot < slots; slot++) {
                const double theta = pEnemyShotSet->muki + 2.0 * DX_PI * slot / slots;

                sEnemyShot* pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = theta;   // 放射方向に長辺を向ける
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotCard[CARDPAT_SUIT_COLOR[(slot + ring) % 4]];
                pEnemyShot->kind = img_enemyShotCard[CARDPAT_SUIT_COLOR[(slot + ring) % 4]];
                pEnemyShot->margin = 120;

                // スロット番号に比例して発射タイミングをずらす（時計回りに掃引される）
                pEnemyShot->param_i[0] = CARDPAT_LAUNCH_START + (int)((double)slot / slots * CARDPAT_LAUNCH_SPAN);
                pEnemyShot->param_d[0] = theta;
                pEnemyShot->param_d[1] = theta;
                pEnemyShot->param_d[2] = CARDPAT_RING_RADIUS[ring];

                pEnemyShot->prev = pHead->prev;
                pEnemyShot->next = pHead;
                pHead->prev->next = pEnemyShot;
                pHead->prev = pEnemyShot;
            }
        }
    }

    // ---------- 効果音 ----------
    if (t == CARDPAT_PHASE1_FRAMES) {
        StopAndPlaySoundMem(sound_enemyCharge);   // 予告音（輪が整列し始める）
    }
    if (t >= CARDPAT_LAUNCH_START && t < CARDPAT_LAUNCH_START + CARDPAT_LAUNCH_SPAN
        && (t - CARDPAT_LAUNCH_START) % 12 == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);   // 発射の間、一定間隔で鳴らす
    }

    // ---------- 移動 ----------
    for (sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
        const int    launchFrame = pShot->param_i[0];
        const double theta = pShot->param_d[0];

        if (t < CARDPAT_PHASE1_FRAMES) {
            // フェーズ1：中心から輪の半径まで、減速しながら放射状に進む
            const double u = (double)(t + 1) / CARDPAT_PHASE1_FRAMES;
            const double r = pShot->param_d[2] * (1.0 - (1.0 - u) * (1.0 - u));
            pShot->x = pEnemyShotSet->x + r * cos(theta);
            pShot->y = pEnemyShotSet->y + r * sin(theta);
            pShot->muki = theta;
            pShot->speed = pShot->param_d[2] * 2.0 * (1.0 - u) / CARDPAT_PHASE1_FRAMES;
        }
        else if (t < launchFrame) {
            // フェーズ2（および発射待ち）：その場で90度回転し、長辺を円周方向へ
            double u = (double)(t - CARDPAT_PHASE1_FRAMES + 1) / CARDPAT_PHASE2_FRAMES;
            if (u > 1.0) u = 1.0;
            const double e = u * u * (3.0 - 2.0 * u);   // ゆっくり始まりゆっくり止まる
            pShot->muki = theta + DX_PI / 2.0 * e;
            pShot->speed = 0.0;
        }
        else {
            // フェーズ3：発射の瞬間の自機位置を狙い、加速しながら回転して直進
            const int n = t - launchFrame;
            if (n == 0) {
                pShot->param_d[1] = atan2(player.y - pShot->y, player.x - pShot->x);
            }

            double speed = CARDPAT_SPEED_START + CARDPAT_SPEED_ACCEL * n;
            if (speed > CARDPAT_SPEED_MAX) speed = CARDPAT_SPEED_MAX;
            pShot->speed = speed;

            pShot->x += speed * cos(pShot->param_d[1]);
            pShot->y += speed * sin(pShot->param_d[1]);
            pShot->muki += CARDPAT_SPIN;   // 進行方向とは無関係にコマのように回す
        }
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_CardOnly_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = CARDPAT_ENEMY_X;
        enemy.y = 40.0+50;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else if (count <= CARDPAT_APPROACH) {
        // 登場位置から定位置まで、減速しながら降りてくる
        const double u = (double)count / CARDPAT_APPROACH;
        enemy.x = CARDPAT_ENEMY_X;
        enemy.y = 40.0+50 + (CARDPAT_ENEMY_Y - 40.0) * (1.0 - (1.0 - u) * (1.0 - u));
    }

    if (count % CARDPAT_LOOP_FRAMES == CARDPAT_FIRST_FRAME) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotCardRing;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);  // 隙間を空ける方向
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