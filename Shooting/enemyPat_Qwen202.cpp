// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕パターン：黄金律の収縮と膨張（ペンローズ・インフレーション）
// ============================================================
static void ShotPenrose(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 予告音で展開の開始を知らせる
        StopAndPlaySoundMem(sound_enemyCharge);

        // 計算用の定数を param_d に格納しておく
        pEnemyShotSet->param_d[0] = 137.508 * DX_PI / 180.0; // 黄金角（ラジアン）
        pEnemyShotSet->param_d[1] = 72.0 * DX_PI / 180.0;    // 5回対称角度（72度）
    }

    int c = pEnemyShotSet->count;
    double golden_angle = pEnemyShotSet->param_d[0];
    double angle_5 = pEnemyShotSet->param_d[1];

    // --------------------------------------------------------
    // フェーズ1：骨組みの展開（5回対称性の提示）
    // 中楕円弾(10.5x7.0)を白(6)で使用。タイルの「面」を表現。
    // 黄金角ずつ回転位相をずらすことで、周期的でないうねりを生む。
    // --------------------------------------------------------
    if (c >= 0 && c < 120+60 && c % 15 == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        for (int i = 0; i < 5; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double base_muki = pEnemyShotSet->muki + i * angle_5;
            double rotate_offset = (c / 15) * golden_angle;

            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = base_muki + rotate_offset;
            pShot->speed = 1.5 + (i % 2) * 0.5; // 速度に差をつけて立体感を出す
            pShot->kind = img_enemyShotMediumOval[6]; // 白、中楕円弾

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // --------------------------------------------------------
    // フェーズ2：タイルの錯覚（Sun and Star パターンの形成）
    // 菱形弾(4.5x2.5)をシアン(3)で使用。タイルの「辺・骨組み」を表現。
    // 5方向に一直線に飛ばすことで、弾と弾の「隙間」に菱形が浮かび上がる。
    // --------------------------------------------------------
    if (c >= 60 && c < 180+60 && c % 20 == 0) {
        for (int i = 0; i < 5; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double base_muki = pEnemyShotSet->muki + i * angle_5;

            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = base_muki;
            pShot->speed = 3.0;
            pShot->kind = img_enemyShotDiamond[3]; // シアン、菱形弾

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // --------------------------------------------------------
    // フェーズ3：インフレーション（置き換えルールの発動）
    // 小玉(2.5x2.5)を橙(8)で使用。
    // さっきまで安全だった「隙間（黄金角の位置）」から弾を噴出させ、
    // 非周期パターンがより細かく分割されていく様子を表現する。
    // --------------------------------------------------------
    if (c >= 120 && c < 300+60 && c % 10 == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        for (int i = 0; i < 5; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            // 中楕円弾の隙間（黄金角ずらし）から発射
            double base_muki = pEnemyShotSet->muki + i * angle_5 + golden_angle;

            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->muki = base_muki;
            pShot->speed = 2.0 + (c - 120) * 0.02; // 時間経過で徐々に加速し、圧迫感を増す
            pShot->kind = img_enemyShotSmallBall[8]; // 橙、小玉

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // --------------------------------------------------------
    // フェーズ4：黄金螺旋の自機狙い
    // 鱗弾(4.0x3.0)をマゼンタ(5)で使用。
    // 自機狙い角度に黄金螺旋的なオフセットを加え、幾何学的な追尾を行う。
    // --------------------------------------------------------
    if (c >= 180 && c < 360+60 && c % 4 == 0) {
        sEnemyShot* pShot = new sEnemyShot;
        double target_muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        // 発射タイミングに応じて角度をずらし、螺旋軌道を描かせる
        double spiral_offset = (c - 180) * 0.15;

        pShot->x = pEnemyShotSet->x;
        pShot->y = pEnemyShotSet->y;
        pShot->muki = target_muki + spiral_offset;
        pShot->speed = 2.5;
        pShot->kind = img_enemyShotScale[5]; // マゼンタ、鱗弾

        pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
        pEnemyShotSet->pEnemyShotHead->prev = pShot;
    }

    // --------------------------------------------------------
    // 弾の移動処理
    // ※ count のインクリメントや画面外消去はメインルーチンで行われる仕様のため、
    //   ここでは座標更新のみを行う。
    // --------------------------------------------------------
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
void EnemyPat_PenroseTile_Qwen() // AI が作成する場合、名前は void EnemyPat_PenroseTile_Qwen() にすること。
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480。中央やや上から開始し、弾幕が画面全体に広がるようにする
        enemy.x = 240.0;
        enemy.y = 80.0+100;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 左右にゆっくりと往復移動。周期を長くして幾何学的な安定感を出す
        enemy.x += 0.5 * (double)muki;
        if (count % 180 == 90) muki *= -1;
    }

    // 360フレーム(約6秒)周期でペンローズ弾幕のセットを生成
    // 1つのセット内でフェーズ1〜4が完結し、美しい幾何学模様が展開・収束する
    if (count % 360 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPenrose;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // 初期向きは下向き(PI/2)を基準とし、そこから5回対称を展開する
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}