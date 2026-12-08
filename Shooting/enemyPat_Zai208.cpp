// ============================================================
//  enemyPat_tmp.cpp
//  反応「妖怪ポリグラフ」再現パターン
//  (東方地霊殿 Extra Boss / 古明地こいし EX5符 / Spell Card 170)
//
//  【原作の仕組み(調査に基づく)】
//   ・生存符卡(時符50秒)。倒すのではなく時間耐久が勝利条件。
//   ・回転レーザー(=ポリグラフの「針」)が反時計回りに回転し、
//     1周目は遅く、途中と終盤に向かって加速する。
//   ・針の通過位置に沿って破片弾(=「グラフ」の線)が連続生成され、
//     生成位置は「自機と中心の距離(半径)」に追従する。
//     → 自機の移動軌跡が円形チャート紙に記録されていく。
//   ・静かに動いていると自機のいた半径に密な弾の壁が描かれ、
//     急激に大きく動くと記録が大きく飛んで隙間が開く
//     (=『The Grimoire of Marisa』「大きく反応させた方が避けやすい」
//       / EN Wiki「急な動きでポリグラフを乱せる」)。
//
//  【本フレームワークへの適応】
//   ・画面外の弾はメインルーチンが自動削除する仕様のため、
//     針の回転中心は画面中心(240,240)、針長は内接円(半径240)以内に収める。
//     (ボス座標(240,40)を中心にすると上方向へ画面外に出て即削除されるため)
//   ・enemy.maxHp=200 固定の仕様のため、生存符卡は
//     「50秒計測 → 針を射出して終了 → 短い休憩 → 再演」のループで再現する。
//   ・針が自機の角度付近を通過する帯域では記録弾を置かない
//     (自機の真上への出現を防止)。この欠測帯が
//     「小ストレイフで隙間を作って通り抜ける」という原作の避け手に対応する。
//
//  【素材の選定】(enemyPat_sampleForAI.cpp の素材一覧から抜粋)
//   ・短レーザー(64x4) 白: 針本体。5本を繋いで半径240の連続ビームにする。
//     危険物は白で最優先に視認させる。
//   ・鱗弾(4x3) シアン/マゼンタ: 記録弾(グラフの線)。原作の破片弾に近い形状。
//     針0=シアン、針1=マゼンタで線の帰属を見分けられるように色分け。
//   ・効果音: sound_enemyCharge=発動予告(符卡宣言)、
//     sound_enemyShot_light=針が自機の角度を跨いだ際の計測ビープ、
//     sound_enemyShot_heavy=計測終了時の針射出。
//     sound_enemyShot_medium / extreme は連続発音が過剰になるため不使用。
//
//  【仕様遵守】
//   ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントは行わない
//     (メインルーチンが毎フレーム自動で+1する)。
//   ・画面外の弾の消去は行わない(メインルーチンが自動で消す)。
//   ・GetRand(x) は 0〜x の x+1 種を返すため、±3 の揺らぎは GetRand(6)-3 で実現。
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ---- 調整用定数 ----
static const double POLY_CENTER_X = 240.0;   // 針(チャート)の回転中心
static const double POLY_CENTER_Y = 240.0;
static const int    SPELL_FRAMES = 50 * 60; // 時符50秒(60fps想定)
static const int    REST_FRAMES = 240;     // 計測終了から再演までの休憩
static const double OMEGA_START = 0.45;    // 開始時の角速度 [rad/s]
static const double OMEGA_END = 1.05;    // 終盤の角速度 [rad/s]
static const double RECORD_LERP = 0.18;    // 記録値の追従遅れ(小さいほど針が重い)
static const double R_MIN = 40.0;    // 記録半径の下限
static const double R_MAX = 320.0;   // 記録半径の上限
static const double TRACE_SPEED = 0.55/5;    // 記録弾の外向き漂流速度 [px/frame]
static const int    SPAWN_NEAR = 4;       // 自機角度近辺の記録間隔 [frame]
static const int    SPAWN_FAR = 8;       // それ以外の記録間隔 [frame]
static const double NEAR_ANGLE = 0.9;     // 「自機の近く」とみなす角度差 [rad]
static const double NO_SPAWN_ANGLE = 0.25;    // 自機の真上には置かない角度差 [rad]
static const int    NEEDLE_SEGMENTS = 5*2;     // 針レーザーの分割数

