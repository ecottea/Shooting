// enemyPat_bowlingStrike.cpp
// 弾幕「ストライク・ロール」
//
// ボウリングをモチーフにした弾幕。専用素材は無いので、既存の敵弾の組み合わせで表現する。
//   ・レーン    : 橙の銃弾(レール)と黒の小玉(ガター)を上から流す。レーン中心は投球時の自機x座標
//   ・ピン      : 白の中楕円弾(胴体)＋首に赤の小玉2個。三角形(1-2-3-4列)に10本並べる
//   ・ボール    : 黒の大玉＋水色の小玉(指穴3個)＋黒の小玉リング。回転しながらフック気味に転がる
//   ・ストライク: ボールがヘッドピンに当たると10本が一斉に飛び散り、白い小玉の尾を引く
//   ・スペア    : 飛び散ったピンのうち数本が一度止まり、横倒しで自機狙いに戻ってくる。
//                 最後に赤い大玉が1発だけゆっくり落ちてくる
//
// 構成(1サイクル = BOWL_CYCLE フレーム)
//   EnemyPat_Bowling_Claude() が各サイクルの開始時に ShotSet を作る
//     ShotBowlLane … レーン(レール/ガター)
//     ShotBowlPin  … ピン1本につき1つ(10個)。胴体・ストライプ・尾引きを持つ
//     ShotBowlBall … ボール本体、ストライク時の衝撃波、スペアの赤い大玉

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  定数
// ============================================================

// 弾の色インデックス（img_enemyShotXxx[色]）
enum {
    BOWL_COL_RED = 0,
    BOWL_COL_YELLOW,
    BOWL_COL_GREEN,
    BOWL_COL_CYAN,
    BOWL_COL_BLUE,
    BOWL_COL_MAGENTA,
    BOWL_COL_WHITE,
    BOWL_COL_BLACK,
    BOWL_COL_ORANGE
};

// 弾の役割（pShot->param_i[0] に入れる。0 は等速直進）
enum {
    BOWL_ROLE_LINEAR = 0,   // 等速直進（レール・ガター・衝撃波・スペア玉）
    BOWL_ROLE_BALL,         // ボールの部品（param_d[0]=中心からの距離, param_d[1]=初期角度）
    BOWL_ROLE_PIN_PART,     // ピンの部品（param_d[0]=軸方向オフセット, param_d[1]=横方向オフセット）
    BOWL_ROLE_TRAIL         // ピンの尾引き（減速してから自機方向へ漂う）
};

static const int    BOWL_CYCLE = 420;    // 1サイクルの長さ(フレーム)

// レーン
static const double BOWL_LANE_HALF_W = 84.0;   // レーン半幅(レールの位置)
static const double BOWL_LANE_X_MIN = 110.0;  // レーン中心xの下限
static const double BOWL_LANE_X_MAX = 370.0;  // レーン中心xの上限
static const int    BOWL_LANE_FRAMES = 200*2;    // レーンを流し続けるフレーム数

// ピン
static const double BOWL_PIN_TOP_Y = 240.0;  // ヘッドピンのy
static const double BOWL_PIN_PITCH_X = 28.0;   // ピンの横間隔
static const double BOWL_PIN_PITCH_Y = 24.0;   // ピンの縦間隔(列間)
static const double BOWL_PIN_APPEAR_STEP = 8.0;    // 列ごとの出現遅れ(フレーム)

// ボール
static const double BOWL_BALL_HIT_OFFSET = 44.0;   // ボール中心がヘッドピンのどれだけ手前で当たるか
static const int    BOWL_ROLL_START = 56;     // 投球開始フレーム
static const int    BOWL_ROLL_FRAMES = 70;     // 投球からヘッドピンに当たるまでのフレーム数
static const int    BOWL_HIT_FRAME = BOWL_ROLL_START + BOWL_ROLL_FRAMES; // ストライクの瞬間
static const double BOWL_BALL_WALL_R = 36.0;   // 壁反射に使うボール半径

// ストライク後
static const int    BOWL_TRAIL_FRAMES = 44;     // ピンが尾を引く期間
static const int    BOWL_SPARE_WAIT = 64;     // スペアのピンが止まってから戻ってくるまで
static const int    BOWL_SPARE_BALL_FRAME = BOWL_HIT_FRAME + 110; // 赤い大玉が出るフレーム

