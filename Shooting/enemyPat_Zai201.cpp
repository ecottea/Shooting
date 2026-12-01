// enemyPat_bowling.cpp
// 弾幕パターン：ボウリング弾幕「ストライク・レーン」
//
// 【構成】1サイクル480フレームのループ
//   (1) ピン設置   : 中玉＋小玉の2発で1本のピンを作り、1-2-3-4の三角形に10本設置
//   (2) 構え       : ボスが投球位置へ移動、チャージ音
//   (3) 投球       : 大玉のボール＋公転小玉3発（回転演出）＋残像でレーンを転がる
//   (4) ストライク : ボール消滅→リング弾24発＋ピンが放射状に飛散（摩擦で減速後、下へ流れる）
//                    左右の隅ピン（7番・10番相当）は倒れず残る＝スプリット
//   (5) スペア     : 残ピンが自機狙い弾を撃ちつつ、2投目のボールがフック軌道で残ピンを片付ける
//
// 【使用素材】
//   弾種: 小玉 / 中玉 / 大玉 のみ（他は不使用）
//   色  : 0:赤(ピンの首・リング) 1:黄(リング) 3:シアン(2投目リング) 4:青(ボール・残像)
//         5:マゼンタ(自機狙い) 6:白(ピン本体・公転小玉)
//   音  : sound_enemyCharge / sound_enemyShot_heavy / sound_enemyShot_extreme / sound_enemyShot_light
//
// 【仕様上の前提】
//   ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントはメインルーチン側で行われる
//     （本ファイルでは読み取りのみ。自分で管理するタイマーは param_i を使う）
//   ・画面外に出た弾の消去はメインルーチン側で行われる
//     （本ファイルで delete するのは残像の寿命切れとインパクト時のボールなど画面内で消したい弾のみ）
//   ・GetRand(x) は 0 以上 x 以下（x+1種類）を返す。全ての乱数使用箇所はこの前提で設計
//
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ===== 調整用定数 =====
static const int    BOWLING_CYCLE = 480*2/3;    // 1サイクルのフレーム数（ピン設置→投球→ストライク→スペア）
static const int    PIN_NUM = 10;     // ピンの本数
static const double PIN_OFF_X[10] = { 0.0, -12.0,  12.0, -24.0,   0.0,  24.0, -36.0, -12.0,  12.0,  36.0 }; // レーン中心からの相対X
static const double PIN_ROW_Y[10] = { 130.0, 154.0, 154.0, 178.0, 178.0, 178.0, 202.0, 202.0, 202.0, 202.0 };      // 各ピンのY
static const int    PIN_SURV_L = 6;      // 1投目で倒さず残す左隅ピン（7番相当）
static const int    PIN_SURV_R = 9;      // 同じく右隅ピン（10番相当）→ 7-10スプリット
static const double PIN_HEAD_GAP = 8.0;    // ピン本体と首（小玉）の縦間隔
static const double PIN_GLIDE_FRAMES = 30.0; // ピン設置アニメの長さ
static const double BALL1_Y = 122.0;  // 1投目インパクト判定Y（1番ピンの首の高さ）
static const double BALL2_Y = 192.0;  // 2投目インパクト判定Y（残ピンの首の高さ）
static const double BALL_SPEED1 = 2.4;    // 1投目の落下速度
static const double BALL_SPEED2 = 2.0;    // 2投目の落下速度
static const double ORBIT_RADIUS = 13.0;   // ボール周回小玉の半径
static const double ORBIT_SPEED = 0.15;   // 周回角速度（rad/フレーム）
static const int    TRAIL_LIFE = 12;     // 残像の寿命（フレーム）
static const double AIM_SPEED = 1.3;    // ピンの自機狙い弾の速度
static const double SWEEP_SPEED = 2.0;    // 散乱後に画面下へ流れる速度

// ===== 弾の役割タグ（sEnemyShot::param_i[0]） =====
static const int TAG_PIN_BODY = 1;  // ピン本体（中玉・白）
static const int TAG_PIN_HEAD = 2;  // ピンの首（小玉・赤）
static const int TAG_BALL = 3;  // ボール本体（大玉・青）
static const int TAG_ORBIT = 4;  // ボール周回小玉（公転演出）
static const int TAG_RING = 5;  // インパクトのリング弾
static const int TAG_AIMED = 6;  // ピンからの自機狙い弾
static const int TAG_TRAIL = 7;  // ボールの残像

