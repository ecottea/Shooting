// ============================================================
//  珠符「五爪龍の珠」風弾幕
//  敵本体: void EnemyPat_Gosoryu_Zai()
//
//  【基本パターンA】五芒星レーザー（長めの間隔で撃ち続ける）
//   ・1辺約300の線分5本で五芒星を構成し、ボスの位置から自機狙いで撃つ
//   ・5本の線分が広角5way（星の5方向）として放射状に配置される
//   ・線分1本 = 短レーザー(64x4)を5個並べて実現（間隔59、4*59+64=300）
//   ・五芒星の頂点5箇所には中玉を配置する
//   ・iセット目のj番目の五芒星は (i+j)%2 の向きに自転する
//   ・回転中に画面端で構成弾が消えて星が欠けるのを防ぐため margin は 240
//
//  【基本パターンB】小玉全方位弾（短めの間隔で撃ち続ける）
//   ・ボスの位置から小玉20wayのリングを発射し、ボレーごとに角度をずらして渦状に
//
//  【使用素材】（enemyPat_sampleForAI.cpp の素材一覧から抜粋）
//   ・弾種: 短レーザー（線分用）/ 中玉（頂点用）/ 小玉（全方位弾用）
//           ※大玉・銃弾・鱗弾・菱形弾・中楕円弾は不使用
//   ・色:   パターンAは黄(1)で統一（龍の珠＝金色）、パターンBは白(6)
//   ・音:   sound_enemyShot_heavy（A）/ sound_enemyShot_light（B）
//
//  ※ count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//    画面外弾の消去はメインルーチンが行う前提で実装している
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 定数
// ------------------------------------------------------------
// パターンA（五芒星）
static const int    PENTA_PER_SET = 5;     // 1セットで発射する五芒星の数
static const int    PENTA_INTERVAL = 60;    // 五芒星の発射間隔（フレーム）
static const int    PENTA_SET_INTERVAL = PENTA_PER_SET * PENTA_INTERVAL; // セット生成間隔(300)
static const int    PENTA_LASER_NUM = 5;     // 線分1本あたりのレーザー数
static const double PENTA_LASER_SPACING = 59.0;  // レーザーの配置間隔（4*59+64=300）
static const double PENTA_HALF_LEN = 150.0; // 線分の半長（全体で約300）
static const double PENTA_OMEGA = 0.04;  // 自転角速度（rad/フレーム）
static const double PENTA_SPEED = 2.5;   // 五芒星全体の移動速度

// パターンB（全方位弾）
static const int    OMNI_INTERVAL = 30;      // 発射間隔（フレーム）
static const int    OMNI_WAY = 20;      // 全方位弾のway数
static const double OMNI_ANGLE_STEP = 0.1;     // ボレーごとにずらす角度（rad）
static const double OMNI_SPEED_BASE = 2.3;     // 基本速度

// 五芒星のジオメトリ:
//   頂点5個は半径STAR_Rの円周上に72°間隔で並ぶ。
//   弦（線分）kは頂点kと頂点k+2を結び、その中点は「頂点k+1の方向にSTAR_Dだけ進んだ位置」。
//   よって各線分は、中点から線分方向に±150の範囲をレーザー5個で敷き詰めればよい。
static const int    STAR_ARMS = 5;
static const double STAR_R = PENTA_HALF_LEN / sin(DX_PI * 2.0 / STAR_ARMS); // 外接半径 ≈157.7
static const double STAR_D = STAR_R * cos(DX_PI * 2.0 / STAR_ARMS);         // 弦の中点までの距離 ≈48.7

// ------------------------------------------------------------
// リンクリスト操作ヘルパー（sampleForAI.cpp と同じ挿入処理）
// ------------------------------------------------------------
// 弾をセットの弾リスト末尾に追加
static void AddShot(sEnemyShotSet* pSet, sEnemyShot* pShot)
{
    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// 弾セットを生成して敵弾セットリストに追加
static sEnemyShotSet* MakeShotSet(sEnemyShotSet::PatternFunc func, double x, double y, int kind)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    return pEnemyShotSet;
}