// ============================================================
//  共通ヘルパー
// ============================================================

// 弾を ShotSet の弾リスト末尾に追加して返す
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// ShotSet を新規作成して全体のリスト末尾に追加して返す
static sEnemyShotSet* AddShotSet(sEnemyShotSet::PatternFunc func, double x, double y, int alive)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->alive = alive;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// 等速直進
static void MoveLinear(sEnemyShot* pShot)
{
    pShot->x += pShot->speed * cos(pShot->muki);
    pShot->y += pShot->speed * sin(pShot->muki);
}

// ============================================================
//  レーン（レール＋ガター）
//    pSet->x = レーン中心x
// ============================================================
static void ShotBowlLane(sEnemyShotSet* pSet)
{
    const int f = pSet->count;
    const double laneX = pSet->x;

    if (f < BOWL_LANE_FRAMES) {
        // レール：橙の銃弾を縦に流す（隙間があるので横切れる）
        if (f % 6 == 0) {
            for (int s = -1; s <= 1; s += 2) {
                AddShot(pSet, laneX + s * BOWL_LANE_HALF_W, 10.0, DX_PI / 2.0, 2.6,
                    img_enemyShotBullet[BOWL_COL_ORANGE]);
            }
        }
        // ガター：レールの外側に黒の小玉を流す
        if (f % 4 == 0) {
            for (int s = -1; s <= 1; s += 2) {
                AddShot(pSet, laneX + s * (BOWL_LANE_HALF_W + 16.0), 10.0, DX_PI / 2.0, 3.0,
                    img_enemyShotSmallBall[BOWL_COL_BLACK]);
            }
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        MoveLinear(pShot);
        pShot = pShot->next;
    }
}

// ============================================================
//  ピン（1本につき1 ShotSet）
//    param_d[0..1] = 中心位置(cx, cy)      param_d[2..3] = 速度(vx, vy)
//    param_d[4]    = 向き(頭の方向)theta   param_d[5]    = 回転速度omega
//    param_d[6..7] = ボールが当たる位置(hitX, hitY)
//    param_d[8..9] = 帰還時の進行方向 / 速さ
//    param_i[0]    = スペア候補(1なら止まってから戻ってくる)
//    param_i[1]    = 出現フレーム
//    param_i[2]    = 状態 0:待機 1:飛散 3:帰還
//    param_i[3]    = ピン番号(0がヘッドピン)
//  ピンの部品(胴体・ストライプ)は、ピンの中心と向きから毎フレーム位置を計算する。
//  どの部品も同じ中心・同じ向きを参照するので、回転しても形が崩れない。
// ============================================================

// ピンの部品を追加する（u: 頭方向へのオフセット, v: 横方向へのオフセット）
static void AddPinPart(sEnemyShotSet* pSet, int kind, double u, double v)
{
    sEnemyShot* pShot = AddShot(pSet, pSet->param_d[0], pSet->param_d[1], pSet->param_d[4], 0.0, kind);
    pShot->param_i[0] = BOWL_ROLE_PIN_PART;
    pShot->param_d[0] = u;
    pShot->param_d[1] = v;
}

// 尾引き弾の更新：しばらく減速して漂い、その後に自機方向へゆっくり加速する
static void UpdateBowlTrail(sEnemyShot* pShot)
{
    if (pShot->param_i[1] == 0) {
        pShot->speed *= 0.95;
        if (pShot->count >= 30) {
            pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
            pShot->speed = 0.2;
            pShot->param_i[1] = 1;
        }
    }
    else {
        pShot->speed += 0.05;
        if (pShot->speed > 2.4) pShot->speed = 2.4;
    }
    MoveLinear(pShot);
}

static void ShotBowlPin(sEnemyShotSet* pSet)
{
    const int f = pSet->count;
    double& cx = pSet->param_d[0];
    double& cy = pSet->param_d[1];
    double& vx = pSet->param_d[2];
    double& vy = pSet->param_d[3];
    double& theta = pSet->param_d[4];
    double& omega = pSet->param_d[5];
    const double hitX = pSet->param_d[6];
    const double hitY = pSet->param_d[7];
    double& retDir = pSet->param_d[8];
    double& retSpeed = pSet->param_d[9];
    const bool isSpare = (pSet->param_i[0] != 0);
    const int  appearFrame = pSet->param_i[1];
    int& state = pSet->param_i[2];
    const bool isHeadPin = (pSet->param_i[3] == 0);

    // ---- 出現：胴体(白の中楕円弾)と、首の赤いストライプ(赤の小玉2個) ----
    if (f == appearFrame) {
        if (isHeadPin) StopAndPlaySoundMem(sound_enemyCharge); // 予告音
        AddPinPart(pSet, img_enemyShotMediumOval[BOWL_COL_WHITE], 0.0, 0.0);
        AddPinPart(pSet, img_enemyShotSmallBall[BOWL_COL_RED], 5.5, -3.2);
        AddPinPart(pSet, img_enemyShotSmallBall[BOWL_COL_RED], 5.5, 3.2);
    }

    // ---- ストライク：ボールの当たった位置から放射状に飛び散る ----
    if (f == BOWL_HIT_FRAME) {
        const double dir = atan2(cy - hitY, cx - hitX) + (GetRand(24) - 12) / 180.0 * DX_PI;
        const double spd = 5.0 + GetRand(30) / 10.0;
        vx = spd * cos(dir);
        vy = spd * sin(dir);
        const double w = 0.12 + GetRand(24) / 100.0;
        omega = (GetRand(1) == 0) ? w : -w;
        state = 1;
    }

    if (state == 1) {
        if (isSpare) {
            // スペア候補：摩擦で減速して止まる
            vx *= 0.93;
            vy *= 0.93;
            omega *= 0.94;
        }
        else {
            // 通常のピン：わずかに下へ流れながら画面外へ出ていく
            vy += 0.04;
        }
        cx += vx;
        cy += vy;
        theta += omega;

        const int t = f - BOWL_HIT_FRAME;

        // 尾引き：進行方向の後ろ側へ白い小玉をばら撒く
        if (t < BOWL_TRAIL_FRAMES && t % 2 == 0) {
            if (isHeadPin && t % 6 == 0) StopAndPlaySoundMem(sound_enemyShot_light);
            const double back = atan2(vy, vx) + DX_PI;
            for (int k = 0; k < 2; k++) {
                const double dir = back + (GetRand(100) - 50) / 180.0 * DX_PI;
                const double spd = 1.4 + GetRand(100) / 100.0;
                sEnemyShot* pTrail = AddShot(pSet, cx, cy, dir, spd, img_enemyShotSmallBall[BOWL_COL_WHITE]);
                pTrail->param_i[0] = BOWL_ROLE_TRAIL;
            }
        }

        // スペア：止まっていたピンが横倒しになり、自機狙い気味に戻ってくる
        if (isSpare && t == BOWL_SPARE_WAIT) {
            if (isHeadPin || pSet->param_i[3] % 3 == 1) StopAndPlaySoundMem(sound_enemyShot_medium);
            retDir = atan2(player.y - cy, player.x - cx) + (GetRand(20) - 10) / 180.0 * DX_PI;
            retSpeed = 0.6;
            theta = retDir + DX_PI / 2.0;   // 進行方向に対して横向き
            omega = 0.0;
            vx = vy = 0.0;
            state = 3;
        }
    }
    else if (state == 3) {
        retSpeed += 0.09;
        if (retSpeed > 4.2) retSpeed = 4.2;
        vx = retSpeed * cos(retDir);
        vy = retSpeed * sin(retDir);
        cx += vx;
        cy += vy;
    }

    // ---- 弾の更新 ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        switch (pShot->param_i[0]) {
        case BOWL_ROLE_PIN_PART: {
            const double u = pShot->param_d[0];
            const double v = pShot->param_d[1];
            pShot->x = cx + u * cos(theta) - v * sin(theta);
            pShot->y = cy + u * sin(theta) + v * cos(theta);
            pShot->muki = theta;
            break;
        }
        case BOWL_ROLE_TRAIL:
            UpdateBowlTrail(pShot);
            break;
        default:
            MoveLinear(pShot);
            break;
        }
        pShot = pShot->next;
    }
}

