// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 魔導算術陣・カウントダウン・オクターブ
// ============================================================

// 7セグメントのパーツ定義 (中心からの相対座標と向き)
// 0:上横, 1:右上縦, 2:右下縦, 3:下横, 4:左下縦, 5:左上縦, 6:中横
struct SegmentPart {
    double dx, dy;
    double muki;
};
static const SegmentPart segments[7] = {
    {  0.0, -40.0, 0.0           }, // 0
    { 30.0, -20.0, DX_PI / 2.0   }, // 1
    { 30.0,  20.0, DX_PI / 2.0   }, // 2
    {  0.0,  40.0, 0.0           }, // 3
    {-30.0,  20.0, DX_PI / 2.0   }, // 4
    {-30.0, -20.0, DX_PI / 2.0   }, // 5
    {  0.0,   0.0, 0.0           }  // 6
};

// 数字ごとの点灯パターン (bitmask: bit0=上横, bit1=右上縦... bit6=中横)
static const int digitPatterns[10] = {
    0b0111111, // 0
    0b0000110, // 1
    0b1011011, // 2
    0b1001111, // 3
    0b1100110, // 4
    0b1101101, // 5
    0b1111101, // 6
    0b0000111, // 7
    0b1111111, // 8
    0b1101111  // 9
};

