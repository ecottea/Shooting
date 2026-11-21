#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  ブーメラン弾幕：リターンブーメラン
//
//  ■ 素材の選び方（enemyPat_sampleForAI.cpp の一覧から）
//  ・弾の種類と半径：小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、
//    銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、
//    中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
//  ・弾の色：0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
//
//  ブーメラン本体は「V字の形」が命なので、選定はこうした：
//  ・中楕円弾(橙) … 中心の関節。V字の頂点で、塊の芯になる
//  ・鱗弾(橙)     … 腕の部分。4.0x3.0と小さく尖っていて、刃が並んだように見える
//  ・菱形弾(黄)   … 両端の先端だけ色と形を変えて、刃先だと分かるようにする
//  ・使わなかったもの：
//    大玉は20.0x20.0で大きすぎてV字が潰れる、
//    短レーザーは64.0x4.0で長すぎてV字が作れない、
//    小玉・中玉だけだと丸の集まりにしか見えないため不採用。
//    軌跡用の小玉も、今回は回転で十分にブーメランらしく見えるため省略した。
//
//  ■ 動き（pEnemyShotSet->count がメインルーチンで自動で+1されるのを利用）
//  ・0〜69F   ：往路。斜めに投げられ、ゆるくカーブしながら進む
//  ・70〜89F  ：折り返し。減速しながら大きく向きを変える
//  ・90〜149F ：復路。折り返し時に決めた自機の少し後ろの点を狙って戻る
//  ・150F     ：分裂。V字が崩れて、3方向に分かれた狙撃弾になる
//
//  ■ 仕様メモ
//  ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメント、
//    画面外の弾の消去はメインルーチン側で行うため、このファイルでは行わない。
//  ・GetRand(x) は 0〜x の x+1 種類を返す。ここでは乱数を使わず、
//    shot_count の偶奇で左右を交互に投げることで再現性を保っている。
// ============================================================

// ブーメラン1つ分の子弾のローカル座標（V字）
//  apex(0,0) を先頭に、後ろ側に2本の腕が広がる
//  X: 進行方向（マイナス側が後ろ）、Y: 横方向
static const double BOOMERANG_OFF_X[7] = { 0.0, -9.0, -18.0, -27.0, -9.0, -18.0, -27.0 };
static const double BOOMERANG_OFF_Y[7] = { 0.0, -7.0, -14.0, -21.0,  7.0,  14.0,  21.0 };

