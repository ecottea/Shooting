#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：バスガス爆発
// バス形状の弾群が左からゆっくり右へ移動 → ガス漏れ → 中央付近で大爆発
static void ShotBusGasExplosion(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    //--------------------------------------------------
    // 初期化：バスの形成
    //--------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        // 予兆音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // バスの初期位置・速度（画面左外から右へ）
        double bus_x = -60.0;
        double bus_y = 220.0-100+GetRand(250);
        double bus_speed = 1.4-0.4 + GetRand(200) / 100.0;;
        double bus_muki = 0.0;          // 右方向

        // バス中心位置と速度をparamに保存
        pEnemyShotSet->param_d[0] = bus_x;   // center x
        pEnemyShotSet->param_d[1] = bus_y;   // center y
        pEnemyShotSet->param_d[2] = bus_speed;
        pEnemyShotSet->param_d[3] = bus_muki;
        pEnemyShotSet->param_i[0] = 0;       // phase 0:移動中  1:爆発後

        // ---- 車体（中玉・白） ----
        // 6列 x 3行 の長方形
        for (int iy = 0; iy < 3; iy++) {
            for (int ix = 0; ix < 6; ix++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = bus_x + (ix - 2.5) * 12.0;
                pEnemyShot->y = bus_y + (iy - 1.0) * 11.0;
                pEnemyShot->muki = bus_muki;
                pEnemyShot->speed = bus_speed;
                pEnemyShot->kind = img_enemyShotMediumBall[6]; // 白
                pEnemyShot->margin = 240;
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        // ---- 窓（小玉・シアン）上段に点在 ----
        for (int ix = 0; ix < 5; ix++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = bus_x + (ix - 2.0) * 12.0;
            pEnemyShot->y = bus_y - 12.0;
            pEnemyShot->muki = bus_muki;
            pEnemyShot->speed = bus_speed;
            pEnemyShot->kind = img_enemyShotSmallBall[3]; // シアン
            pEnemyShot->margin = 240;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---- タイヤ（中玉・黒） ----
        for (int i = 0; i < 2; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = bus_x + (i == 0 ? -22.0 : 22.0);
            pEnemyShot->y = bus_y + 22.0;
            pEnemyShot->muki = bus_muki;
            pEnemyShot->speed = bus_speed;
            pEnemyShot->kind = img_enemyShotMediumBall[7]; // 黒
            pEnemyShot->margin = 240;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    //--------------------------------------------------
    // 移動フェーズ（phase == 0）
    //--------------------------------------------------
    if (pEnemyShotSet->param_i[0] == 0) {
        // バス中心を更新
        pEnemyShotSet->param_d[0] += pEnemyShotSet->param_d[2] * cos(pEnemyShotSet->param_d[3]);
        pEnemyShotSet->param_d[1] += pEnemyShotSet->param_d[2] * sin(pEnemyShotSet->param_d[3]);

        // ガス漏れ（ある程度進んでから）
        if (pEnemyShotSet->count >= 40-30 && pEnemyShotSet->count < 160 && pEnemyShotSet->count % 5 == 0) {
            int gasNum = 1 + GetRand(1); // 1〜2発
            for (int g = 0; g < gasNum; g++) {
                pEnemyShot = new sEnemyShot;
                // 後部から漏れる
                pEnemyShot->x = pEnemyShotSet->param_d[0] - 38.0 + (GetRand(12) - 6);
                pEnemyShot->y = pEnemyShotSet->param_d[1] + (GetRand(16) - 8);
                // 下方向を中心に少しばらつかせる
                pEnemyShot->muki = DX_PI * 0.5 + (GetRand(70) - 35) / 180.0 * DX_PI;
                pEnemyShot->speed = 0.7 + GetRand(60) / 100.0;
                // 黄 or 緑の小玉
                pEnemyShot->kind = (GetRand(1) == 0) ? img_enemyShotSmallBall[1] : img_enemyShotSmallBall[2];
                pEnemyShot->margin = 240;
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        // 爆発直前の予兆音
        if (pEnemyShotSet->count == 145) {
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }

        // 爆発トリガー（時間 or 位置）
        if (pEnemyShotSet->count == 165 || pEnemyShotSet->param_d[0] > 260.0+200) {
            pEnemyShotSet->param_i[0] = 1; // 爆発フェーズへ

            // 爆発音
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

            double cx = pEnemyShotSet->param_d[0];
            double cy = pEnemyShotSet->param_d[1];

            // 既存のバス弾を爆発弾に変換（放射状に飛ばす）
            sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
            while (pShot != pEnemyShotSet->pEnemyShotHead) {
                double dx = pShot->x - cx;
                double dy = pShot->y - cy;
                double baseMuki = atan2(dy, dx);
                pShot->muki = baseMuki + (GetRand(50) - 25) / 180.0 * DX_PI;
                pShot->speed = 2.2 + GetRand(180) / 100.0;

                // 炎色に変更
                int col = GetRand(2);
                if (col == 0)      pShot->kind = img_enemyShotMediumBall[0]; // 赤
                else if (col == 1) pShot->kind = img_enemyShotMediumBall[8]; // 橙
                else               pShot->kind = img_enemyShotMediumBall[1]; // 黄

                pShot = pShot->next;
            }

            // 追加の爆発弾（中心から多方向）
            // 第1波：大玉・中玉の高速放射
            for (int i = 0; i < 32; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = cx;
                pEnemyShot->y = cy;
                pEnemyShot->muki = (i * 11.25 + (GetRand(8) - 4)) / 180.0 * DX_PI;
                pEnemyShot->speed = 3.0 + GetRand(120) / 100.0;
                int col = i % 3;
                if (col == 0)      pEnemyShot->kind = img_enemyShotLargeBall[0];      // 赤大玉
                else if (col == 1) pEnemyShot->kind = img_enemyShotMediumBall[8];     // 橙中玉
                else               pEnemyShot->kind = img_enemyShotMediumOval[1];     // 黄楕円
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }

            // 第2波：少し遅め・密度高めの炎弾
            for (int i = 0; i < 24; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = cx + (GetRand(20) - 10);
                pEnemyShot->y = cy + (GetRand(20) - 10);
                pEnemyShot->muki = (i * 15.0 + (GetRand(20) - 10)) / 180.0 * DX_PI;
                pEnemyShot->speed = 1.6 + GetRand(100) / 100.0;
                int col = GetRand(2);
                if (col == 0)      pEnemyShot->kind = img_enemyShotMediumBall[0];
                else if (col == 1) pEnemyShot->kind = img_enemyShotScale[8];          // 橙鱗弾
                else               pEnemyShot->kind = img_enemyShotSmallBall[1];
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }

            // 第3波：ゆっくり漂う残炎（小玉）
            for (int i = 0; i < 16; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = cx + (GetRand(40) - 20);
                pEnemyShot->y = cy + (GetRand(40) - 20);
                pEnemyShot->muki = GetRand(360) / 180.0 * DX_PI;
                pEnemyShot->speed = 0.5 + GetRand(60) / 100.0;
                pEnemyShot->kind = (GetRand(1) == 0) ? img_enemyShotSmallBall[0] : img_enemyShotSmallBall[8];
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    //--------------------------------------------------
    // 全弾の移動（毎フレーム）
    //--------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_BasuGasuBakuhatsu_Grok()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // 敵本体は上部で軽く左右に揺れる程度
        enemy.x = 240.0 + sin(count * 0.03) * 30.0;
    }

    // バスガス爆発パターンを1回だけ発生させる
    if (count % 120 == 30) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBusGasExplosion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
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