// ピンの状態（sEnemyShot::param_i[1]）
//   0=設置中（ボスから定位置へ移動） 1=待機（揺れ＋自機狙い弾）
//   2=散乱（初速＋摩擦）             3=流れ（画面下へ抜けてメイン側で消去）

// ============================================================
//  ユーティリティ
// ============================================================

// 弾をセットの連結リスト末尾に追加してポインタを返す
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pSet->pEnemyShotHead->prev;
    pEnemyShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pEnemyShot;
    pSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// 弾をリストから外して消去（プールに返却）
static void RemoveShot(sEnemyShot* pEnemyShot)
{
    pEnemyShot->prev->next = pEnemyShot->next;
    pEnemyShot->next->prev = pEnemyShot->prev;
    delete pEnemyShot;
}

// 0..1 を滑らかに補間（ピン設置・ボールのフック軌道に使用）
static double SmoothStep(double t)
{
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    return t * t * (3.0 - 2.0 * t);
}

// ============================================================
//  生成系
// ============================================================

// ピン1本＝本体（中玉・白）＋首（小玉・赤）の2発。
// ボスの手元に出現し、定位置へ滑らせて設置する。
static void SpawnPin(sEnemyShotSet* pSet, int idx)
{
    double tx = pSet->param_d[0] + PIN_OFF_X[idx];   // 目標X（レーン中心＋オフセット）
    double ty = PIN_ROW_Y[idx];                       // 目標Y
    double sx = enemy.x;                              // 出発点＝ボスの手元
    double sy = enemy.y + 12.0;

    // 本体
    sEnemyShot* pBody = AddShot(pSet, sx, sy, DX_PI * 0.5, 0.0, img_enemyShotMediumBall[6]);
    pBody->param_i[0] = TAG_PIN_BODY;
    pBody->param_i[1] = 0;              // 状態：設置中
    pBody->param_i[2] = idx;            // ピン番号
    pBody->param_i[3] = 6 + idx * 4;    // 自機狙い弾クールダウン初期値（番号が遅いほど後）

    pBody->param_i[4] = 90;             // 散乱時の摩擦（%/フレーム）
    pBody->param_d[0] = tx;             // 目標X
    pBody->param_d[1] = ty;             // 目標Y
    pBody->param_d[2] = 0.0;            // 散乱速度X
    pBody->param_d[3] = 0.0;            // 散乱速度Y
    pBody->param_d[4] = sx;             // 出発X
    pBody->param_d[5] = sy;             // 出発Y

    // 首（本体の PIN_HEAD_GAP px 上）
    sEnemyShot* pHead = AddShot(pSet, sx, sy - PIN_HEAD_GAP, DX_PI * 0.5, 0.0, img_enemyShotSmallBall[0]);
    pHead->param_i[0] = TAG_PIN_HEAD;
    pHead->param_i[1] = 0;
    pHead->param_i[2] = idx;
    pHead->param_i[3] = 6 + idx * 4;
    pHead->param_i[4] = 90;
    pHead->param_d[0] = tx;
    pHead->param_d[1] = ty - PIN_HEAD_GAP;
    pHead->param_d[2] = 0.0;
    pHead->param_d[3] = 0.0;
    pHead->param_d[4] = sx;
    pHead->param_d[5] = sy - PIN_HEAD_GAP;
}