// ============================================================
//  ボール
//    param_d[0..1]  = ボール中心(bx, by)     param_d[2..3] = 速度(bvx, bvy)
//    param_d[4]     = 回転角
//    param_d[6..7]  = ヘッドピンに当たる位置(hitX, hitY)
//    param_d[8..9]  = 投球開始位置
//    param_d[10]    = フックの大きさ(符号付き)
//    param_d[11]    = ストライク後に逸れる向き(-1:左 / +1:右)
//    param_d[12]    = ボールの進行方向（部品のmukiに使う）
//  ボールの部品は「中心＋回転した極座標オフセット」で毎フレーム位置を決める。
// ============================================================

static void AddBowlBallPart(sEnemyShotSet* pSet, int kind, double r, double phi)
{
    sEnemyShot* pShot = AddShot(pSet, pSet->param_d[0], pSet->param_d[1], DX_PI / 2.0, 0.0, kind);
    pShot->param_i[0] = BOWL_ROLE_BALL;
    pShot->param_d[0] = r;
    pShot->param_d[1] = phi;
}

// ボール本体を構成する弾を生成する
static void AddBowlBallParts(sEnemyShotSet* pSet)
{
    // 本体：黒の大玉
    AddBowlBallPart(pSet, img_enemyShotLargeBall[BOWL_COL_BLACK], 0.0, 0.0);

    // 指穴：水色の小玉3個
    for (int k = 0; k < 3; k++) {
        AddBowlBallPart(pSet, img_enemyShotSmallBall[BOWL_COL_CYAN], 9.0, DX_PI / 2.0 + k * 2.0 * DX_PI / 3.0);
    }

    // 縁：黒の小玉を同心円状に3重で敷き詰める
    static const double ringR[3] = { 23.5, 28.5, 33.5 };
    for (int ring = 0; ring < 3; ring++) {
        const int n = (int)(2.0 * DX_PI * ringR[ring] / 4.8);
        for (int j = 0; j < n; j++) {
            const double phi = (j + ring * 0.5) * 2.0 * DX_PI / n;
            AddBowlBallPart(pSet, img_enemyShotSmallBall[BOWL_COL_BLACK], ringR[ring], phi);
        }
    }
}

