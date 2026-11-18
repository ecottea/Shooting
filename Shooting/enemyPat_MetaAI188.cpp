#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 大観覧車「廻天輪」
// 画面いっぱい (480x480) の観覧車を敵弾だけで表現する
// 専用素材なし / 敵弾のみでフレーム・スポーク・ゴンドラを組む
//
// 仕様メモ:
//  - count, pEnemyShotSet->count, pEnemyShot->count のインクリメントは
//    メインルーチン側で行うため、ここでは絶対にインクリメントしない
//  - 画面外の弾の消去もメインルーチン側 (margin=20.0 で判定)
//  - GetRand(x) は 0〜x の x+1 種類を返す。ここでは再現性を優先し
//    基本的に GetRand を使わず決定的な角度で配置する
//  - 1サイクル = 1440フレーム (60fps換算で24秒) でループする
// ============================================================

static const double FERRIS_CX = 240.0;  // 観覧車中心 x (画面中央)
static const double FERRIS_CY = 240.0;  // 観覧車中心 y (画面中央)
static const double FERRIS_R = 225.0;  // 観覧車半径 (画面いっぱい: 240±225 = 15〜465)
static const int    FERRIS_CYCLE = 1440; // 1周のフレーム数

// フェーズ: 0〜479:ゆっくり時計回り / 480〜959:停止+ゴンドラ落下 / 960〜1439:高速逆回転
// 終了時に角度が -2π になるよう速度を調整し、次サイクルへの継ぎ目でスナップしない

static double FerrisWheelAngle(int t)
{
    if (t < 480) {
        return t * 0.006; // 0 -> 2.88 rad (約165度)
    }
    if (t < 960) {
        return 2.88; // 停止
    }
    // 2.88 -> 2.88 - (2π + 2.88) = -2π まで高速逆回転
    const double phase3Speed = -(2.0 * DX_PI + 2.88) / 480.0; // 約 -0.01909 rad/f
    return 2.88 + (t - 960) * phase3Speed;
}

// ゴンドラの吊り下げ支点 (外周上の点) を求める
static void GondolaAttach(int idx, double wheelAngle, double* outX, double* outY)
{
    double a = idx * DX_PI / 4.0 + wheelAngle;
    *outX = FERRIS_CX + FERRIS_R * cos(a);
    *outY = FERRIS_CY + FERRIS_R * sin(a);
}

// ------------------------------------------------------------
// 共通ヘルパー: 弾セット生成と弾追加
// ------------------------------------------------------------
static sEnemyShotSet* CreateEnemyShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = muki;
    pSet->kind = 0;
    pSet->alive = 600;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