// ボール＝大玉本体＋公転小玉3発。second==false で1投目、true でスペアの2投目。
// y は等速落下、x はスムーズステップで目標Xへ寄る＝フックのかかった軌道。
static void SpawnBall(sEnemyShotSet* pSet, bool second)
{
    double sx = enemy.x;
    double sy = enemy.y + 8.0;
    double tx, vy, fallY;

    if (!second) {
        tx = pSet->param_d[0];          // レーン中心（1番ピン）を狙う
        fallY = BALL1_Y;
        vy = BALL_SPEED1;
    }
    else {
        // 投球位置が左なら左の残ピン、右なら右の残ピンを狙う
        tx = (pSet->param_d[1] < pSet->param_d[0]) ? pSet->param_d[0] + PIN_OFF_X[PIN_SURV_L]
            : pSet->param_d[0] + PIN_OFF_X[PIN_SURV_R];
        fallY = BALL2_Y;
        vy = BALL_SPEED2;
    }
    double frames = (fallY - sy) / vy;  // インパクトまでのフレーム数

    sEnemyShot* pBall = AddShot(pSet, sx, sy, DX_PI * 0.5, vy, img_enemyShotLargeBall[4]);
    pBall->param_i[0] = TAG_BALL;
    pBall->param_d[0] = sx;             // 開始X
    pBall->param_d[2] = frames;         // 目標到達フレーム数
    pBall->param_d[3] = tx;             // 目標X
    pBall->param_d[4] = vy;             // 落下速度

    // 公転する小玉3発＝転がる回転の演出
    for (int k = 0; k < 3; k++) {
        sEnemyShot* pOrbit = AddShot(pSet, sx, sy, DX_PI * 0.5, 0.0, img_enemyShotSmallBall[6]);
        pOrbit->param_i[0] = TAG_ORBIT;
        pOrbit->param_d[4] = DX_PI * 2.0 * k / 3.0;   // 周回位相
    }

    StopAndPlaySoundMem(sound_enemyShot_heavy);
}

// ============================================================
//  インパクト演出
// ============================================================

// インパクト1（ストライク）：リング弾＋ピン散乱。左右隅ピンは残す。
static void DoImpactStrike(sEnemyShotSet* pSet)
{
    double ix = pSet->param_d[6];
    double iy = pSet->param_d[7];

    StopAndPlaySoundMem(sound_enemyShot_extreme);

    // 衝撃波のリング（24発・赤と黄を交互に）
    for (int k = 0; k < 24*5; k++) for(int j=0;j<3;j++){
        double ang = DX_PI * 2.0 * k / 24.0/5 + (GetRand(16) - 8) * 0.012;   // ±8 × 0.012 ≈ ±5.5度のゆらぎ
        sEnemyShot* pRing = AddShot(pSet, ix, iy, ang, 2.6 + GetRand(80) / 100.0+j,   // 2.6〜3.4
            img_enemyShotSmallBall[(k % 2 == 0) ? 0 : 1]);
        pRing->param_i[0] = TAG_RING;
    }

    // ピンの飛散方向を先に決める（本体と首が同じ速度で飛ぶ＝1本として飛ぶ）。
    // 向きはインパクト地点→ピン定位置の放射方向。左右隅ピンは対象外。
    double svx[PIN_NUM], svy[PIN_NUM];
    for (int i = 0; i < PIN_NUM; i++) {
        svx[i] = 0.0;
        svy[i] = 0.0;
        if (i == PIN_SURV_L || i == PIN_SURV_R) continue;
        double px = pSet->param_d[0] + PIN_OFF_X[i];
        double py = PIN_ROW_Y[i];
        double ang = atan2(py - iy, px - ix) + (GetRand(30) - 15) / 180.0 * DX_PI;  // ±15度のゆらぎ
        double sp = 2.5 + GetRand(250) / 100.0;                                     // 2.5〜5.0
        svx[i] = sp * cos(ang);
        svy[i] = sp * sin(ang);
    }

    // 立っているピンを散乱状態へ
    for (sEnemyShot* p = pSet->pEnemyShotHead->next; p != pSet->pEnemyShotHead; p = p->next) {
        if ((p->param_i[0] == TAG_PIN_BODY || p->param_i[0] == TAG_PIN_HEAD) && p->param_i[1] == 1) {
            int idx = p->param_i[2];
            if (idx == PIN_SURV_L || idx == PIN_SURV_R) continue;
            p->param_i[1] = 2;
            p->param_i[4] = 90;             // 摩擦：強め（減速してからゆっくり流れる）
            p->param_d[2] = svx[idx];
            p->param_d[3] = svy[idx];
        }
    }

    pSet->param_i[6] = 2;   // 残ピンのみ射撃再開（スペアフェーズ）
}

