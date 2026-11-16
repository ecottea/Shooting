// enemyPat_tmp.cpp
// 弾幕：珠符「五爪龍の珠」（ダブルスポイラー）
//
// 基本パターンA（240F間隔・長め）：
//   一辺300の五芒星5個を、ボス位置から自機狙い±60°の広角5wayで発射。
//   iセット目のj番目の星は (i+j)%2 の方向に自転（0:右回り 1:左回り）。
//   辺＝短レーザー12本（長さ64を25px間隔で配置し隙間なし）、頂点＝中玉。
//   星が画面外にかかっても欠けないよう margin=240。
// 基本パターンB（30F間隔・短め）：
//   ボス位置から小玉の全方位2重リング（16way×2、位相は撃つたびに回転）。
//
// 注意：count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//       画面外弾の消去はメインルーチン側で行う（このファイルでは行わない）。
//       GetRand 不使用＝完全決定的でリプレイ再現性あり。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 基本パターンA：五芒星（並進＋自転）
// ------------------------------------------------------------
static void ShotPentagram(sEnemyShotSet* pEnemyShotSet)
{
    const double STAR_SPEED = 1.3;    // 星中心の移動速さ
    const double ROT_SPEED = 0.012;  // 自転の速さ[rad/F]（約0.69°/F）
    const int    LASER_N = 12;     // 1辺あたりのレーザー本数（300/12=25px間隔＜長さ64）

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 一辺300の五芒星 → 外接円半径 R = 300 / (2*sin72°) ≈ 157.7
        const double R = 300.0 / (2.0 * sin(DX_PI * 0.4));

        // 星を構成する1発を追加（ローカル座標 lx,ly は自転前の星中心基準）
        auto addStarShot = [&](double dir, double rotSpd, double lx, double ly, double muki0, int kind) {
            sEnemyShot* p = new sEnemyShot;
            p->x = pEnemyShotSet->x + lx;
            p->y = pEnemyShotSet->y + ly;
            p->muki = muki0;
            p->speed = 0.0;          // 位置は下の更新ループで直接計算するため未使用
            p->kind = kind;
            p->margin = 240.0;       // 画面外でも星が欠けないように（指定値）
            p->param_d[0] = pEnemyShotSet->x; // 星中心の初期x
            p->param_d[1] = pEnemyShotSet->y; // 星中心の初期y
            p->param_d[2] = dir;              // 星中心の移動方向
            p->param_d[3] = STAR_SPEED;       // 星中心の移動速さ
            p->param_d[4] = lx;               // 自転前ローカルx
            p->param_d[5] = ly;               // 自転前ローカルy
            p->param_d[6] = rotSpd;           // 符号付き自転速度
            p->param_d[7] = muki0;            // 弾の基準向き（レーザーの軸）
            p->prev = pEnemyShotSet->pEnemyShotHead->prev;
            p->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = p;
            pEnemyShotSet->pEnemyShotHead->prev = p;
        };

        for (int j = 0; j < 5; j++) {
            // 自機狙いの広角5way（±60°、30°刻み）
            const double dir = pEnemyShotSet->muki + (j - 2) * (DX_PI / 6.0)*1.5;

            // iセット目のj番目：(i+j)%2 で自転方向（i = pEnemyShotSet->kind）
            const int    parity = (pEnemyShotSet->kind + j) % 2;
            const double rotSpd = (parity == 0 ? 1.0 : -1.0) * ROT_SPEED;
            const int laserCol = (parity == 0 ? 3 : 5);  // 右回り:シアン / 左回り:マゼンタ

            // 星ごとに初期位相を36°ずつずらす
            const double base = pEnemyShotSet->muki + j * (DX_PI / 5.0);

            // 頂点のローカル座標（72°刻み）
            double vx[5], vy[5];
            for (int k = 0; k < 5; k++) {
                double a = base + k * (DX_PI * 2.0 / 5.0);
                vx[k] = R * cos(a);
                vy[k] = R * sin(a);
            }

            for (int k = 0; k < 5; k++) {
                // 頂点の中玉（白＝珠）
                addStarShot(dir, rotSpd, vx[k], vy[k],
                    base + k * (DX_PI * 2.0 / 5.0), img_enemyShotMediumBall[6]);

                // 辺 k→(k+2)%5 をレーザー12本で構成（頂点間を等間隔に埋める）
                const int k2 = (k + 2) % 5;
                const double lm = atan2(vy[k2] - vy[k], vx[k2] - vx[k]); // 辺の軸方向
                for (int m = 0; m < LASER_N; m++) {
                    double f = (m + 0.5) / LASER_N;
                    addStarShot(dir, rotSpd,
                        vx[k] + (vx[k2] - vx[k]) * f,
                        vy[k] + (vy[k2] - vy[k]) * f,
                        lm, img_enemyShotLaser[laserCol]);
                }
            }
        }
    }

    // 毎フレーム更新：t = 弾の年齢（count はメインルーチンが+1）から
    // 「中心の等速直線運動」＋「中心まわりの自転」を閉形式で計算（累積誤差なし）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double t = (double)pShot->count;
        double cx = pShot->param_d[0] + pShot->param_d[3] * t * cos(pShot->param_d[2]);
        double cy = pShot->param_d[1] + pShot->param_d[3] * t * sin(pShot->param_d[2]);
        double rot = pShot->param_d[6] * t;
        double c = cos(rot), s = sin(rot);
        pShot->x = cx + pShot->param_d[4] * c - pShot->param_d[5] * s;
        pShot->y = cy + pShot->param_d[4] * s + pShot->param_d[5] * c;
        pShot->muki = pShot->param_d[7] + rot; // レーザーの軸も星と一緒に回す
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 基本パターンB：小玉の全方位2重リング
// ------------------------------------------------------------
static void ShotSmallRing(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        const int    N = 16;
        const double base = pEnemyShotSet->kind * 0.4; // 撃つたびに位相を回転させる

        for (int layer = 0; layer < 2; layer++) {
            const double spd = (layer == 0 ? 2.2 : 1.5);
            const double ofs = base + layer * (DX_PI / N); // 2重目は半ステップずらす
            for (int i = 0; i < N; i++) {
                sEnemyShot* p = new sEnemyShot;
                p->x = pEnemyShotSet->x;
                p->y = pEnemyShotSet->y;
                p->muki = ofs + i * (DX_PI * 2.0 / N);
                p->speed = spd;
                p->kind = img_enemyShotSmallBall[0]; // 赤い小玉
                // margin は既定値(20)のまま

                p->prev = pEnemyShotSet->pEnemyShotHead->prev;
                p->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = p;
                pEnemyShotSet->pEnemyShotHead->prev = p;
            }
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
// 敵本体：珠符「五爪龍の珠」
// ------------------------------------------------------------
void EnemyPat_Gosoryu_Qwen()
{
    static int muki;
    static int star_count; // 五芒星セットの通し番号 i
    static int ring_count; // 全方位弾セットの通し番号

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 120.0; // 星（半径約158）が画面上部におおむね収まる高さ
        enemy.maxHp = enemy.hp = 200; // 200から変更しない
        muki = 1;
        star_count = 0;
        ring_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 基本パターンA：長めの間隔（240F）で五芒星を撃ち続ける
    if (count % 240 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPentagram;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = star_count++; // 自転方向の parity 判定に使う
        pEnemyShotSet->alive = 1500;        // margin240で画面外に長く残るため存在保証は長めに

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 基本パターンB：短めの間隔（30F）で全方位弾を撃ち続ける（Aと発射Fを分散）
    if (count % 30 == 15) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSmallRing;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0; // 全方位なので狙いは不要
        pEnemyShotSet->kind = ring_count++; // リング位相の回転に使う

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}