#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 雪だるまモチーフ弾幕：スノーマン・ブリザード
//  ファイル：EnemyPat_Snowman_MetaAI.cpp（新規1ファイル）
//  敵本体：void EnemyPat_Snowman_MetaAI()
//
//  コンセプト：
//    雪が降る → 雪が集まって雪だるまになる → 雪だるまが攻撃する
//    → 崩れて雪に戻る、を600フレームでループする。
//
//  前提（メインルーチン側の仕様）：
//    ・count / pEnemyShotSet->count / pEnemyShot->count の
//      インクリメントはメインルーチンで行われるため、ここでは増やさない。
//    ・画面外の弾の消去もメインルーチンで行われるため、ここでは消さない。
//      ただし雪だるま本体は「画面外に出す」ことで消去を誘発しない。
//      融解時は散弾に変身させて自然に画面外へ逃がす。
//    ・GetRand(x) は 0 以上 x 以下の x+1 種類の整数を返す。
//      例：GetRand(480)-240 → -240〜+240、GetRand(120)-60 → -60〜+60
//    ・ゲーム画面は 480x480、enemy.hp は 200から変更しないこと。
// ============================================================
#include "DxLib.h"
#include "gv.h"
#include <cmath>

// ------------------------------------------------------------
// 素材の割り当て（enemyPat_sampleForAI.cpp の一覧から抜粋）
// ------------------------------------------------------------
//  弾の種類：
//    小玉(2.5x2.5)      → 粉雪・雪の粒
//    大玉(20.0x20.0)    → 雪玉・雪だるまの体
//    銃弾(5.0x2.0)      → にんじんの鼻・つらら（細長いので）
//  弾の色：
//    6:白 → 雪・雪だるま本体
//    7:黒 → 雪だるまの目
//    8:橙 → にんじんの鼻
//    3:シアン → つらら
//  使わない素材：中玉・鱗弾・菱形弾・中楕円弾・短レーザーは
//  今回は使わない（雪の表現に不要なため抜粋）
//
//  効果音：
//    sound_enemyShot_light   → 降雪
//    sound_enemyShot_medium  → 雪だるま生成
//    sound_enemyShot_heavy   → 雪だるま攻撃
//    sound_enemyShot_light   → 融解（崩壊）
// ------------------------------------------------------------