// インパクト2（スペア）：小さめのリング＋残ピンを散らして片付ける
static void DoImpactSpare(sEnemyShotSet* pSet)
{
    double ix = pSet->param_d[6];
    double iy = pSet->param_d[7];

    StopAndPlaySoundMem(sound_enemyShot_extreme);

    // リング（12発・シアン）
    for (int k = 0; k < 12*5; k++) for(int j=0;j<2;j++){
        double ang = DX_PI * 2.0 * k / 12.0/5 + (GetRand(16) - 8) * 0.012;
        sEnemyShot* pRing = AddShot(pSet, ix, iy, ang, 2.4 + GetRand(60) / 100.0+j,   // 2.4〜3.0
            img_enemyShotSmallBall[3]);
        pRing->param_i[0] = TAG_RING;
    }

    // 残ピン（本体＋首）の飛散方向をピン番号単位で決める
    double svx[PIN_NUM], svy[PIN_NUM];
    for (int i = 0; i < PIN_NUM; i++) {
        svx[i] = 0.0;
        svy[i] = 0.0;
        if (i != PIN_SURV_L && i != PIN_SURV_R) continue;
        double px = pSet->param_d[0] + PIN_OFF_X[i];
        double py = PIN_ROW_Y[i];
        double ang = atan2(py - iy, px - ix) + (GetRand(30) - 15) / 180.0 * DX_PI;
        double sp = 4.0 + GetRand(250) / 100.0;    // 4.0〜6.5（画面外まで流す）
        svx[i] = sp * cos(ang);
        svy[i] = sp * sin(ang);
    }

    for (sEnemyShot* p = pSet->pEnemyShotHead->next; p != pSet->pEnemyShotHead; p = p->next) {
        if ((p->param_i[0] == TAG_PIN_BODY || p->param_i[0] == TAG_PIN_HEAD) && p->param_i[1] == 1) {
            int idx = p->param_i[2];
            p->param_i[1] = 2;
            p->param_i[4] = 97;             // 摩擦：弱め（速度を保ったまま画面外へ流れてメイン側で消去）
            p->param_d[2] = svx[idx];
            p->param_d[3] = svy[idx];
        }
    }

    pSet->param_i[6] = 0;   // 全射撃停止
}