static sEnemyShot* AddEnemyShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->margin = 20.0;
    for (int i = 0; i < 16; i++) {
        pShot->param_i[i] = 0;
        pShot->param_d[i] = 0.0;
    }

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// ------------------------------------------------------------
// 観覧車本体: フレーム + スポーク + ゴンドラ + ハブ
// 素材選定:
//  - フレーム: 中玉(7.0x7.0) 青 [img_enemyShotMediumBall[4]] … 輪郭が太く見え、60発で円に見える
//  - スポーク: 短レーザー(64.0x4.0) シアン [img_enemyShotLaser[3]] … 64の長さで支柱らしく、mukiで放射状に向けられる
//  - ハブ: 大玉(20.0x20.0) 赤 [img_enemyShotLargeBall[0]] … 中心の軸として目立つ
//  - ゴンドラ吊り紐: 小玉(2.5x2.5) 白 [img_enemyShotSmallBall[6]] … 細い紐に見える
//  - ゴンドラ本体(カゴ): 中楕円弾(10.5x7.0) マゼンタ [img_enemyShotMediumOval[5]] … 横長2発でカゴの横幅を出す
//  - 乗客: 中玉(7.0x7.0) 黄 [img_enemyShotMediumBall[1]] … カゴの中で目立つ
//  ※ 銃弾・鱗弾・菱形弾は今回は使わない (針状でスポークと混ざるため)
// ------------------------------------------------------------
// param_i[0] カテゴリ: 0=フレーム, 1=スポーク, 2=吊り紐, 3=カゴ, 4=乗客, 5=ハブ
// param_i[1] インデックス: フレーム 0-59 / スポーク・ゴンドラ 0-7
// param_i[2] サブ: スポーク 0-2 (半径位置) / 吊り紐 0-1 / カゴ 0=左,1=右
// param_d[0] 基準角度 / param_d[1] 基準半径 (スポークのみ)
// ------------------------------------------------------------
static void ShotWheel(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // --- フレーム: 円周上に60発 ---
        for (int i = 0; i < 60; i++) {
            double base = i * 2.0 * DX_PI / 60.0;
            double x = FERRIS_CX + FERRIS_R * cos(base);
            double y = FERRIS_CY + FERRIS_R * sin(base);
            sEnemyShot* p = AddEnemyShot(pEnemyShotSet, x, y, 0.0, 0.0, img_enemyShotMediumBall[4]);
            p->param_i[0] = 0;
            p->param_i[1] = i;
            p->param_d[0] = base;
        }
        // --- スポーク: 8本 × 3本の短レーザー (半径 45/115/185) ---
        const double spokeR[3] = { 45.0, 115.0, 185.0 };
        for (int s = 0; s < 8; s++) {
            double base = s * DX_PI / 4.0;
            for (int k = 0; k < 3; k++) {
                double x = FERRIS_CX + spokeR[k] * cos(base);
                double y = FERRIS_CY + spokeR[k] * sin(base);
                sEnemyShot* p = AddEnemyShot(pEnemyShotSet, x, y, base, 0.0, img_enemyShotLaser[3]);
                p->param_i[0] = 1;
                p->param_i[1] = s;
                p->param_i[2] = k;
                p->param_d[0] = base;
                p->param_d[1] = spokeR[k];
            }
        }
        // --- ゴンドラ: 8台 × 5発 = 40発 ---
        for (int g = 0; g < 8; g++) {
            double base = g * DX_PI / 4.0;
            double ax = FERRIS_CX + FERRIS_R * cos(base);
            double ay = FERRIS_CY + FERRIS_R * sin(base);
            // 吊り紐 2発 (下方向に 8, 16)
            for (int k = 0; k < 2; k++) {
                double dy = (k == 0) ? 8.0 : 16.0;
                sEnemyShot* p = AddEnemyShot(pEnemyShotSet, ax, ay + dy, 0.0, 0.0, img_enemyShotSmallBall[6]);
                p->param_i[0] = 2;
                p->param_i[1] = g;
                p->param_i[2] = k;
                p->param_d[0] = base;
            }
            // カゴ 2発 (左右に -6 / +6, 下方向に 26) 横長楕円でカゴに見せる
            for (int k = 0; k < 2; k++) {
                double dx = (k == 0) ? -6.0 : 6.0;
                sEnemyShot* p = AddEnemyShot(pEnemyShotSet, ax + dx, ay + 26.0, 0.0, 0.0, img_enemyShotMediumOval[5]);
                p->param_i[0] = 3;
                p->param_i[1] = g;
                p->param_i[2] = k;
                p->param_d[0] = base;
            }
            // 乗客 1発 (カゴ中央)
            sEnemyShot* p = AddEnemyShot(pEnemyShotSet, ax, ay + 26.0, 0.0, 0.0, img_enemyShotMediumBall[1]);
            p->param_i[0] = 4;
            p->param_i[1] = g;
            p->param_d[0] = base;
        }
        // --- ハブ 1発 ---
        sEnemyShot* pHub = AddEnemyShot(pEnemyShotSet, FERRIS_CX, FERRIS_CY, 0.0, 0.0, img_enemyShotLargeBall[0]);
        pHub->param_i[0] = 5;
    }

    // --- 毎フレームの位置更新 (speedではなく角度から再計算) ---
    int t = (count - 1-15) % FERRIS_CYCLE;
    double wheelAngle = FerrisWheelAngle(t);

    // フェーズ3: スポーク伸長 (最大 +18)
    double spokeExt = 0.0;
    if (t >= 960) {
        spokeExt = (t - 960) / 480.0 * 18.0;
    }

    // フェーズ2: ゴンドラ 0番と4番が落下する
    // dropT 60〜140 で落下 (fall = 0.02 * d^2, 最大128)
    // 140で爆発 (EnemyPat_FerrisWheel_MetaAI側で生成) と同時に元の位置へ戻る = 補充されたように見える
    double fall0 = 0.0, fall4 = 0.0;
    if (t >= 480 && t < 960) {
        int dropT = t - 480;
        if (dropT >= 60 && dropT < 140) {
            double d = (double)(dropT - 60);
            double f = 0.02 * d * d; // dropT=140で128、画面外消去(500)に入る前に戻す
            fall0 = f;
            fall4 = f;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int cat = pShot->param_i[0];
        int idx = pShot->param_i[1];
        int sub = pShot->param_i[2];
        double base = pShot->param_d[0];
        double rad = pShot->param_d[1];

        if (cat == 0) {
            // フレーム: 外周を回転
            double a = base + wheelAngle;
            pShot->x = FERRIS_CX + FERRIS_R * cos(a);
            pShot->y = FERRIS_CY + FERRIS_R * sin(a);
            pShot->muki = a;
        }
        else if (cat == 1) {
            // スポーク: 中心から放射状、フェーズ3で外へ伸びる
            double a = base + wheelAngle;
            double r = rad + spokeExt;
            pShot->x = FERRIS_CX + r * cos(a);
            pShot->y = FERRIS_CY + r * sin(a);
            pShot->muki = a; // レーザーを放射方向に向ける
        }
        else if (cat == 2 || cat == 3 || cat == 4) {
            // ゴンドラ: 支点は回転するが、本体は常に下を向く (重力で垂れる)
            double a = base + wheelAngle;
            double ax = FERRIS_CX + FERRIS_R * cos(a);
            double ay = FERRIS_CY + FERRIS_R * sin(a);
            double dx = 0.0, dy = 0.0;
            if (cat == 2) {
                dx = 0.0;
                dy = (sub == 0) ? 8.0 : 16.0;
            }
            else if (cat == 3) {
                dx = (sub == 0) ? -6.0 : 6.0;
                dy = 26.0;
            }
            else {
                dx = 0.0;
                dy = 26.0;
            }
            double fall = 0.0;
            if (idx == 0) fall = fall0;
            else if (idx == 4) fall = fall4;
            pShot->x = ax + dx;
            pShot->y = ay + dy + fall;
            pShot->muki = 0.0; // カゴは常に水平
        }
        else if (cat == 5) {
            pShot->x = FERRIS_CX;
            pShot->y = FERRIS_CY;
        }

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// ゴンドラからの狙撃弾 (フェーズ1)
// ------------------------------------------------------------
static void ShotGondolaAimed(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 中玉 赤で乗客が撃ったように見せる
        AddEnemyShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
            pEnemyShotSet->muki, 3.0, img_enemyShotMediumBall[0]);
    }
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// ゴンドラ落下後の爆発 (フェーズ2)
// ------------------------------------------------------------
static void ShotGondolaBurst(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 小玉 橙 8方向
        for (int i = 0; i < 8*100; i++) {
            double muki = i * DX_PI / 4.0/100;
            AddEnemyShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                muki, 2.2-1+i%20*0.1, img_enemyShotSmallBall[8]);
        }
    }
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// ハブからの放射弾 (フェーズ3)
// ------------------------------------------------------------
static void ShotHubRadial(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 小玉 シアン 12方向
        for (int i = 0; i < 12; i++) {
            double muki = i * DX_PI / 6.0;
            AddEnemyShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                muki, 2.0, img_enemyShotSmallBall[3]);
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
// 敵本体のパターン
// ============================================================
void EnemyPat_FerrisWheel_MetaAI()
{
    static bool wheelSpawned = false;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = FERRIS_CX;
        enemy.y = FERRIS_CY;
        enemy.maxHp = enemy.hp = 150; // 200から変更しないこと
        wheelSpawned = false;
    }

    // 観覧車の中心に固定 (動かさない)
    enemy.x = FERRIS_CX;
    enemy.y = FERRIS_CY;

    // 観覧車本体は1サイクル通して1セットだけ生成し、使い回す
    if (!wheelSpawned&&count>15) {
        wheelSpawned = true;
        sEnemyShotSet* pWheel = CreateEnemyShotSet(ShotWheel, FERRIS_CX, FERRIS_CY, 0.0);
        pWheel->alive = 1000000; // サイクル中ずっと残す
    }

    int t = (count - 1-15) % FERRIS_CYCLE;

    // --- フェーズ1 (t=0〜479): 頂点のゴンドラが60Fごとに狙撃 ---
    if (t < 480 && t % 20 == 0) {
        double wheelAngle = FerrisWheelAngle(t);
        // 頂点 (-π/2) に最も近いゴンドラを探す
        int best = 0;
        double bestDiff = 1e9;
        for (int i = 0; i < 8; i++) {
            double a = i * DX_PI / 4.0 + wheelAngle;
            double diff = a - (-DX_PI / 2.0);
            while (diff > DX_PI) diff -= 2.0 * DX_PI;
            while (diff < -DX_PI) diff += 2.0 * DX_PI;
            double ad = (diff < 0.0) ? -diff : diff;
            if (ad < bestDiff) {
                bestDiff = ad;
                best = i;
            }
        }
        double ax = 0.0, ay = 0.0;
        GondolaAttach(best, wheelAngle, &ax, &ay);
        double gx = ax;
        double gy = ay + 26.0; // 乗客位置
        double muki = atan2(player.y - gy, player.x - gx);
        CreateEnemyShotSet(ShotGondolaAimed, gx, gy, muki);
    }

    // --- フェーズ2 (t=620 = 480+140): 落下ゴンドラ2台が爆発 ---
    if (t == 620) {
        double wheelAngle = FerrisWheelAngle(t);
        double fall = 0.02 * 80.0 * 80.0; // 128.0 (ShotWheel側と一致)
        const int dropIdx[2] = { 0, 4 };
        for (int k = 0; k < 2; k++) {
            double ax = 0.0, ay = 0.0;
            GondolaAttach(dropIdx[k], wheelAngle, &ax, &ay);
            double gx = ax;
            double gy = ay + 26.0 + fall;
            CreateEnemyShotSet(ShotGondolaBurst, gx, gy, 0.0);
        }
    }

    // --- フェーズ3 (t=960〜1439): 90Fごとにハブから放射 ---
    if (t >= 960 && t % 45 == 0) {
        CreateEnemyShotSet(ShotHubRadial, FERRIS_CX, FERRIS_CY, 0.0);
    }
}