#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================================
//  鵺符「鵺的スネークショー」再現パターン
//  ファイル: enemyPat_Tmp.cpp (新規1ファイル)
//  前提: enemyPat_sampleForAI.cpp と同じプロジェクトで使うこと。
//        グローバル変数・画像・効果音・GetRand・DX_PI などはそちら側で定義済み。
//
//  【原作の仕組み / 調査メモ】
//  ・星蓮船Ex スペルカード106番、使用者:鵺。名前と位置のみ公式記録あり。
//  ・本質は「うねる曲射レーザー」。二次創作でも「波状パターンで曲射レーザーを撃つ」と再現される。
//  ・再現の核は「角速度を一定フレームごとに -1倍に反転させる」こと。
//    (Danmakufu チュートリアル: Snaking Lasers / Bullet Lines の考え方)
//
//  【このファイルでの再現方法】
//  ・へにょりレーザー専用素材は無いので、通常の敵弾を複数個並べて再現する。
//  ・1匹の蛇 = 1つの sEnemyShotSet。
//  ・蛇の頭(仮想ヘッド)が蛇行しながら前進し、その軌跡上に2フレームごとに
//    鱗弾を1個ずつ置いていく。置かれた弾はそれぞれ自分の角速度スケジュールで
//    さらに蛇行しながら前進するため、帯全体がうねって見える。
//  ・頭の角速度は set->count、体節の角速度は各弾の count を基準に反転する。
//    count 系はメインルーチンが自動で +1 する仕様なので、ここでは読むだけ。
//    (count / pEnemyShotSet->count / pEnemyShot->count を自前で増やさない)
//
//  【素材の選び方】
//  ・体節: 鱗弾(4.0x3.0) … 蛇の鱗の見た目に一番近く、細身で帯が作りやすい。
//  ・頭: 中玉(7.0x7.0) … 体節より一回り大きくして、蛇の進行方向を読めるようにする。
//  ・色: 緑(2) / 青(4) / シアン(3) を蛇ごとにローテーション。
//        鵺の青い尾・蛇のイメージに合わせ、赤・黄などは使わない。
//  ・効果音: sound_enemyShot_medium … 蛇1匹の生成時に1回だけ鳴らす。体節ごとには鳴らさない。
// ============================================================================

static void ShotSnake(sEnemyShotSet* pEnemyShotSet);

// 敵本体のパターン
void EnemyPat_NueSnakeShow_MetaAI()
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
        // サンプルと同じ左右の往復。蛇の発射起点が少し動く程度に留める。
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 75フレームに1匹、蛇を放つ。最初の30フレームは導入として空ける。
    if (count % 15 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnake;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        int idx = shot_count++; // 蛇ごとの番号。色と蛇行方向を決める。

        // 狙いは自機方向を基準に、蛇ごとに左右へ 0.35rad ほどずらす。
        // 真っ直ぐ自機狙いだけにすると全ての蛇が重なってしまうため。
        double dir = (idx % 2 == 0) ? 1.0 : -1.0;
        double aim = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        // GetRand(x) は 0〜x の x+1 種類を返すので、GetRand(20)-10 で -10〜+10度。
        double jitter = (GetRand(20) - 10) / 180.0 * DX_PI;
        pEnemyShotSet->muki = aim + dir * 0.35/10 + jitter;
        pEnemyShotSet->kind = idx;

        // --- 蛇ヘッド(仮想)の状態は Set の param に持つ ---
        // param_d[0]: ヘッド x
        // param_d[1]: ヘッド y
        // param_d[2]: ヘッドの向き(ラジアン)
        // param_d[3]: 角速度の大きさ [rad/frame]
        // param_d[4]: 弾速
        // param_i[0]: ここまでに置いた体節の数
        // param_i[1]: 蛇行の初期方向 (+1 / -1)
        pEnemyShotSet->param_d[0] = pEnemyShotSet->x;
        pEnemyShotSet->param_d[1] = pEnemyShotSet->y;
        pEnemyShotSet->param_d[2] = pEnemyShotSet->muki;
        pEnemyShotSet->param_d[3] = 0.045;
        pEnemyShotSet->param_d[4] = 2.2;
        pEnemyShotSet->param_i[0] = 0;
        pEnemyShotSet->param_i[1] = (dir > 0.0) ? 1 : -1;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}