// ------------------------------------------------------------
// 基本パターンA: 五芒星レーザー
// ------------------------------------------------------------
static void ShotPentagram(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // j番目の五芒星を発射（j = セット内の五芒星番号 0～PENTA_PER_SET-1）
    if (pEnemyShotSet->count % PENTA_INTERVAL == 0 &&
        pEnemyShotSet->count / PENTA_INTERVAL < PENTA_PER_SET) {

        int    j = pEnemyShotSet->count / PENTA_INTERVAL;
        // 発射時点のボス位置から自機狙い
        double aim = atan2(player.y - enemy.y, player.x - enemy.x);
        // (i+j)%2 で自転方向を決定（0:正方向＝画面上で時計回り / 1:負方向）
        double dir = (((pEnemyShotSet->kind + j) % 2) == 0) ? 1.0 : -1.0;
        double omega = dir * PENTA_OMEGA;
        double cvx = PENTA_SPEED * cos(aim); // 星中心の移動速度
        double cvy = PENTA_SPEED * sin(aim);

        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 5本の線分（弦kは頂点kと頂点k+2を結ぶ）
        for (int k = 0; k < STAR_ARMS; k++) {
            double beta = aim + DX_PI * 2.0 / STAR_ARMS * (k + 1); // 弦の中点方向＝頂点k+1の方向
            double theta = beta + DX_PI * 0.5;                      // 線分の向き
            double mx = STAR_D * cos(beta);
            double my = STAR_D * sin(beta);
            double ct = cos(theta);
            double st = sin(theta);

            for (int n = 0; n < PENTA_LASER_NUM; n++) {
                double s = (n - (PENTA_LASER_NUM - 1) / 2) * PENTA_LASER_SPACING; // -118,-59,0,+59,+118
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = enemy.x + mx + s * ct;
                pEnemyShot->y = enemy.y + my + s * st;
                pEnemyShot->muki = theta;
                pEnemyShot->speed = 0.0;                   // 位置は毎フレームparamから再計算するので0
                pEnemyShot->kind = img_enemyShotLaser[1]; // 黄
                // 自転・飛行中に画面外判定で消えないようmarginを拡大（仕様）
                pEnemyShot->margin = 240.0;

                // param_d の使い道（弾が自分の属する五芒星の状態を保持する）
                //   [0][1]: 星中心から見た初期オフセット  [2]: 線分の向き
                //   [3]: 自転角速度（符号付き）  [4][5]: 星中心の移動速度  [6][7]: 星中心の初期位置
                pEnemyShot->param_d[0] = mx + s * ct;
                pEnemyShot->param_d[1] = my + s * st;
                pEnemyShot->param_d[2] = theta;
                pEnemyShot->param_d[3] = omega;
                pEnemyShot->param_d[4] = cvx;
                pEnemyShot->param_d[5] = cvy;
                pEnemyShot->param_d[6] = enemy.x;
                pEnemyShot->param_d[7] = enemy.y;

                AddShot(pEnemyShotSet, pEnemyShot);
            }
        }

        // 頂点（星の突起5箇所）に中玉を配置
        for (int k = 0; k < STAR_ARMS; k++) {
            double ta = aim + DX_PI * 2.0 / STAR_ARMS * k;
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = enemy.x + STAR_R * cos(ta);
            pEnemyShot->y = enemy.y + STAR_R * sin(ta);
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotMediumBall[1]; // 黄
            pEnemyShot->margin = 240.0;

            pEnemyShot->param_d[0] = STAR_R * cos(ta);
            pEnemyShot->param_d[1] = STAR_R * sin(ta);
            pEnemyShot->param_d[2] = 0.0; // 中玉は円形なので向きは不使用
            pEnemyShot->param_d[3] = omega;
            pEnemyShot->param_d[4] = cvx;
            pEnemyShot->param_d[5] = cvy;
            pEnemyShot->param_d[6] = enemy.x;
            pEnemyShot->param_d[7] = enemy.y;

            AddShot(pEnemyShotSet, pEnemyShot);
        }
    }

    // 毎フレーム: 五芒星を剛体として自転させながら等速直進させる
    // 位置は「生成時の状態 + 経過フレームt(=pShot->count)」から完全に決定論的に再計算される
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double t = (double)pShot->count;
        double rot = pShot->param_d[3] * t;
        double c = cos(rot);
        double s = sin(rot);
        pShot->x = pShot->param_d[6] + pShot->param_d[4] * t
            + pShot->param_d[0] * c - pShot->param_d[1] * s;
        pShot->y = pShot->param_d[7] + pShot->param_d[5] * t
            + pShot->param_d[0] * s + pShot->param_d[1] * c;
        pShot->muki = pShot->param_d[2] + rot;
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 基本パターンB: 小玉全方位弾
// ------------------------------------------------------------
static void ShotOmni(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        for (int i = 0; i < OMNI_WAY; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // ボレーごとに少しずつ発射角度をずらして渦状に
            pEnemyShot->muki = DX_PI * 2.0 * i / OMNI_WAY + pEnemyShotSet->kind * OMNI_ANGLE_STEP;
            // GetRand(x)は0～xのx+1種類を返すので、速度は2.30～2.70の41通り
            pEnemyShot->speed = OMNI_SPEED_BASE + GetRand(40) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 白

            AddShot(pEnemyShotSet, pEnemyShot);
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
// 敵本体のパターン: 珠符「五爪龍の珠」
// ------------------------------------------------------------
void EnemyPat_Gosoryu_Zai()
{
    static int muki;
    static int pentaSetCount; // i: 五芒星のセット番号
    static int omniCount;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 25 * 60; // 200から変更しないこと
        muki = 1;
        pentaSetCount = 0;
        omniCount = 0;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x += 0.8 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }
    enemy.hp--;

    // パターンA: 五芒星セットを長めの間隔で生成（セット内で5個を60f間隔で発射）
    if (count % PENTA_SET_INTERVAL == 30) {
        MakeShotSet(ShotPentagram, enemy.x, enemy.y, pentaSetCount++);
    }

    // パターンB: 全方位弾を短めの間隔で生成
    if (count % OMNI_INTERVAL == 15) {
        MakeShotSet(ShotOmni, enemy.x, enemy.y + 10.0, omniCount++);
    }
}