static void ShotBowlBall(sEnemyShotSet* pSet)
{
    const int f = pSet->count;
    double& bx = pSet->param_d[0];
    double& by = pSet->param_d[1];
    double& bvx = pSet->param_d[2];
    double& bvy = pSet->param_d[3];
    double& spin = pSet->param_d[4];
    const double hitX = pSet->param_d[6];
    const double hitY = pSet->param_d[7];
    double& startX = pSet->param_d[8];
    double& startY = pSet->param_d[9];
    const double hookAmp = pSet->param_d[10];
    const double side = pSet->param_d[11];
    double& travelDir = pSet->param_d[12];

    // ---- 投球：敵の位置からボールを出す ----
    if (f == BOWL_ROLL_START) {
        startX = enemy.x;
        startY = enemy.y + 30.0;
        bx = startX;
        by = startY;
        travelDir = DX_PI / 2.0;
        StopAndPlaySoundMem(sound_enemyShot_medium);
        AddBowlBallParts(pSet);
    }

    // ---- ボール中心の移動 ----
    if (f >= BOWL_ROLL_START) {
        const double oldX = bx;
        const double oldY = by;

        if (f <= BOWL_HIT_FRAME) {
            // 転がり：だんだん加速し、終盤でフック気味に横へ曲がる
            const double u = (double)(f - BOWL_ROLL_START) / (double)BOWL_ROLL_FRAMES;
            const double s = 0.30 * u + 0.70 * u * u;
            bx = startX + (hitX - startX) * s + hookAmp * sin(DX_PI * u) * u;
            by = startY + (hitY - startY) * s;
        }
        else {
            // ストライク後：ガター側へ逸れ、壁で反射しながら画面下へ消える
            bx += bvx;
            by += bvy;
            if (bx < BOWL_BALL_WALL_R) {
                bx = BOWL_BALL_WALL_R;
                bvx = -bvx;
            }
            else if (bx > 480.0 - BOWL_BALL_WALL_R) {
                bx = 480.0 - BOWL_BALL_WALL_R;
                bvx = -bvx;
            }
        }
        spin += 0.22;

        const double dx = bx - oldX;
        const double dy = by - oldY;
        if (dx * dx + dy * dy > 1e-6) travelDir = atan2(dy, dx);

        // ---- ストライク：衝撃波 ----
        if (f == BOWL_HIT_FRAME) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);
            bvx = side * 3.2;
            bvy = 3.0;

            // 黄色の小玉リング(速い)
            for (int i = 0; i < 40; i++) {
                const double ang = i * 2.0 * DX_PI / 40.0;
                AddShot(pSet, bx, by, ang, 3.0, img_enemyShotSmallBall[BOWL_COL_YELLOW]);
            }
            // 白の中玉リング(遅い・半歩ずらし)
            for (int i = 0; i < 20; i++) {
                const double ang = (i + 0.5) * 2.0 * DX_PI / 20.0;
                AddShot(pSet, bx, by, ang, 1.7, img_enemyShotMediumBall[BOWL_COL_WHITE]);
            }
        }
    }

    // ---- スペア：赤い大玉が1発だけゆっくりレーン中央を落ちてくる ----
    if (f == BOWL_SPARE_BALL_FRAME) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        AddShot(pSet, hitX, 30.0, DX_PI / 2.0, 1.5, img_enemyShotLargeBall[BOWL_COL_RED]);
    }

    // ---- 弾の更新 ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == BOWL_ROLE_BALL) {
            const double r = pShot->param_d[0];
            const double a = pShot->param_d[1] + spin;
            pShot->x = bx + r * cos(a);
            pShot->y = by + r * sin(a);
            pShot->muki = travelDir;
        }
        else {
            MoveLinear(pShot);
        }
        pShot = pShot->next;
    }
}

