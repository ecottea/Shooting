//============================================================================
//  棒人間弾幕「デッサン」  ―  void EnemyPat_Stickman_Zai()
//----------------------------------------------------------------------------
//  【コンセプト】
//      既存の円弾(小玉・中玉)だけを組み合わせて「棒人間のシルエット」を描き、
//      ポーズで攻撃を予告してから動き出す「見せる弾幕」。
//      色は 白=素描 / マゼンタ=攻撃 / 赤=崩壊 / 青=基礎射撃 で使い分ける。
//
//  【棒人間の構成(腰基準のローカル座標 / 下方向が+Y / 計43発)】
//      頭     : 中玉12発の輪(中心(0,-90) 半径20)
//      首・腰 : 中玉各1発
//      背骨   : 小玉5発の縦線((0,-60)→(0,0))
//      腕     : 小玉6本+手先に中玉1(肩(0,-60)から全長86)×2
//      脚     : 小玉5本(太もも53+すね51)×2
//
//  【流れ(set->count基準 / 約9.7秒周期)】
//         0- 89  下書き  … 全弾が画面端から集束し、中心部から順に描かれる
//        90-179  完成    … 右腕がプレイヤーへゆっくり向く(攻撃予告) /
//                          頭の輪が回転 / 本体がプレイヤーへゆっくり寄る
//          180   攻撃①   … パンチ: 右前腕+手が腕の延長線上を直進(貫通弾の槍)
//                          → その後、肩から腕を描き直す
//          260   攻撃②   … 頭リング: 頭の輪がそのまま外へ拡散 → 描き直す
//       340-411   攻撃③   … なぎ払い: 左脚を振り子にして足先からキック弾
//                          (脚がプレイヤー側へ来るよう図ごと左右反転)
//          440   消しゴム … 全弾が「自分の骨の延長線方向」へ弾け飛ぶ
//        以降            … プレイヤー付近に再描画(下書きからやり直し)
//
//  【仕様上の注意】
//      - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//        画面外の弾の消去はメインルーチンで行われる前提のため、ここでは行わない
//        (count は読み取りと、生成直後の 0 初期化にのみ使用)。
//      - GetRand(x) は 0〜x の x+1 種類を返すので、範囲計算に注意して使用。
//      - 使用素材: 小玉/中玉(白・マゼンタ・赤・青)、
//        効果音 light/medium/heavy/extreme/charge のみ。
//============================================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ---------------------------------------------------------------------------
// 定数
// ---------------------------------------------------------------------------
// 弾の状態 (sEnemyShot::param_i[1])
enum {
    ST_FORM = 0,    // 下書き: 開始位置→home へイージング移動
    ST_HOLD,        // 完成: home に張り付く(ポーズのアニメに追従)
    ST_DASH,        // 直線移動(パンチ/リング/なぎ払い/崩壊)
};
// 骨のグループID (sEnemyShot::param_i[2])
enum {
    B_HEAD = 0, B_SPINE, B_RARM, B_LARM, B_RLEG, B_LLEG, B_JOINT_N, B_JOINT_W,
};
// 弾の色
enum { COL_RED = 0, COL_BLUE = 4, COL_MAG = 5, COL_WHITE = 6 };
// 弾種(画像配列の選択用)
enum { BALL_SMALL = 0, BALL_MEDIUM = 1 };
// フェーズ(set->count 基準のフレーム数)
enum {
    PH_FORM_END = 90,     // 下書き完了
    PH_PUNCH = 180,    // 攻撃①パンチ
    PH_PUNCH_END = 200,    // パンチ追撃ストリームの終了
    PH_RING = 260,    // 攻撃②頭リング
    PH_SWEEP_B = 340,    // 攻撃③なぎ払い開始
    PH_SWEEP_E = 412,    // 攻撃③なぎ払い終了
    PH_COLLAPSE = 440,    // 消しゴム(崩壊)
};
// 棒人間の寸法
static const double HEAD_R = 20.0;   // 頭の輪の半径
static const double LEG_THIGH = 53.0;   // 太ももの長さ
static const double LEG_SHIN = 51.0;   // すねの長さ
// 腕のパーツ位置(肩からの距離 / 末尾は手先の中玉)
static const double ARM_D[7] = { 14.0, 26.0, 38.0, 50.0, 62.0, 74.0, 86.0 };
// 脚のパーツ位置(腰からの距離 / 0〜1が太もも、2〜4がすね)
static const double LEG_D[5] = { 18.0, 36.0, 70.0, 88.0, 103.0 };