// sEnemyShotSet->param の使い方
//  param_d[0] : 回転角 spin（ブーメラン全体の回転）
//  param_d[1] : 現在の速さ speed
//  param_d[2] : 復路の狙う点 x（70Fで自機位置から決める）
//  param_d[3] : 復路の狙う点 y
//  param_i[0] : 分裂済みか 0=未分裂(隊形維持) / 1=分裂済み(各弾が独立)
//  param_i[1] : カーブ方向 1=右回り / -1=左回り（EnemyPat_Boomerang_MetaAI が設定）
//
// sEnemyShot->param の使い方
//  param_d[0] : ローカル座標 offX（隊形維持時に使う）
//  param_d[1] : ローカル座標 offY
static void ShotBoomerang(sEnemyShotSet* pEnemyShotSet)
{
    // ---------- 初回だけ：ブーメラン本体を7発で生成 ----------
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium,
        // sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // spin の初期値は進行方向に合わせる。ここから回転し始める
        pEnemyShotSet->param_d[0] = pEnemyShotSet->muki;
        pEnemyShotSet->param_d[1] = 2.6; // 初速
        pEnemyShotSet->param_i[0] = 0;   // 未分裂

        for (int i = 0; i < 7; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->param_d[0] = BOOMERANG_OFF_X[i];
            pEnemyShot->param_d[1] = BOOMERANG_OFF_Y[i];

            // 中心・腕・先端で素材を変える
            if (i == 0) {
                // 中心：中楕円弾・橙(8)
                pEnemyShot->kind = img_enemyShotMediumOval[8];
            }
            else if (i == 3 || i == 6) {
                // 両端の先端：菱形弾・黄(1)で刃先を強調
                pEnemyShot->kind = img_enemyShotDiamond[1];
            }
            else {
                // 腕：鱗弾・橙(8)
                pEnemyShot->kind = img_enemyShotScale[8];
            }

            // 初期位置は中心 + 回転済みオフセット
            // （このフレームの後半の隊形更新でも同じ位置に揃え直される）
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->param_d[0];
            pEnemyShot->speed = 0.0;
            pEnemyShot->margin = 240;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    const int cnt = pEnemyShotSet->count;
    int curveDir = pEnemyShotSet->param_i[1];
    if (curveDir == 0) curveDir = 1;

    // ---------- 分裂済み：各弾が独立して直進 ----------
    if (pEnemyShotSet->param_i[0] == 1) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
        return;
    }

    // ---------- 未分裂：ブーメランとして隊形を維持 ----------
    // 70Fで復路の狙う点を1回だけ決める
    if (cnt == 70) {
        // 真っ直ぐ自機を狙うのではなく、少し後ろ・少し外側を狙う
        // ＝「避けたはずなのに後ろから戻ってくる」感じになる
        pEnemyShotSet->param_d[2] = player.x + curveDir * 50.0;
        pEnemyShotSet->param_d[3] = player.y - 30.0;
    }

    if (cnt < 70) {
        // 往路：ゆるくカーブしながら進む
        pEnemyShotSet->muki += curveDir * 0.012;
        pEnemyShotSet->param_d[1] = 2.6;
    }
    else if (cnt < 90) {
        // 折り返し：減速して大きく向きを変える
        pEnemyShotSet->muki += curveDir * 0.085;
        pEnemyShotSet->param_d[1] = 1.2;
    }
    else if (cnt < 150) {
        // 復路：狙う点へ少しずつ向きを合わせながら加速
        double targetAngle = atan2(pEnemyShotSet->param_d[3] - pEnemyShotSet->y,
            pEnemyShotSet->param_d[2] - pEnemyShotSet->x);
        double diff = targetAngle - pEnemyShotSet->muki;
        while (diff > DX_PI)  diff -= 2.0 * DX_PI;
        while (diff < -DX_PI) diff += 2.0 * DX_PI;

        const double maxTurn = 0.06;
        if (diff > maxTurn)       pEnemyShotSet->muki += maxTurn;
        else if (diff < -maxTurn) pEnemyShotSet->muki -= maxTurn;
        else                      pEnemyShotSet->muki = targetAngle;

        // 3.4 まで徐々に加速
        pEnemyShotSet->param_d[1] += (3.4 - pEnemyShotSet->param_d[1]) * 0.05;
    }

    // 中心を進める
    const double speed = pEnemyShotSet->param_d[1];
    pEnemyShotSet->x += speed * cos(pEnemyShotSet->muki);
    pEnemyShotSet->y += speed * sin(pEnemyShotSet->muki);

    // ブーメラン全体を回転させる（約1周/35F）
    pEnemyShotSet->param_d[0] += 0.18;
    const double spin = pEnemyShotSet->param_d[0];
    const double cosSpin = cos(spin);
    const double sinSpin = sin(spin);

    // 子弾を「中心 + 回転済みオフセット」に配置し直す
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double offX = pShot->param_d[0];
        double offY = pShot->param_d[1];
        pShot->x = pEnemyShotSet->x + offX * cosSpin - offY * sinSpin;
        pShot->y = pEnemyShotSet->y + offX * sinSpin + offY * cosSpin;
        // 弾の絵自体も隊形と一緒に回転させる
        pShot->muki = spin;
        pShot = pShot->next;
    }

    // ---------- 150F：分裂 ----------
    if (cnt == 150) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        pEnemyShotSet->param_i[0] = 1; // 以後は各弾が独立

        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            double offY = pShot->param_d[1];
            // 上側の腕は左へ、下側の腕は右へ、中心は真っ直ぐ
            double diverge = 0.0;
            if (offY < 0.0)      diverge = -0.32;
            else if (offY > 0.0) diverge = 0.32;
            else                 diverge = 0.0;

            pShot->muki = pEnemyShotSet->muki + diverge;
            pShot->speed = 3.0;
            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_Boomerang_MetaAI() // AI が作成する場合、名前は void EnemyPat_Boomerang_MetaAI() にすること。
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
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 90Fに1回、左右交互にブーメランを投げる
    // 1.5秒間隔なら、画面上に最大で2〜3個のブーメランが残る程度で適度な密度になる
    if (count % 90 == 1) {
        for (int i = -3; i <= 3; i++) {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotBoomerang;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 10.0;

            // 真っ直ぐ自機を狙わず、少し外して投げる。
            // 往路のカーブと組み合わさって、ブーメランらしい弧を描く
            double baseMuki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
            int dir = (shot_count % 2 == 0) ? 1 : -1;
            pEnemyShotSet->muki = baseMuki + dir * 0.35 + i * 0.5;
            pEnemyShotSet->kind = shot_count;

            // カーブ方向を ShotBoomerang へ渡す
            pEnemyShotSet->param_i[1] = dir;

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
        shot_count++;
    }
}