// ============================================================
//  1サイクル分の ShotSet を生成する
// ============================================================
static void SpawnBowlingCycle(int cycleNo)
{
    // レーン中心は投球時の自機x（画面端でレールがはみ出さないように制限）
    double laneX = player.x;
    if (laneX < BOWL_LANE_X_MIN) laneX = BOWL_LANE_X_MIN;
    if (laneX > BOWL_LANE_X_MAX) laneX = BOWL_LANE_X_MAX;

    const double hitX = laneX;
    const double hitY = BOWL_PIN_TOP_Y - BOWL_BALL_HIT_OFFSET;

    // レーン（一番奥＝最初に描画）
    AddShotSet(ShotBowlLane, laneX, 0.0, BOWL_LANE_FRAMES + 2);

    // ピン：三角形に10本（ヘッドピンが手前＝敵側）
    const int spareMod = cycleNo % 3;   // スペア候補になるピンはサイクルごとにずらす
    int pinIndex = 0;
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col <= row; col++) {
            sEnemyShotSet* pPin = AddShotSet(ShotBowlPin, 0.0, 0.0, BOWL_HIT_FRAME + BOWL_TRAIL_FRAMES + 2);
            pPin->param_d[0] = laneX + (col - row * 0.5) * BOWL_PIN_PITCH_X;
            pPin->param_d[1] = BOWL_PIN_TOP_Y + row * BOWL_PIN_PITCH_Y;
            pPin->param_d[4] = -DX_PI / 2.0;     // 頭は上（敵のいる側）を向く
            pPin->param_d[6] = hitX;
            pPin->param_d[7] = hitY;
            pPin->param_i[0] = (pinIndex % 3 == spareMod) ? 1 : 0;
            pPin->param_i[1] = (int)(row * BOWL_PIN_APPEAR_STEP);
            pPin->param_i[3] = pinIndex;
            pinIndex++;
        }
    }

    // ボール（ピンより手前に描画）
    sEnemyShotSet* pBall = AddShotSet(ShotBowlBall, laneX, 0.0, BOWL_SPARE_BALL_FRAME + 2);
    pBall->param_d[6] = hitX;
    pBall->param_d[7] = hitY;
    pBall->param_d[10] = ((GetRand(1) == 0) ? 1.0 : -1.0) * (50.0 + GetRand(30)); // フックの向きと大きさ
    pBall->param_d[11] = (GetRand(1) == 0) ? 1.0 : -1.0;                          // ストライク後に逸れる側
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_Bowling_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x = 240.0 + 60.0 * sin(count * 2.0 * DX_PI / 300.0);
        enemy.y = 40.0;
    }

    if (count % BOWL_CYCLE == 1) {
        SpawnBowlingCycle((count - 1) / BOWL_CYCLE);
    }
}