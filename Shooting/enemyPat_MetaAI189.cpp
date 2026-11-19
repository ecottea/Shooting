#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================================
// ブーバキキ効果 弾幕
//  ボス1: ブーバ ... 丸い / 柔らかい / 大きい / 遅い
//  ボス2: キキ   ... 尖った / 硬い / 小さい / 速い
//
// 素材選定 (enemyPat_sampleForAI.cpp の一覧より)
//  弾の種類と半径: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、
//                   鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
//  弾の色: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
//
//  ブーバ用: 角のないものだけ
//    中玉 + 大玉 + 中楕円弾  ... すべて丸・楕円で角なし
//    色は暖色のみ 1:黄 / 8:橙 / 5:マゼンタ (黒7は視認性のため使わない)
//    音は sound_enemyShot_light (柔らかい)
//  キキ用: 尖ったものだけ
//    銃弾 + 鱗弾 + 菱形弾 + 短レーザー ... すべて先端が尖るか直線が長い
//    色は寒色のみ 3:シアン / 4:青 / 6:白
//    音は sound_enemyShot_extreme (鋭い)
//
// 注意事項 (仕様)
//  - count / pEnemyShotSet->count / pEnemyShot->count のインクリメント、
//    画面外の弾の消去はメインルーチン側で行うため、ここでは行わない。読むだけ。
//  - GetRand(x) は 0以上 x以下 の x+1種類を返す。GetRand(2) = 0,1,2。
// ============================================================================