// ============================================================
// 弾幕1：降雪フェイズ
//  小さい白い小玉が斜めに降り、たまにシアンの銃弾＝つららが
//  真っ直ぐ速く落ちる。
// ============================================================
static void ShotSnowfall(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // --- 粉雪：小玉・白 ×24 ---
        for (int i = 0; i < 24; i++) {
            pEnemyShot = new sEnemyShot;

            // 画面全体にばら撒く：x = 0〜480
            // GetRand(480) は 0〜480 なので -240 してから足す
            pEnemyShot->x = pEnemyShotSet->x + GetRand(480) - 240;
            pEnemyShot->y = pEnemyShotSet->y + GetRand(40) - 20;
            // 下方向を中心に ±20度ばらつかせる
            pEnemyShot->muki = DX_PI / 2.0 + (GetRand(40) - 20) / 180.0 * DX_PI;
            // 1.0〜2.0
            pEnemyShot->speed = 1.0 + GetRand(100) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 小玉・白

            // 揺れの位相を保存（移動時に sin で使う）
            // GetRand(628) は 0〜628 → 0〜6.28 rad
            pEnemyShot->param_d[0] = GetRand(628) / 100.0;
            pEnemyShot->param_i[0] = 0; // 0:粉雪 / 1:つらら

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- つらら：銃弾・シアン ×2 ---
        for (int i = 0; i < 2; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x + GetRand(480) - 240;
            pEnemyShot->y = pEnemyShotSet->y + GetRand(40) - 20;
            pEnemyShot->muki = DX_PI / 2.0; // 真下
            pEnemyShot->speed = 3.5;
            pEnemyShot->kind = img_enemyShotBullet[3]; // 銃弾・シアン

            pEnemyShot->param_d[0] = 0.0;
            pEnemyShot->param_i[0] = 1;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        // 粉雪だけ横にふわりと揺らす（つららは揺らさない）
        if (pShot->param_i[0] == 0) {
            pShot->x += sin(pShot->count * 0.05 + pShot->param_d[0]) * 0.3;
        }
        pShot = pShot->next;
    }
}


// ============================================================
// 弾幕2：雪だるま本体
//  大玉・白を積み上げて雪だるまのシルエットを作る。
//  目＝小玉・黒、鼻＝銃弾・橙も一緒に置く。
//  enemy に追従して揺れる。生成から300フレーム後に
//  全弾がランダム方向に散って「融解・崩壊」を表現する。
// ============================================================
static void ShotSnowmanBody(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 雪だるまの各パーツの enemy からの相対位置 (offsetX, offsetY)
        //  enemy.y = 40 付近なので、下に積むほど y が大きくなる
        //  [0]〜[5]:体（大玉・白）、[6][7]:目（小玉・黒）、[8]:鼻（銃弾・橙）
        const double offsetX[9] = { -22.0, 0.0, 22.0,  -11.0, 11.0,  0.0,  -4.0, 4.0,  0.0 };
        const double offsetY[9] = { 60.0, 60.0, 60.0,  35.0, 35.0, 12.0,   8.0, 8.0, 13.0 };

        for (int i = 0; i < 9; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x + offsetX[i];
            pEnemyShot->y = pEnemyShotSet->y + offsetY[i];
            pEnemyShot->speed = 0.0; // その場に留まる（追従は移動パートで行う）

            if (i <= 5) {
                // 体：大玉・白
                pEnemyShot->kind = img_enemyShotLargeBall[6];
                pEnemyShot->muki = 0.0;
            }
            else if (i <= 7) {
                // 目：小玉・黒
                pEnemyShot->kind = img_enemyShotSmallBall[7];
                pEnemyShot->muki = 0.0;
            }
            else {
                // 鼻：銃弾・橙、下向き（プレイヤー方向）
                pEnemyShot->kind = img_enemyShotBullet[8];
                pEnemyShot->muki = DX_PI / 2.0;
            }

            // 追従用のオフセットを保存
            pEnemyShot->param_d[0] = offsetX[i];
            pEnemyShot->param_d[1] = offsetY[i];
            // 0:まだ雪だるま / 1:散った（融解後）
            pEnemyShot->param_i[0] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 融解の瞬間（生成から300フレーム後）に1回だけ音を鳴らす
    if (pEnemyShotSet->count == 300) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            if (pEnemyShotSet->count >= 300) {
                // --- 融解：雪だるまが崩れて散る ---
                // ランダム方向へ：GetRand(360) は 0〜360 → 0〜2π
                pShot->muki = GetRand(360) / 180.0 * DX_PI;
                // 1.5〜2.5
                pShot->speed = 1.5 + GetRand(100) / 100.0;
                pShot->param_i[0] = 1;
            }
            else {
                // --- 追従：enemy の現在位置 + オフセット ---
                pShot->x = enemy.x + pShot->param_d[0];
                pShot->y = enemy.y + pShot->param_d[1];
            }
        }
        else {
            // 散った後は普通の弾として直進（画面外でメインルーチンが消去）
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}


// ============================================================
// 弾幕3：雪だるま攻撃
//  頭から粉雪を扇状に5方向、体から雪玉を2発ゆっくり転がす。
//  kind が偶数の回だけ、にんじん（銃弾・橙）をプレイヤー狙いで撃つ。
//  kind には EnemyPat_Snowman_MetaAI() から攻撃回数が渡される。
// ============================================================
static void ShotSnowmanAttack(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 頭の位置（本体の頭と同じオフセット）
        const double headX = pEnemyShotSet->x;
        const double headY = pEnemyShotSet->y + 12.0;

        // --- 粉雪：小玉・白を扇状に5方向 ---
        for (int i = 0; i < 5; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = headX;
            pEnemyShot->y = headY;
            // 下方向を中心に -30度〜+30度、15度刻み
            // (i-2) は -2〜+2 → GetRand を使わず固定で扇を作る
            pEnemyShot->muki = DX_PI / 2.0 + (i - 2) * (DX_PI / 12.0);
            // 1.8〜2.0
            pEnemyShot->speed = 1.8 + GetRand(20) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 小玉・白

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- 転がる雪玉：大玉・白 ×2、プレイヤー方向へゆっくり ---
        for (int i = 0; i < 2; i++) {
            pEnemyShot = new sEnemyShot;

            // 左右の体から出す：i=0 → 左、i=1 → 右
            const double sideX = (i == 0) ? -11.0 : 11.0;
            pEnemyShot->x = pEnemyShotSet->x + sideX;
            pEnemyShot->y = pEnemyShotSet->y + 35.0;
            // プレイヤー狙いに ±0.15 rad だけずらす
            const double aim = atan2(player.y - pEnemyShot->y, player.x - pEnemyShot->x);
            pEnemyShot->muki = aim + ((i == 0) ? -0.15 : 0.15);
            pEnemyShot->speed = 1.2;
            pEnemyShot->kind = img_enemyShotLargeBall[6]; // 大玉・白

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- にんじん：銃弾・橙 ×1、偶数回の攻撃だけ ---
        if (pEnemyShotSet->kind % 2 == 0) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = headX;
            pEnemyShot->y = headY;
            pEnemyShot->muki = atan2(player.y - pEnemyShot->y, player.x - pEnemyShot->x);
            pEnemyShot->speed = 3.0;
            pEnemyShot->kind = img_enemyShotBullet[8]; // 銃弾・橙

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}


// ============================================================
// 敵本体
//  600フレームで1サイクル：
//    0〜179   ：降雪（20フレームごとに降雪セットを出す）
//    180      ：雪だるま生成（本体セットを1回出す）
//    240〜479 ：雪だるま攻撃（40フレームごとに攻撃セットを出す）
//    480〜599 ：融解（本体セットが count==300 で自動で散る）
//  ※ count のインクリメントはメインルーチン任せ。ここではしない。
// ============================================================
void EnemyPat_Snowman_MetaAI()
{
    static int muki;
    static int shot_count; // 攻撃回数（にんじんの偶数判定に使う）

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.8 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 600フレーム周期での現在位置（0〜599）
    const int cycle = (count - 1) % 600;

    // ---- 降雪フェイズ：20フレームごと ----
    if (cycle < 180 && cycle % 20 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0; // 初期値のみ設定（以後はメインルーチンが+1）
        pEnemyShotSet->patternFunc = ShotSnowfall;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 200;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // ---- 雪だるま生成：cycle == 180 で1回だけ ----
    if (cycle == 180) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnowmanBody;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 400; // 300フレーム生きるので長めに保証

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // ---- 雪だるま攻撃フェイズ：40フレームごと ----
    if (cycle >= 240 && cycle < 480 && cycle % 40 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnowmanAttack;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = atan2(player.y - (enemy.y + 12.0), player.x - enemy.x);
        pEnemyShotSet->kind = shot_count++; // 攻撃回数（にんじん判定用）
        pEnemyShotSet->alive = 200;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    // cycle 480〜599 は何も出さない。
    // 本体セットが count==300（= cycle 480）で散って融解する。
}