// ---------------------------------------------------------------------------
// 補助: ショットセット/弾の生成(sample と同じリンクリスト接続)
// ---------------------------------------------------------------------------
static sEnemyShot* AddBullet(sEnemyShotSet* pEnemyShotSet, double x, double y,
    double muki, double speed, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;
    pEnemyShot->margin = 480;
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// 弾種(小玉/中玉)+色を設定
static void SetBall(sEnemyShot* pEnemyShot, int family, int color)
{
    if (family == BALL_MEDIUM) pEnemyShot->kind = img_enemyShotMediumBall[color];
    else                       pEnemyShot->kind = img_enemyShotSmallBall[color];
}

static sEnemyShotSet* CreateShotSet(void (*func)(sEnemyShotSet*), double x, double y)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;    // 0初期化のみ(インクリメントはメインルーチン)
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = 0;
    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// ---------------------------------------------------------------------------
// 弾の home 座標(腰基準のローカル座標)を現在のポーズから計算し param_d[0..1] へ
//   set->param_d[0] : 右腕(パンチ腕)のワールド角度
//   set->param_d[1] : 左腕のワールド角度
//   set->param_d[2] : 頭の輪の回転量
//   set->param_d[3] : 左脚の振り角
//   set->param_i[1] : ミラー(+1/-1) … 左脚のなぎ払いをプレイヤー側へ向ける
//                     (腕はワールド角度で計算済みなので脚にのみ適用する)
// ---------------------------------------------------------------------------
static void CalcHome(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pEnemyShot)
{
    const double m = (double)pEnemyShotSet->param_i[1];
    const double aR = pEnemyShotSet->param_d[0];
    const double aL = pEnemyShotSet->param_d[1];
    const double ring = pEnemyShotSet->param_d[2];
    const double sweep = pEnemyShotSet->param_d[3];
    const double d = pEnemyShot->param_d[8];
    double lx = 0.0, ly = 0.0;

    switch (pEnemyShot->param_i[2]) {
    case B_HEAD: {                      // 頭: 中玉12発の輪
        double a = ring + pEnemyShot->param_i[3] * (DX_PI * 2.0 / 12.0);
        lx = HEAD_R * cos(a);
        ly = -90.0 + HEAD_R * sin(a);
    } break;
    case B_SPINE:                       // 背骨: 首(0,-60)→腰(0,0)
        lx = 0.0;
        ly = -60.0 + d;
        break;
    case B_RARM:                        // 右腕: 肩(0,-60)から全長86
        lx = cos(aR) * d;
        ly = -60.0 + sin(aR) * d;
        break;
    case B_LARM:                        // 左腕
        lx = cos(aL) * d;
        ly = -60.0 + sin(aL) * d;
        break;
    case B_RLEG: {                      // 右脚: 腰(0,0)→膝→足
        double aT = 1.01;
        double aS = aT + 0.324;
        if (d <= LEG_THIGH) { lx = cos(aT) * d; ly = sin(aT) * d; }
        else {
            lx = cos(aT) * LEG_THIGH + cos(aS) * (d - LEG_THIGH);
            ly = sin(aT) * LEG_THIGH + sin(aS) * (d - LEG_THIGH);
        }
        lx *= m;
    } break;
    case B_LLEG: {                      // 左脚: 振り角 sweep で腰中心に回転
        double aT = 2.13 + sweep;
        double aS = aT - 0.324;
        if (d <= LEG_THIGH) { lx = cos(aT) * d; ly = sin(aT) * d; }
        else {
            lx = cos(aT) * LEG_THIGH + cos(aS) * (d - LEG_THIGH);
            ly = sin(aT) * LEG_THIGH + sin(aS) * (d - LEG_THIGH);
        }
        lx *= m;
    } break;
    case B_JOINT_N:                     // 首
        lx = 0.0; ly = -60.0;
        break;
    case B_JOINT_W:                     // 腰
        lx = 0.0; ly = 0.0;
        break;
    }
    pEnemyShot->param_d[0] = lx;
    pEnemyShot->param_d[1] = ly;
}

// ---------------------------------------------------------------------------
// 棒人間のパーツ弾を1発追加する(下書き状態 ST_FORM で登録)
//   bone / idx / d : 骨のグループ、グループ内番号、骨に沿った距離
//   family         : 小玉/中玉
//   delay          : 描き順(待ちフレーム/中心部ほど先に描かれる)
//   fromEdge       : 1=画面端の外側方向から集束 / 0=呼び出し後に開始位置を上書き
// ---------------------------------------------------------------------------
static sEnemyShot* SpawnPart(sEnemyShotSet* pEnemyShotSet, int bone, int idx,
    double d, int family, int delay, int fromEdge)
{
    sEnemyShot* pEnemyShot = AddBullet(pEnemyShotSet, 0.0, 0.0, 0.0, 0.0, 0);
    SetBall(pEnemyShot, family, COL_WHITE);
    pEnemyShot->param_i[0] = delay;      // 描き順
    pEnemyShot->param_i[1] = ST_FORM;
    pEnemyShot->param_i[2] = bone;
    pEnemyShot->param_i[3] = idx;
    pEnemyShot->param_i[4] = family;     // 色替え用に弾種を記憶
    pEnemyShot->param_d[8] = d;
    CalcHome(pEnemyShotSet, pEnemyShot);
    if (fromEdge) {
        // 図の中心(首と腰の中間)から home 方向へ280px 離れた画面内の点から飛んでくる
        double hx = pEnemyShotSet->x + pEnemyShot->param_d[0];
        double hy = pEnemyShotSet->y + pEnemyShot->param_d[1];
        double dx = hx - pEnemyShotSet->x;
        double dy = hy - (pEnemyShotSet->y - 45.0);
        double len = sqrt(dx * dx + dy * dy);
        if (len < 1.0) { dx = 0.0; dy = 1.0; len = 1.0; }
        double sx = hx + dx / len * 280.0*2;
        double sy = hy + dy / len * 280.0*2;
       // if (sx < 26.0) sx = 26.0;      // margin(20) より内側に収めて即消去を防ぐ
       // if (sx > 454.0) sx = 454.0;
       // if (sy < 26.0) sy = 26.0;
       // if (sy > 454.0) sy = 454.0;
        pEnemyShot->x = sx;
        pEnemyShot->y = sy;
        pEnemyShot->param_d[2] = sx;
        pEnemyShot->param_d[3] = sy;
    }
    return pEnemyShot;
}

// ---------------------------------------------------------------------------
// 基礎射撃: プレイヤー狙い3-way(青の小玉)
// 棒人間の攻撃の合間も画面が止まらないようにする軽いプレッシャー用。
// ---------------------------------------------------------------------------
static void ShotAim3(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        double base = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        for (int i = 0; i < 3; i++) {
            pEnemyShot = AddBullet(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                base + (i - 1) * 0.16, 2.8,
                img_enemyShotSmallBall[COL_BLUE]);
        }
    }
    pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
        pEnemyShot->x += pEnemyShot->speed * cos(pEnemyShot->muki);
        pEnemyShot->y += pEnemyShot->speed * sin(pEnemyShot->muki);
        pEnemyShot = pEnemyShot->next;
    }
}