// ============================================================
//  ボウリング1サイクル分の弾セット
// ============================================================
// param_i[0]=ピン設置カウンタ  [1]=1投目フラグ  [2]=インパクト1フラグ  [3]=2投目フラグ
// param_i[4]=インパクト2フラグ [5]=チャージ音フラグ
// param_i[6]=ピン射撃モード(0:禁止 1:投球前 2:スペア中 9:撃破後掃除済み)
// param_i[7]=インパクト1処理済み [8]=インパクト2処理済み
// param_d[0]=レーン中心X  [1]=投球位置X  [6],[7]=インパクト座標  [8],[9]=ボール現在座標
static void ShotBowlingLane(sEnemyShotSet* pEnemyShotSet)
{
    const int c = pEnemyShotSet->count;

    // ---- ピン設置（6フレームに1本、10本まで。カウンタ方式なので開始フレームの揺らぎに強い） ----
    while (pEnemyShotSet->param_i[0] < PIN_NUM && c >= pEnemyShotSet->param_i[0] * 6 && enemy.hp > 0) {
        SpawnPin(pEnemyShotSet, pEnemyShotSet->param_i[0]);
        pEnemyShotSet->param_i[0]++;
    }

    // ---- ピンからの自機狙い弾の許可 ----
    if (c >= 40 && c < 96 && pEnemyShotSet->param_i[6] == 0) pEnemyShotSet->param_i[6] = 1;  // 設置後〜投球直前
    if (c >= 96 && pEnemyShotSet->param_i[6] == 1) pEnemyShotSet->param_i[6] = 0;            // 投球の構えでは沈黙（公平性）

    // ---- 構えのチャージ音 ----
    if (c >= 100 && pEnemyShotSet->param_i[5] == 0 && enemy.hp > 0) {
        pEnemyShotSet->param_i[5] = 1;
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // ---- 1投目（ボスは投球位置で静止しているので enemy.x から撃つ） ----
    if (pEnemyShotSet->param_i[1] == 0 && c >= 126 && c <= 134 && enemy.hp > 0) {
        pEnemyShotSet->param_i[1] = 1;
        SpawnBall(pEnemyShotSet, false);
    }

    // ---- 2投目（ストライク後、残ピンへ） ----
    if (pEnemyShotSet->param_i[3] == 0 && pEnemyShotSet->param_i[2] == 1 &&
        c >= 225 && c <= 235 && enemy.hp > 0) {
        pEnemyShotSet->param_i[3] = 1;
        SpawnBall(pEnemyShotSet, true);
    }

    // ---- 弾の更新 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next;   // ループ中に消去する場合に備えて先に保存

        switch (pShot->param_i[0]) {
        case TAG_PIN_BODY:
        case TAG_PIN_HEAD:
        {
            int st = pShot->param_i[1];
            if (st == 0) {
                // 設置中：ボスの手元から定位置へスムーズに移動
                double t = SmoothStep(pShot->count / PIN_GLIDE_FRAMES);
                pShot->x = pShot->param_d[4] + (pShot->param_d[0] - pShot->param_d[4]) * t;
                pShot->y = pShot->param_d[5] + (pShot->param_d[1] - pShot->param_d[5]) * t;
                if (pShot->count >= (int)PIN_GLIDE_FRAMES) {
                    pShot->param_i[1] = 1;
                }
            }
            else if (st == 1) {
                // 待機：わずかに揺れて自機狙い弾を撃つ
                pShot->x = pShot->param_d[0];
                pShot->y = pShot->param_d[1] + sin(pShot->count * 0.12) * 1.5;
                if (pEnemyShotSet->param_i[6] == 1 || pEnemyShotSet->param_i[6] == 2) {
                    if (pShot->param_i[3] > 0) {
                        pShot->param_i[3]--;   // 自前タイマーなのでここで操作してよい
                    }
                    else {
                        pShot->param_i[3] = 60 + GetRand(40);   // 60〜100フレーム後に再射撃
                        double ang = atan2(player.y - pShot->y, player.x - pShot->x);
                        sEnemyShot* pAim = AddShot(pEnemyShotSet, pShot->x, pShot->y, ang, AIM_SPEED,
                            img_enemyShotSmallBall[5]);
                        pAim->param_i[0] = TAG_AIMED;
                        StopAndPlaySoundMem(sound_enemyShot_light);
                    }
                }
            }
            else if (st == 2) {
                // 散乱：初速＋摩擦で減速
                pShot->x += pShot->param_d[2];
                pShot->y += pShot->param_d[3];
                double fr = pShot->param_i[4] / 100.0;
                pShot->param_d[2] *= fr;
                pShot->param_d[3] *= fr;
                if (pShot->param_d[2] * pShot->param_d[2] + pShot->param_d[3] * pShot->param_d[3] < 0.25) {
                    // ほぼ止まったら画面下へ流れて消える（消去はメインルーチン側）
                    pShot->param_i[1] = 3;
                    pShot->param_d[2] = 0.0;
                    pShot->param_d[3] = SWEEP_SPEED;
                }
            }
            else {
                // 流れ：等速で画面下へ
                pShot->x += pShot->param_d[2];
                pShot->y += pShot->param_d[3];
            }
            break;
        }
        case TAG_BALL:
        {
            // y は等速落下、x はスムーズステップで目標Xへ＝フックのかかった軌道
            double t = pShot->count / pShot->param_d[2];
            double targetX = pShot->param_d[0] + (pShot->param_d[3] - pShot->param_d[0]) * SmoothStep(t);
            double dx = targetX - pShot->x;
            pShot->x = targetX;
            pShot->y += pShot->param_d[4];
            pShot->muki = atan2(pShot->param_d[4], dx);                       // 表示用の向き
            pShot->speed = sqrt(dx * dx + pShot->param_d[4] * pShot->param_d[4]);

            // ボール位置を記録（残像の発生元）
            pEnemyShotSet->param_d[8] = pShot->x;
            pEnemyShotSet->param_d[9] = pShot->y;

            // インパクト判定（1投目／2投目で判定Yが違う）
            bool second = (pEnemyShotSet->param_i[2] == 1);
            double trigY = second ? BALL2_Y : BALL1_Y;
            if (pShot->y >= trigY) {
                pEnemyShotSet->param_d[6] = pShot->x;   // インパクト座標を記録
                pEnemyShotSet->param_d[7] = pShot->y;
                if (second) pEnemyShotSet->param_i[4] = 1;
                else        pEnemyShotSet->param_i[2] = 1;
                RemoveShot(pShot);                       // ボールはここで消滅（画面内での消去はこちらの責務）
            }
            break;
        }
        case TAG_ORBIT:
        {
            // ボール本体を探して周回位置に乗せる（本体が消えたら自分も消える）
            sEnemyShot* pBall = NULL;
            for (sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next; p != pEnemyShotSet->pEnemyShotHead; p = p->next) {
                if (p->param_i[0] == TAG_BALL) {
                    pBall = p;
                    break;
                }
            }
            if (pBall == NULL) {
                RemoveShot(pShot);
                break;
            }
            double ang = pShot->param_d[4] + pShot->count * ORBIT_SPEED;
            pShot->x = pBall->x + cos(ang) * ORBIT_RADIUS;
            pShot->y = pBall->y + sin(ang) * ORBIT_RADIUS;
            break;
        }
        case TAG_TRAIL:
            // 残像：その場に留まり、寿命が来たら消える
            if (pShot->count > TRAIL_LIFE) RemoveShot(pShot);
            break;
        default:
            // リング弾・自機狙い弾など：等速直線移動
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            break;
        }

        pShot = pNext;
    }

    // ---- ボールの残像（飛行中のみ3フレームに1個） ----
    bool ballFlying = (pEnemyShotSet->param_i[1] == 1 && pEnemyShotSet->param_i[2] == 0) ||
        (pEnemyShotSet->param_i[3] == 1 && pEnemyShotSet->param_i[4] == 0);
    if (ballFlying && c % 3 == 0 && pEnemyShotSet->param_d[8] > 0.0) {
        sEnemyShot* pTrail = AddShot(pEnemyShotSet, pEnemyShotSet->param_d[8], pEnemyShotSet->param_d[9],
            DX_PI * 0.5, 0.0, img_enemyShotSmallBall[4]);
        pTrail->param_i[0] = TAG_TRAIL;
    }

    // ---- インパクト処理（弾ループ内でフラグが立ったら直後に演出へ） ----
    if (pEnemyShotSet->param_i[2] == 1 && pEnemyShotSet->param_i[7] == 0) {
        pEnemyShotSet->param_i[7] = 1;
        DoImpactStrike(pEnemyShotSet);
    }
    if (pEnemyShotSet->param_i[4] == 1 && pEnemyShotSet->param_i[8] == 0) {
        pEnemyShotSet->param_i[8] = 1;
        DoImpactSpare(pEnemyShotSet);
    }

    // ---- ボス撃破後の掃除：立っているピンを静かに流して画面を空ける ----
    if (enemy.hp <= 0 && pEnemyShotSet->param_i[6] != 9) {
        pEnemyShotSet->param_i[6] = 9;
        for (sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next; p != pEnemyShotSet->pEnemyShotHead; p = p->next) {
            if ((p->param_i[0] == TAG_PIN_BODY || p->param_i[0] == TAG_PIN_HEAD) && p->param_i[1] == 1) {
                p->param_i[1] = 3;
                p->param_d[2] = 0.0;
                p->param_d[3] = SWEEP_SPEED;
            }
        }
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_Bowling_Zai()
{
    static int laneCenterX;   // レーン（ピン配置）の中心X
    static int throwX;        // 投球位置X

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    int cyc = (count - 1) % BOWLING_CYCLE;

    if (cyc == 0 && enemy.hp > 0) {
        // サイクルごとにレーン位置と投球位置を決め直す
        laneCenterX = 200 + GetRand(80);              // 200〜280
        throwX = laneCenterX + GetRand(120) - 60;     // レーン中心±60
        if (throwX < 150) throwX = 150;
        if (throwX > 330) throwX = 330;

        // このサイクルの弾セットを生成
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBowlingLane;
        pEnemyShotSet->x = (double)laneCenterX;
        pEnemyShotSet->y = 0.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 7;
        pEnemyShotSet->param_d[0] = (double)laneCenterX;   // レーン中心
        pEnemyShotSet->param_d[1] = (double)throwX;        // 投球位置

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // ボスの移動（投球の構え）
    if (enemy.hp > 0) {
        double targetX = (double)throwX;
        if (cyc >= 180 && cyc < 300) {
            // スペア投球に備えて残ピン側へ移動
            targetX = (throwX < laneCenterX) ? (double)laneCenterX + PIN_OFF_X[PIN_SURV_L]
                : (double)laneCenterX + PIN_OFF_X[PIN_SURV_R];
        }
        else if (cyc >= 300) {
            targetX = 240.0;   // レーン中央へ戻る
        }
        enemy.x += (targetX - enemy.x) * 0.05;
    }
}