// 弾幕パターン関数
static void ShotMagicSquare(sEnemyShotSet* pSet)
{
    int phase = pSet->param_i[0];
    int digit = pSet->param_i[1];
    int timer = pSet->param_i[2];
    int c = pSet->count;

    // 敵の現在位置に追従させる
    pSet->x = enemy.x;
    pSet->y = enemy.y;

    // ---------------------------------------------------------
    // フェーズ0: 展開 (0 ~ 60フレーム)
    // 円環の描画と、7セグメント数字「8」の空中組み立て
    // ---------------------------------------------------------
    if (phase == 0) {
        if (c == 0) {
            StopAndPlaySoundMem(sound_enemyCharge);
        }

        // 外周円環の生成 (15個の弾で五芒星を模した外枠を作る)
        if (c % 2 == 0 && c < 60) {
            int idx = c / 2;
            double angle = (idx / 15.0/2) * (2.0 * DX_PI);
            sEnemyShot* shot = new sEnemyShot;
            shot->x = pSet->x + cos(angle) * 90.0;
            shot->y = pSet->y + sin(angle) * 90.0;
            shot->muki = angle + DX_PI / 2.0;
            shot->speed = 0.0;

            // 5箇所を中玉(青)で五芒星の頂点に見立て、他を小玉(シアン)にする
            if (idx % 3 == 0) {
                shot->kind = img_enemyShotMediumBall[4]; // 4:青
                shot->param_d[4] = 1.0; // is_star_point フラグ
            }
            else {
                shot->kind = img_enemyShotSmallBall[3];  // 3:シアン
                shot->param_d[4] = 0.0;
            }
            // 脈動用の基準座標を保存
            shot->param_d[2] = shot->x;
            shot->param_d[3] = shot->y;
            shot->margin = 240;

            shot->prev = pSet->pEnemyShotHead->prev;
            shot->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = shot;
            pSet->pEnemyShotHead->prev = shot;
        }

        // 7セグメントパーツの生成 (c == 10 で中心に出現)
        if (c == 10) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
            for (int i = 0; i < 7; i++) {
                sEnemyShot* shot = new sEnemyShot;
                shot->x = pSet->x;
                shot->y = pSet->y;
                shot->muki = segments[i].muki;
                shot->speed = 0.0;
                shot->kind = img_enemyShotLaser[5]; // 5:マゼンタ (魔法陣色)

                // 目標座標と識別用フラグ
                shot->param_d[0] = pSet->x + segments[i].dx; // target_x
                shot->param_d[1] = pSet->y + segments[i].dy; // target_y
                shot->param_d[2] = 1.0; // is_segment フラグ
                shot->param_d[3] = (double)i; // segment index
                shot->margin = 240;

                shot->prev = pSet->pEnemyShotHead->prev;
                shot->next = pSet->pEnemyShotHead;
                pSet->pEnemyShotHead->prev->next = shot;
                pSet->pEnemyShotHead->prev = shot;
            }
        }

        // パーツの移動 (組み立て演出)
        if (c >= 10 && c < 50) {
            sEnemyShot* shot = pSet->pEnemyShotHead->next;
            while (shot != pSet->pEnemyShotHead) {
                if (shot->param_d[2] == 1.0) {
                    double tx = shot->param_d[0];
                    double ty = shot->param_d[1];
                    shot->x += (tx - shot->x) * 0.2;
                    shot->y += (ty - shot->y) * 0.2;
                }
                shot = shot->next;
            }
        }

        if (c == 60) {
            pSet->param_i[0] = 1; // フェーズ1へ
            pSet->param_i[2] = 0; // timer リセット
        }
    }
    // ---------------------------------------------------------
    // フェーズ1: カウントダウン (61 ~ 180フレーム)
    // 数字の切り替えと、魔方陣全体の脈動
    // ---------------------------------------------------------
    else if (phase == 1) {
        // 30フレームごとに数字をカウントダウン
        if (timer % 30 == 0 && timer > 0) {
            digit--;
            if (digit < 0) digit = 0;
            pSet->param_i[1] = digit;
            StopAndPlaySoundMem(sound_enemyShot_light);
        }

        // 脈動計算 (sin波で拡大・縮小)
        double pulse = 1.0 + sin(c * 0.15) * 0.08;
        int pattern = digitPatterns[digit];

        sEnemyShot* shot = pSet->pEnemyShotHead->next;
        while (shot != pSet->pEnemyShotHead) {
            if (shot->param_d[2] == 1.0) { // 7セグメントパーツ
                int idx = (int)shot->param_d[3];
                int is_on = (pattern >> idx) & 1;

                double tx = pSet->x + segments[idx].dx * pulse;
                double ty = pSet->y + segments[idx].dy * pulse;

                if (is_on) {
                    shot->kind = img_enemyShotLaser[5]; // マゼンタ (点灯)
                    shot->x += (tx - shot->x) * 0.3;
                    shot->y += (ty - shot->y) * 0.3;
                }
                else {
                    shot->kind = img_enemyShotLaser[7]; // 黒 (消灯)
                    // 消灯時は中心へ少し引き寄せて「縮こまる」演出
                    shot->x += (pSet->x - shot->x) * 0.15;
                    shot->y += (pSet->y - shot->y) * 0.15;
                }
            }
            else {
                // 円環の脈動
                double angle = atan2(shot->y - pSet->y, shot->x - pSet->x);
                double dist = 90.0 * pulse;
                shot->x = pSet->x + cos(angle) * dist;
                shot->y = pSet->y + sin(angle) * dist;
            }
            shot = shot->next;
        }

        // digitが0になり、さらに30フレーム経過したら崩壊へ
        if (digit == 0 && timer > 30) {
            pSet->param_i[0] = 2;
            pSet->param_i[2] = 0;
            StopAndPlaySoundMem(sound_enemyShot_extreme);
        }
        pSet->param_i[2]++;
    }
    // ---------------------------------------------------------
    // フェーズ2: 崩壊 (181フレーム ~ )
    // 魔方陣の解体。数字は自機狙いに、円環は螺旋拡散に。
    // ---------------------------------------------------------
    else if (phase == 2) {
        sEnemyShot* shot = pSet->pEnemyShotHead->next;
        while (shot != pSet->pEnemyShotHead) {
            if (shot->param_d[2] == 1.0) { // 7セグメントパーツ
                // 点灯していたものだけ攻撃化 (黒いものはそのまま消滅させる)
                if (shot->kind == img_enemyShotLaser[5]) {
                    shot->muki = atan2(player.y - shot->y, player.x - shot->x);
                    shot->speed = 3.5 + GetRand(100) / 50.0; // 3.5 ~ 4.5
                    shot->kind = img_enemyShotLaser[0]; // 0:赤 (攻撃色)
                    shot->param_d[2] = 2.0; // 通常移動モードへ移行
                }
            }
            else {
                // 円環の崩壊
                if (shot->param_d[4] == 1.0) {
                    // 五芒星の頂点(中玉)は放射状に高速拡散
                    shot->muki = atan2(shot->y - pSet->y, shot->x - pSet->x);
                    shot->speed = 4.5;
                    shot->kind = img_enemyShotMediumBall[0]; // 赤
                    shot->param_d[2] = 2.0;
                }
                else {
                    // それ以外(小玉)は螺旋状に拡散
                    double angle = atan2(shot->y - pSet->y, shot->x - pSet->x);
                    angle += 0.15/3; // 回転
                    double dist = 90.0 + timer * 3.0;
                    shot->x = pSet->x + cos(angle) * dist;
                    shot->y = pSet->y + sin(angle) * dist;
                    shot->kind = img_enemyShotSmallBall[8]; // 8:橙
                }
            }
            shot = shot->next;
        }
        pSet->param_i[2]++;
    }

    // 通常移動処理 (フェーズ2で速度が設定された弾用)
    sEnemyShot* shot = pSet->pEnemyShotHead->next;
    while (shot != pSet->pEnemyShotHead) {
        if (shot->param_d[2] == 2.0) {
            shot->x += shot->speed * cos(shot->muki);
            shot->y += shot->speed * sin(shot->muki);
        }
        shot = shot->next;
    }
}

// ============================================================
// 敵本体のパターン (AI作成用テンプレート)
// ============================================================
void EnemyPat_MagicSquare_Qwen()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0+100;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        // 敵の簡単な左右移動
        enemy.x += 0.8 * (double)muki;
        if (enemy.x > 400.0 || enemy.x < 80.0) {
            muki *= -1;
        }
    }

    if (count % 300 == 1) {
        // 弾幕セットの初期化
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotMagicSquare;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0.0;
        pSet->kind = 0;

        // param_i[0]: phase (0:展開, 1:カウントダウン, 2:崩壊)
        // param_i[1]: current_digit (初期値 8)
        // param_i[2]: timer
        pSet->param_i[0] = 0;
        pSet->param_i[1] = 8;
        pSet->param_i[2] = 0;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}