// 弾幕: 鵺的スネークショー (1セット = 1匹の蛇)
static void ShotSnake(sEnemyShotSet* pEnemyShotSet)
{
    // ---- 定数 ----
    const double kSpeed = 2.2;        // 蛇の進行速度。ヘッドと体節で共通。
    const double kAngularVel = 0.045; // 角速度の大きさ [rad/frame]
    const int kHeadFlip = 30;         // ヘッドが蛇行方向を反転する間隔 [frame]
    const int kBodyFlip = 28;         // 体節が蛇行方向を反転する間隔 [frame]
    const int kSpawnInterval = 2;     // 体節を置く間隔 [frame]。2.2*2=4.4px間隔 ≒ 鱗弾の長さ4.0
    const int kMaxLen = 72;           // 1匹の体節数。72*4.4 ≒ 317px の蛇になる。

    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        // 蛇1匹につき1回だけ。体節ごとに鳴らすと連射音で埋まる。
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    // ---- 1. ヘッドを蛇行させながら前進させる ----
    // set->count はメインルーチンが自動で +1 するので読むだけ。
    int headPhase = (pEnemyShotSet->count / kHeadFlip) % 2;
    double headDir = (pEnemyShotSet->param_i[1] > 0) ? 1.0 : -1.0;
    double headW = kAngularVel * ((headPhase == 0) ? headDir : -headDir);

    pEnemyShotSet->param_d[2] += headW; // ヘッドの向き += 角速度
    pEnemyShotSet->param_d[0] += kSpeed * cos(pEnemyShotSet->param_d[2]);
    pEnemyShotSet->param_d[1] += kSpeed * sin(pEnemyShotSet->param_d[2]);

    // ---- 2. ヘッドの現在位置に体節を1個置く ----
    if (pEnemyShotSet->count % kSpawnInterval == 0 &&
        pEnemyShotSet->param_i[0] < kMaxLen) {

        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->param_d[0];
        pEnemyShot->y = pEnemyShotSet->param_d[1];
        pEnemyShot->muki = pEnemyShotSet->param_d[2];
        pEnemyShot->speed = kSpeed;

        // 体節は生まれた瞬間のヘッドの角速度を引き継ぎ、
        // 以後は自分の count を基準に反転していく。
        // これが「各体節が同じ蛇行パターンを時間差でなぞる」仕組み。
        pEnemyShot->param_d[1] = headW;
        pEnemyShot->param_i[0] = pEnemyShotSet->param_i[0]; // 0=頭、それ以外=体節

        // 弾の種類一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
        // 弾の色一覧:   0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
        // 実際には全て使うのではなく必要なものを抜粋して使用すること。
        // → 蛇ごとに緑/青/シアンをローテーション。頭だけ中玉、体は鱗弾。
        int color = 2; // 緑
        switch (pEnemyShotSet->kind % 3) {
        case 0: color = 2; break; // 緑
        case 1: color = 4; break; // 青
        case 2: color = 3; break; // シアン
        }
        if (pEnemyShot->param_i[0] == 0) {
            pEnemyShot->kind = img_enemyShotMediumBall[color]; // 頭
        }
        else {
            pEnemyShot->kind = img_enemyShotScale[color]; // 体節
        }

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        pEnemyShotSet->param_i[0]++; // 置いた数。count ではないので自前で増やしてよい。
    }

    // ---- 3. 全体節を、それぞれの蛇行で前進させる ----
    // 画面外の弾の消去はメインルーチンに任せる。ここでは消さない。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 各弾の count はメインルーチンが自動で +1 するので読むだけ。
        // 28フレームごとに角速度の符号を反転 = 蛇行。
        int phase = (pShot->count / kBodyFlip) % 2;
        double w = (phase == 0) ? pShot->param_d[1] : -pShot->param_d[1];

        pShot->muki += w;
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}