// ---------------------------------------------------------------------------
// 棒人間本体のショットセット
// ---------------------------------------------------------------------------
static void ShotStickFigure(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot, * pShot;

    // ---------------- 出現フレーム: 全パーツ(43発)を生成 ----------------
    if (pEnemyShotSet->count == 0) {
        // 召喚の予告音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // なぎ払いの左脚がプレイヤー側へ来るよう図を左右反転
        // (GetRand(60) は 0〜60 の 61 種類 → -30〜+30 にシフト)
        pEnemyShotSet->param_i[1] = (player.x >= pEnemyShotSet->x) ? -1 : 1;

        // 右腕(パンチ腕)は最初からプレイヤー方向へ/左腕はその反対側へ
        double t = atan2(player.y - (pEnemyShotSet->y - 60.0),
            player.x - pEnemyShotSet->x);
        if (t < 0.25) t = 0.25;
        if (t > DX_PI - 0.25) t = DX_PI - 0.25;
        pEnemyShotSet->param_d[0] = t;
        pEnemyShotSet->param_d[1] = (t < DX_PI / 2.0) ? 2.44 : 0.70;
        pEnemyShotSet->param_d[2] = 0.0;   // 頭の輪の回転
        pEnemyShotSet->param_d[3] = 0.0;   // 左脚の振り角

        // 背骨→関節→頭→腕→脚 の順に描かれる(描き順=遅延フレーム)
        for (int i = 0; i < 5; i++)
            SpawnPart(pEnemyShotSet, B_SPINE, i, 10.0 * (i + 1), BALL_SMALL,
                GetRand(4), 1);
        SpawnPart(pEnemyShotSet, B_JOINT_N, 0, 0.0, BALL_MEDIUM, GetRand(4), 1);
        SpawnPart(pEnemyShotSet, B_JOINT_W, 0, 0.0, BALL_MEDIUM, GetRand(4), 1);
        for (int i = 0; i < 12; i++)
            SpawnPart(pEnemyShotSet, B_HEAD, i, 0.0, BALL_MEDIUM, 8 + GetRand(4), 1);
        for (int i = 0; i < 7; i++)
            SpawnPart(pEnemyShotSet, B_RARM, i, ARM_D[i],
                (i == 6) ? BALL_MEDIUM : BALL_SMALL, 14 + GetRand(5), 1);
        for (int i = 0; i < 7; i++)
            SpawnPart(pEnemyShotSet, B_LARM, i, ARM_D[i],
                (i == 6) ? BALL_MEDIUM : BALL_SMALL, 14 + GetRand(5), 1);
        for (int i = 0; i < 5; i++) {
            SpawnPart(pEnemyShotSet, B_RLEG, i, LEG_D[i], BALL_SMALL, 22 + GetRand(5), 1);
            SpawnPart(pEnemyShotSet, B_LLEG, i, LEG_D[i], BALL_SMALL, 22 + GetRand(5), 1);
        }
    }

    const int c = pEnemyShotSet->count;

    // ------ 完成: 右腕をプレイヤーへ徐々に向け、本体もゆっくり寄る ------
    if (c >= PH_FORM_END && c < PH_PUNCH) {
        double t = atan2(player.y - (pEnemyShotSet->y - 60.0),
            player.x - pEnemyShotSet->x);
        if (t < 0.25) t = 0.25;
        if (t > DX_PI - 0.25) t = DX_PI - 0.25;
        double da = t - pEnemyShotSet->param_d[0];
        if (da > 0.035) da = 0.035;
        if (da < -0.035) da = -0.035;
        pEnemyShotSet->param_d[0] += da;       // 攻撃予告を兼ねた照準
        pEnemyShotSet->param_d[2] += 0.012;    // 頭の輪をゆっくり回す
        double dx = player.x - pEnemyShotSet->x;
        if (dx > 0.4) dx = 0.4;
        if (dx < -0.4) dx = -0.4;
        pEnemyShotSet->x += dx;
        if (pEnemyShotSet->x < 110.0) pEnemyShotSet->x = 110.0;
        if (pEnemyShotSet->x > 370.0) pEnemyShotSet->x = 370.0;
    }

    // ---------------- 攻撃① パンチ(貫通弾の槍) ----------------
    if (c == PH_PUNCH) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            // 右前腕+手(d>=50)を腕の延長線方向へ直進させる
            if (pShot->param_i[1] == ST_HOLD && pShot->param_i[2] == B_RARM
                && pShot->param_d[8] >= 50.0) {
                pShot->param_i[1] = ST_DASH;
                pShot->muki = pEnemyShotSet->param_d[0];
                pShot->speed = 5.5;
                SetBall(pShot, pShot->param_i[4], COL_MAG);
            }
            pShot = pShot->next;
        }
    }
    // パンチの追撃ストリーム(肩から連射して槍を伸ばす)
    if (c > PH_PUNCH && c < PH_PUNCH_END && c % 3 == 0) {
        double sx = pEnemyShotSet->x + cos(pEnemyShotSet->param_d[0]) * 30.0;
        double sy = pEnemyShotSet->y - 60.0 + sin(pEnemyShotSet->param_d[0]) * 30.0;
        pEnemyShot = AddBullet(pEnemyShotSet, sx, sy,
            pEnemyShotSet->param_d[0], 5.5,
            img_enemyShotSmallBall[COL_MAG]);
        pEnemyShot->param_i[1] = ST_DASH;
    }
    // 欠けた右腕を肩から描き直す
    if (c >= PH_PUNCH + 3 && c < PH_PUNCH + 24 && c % 3 == 0) {
        int k = (c - (PH_PUNCH + 3)) / 3;   // 0..6
        pEnemyShot = SpawnPart(pEnemyShotSet, B_RARM, k, ARM_D[k],
            (k == 6) ? BALL_MEDIUM : BALL_SMALL, 0, 0);
        double sx = pEnemyShotSet->x;
        double sy = pEnemyShotSet->y - 60.0;
        pEnemyShot->x = sx;  pEnemyShot->y = sy;
        pEnemyShot->param_d[2] = sx;  pEnemyShot->param_d[3] = sy;
    }

    // ---------------- 攻撃② 頭の輪リング ----------------
    if (c == PH_RING) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[1] == ST_HOLD && pShot->param_i[2] == B_HEAD) {
                // 輪の各弾が外向きに飛ぶ
                pShot->param_i[1] = ST_DASH;
                pShot->muki = atan2(pShot->param_d[1] + 90.0, pShot->param_d[0]);
                pShot->speed = 3.0;
                SetBall(pShot, BALL_MEDIUM, COL_MAG);
            }
            pShot = pShot->next;
        }
    }
    // 頭の中心から輪を描き直す
    if (c > PH_RING && c <= PH_RING + 24 && c % 2 == 0) {
        int idx = (c - PH_RING - 2) / 2;    // 0..11
        pEnemyShot = SpawnPart(pEnemyShotSet, B_HEAD, idx, 0.0, BALL_MEDIUM, 0, 0);
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y - 90.0;
        pEnemyShot->param_d[2] = pEnemyShot->x;
        pEnemyShot->param_d[3] = pEnemyShot->y;
    }

    // ---------------- 攻撃③ 左脚のなぎ払い ----------------
    if (c >= PH_SWEEP_B && c < PH_SWEEP_E) {
        if (c == PH_SWEEP_B) {
            if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
            PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        }
        double t = (double)(c - PH_SWEEP_B) / (double)(PH_SWEEP_E - PH_SWEEP_B);
        pEnemyShotSet->param_d[3] = 1.05 * sin(t * DX_PI);   // 振り子運動
        if (c % 2 == 0) {
            // 足先からすねの延長方向へキック弾
            const int m = pEnemyShotSet->param_i[1];
            double aT = 2.13 + pEnemyShotSet->param_d[3];
            double aS = aT - 0.324;
            double fx = m * (cos(aT) * LEG_THIGH + cos(aS) * LEG_SHIN);
            double fy = sin(aT) * LEG_THIGH + sin(aS) * LEG_SHIN;
            double a = (m == 1) ? aS : DX_PI - aS;
            a += (GetRand(12) - 6) * (DX_PI / 180.0);   // -6°〜+6°のばらつき
            pEnemyShot = AddBullet(pEnemyShotSet,
                pEnemyShotSet->x + fx, pEnemyShotSet->y + fy,
                a, 3.0 + GetRand(100) / 100.0,
                img_enemyShotSmallBall[COL_MAG]);
            pEnemyShot->param_i[1] = ST_DASH;
        }
    }

    // ---------------- 消しゴム: 全弾が骨の延長線方向へ弾け飛ぶ ----------------
    if (c == PH_COLLAPSE) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[1] != ST_DASH) {
                // 「骨の根元→home」の方向 = 骨の延長線
                double ox = 0.0, oy = 0.0;
                switch (pShot->param_i[2]) {
                case B_HEAD:    oy = -90.0; break;   // 頭の中心(外向き)
                case B_SPINE:
                case B_RARM:
                case B_LARM:
                case B_JOINT_N: oy = -60.0; break;   // 肩(首)基準
                default:        oy = 0.0; break;   // 腰基準
                }
                double dx = pShot->param_d[0] - ox;
                double dy = pShot->param_d[1] - oy;
                double len = sqrt(dx * dx + dy * dy);
                if (len < 0.5) {
                    // 関節そのものは縦方向へ(首は上、腰は下)
                    dx = 0.0;
                    dy = (pShot->param_i[2] == B_JOINT_N) ? -1.0 : 1.0;
                    len = 1.0;
                }
                pShot->param_i[1] = ST_DASH;
                pShot->muki = atan2(dy, dx);
                pShot->speed = 6.5 + GetRand(150) / 100.0;
                SetBall(pShot, pShot->param_i[4], COL_RED);
            }
            pShot = pShot->next;
        }
    }

    // ---------------- 全弾の更新 ----------------
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[1] == ST_DASH) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            CalcHome(pEnemyShotSet, pShot);
            double hx = pEnemyShotSet->x + pShot->param_d[0];
            double hy = pEnemyShotSet->y + pShot->param_d[1];
            if (pShot->param_i[1] == ST_FORM) {
                // 下書き: 開始位置→home を3次イージングで移動
                double p = (pShot->count - pShot->param_i[0]) / 45.0;
                if (p < 0.0) p = 0.0;
                if (p > 1.0) p = 1.0;
                double e = 1.0 - (1.0 - p) * (1.0 - p) * (1.0 - p);
                pShot->x = pShot->param_d[2] + (hx - pShot->param_d[2]) * e;
                pShot->y = pShot->param_d[3] + (hy - pShot->param_d[3]) * e;
                if (p >= 1.0) pShot->param_i[1] = ST_HOLD;
            }
            else {   // ST_HOLD: home に張り付く(ポーズアニメに追従)
                pShot->x = hx;
                pShot->y = hy;
            }
        }
        pShot = pShot->next;
    }
}

// ---------------------------------------------------------------------------
// 敵本体のパターン: 棒人間弾幕「デッサン」
// ---------------------------------------------------------------------------
void EnemyPat_Stickman_Zai()
{
    static int figTimer;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;   // 200から変更しないこと
        figTimer = 580 - 40;            // count=40 で最初の棒人間を召喚
    }
    else {
        // 本体は画面上端でゆっくり揺れる
        enemy.x = 240.0 + 50.0 * sin(count * 0.012);
    }

    // 基礎射撃: プレイヤー狙いの3-way
    if (count > 100 && count % 50 == 0) {
        CreateShotSet(ShotAim3, enemy.x, enemy.y + 10.0);
    }

    // 周期ごとにプレイヤー付近へ棒人間を召喚
    // (前周期の崩壊弾が画面外へ抜けてから: 崩壊440+飛散 ≒ 530 < 580)
    figTimer++;
    if (figTimer >= 580) {
        double fx = player.x + (GetRand(60) - 30);   // -30〜+30 のばらつき
        if (fx < 110.0) fx = 110.0;
        if (fx > 370.0) fx = 370.0;
        CreateShotSet(ShotStickFigure, fx, 210.0);
        figTimer = 0;
    }
}