// ----------------------------------------------------------------------------
// ブーバ: 「ふくらむシャボン」
//  16方向の中玉リング + その周りを回る楕円の衛星 + 呼吸する大玉リング
//  全て sin波でぷるぷる揺れる。直線弾・直角な動きは一切なし。
// ----------------------------------------------------------------------------
static void ShotBouba(sEnemyShotSet* pEnemyShotSet)
{
    // --- 生成は count == 0 の1回だけ ---
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 暖色テーブル: 1:黄, 8:橙, 5:マゼンタ
        const int boubaColors[3] = { 1, 8, 5 };

        // (1) 中玉 16方向リング
        for (int i = 0; i < 16; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            double ang = i * DX_PI / 8.0; // 0 .. 2PI を16等分

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 1.0 + GetRand(20) / 100.0; // 1.0 .. 1.2 遅い

            // 色はランダムで暖色から1つ。GetRand(2) = 0,1,2
            pEnemyShot->kind = img_enemyShotMediumBall[boubaColors[GetRand(2)]];

            pEnemyShot->param_i[0] = 0; // 種別: 0 = 中玉
            pEnemyShot->param_d[0] = GetRand(628) / 100.0; // ゆらぎ位相 0.00 .. 6.28

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // (2) 楕円の衛星 16個: 中玉と同じ中心を進みながら、その周りを円軌道する
        for (int i = 0; i < 16; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            double ang = i * DX_PI / 8.0;

            // param_d[0]=中心X, [1]=中心Y, [2]=公転角度, [3]=公転半径,
            //         [4]=中心の進行方向, [5]=中心の速度
            pEnemyShot->param_d[0] = pEnemyShotSet->x;
            pEnemyShot->param_d[1] = pEnemyShotSet->y;
            pEnemyShot->param_d[2] = ang;
            pEnemyShot->param_d[3] = 18.0;
            pEnemyShot->param_d[4] = ang;
            pEnemyShot->param_d[5] = 1.1;

            pEnemyShot->x = pEnemyShot->param_d[0] + cos(ang) * 18.0;
            pEnemyShot->y = pEnemyShot->param_d[1] + sin(ang) * 18.0;
            pEnemyShot->muki = ang + DX_PI / 2.0;
            pEnemyShot->speed = 0.0; // 位置は公転計算で決めるため直接移動では使わない

            pEnemyShot->kind = img_enemyShotMediumOval[boubaColors[GetRand(2)]];

            pEnemyShot->param_i[0] = 1; // 種別: 1 = 衛星楕円

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // (3) 大玉 12個リング: 呼吸するように速度が変化する壁
        for (int i = 0; i < 12*2; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            double ang = i * DX_PI / 6.0/2 + 0.26; // 少しずらして中玉と重ならないように

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.55;

            // 大玉は黄・橙で大きく柔らかく
            pEnemyShot->kind = img_enemyShotLargeBall[(i % 2 == 0) ? 1 : 8];

            pEnemyShot->param_i[0] = 2; // 種別: 2 = 大玉
            pEnemyShot->param_d[0] = GetRand(628) / 100.0; // 呼吸位相

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // --- 毎フレームの移動 ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next; // 途中でリストを触らないが念のため保存

        if (pShot->param_i[0] == 0) {
            // 中玉: ゆっくり + sinでぷるぷる曲がる
            pShot->muki += sin(pEnemyShotSet->count * 0.06 + pShot->param_d[0]) * 0.018;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else if (pShot->param_i[0] == 1) {
            // 衛星楕円: 中心を前に進めつつ、周りを回る
            pShot->param_d[4] += sin(pEnemyShotSet->count * 0.06 + pShot->param_d[2]) * 0.018;
            pShot->param_d[0] += pShot->param_d[5] * cos(pShot->param_d[4]);
            pShot->param_d[1] += pShot->param_d[5] * sin(pShot->param_d[4]);
            pShot->param_d[2] += 0.08; // 公転速度
            pShot->x = pShot->param_d[0] + cos(pShot->param_d[2]) * pShot->param_d[3];
            pShot->y = pShot->param_d[1] + sin(pShot->param_d[2]) * pShot->param_d[3];
            pShot->muki = pShot->param_d[2] + DX_PI / 2.0;
        }
        else if (pShot->param_i[0] == 2) {
            // 大玉: 呼吸するように速度が 0.30 .. 0.80 で変化
            double sp = 0.55 + 0.25 * sin(pEnemyShotSet->count * 0.05 + pShot->param_d[0]);
            pShot->x += sp * cos(pShot->muki);
            pShot->y += sp * sin(pShot->muki);
        }

        pShot = pNext;
    }
}

// ----------------------------------------------------------------------------
// キキ: 「砕ける稲妻」
//  クナイ5-WAYが12フレームごとに直角に折れ曲がる (ジグザグ)
//  折れた頂点で鱗弾の火花を散らす + 菱形の星が中心に収束 + 短レーザーの刺突
//  曲線は使わない。全て直線と直角のみ。
// ----------------------------------------------------------------------------
static void ShotKiki(sEnemyShotSet* pEnemyShotSet)
{
    // --- 生成は count == 0 の1回だけ ---
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        // 寒色テーブル: 3:シアン, 4:青, 6:白
        const int kikiColors[3] = { 3, 4, 6 };

        // (1) クナイ (銃弾) 5-WAY: プレイヤー狙い + 扇状
        for (int i = -2*3; i <= 2*3; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki + i * 0.18/3;
            pEnemyShot->speed = 3.6; // 速い

            pEnemyShot->kind = img_enemyShotBullet[kikiColors[GetRand(2)]];

            pEnemyShot->param_i[0] = 0; // 種別: 0 = クナイ (ジグザグ)
            pEnemyShot->param_i[1] = (i % 2 == 0) ? 1 : -1; // 最初の折れ方向
            pEnemyShot->param_i[2] = 0; // 折れた回数 (火花は最初の2回だけ)

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // (2) 菱形の星 8個: 外側の円周から中心へ収束する
        for (int i = 0; i < 8*2; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            double ang = i * DX_PI / 4.0/2; // 45度ずつ = 星形・×形

            pEnemyShot->x = pEnemyShotSet->x + cos(ang) * 90.0;
            pEnemyShot->y = pEnemyShotSet->y + sin(ang) * 90.0;
            pEnemyShot->muki = ang + DX_PI; // 中心へ向かう
            pEnemyShot->speed = 2.8;
            pEnemyShot->margin = 240;

            pEnemyShot->kind = img_enemyShotDiamond[6]; // 白でギラつかせる

            pEnemyShot->param_i[0] = 1; // 種別: 1 = 菱形
            pEnemyShot->param_d[0] = ang;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // (3) 短レーザー 2本: プレイヤー方向を挟んで刺突
        for (int i = -1; i <= 1; i += 2) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki + i * 0.30;
            pEnemyShot->speed = 5.0; // 最速

            pEnemyShot->kind = img_enemyShotLaser[4]; // 青
            pEnemyShot->margin = 80;

            pEnemyShot->param_i[0] = 2; // 種別: 2 = 短レーザー

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // --- 毎フレームの移動 ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next;

        if (pShot->param_i[0] == 0) {
            // クナイ: 12フレームごとに90度直角に折れる
            if (pShot->count % 12 == 0 && pShot->count != 0) {
                pShot->muki += (DX_PI / 2.0) * (double)pShot->param_i[1];
                pShot->param_i[1] *= -1; // 次は逆方向に折れてジグザグに

                // 最初の2回だけ、折れた頂点から鱗弾の火花を2発散らす
                // (無制限に増やすとプール枯渇するため制限する)
                if (pShot->param_i[2] < 2) {
                    pShot->param_i[2]++;
                    for (int s = 0; s < 2; s++) {
                        sEnemyShot* pSpark = new sEnemyShot;
                        pSpark->x = pShot->x;
                        pSpark->y = pShot->y;
                        pSpark->muki = pShot->muki + (s == 0 ? 0.7 : -0.7);
                        pSpark->speed = 2.2;
                        pSpark->kind = img_enemyShotScale[3]; // シアン
                        pSpark->param_i[0] = 3; // 種別: 3 = 火花 (直進のみ)

                        pSpark->prev = pEnemyShotSet->pEnemyShotHead->prev;
                        pSpark->next = pEnemyShotSet->pEnemyShotHead;
                        pEnemyShotSet->pEnemyShotHead->prev->next = pSpark;
                        pEnemyShotSet->pEnemyShotHead->prev = pSpark;
                    }
                }
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            // 菱形 / 短レーザー / 火花 は直進のみ (キキは曲線を使わない)
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pNext;
    }
}

// ----------------------------------------------------------------------------
// 敵本体
//  ボス1 (ブーバ) : enemy.x, enemy.y  ... 左側
//  ボス2 (キキ)   : enemy.x2, enemy.y2 ... 右側
//  HPは2体で共用 (200から変更しない)
//  画面は 480x480
// ----------------------------------------------------------------------------
void EnemyPat_BoubaKikiEffect_MetaAI()
{
    static int mukiBouba;
    static int mukiKiki;
    static int shot_count_bouba;
    static int shot_count_kiki;

    if (count == 1) {
        enemy.x = 150.0;
        enemy.y = 50.0;
        enemy.x2 = 330.0;
        enemy.y2 = 50.0;
        enemy.maxHp = enemy.hp = 300; // 200から変更しないこと
        mukiBouba = 1;
        mukiKiki = -1;
        shot_count_bouba = 0;
        shot_count_kiki = 0;
    }
    else {
        // ブーバ: ゆっくり滑らかに移動 (sinで上下に呼吸)
        enemy.x += 0.6 * (double)mukiBouba;
        if (count % 180 == 0) mukiBouba *= -1; // 180Fごとにゆるやかに反転
        enemy.y = 50.0 + 8.0 * sin(count * 0.02);

        // キキ: 速く鋭く移動 (40Fごとに直角に反転するようなキレ)
        enemy.x2 += 1.8 * (double)mukiKiki;
        if (count % 40 == 0) mukiKiki *= -1;
        enemy.y2 = 50.0;
    }

    // --- ボス1: ブーバ 90Fごと ---
    if (count % 90 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBouba;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        // ブーバは全方位リングなので狙いは使わないが、仕様に合わせて一応設定
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count_bouba++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // --- ボス2: キキ 70Fごと (ブーバとずらして発射) ---
    if (count % 70 == 35) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKiki;
        pEnemyShotSet->x = enemy.x2;
        pEnemyShotSet->y = enemy.y2 + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count_kiki++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}