// 角度を [-PI, PI] に正規化
static double WrapAngle(double a)
{
    while (a > DX_PI) a -= 2.0 * DX_PI;
    while (a < -DX_PI) a += 2.0 * DX_PI;
    return a;
}

// 弾をセットのリンクリストへ追加(共通処理)
// type_i: 1=針レーザー / 2=記録弾(グラフ)
// r     : 針レーザーの場合は中心からの距離(回転再配置に使用)
static void AddEnemyShot(sEnemyShotSet* pSet, double x, double y,
    double muki, double speed, int kind,
    int type_i, double r)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->param_i[0] = type_i;
    p->param_d[0] = r;
    p->margin = 240;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
}

// 針1本分のレーザー+記録弾を管理するパターン
static void ShotPolygraphNeedle(sEnemyShotSet* pSet)
{
    // セットのパラメータ配置
    //   param_d[0]: 針の現在角度 theta
    //   param_d[2]: 記録値(自機半径・追従遅れつき)=ポリグラフの針の位置
    //   param_d[3]: 角速度倍率(針1は0.82倍で後ろから追いかける)
    //   param_i[0]: 相位 0=計測中 / 1=計測終了(針射出済み)
    //   param_i[1]: 記録弾のスポーンタイマー
    //   param_i[2]: 交差判定用の前フレームの符号
    //   kind      : 針の識別(0/1) 効果音重複防止と記録弾の色分けに使用

    // ---- 初回: 針レーザーを生成し、記録値を実値で初期化 ----
    if (pSet->count == 0) {
        for (int i = 0; i < NEEDLE_SEGMENTS; i++) {
            double r = 20.0 + 47.0 * i;   // 20,67,114,161,208 (+32pxで内接円をカバー)
            AddEnemyShot(pSet,
                pSet->x + r * cos(pSet->param_d[0]),
                pSet->y + r * sin(pSet->param_d[0]),
                pSet->param_d[0], 0.0,
                img_enemyShotLaser[6], 1, r);
        }
        double dx = player.x - pSet->x;
        double dy = player.y - pSet->y;
        pSet->param_d[2] = sqrt(dx * dx + dy * dy);
    }

    // ---- 針の回転(符卡の進行で加速: 「1周目は遅く、終盤は速く」) ----
    if (pSet->param_i[0] == 0) {
        double progress = (double)pSet->count / (double)SPELL_FRAMES;
        if (progress > 1.0) progress = 1.0;
        double omega = (OMEGA_START + (OMEGA_END - OMEGA_START) * progress) * pSet->param_d[3];
        pSet->param_d[0] += omega / 60.0;   // 1フレーム分の回転角
    }

    // 自機の角度と、針が自機の角度をどれだけ進んでいるか(正=通過済み側)
    double pa = atan2(player.y - pSet->y, player.x - pSet->x);
    double d = WrapAngle(pSet->param_d[0] - pa);

    // ---- 記録値の更新(自機の半径へ追従=ポリグラフの針の遊び) ----
    // 遅れをつけて追従するため、急なラフ移動(低速解除ダッシュ等)では
    // 記録が大きく飛び=弾の壁に隙間が開く。静かな動きでは密な壁になる。
    if (pSet->param_i[0] == 0) {
        double dx = player.x - pSet->x;
        double dy = player.y - pSet->y;
        double rPlayer = sqrt(dx * dx + dy * dy);
        pSet->param_d[2] += (rPlayer - pSet->param_d[2]) * RECORD_LERP;
        if (pSet->param_d[2] < R_MIN) pSet->param_d[2] = R_MIN;
        if (pSet->param_d[2] > R_MAX) pSet->param_d[2] = R_MAX;
    }

    // ---- 記録弾の生成(針の通過位置=チャートに線を刻む) ----
    if (pSet->param_i[0] == 0) {
        pSet->param_i[1]--;
        if (pSet->param_i[1] <= 0) {
            double dAbs = fabs(d);
            if (dAbs < NO_SPAWN_ANGLE) {
                // 自機の真上には置かない: 次フレームへ持ち越し。
                // この欠測帯が「小ストレイフで作った隙間」として機能する。
                pSet->param_i[1] = 1;
            }
            else {
                // GetRand(x)は0〜xのx+1種を返すので±3の揺らぎは GetRand(6)-3
                double r = pSet->param_d[2] + (GetRand(6) - 3);
                int color = (pSet->kind == 0) ? 3 : 5;   // シアン / マゼンタ
                AddEnemyShot(pSet,
                    pSet->x + r * cos(pSet->param_d[0]),
                    pSet->y + r * sin(pSet->param_d[0]),
                    pSet->param_d[0], TRACE_SPEED,
                    img_enemyShotScale[color], 2, 0.0);
                // 針が自機の角度近辺を通過中は高密度(原作の観測に対応)
                pSet->param_i[1] = (dAbs < NEAR_ANGLE) ? SPAWN_NEAR : SPAWN_FAR;
            }
        }
    }

    // ---- 交差判定: 針が自機の角度を跨いだら計測ビープ ----
    if (pSet->param_i[0] == 0 && pSet->count > 30) {
        int side = (d >= 0.0) ? 1 : -1;
        if (pSet->param_i[2] != 0 && side != pSet->param_i[2]) {
            StopAndPlaySoundMem(sound_enemyShot_light);
        }
        pSet->param_i[2] = side;
    }

    // ---- 時符終了: 針をレーザーごと外へ射出して計測終了 ----
    // 射出されたレーザーは直進し、画面外でメインルーチンが自動削除する。
    if (pSet->param_i[0] == 0 && pSet->count >= SPELL_FRAMES) {
        pSet->param_i[0] = 1;
        sEnemyShot* pCur = pSet->pEnemyShotHead->next;
        while (pCur != pSet->pEnemyShotHead) {
            if (pCur->param_i[0] == 1) {
                pCur->speed = 8.0;
                pCur->muki = pSet->param_d[0];
            }
            pCur = pCur->next;
        }
        if (pSet->kind == 0) StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    // ---- 全弾更新 ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 1 && pSet->param_i[0] == 0) {
            // 針レーザー(計測中): 現在の針角度へ再配置(回転)
            pShot->x = pSet->x + pShot->param_d[0] * cos(pSet->param_d[0]);
            pShot->y = pSet->y + pShot->param_d[0] * sin(pSet->param_d[0]);
            pShot->muki = pSet->param_d[0];
        }
        else {
            // 記録弾と射出後の針: 直進(画面外の消去はメインルーチン)
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 反応「妖怪ポリグラフ」の発動: 針2本のセットを生成
static void CastPolygraph()
{
    for (int i = 0; i < 2; i++) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotPolygraphNeedle;
        pSet->x = POLY_CENTER_X;
        pSet->y = POLY_CENTER_Y;
        pSet->muki = 0.0;
        pSet->kind = i;
        pSet->alive = SPELL_FRAMES + 600;   // 存在保証(計測中+射出後の飛翔+記録弾の漂流)
        pSet->param_i[0] = 0;               // 計測中
        pSet->param_i[1] = 0;               // スポーンタイマー
        pSet->param_i[2] = 0;               // 交差判定用
        // 針0は真下(自機側)から、針1は120度の位相差・角速度0.82倍で後ろから追いかける
        pSet->param_d[0] = 0.5 * DX_PI + (i == 0 ? 0.0 : 2.0 * DX_PI / 3.0)-DX_PI/10;
        pSet->param_d[1] = 0.0;
        pSet->param_d[2] = 150.0;           // 記録値の初期値(count==0で実値に置換)
        pSet->param_d[3] = (i == 0) ? 1.0 : 0.82+0.065;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}

// 敵本体のパターン: 反応「妖怪ポリグラフ」
void EnemyPat_YoukaiPolygraph_Zai()
{
    static int lastCast = 1;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;   // 仕様により200から変更しない
        lastCast = count;

        // 原作の生存符卡中はボスがほぼ静止するため移動は行わない
        StopAndPlaySoundMem(sound_enemyCharge);   // 発動予告(符卡宣言)
        CastPolygraph();
    }
    else if (count - lastCast >= SPELL_FRAMES + REST_FRAMES) {
        // 時符終了→短い休憩→再演(生存符卡のループ再現)
        lastCast = count;

        StopAndPlaySoundMem(sound_enemyCharge);
        CastPolygraph();
    }
}