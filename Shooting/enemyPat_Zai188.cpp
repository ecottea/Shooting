//--------------------------------------------------------------------------
//  弾幕パターン: 大観覧車「グランド・フェリーウィール」
//
//  ○コンセプト
//    ボス(画面中央)を回転軸=ハブに見立て、敵弾だけで 480x480 の画面いっぱいの
//    観覧車を組み立て、ゆっくり回転させ続ける「動く地形」弾幕。
//
//    観覧車の構造(全て汎用弾の組み合わせで表現):
//      ・リム     = 白の中玉を円周上に32発(半径240 = 画面の半分、上下左右の端に接する)
//      ・スポーク = 白の小玉を8本の放射状直線に(1本9発、間隔19pxですり抜け可能)
//      ・ゴンドラ = 中玉5発のクラスタ×8基(赤/黄/青/緑の4色循環、リムの内側に連結)
//
//    攻撃は観覧車の「運行」に乗せて行う:
//      1. 頂上(12時方向)を通過するゴンドラが乗降弾(重力落下)をばら撒く
//      2. 90°ごとの「乗降停止」の間、プレイヤーに近いスポーク2本から狙い弾を発射
//      3. 1周(停止4回)ごとに回転方向が反転し、リム全弾が内波(収縮リング)を放つ
//      4. HP半分で回転加速(強化)、撃破時は構造弾が全て外向きの破片になって解体
//
//  ○素材の選定(enemyPat_sampleForAI.cpp 記載の一覧から抜粋)
//    小玉(2.5, 白6)          : スポーク ... 細い支柱の表現。間隔を空けて通過可能に
//    中玉(7.0, 白6)          : リム ... 外周の輪
//    中玉(7.0, 赤0/黄1/青4/緑2): ゴンドラ ... 塗り分けで「客室」に見せる
//    中玉(7.0, シアン3)      : 乗降弾(落下弾)
//    中玉(7.0, マゼンタ5)    : スポーク狙い弾
//    中玉(7.0, 橙8)          : リム内波
//    大玉/銃弾/鱗弾/菱形弾/短レーザー/黒(7)は不使用
//      (輪と支柱は小さな玉の並びが最も構造物らしく見えること、
//       攻撃弾は色で構造弾と区別すること、を優先した抜粋)
//    音: sound_enemyCharge  = 組立開始と強化の予告
//        sound_enemyShot_medium  = 運転開始
//        sound_enemyShot_heavy   = 乗降停止(狙い弾)の予告
//        sound_enemyShot_light   = 乗降弾
//        sound_enemyShot_extreme = 内波と解体
//
//  ○実装メモ
//    ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//      画面外弾の消去はメインルーチンが行う仕様のため、ここでは一切行わない。
//    ・構造弾は「ハブ中心の極座標(目標半径, ローカル角度)」を param に持ち、
//      毎フレーム enemy.x/enemy.y を軸に座標を再計算する。
//      これにより観覧車全体が剛体として回転し、ボスが揺れると一緒に揺れる。
//    ・ゴンドラをリムの「内側」に連結しているのは、外側(重力方向)に吊ると
//      画面下で弾が margin(20px) を超えてメインルーチンに自動消去されてしまうため。
//      (構造弾は画面内に留まり続けるのが前提の設計)
//    ・GetRand(x) は 0 以上 x 以下の x+1 種を返すので、
//      ±N の揺らぎは GetRand(2*N) - N で作ること。
//    ・時間系の定数は 60fps 想定。
//--------------------------------------------------------------------------
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ==========================================================================
//  定数(チューニング用)
// ==========================================================================
static const double FERRIS_THETA0 = DX_PI / 8.0;   // 初期角度オフセット22.5°(開幕時スポークが真下を向かないように)
static const double FERRIS_RIM_R = 240.0;         // リム半径 = 画面480の半分(観覧車が画面いっぱい)
static const double FERRIS_CAB_R = 214.0;         // ゴンドラ客室クラスタ中心の半径(リムの内側26px)
static const double FERRIS_SPOKE_R0 = 34.0;          // スポーク弾の始端半径(ボス周囲は空けて攻撃できるように)
static const double FERRIS_SPOKE_DR = 19.0;          // スポーク弾の間隔(玉と玉の間に14pxのすり抜け隙間)
static const int    FERRIS_SPOKE_N = 9;             // スポーク1本あたりの弾数
static const int    FERRIS_SPOKE_NUM = 8*2;             // スポーク本数 = ゴンドラ数
static const int    FERRIS_RIM_N = 32;            // リムの弾数(11.25°間隔)
static const double FERRIS_OMEGA = DX_PI * 2.0 / (22.0 * 60.0)*1.5; // 角速度(1周22秒@60fps)
static const double FERRIS_OMEGA_UP = 1.35;          // 強化時の回転倍率
static const int    FERRIS_FLY_TIME = 46;            // 組立時の飛行時間(フレーム)
static const int    FERRIS_FORM_END = 96;            // 組立完了フレーム(セットcount)
static const int    FERRIS_STOP_TIME = 70;            // 乗降停止の長さ(フレーム)
static const double FERRIS_STOP_STEP = DX_PI / 2.0;   // 90°ごとに停止
static const double FERRIS_DROP_WIN = 0.30;          // 「頂上付近」判定窓(±0.30rad ≈ ±17°)
static const double FERRIS_DROP_G = 0.06;          // 乗降弾の重力(毎フレームの加速量)
static const double FERRIS_DROP_VMAX = 7.0;           // 乗降弾の最高速度

// ゴンドラ客室の塗装色(中玉の色番号): 赤→黄→青→緑 の4色循環
static const int FERRIS_CABIN_COLOR[4] = { 0, 1, 4, 2 };

// 弾の役割ID(sEnemyShot::param_i[0] に格納)
enum {
    FERRIS_RIM = 0,   // リム(外周の輪)        ... 極座標・構造弾
    FERRIS_SPOKE,     // スポーク(支柱)        ... 極座標・構造弾
    FERRIS_GONDOLA,   // ゴンドラ(客室)        ... 極座標・構造弾
    FERRIS_DROP,      // 乗降弾(重力落下)      ... 直線運動+重力
    FERRIS_TRACER,    // スポーク狙い弾        ... 直線運動
    FERRIS_WAVE,      // リム内波(収縮リング)  ... 直線運動
    FERRIS_DEBRIS,    // 解体破片              ... 直線運動
};

// ==========================================================================
//  ヘルパー
// ==========================================================================

// 効果音の再生(鳴っている場合は止めてから鳴らす: sample の作法に準拠)
static void Ferris_PlaySound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 角度差 a-b を [-PI, PI] に正規化して返す
static double Ferris_AngleDiff(double a, double b)
{
    double d = fmod(a - b + DX_PI, DX_PI * 2.0);
    if (d < 0.0) d += DX_PI * 2.0;
    return d - DX_PI;
}

// 弾をセットのリスト末尾に追加する(リンク操作は sample の作法に準拠)
static sEnemyShot* Ferris_AddShot(sEnemyShotSet* pSet, double x, double y,
    double muki, double speed, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// ==========================================================================
//  観覧車の構造物生成(セットcount==0 のフレームに1度だけ呼ぶ)
//  全構造弾をハブ原点(半径0)で生成し、radial 方向へ飛ばして配置する「組立」演出。
//  param_d[0]=目標半径  param_d[1]=ローカル角度(車輪固定)
//  param_d[4]=現在半径  param_d[5]=飛行速度
//  param_i[1]=0:飛行中 / 1:配置完了   param_i[2]=出発までの遅延フレーム
// ==========================================================================
static void Ferris_BuildStructure(sEnemyShotSet* pSet)
{
    const double hubX = enemy.x;
    const double hubY = enemy.y;

    // --- リム: 白の中玉32発 ---
    for (int k = 0; k < FERRIS_RIM_N; k++) {
        double a = FERRIS_THETA0 + k * (DX_PI * 2.0 / FERRIS_RIM_N);
        sEnemyShot* p = Ferris_AddShot(pSet, hubX, hubY, 0.0, 0.0,
            img_enemyShotMediumBall[6]); // 白
        p->param_i[0] = FERRIS_RIM;
        p->param_i[2] = 0;                                          // 即出発
        p->param_d[0] = FERRIS_RIM_R;
        p->param_d[1] = a;
        p->param_d[4] = 0.0;
        p->param_d[5] = FERRIS_RIM_R / (double)FERRIS_FLY_TIME;
    }

    // --- スポーク: 白の小玉 8本×9発 ---
    for (int s = 0; s < FERRIS_SPOKE_NUM; s++) {
        double a = FERRIS_THETA0 + s * (DX_PI / 4.0/2);
        for (int j = 0; j < FERRIS_SPOKE_N; j++) {
            double r = FERRIS_SPOKE_R0 + FERRIS_SPOKE_DR * j;
            sEnemyShot* p = Ferris_AddShot(pSet, hubX, hubY, 0.0, 0.0,
                img_enemyShotSmallBall[6]); // 白
            p->param_i[0] = FERRIS_SPOKE;
            p->param_i[2] = 8;                                          // リムより少し遅れて出発
            p->param_d[0] = r;
            p->param_d[1] = a;
            p->param_d[4] = 0.0;
            p->param_d[5] = r / (double)FERRIS_FLY_TIME;
        }
    }

    // --- ゴンドラ: 中玉5発のクラスタ×8基(リムの内側に連結) ---
    //  客室は中心1発+半径方向±9px+接線方向±9px の「十字」配置で塊に見せる。
    for (int s = 0; s < FERRIS_SPOKE_NUM; s++) {
        double a = FERRIS_THETA0 + s * (DX_PI / 4.0/2);
        int color = FERRIS_CABIN_COLOR[s % 4];
        const double dr[5] = { 0.0, -9.0, 9.0, 0.0, 0.0 };
        const double dt[5] = { 0.0, 0.0, 0.0, -9.0 / FERRIS_CAB_R, 9.0 / FERRIS_CAB_R };
        for (int j = 0; j < 5; j++) {
            double r = FERRIS_CAB_R + dr[j];
            sEnemyShot* p = Ferris_AddShot(pSet, hubX, hubY, 0.0, 0.0,
                img_enemyShotMediumBall[color]);
            p->param_i[0] = FERRIS_GONDOLA;
            p->param_i[2] = 20;                                         // 最後に「取り付けられる」
            p->param_d[0] = r;
            p->param_d[1] = a + dt[j];
            p->param_d[4] = 0.0;
            p->param_d[5] = r / (double)FERRIS_FLY_TIME;
        }
    }
}

// ==========================================================================
//  攻撃1: 乗降停止中の狙い弾(プレイヤーに近いスポーク2本から支柱に沿って外へ)
// ==========================================================================
static void Ferris_FireTracers(sEnemyShotSet* pSet, double hubX, double hubY, double theta)
{
    double phi = atan2(player.y - hubY, player.x - hubX);

    // プレイヤー方向に最も近いスポーク2本を探す
    int k1 = 0, k2 = 1;
    double d1 = 1e9, d2 = 1e9;
    for (int k = 0; k < FERRIS_SPOKE_NUM; k++) {
        double w = theta + FERRIS_THETA0 + k * (DX_PI / 4.0/2);
        double d = fabs(Ferris_AngleDiff(w, phi));
        if (d < d1) { d2 = d1; k2 = k1; d1 = d; k1 = k; }
        else if (d < d2) { d2 = d; k2 = k; }
    }

    const double angle[2] = { theta + FERRIS_THETA0 + k1 * (DX_PI / 4.0/2),
                              theta + FERRIS_THETA0 + k2 * (DX_PI / 4.0/2) };
    for (int i = 0; i < 2; i++) {
        // マゼンタ中玉。ハブのすぐ外(r=26)からスポークに沿って走らせる。
        sEnemyShot* p = Ferris_AddShot(pSet,
            hubX + 26.0 * cos(angle[i]),
            hubY + 26.0 * sin(angle[i]),
            angle[i], 6.2,
            img_enemyShotMediumBall[5]); // マゼンタ
        p->param_i[0] = FERRIS_TRACER;
    }
}

// ==========================================================================
//  攻撃2: リム内波(1周記念。リム32発が一斉にハブ方向へ低速弾を放つ収縮リング)
// ==========================================================================
static void Ferris_FireWave(sEnemyShotSet* pSet, double hubX, double hubY, double theta)
{
    for (int k = 0; k < FERRIS_RIM_N; k++) {
        double w = theta + FERRIS_THETA0 + k * (DX_PI * 2.0 / FERRIS_RIM_N);
        // オレンジ中玉。リムの位置からハブへ向けてゆっくり収縮し、
        // ハブを通り抜けた後は外側へ広がるリングとして押し返してくる。
        sEnemyShot* p = Ferris_AddShot(pSet,
            hubX + FERRIS_RIM_R * cos(w),
            hubY + FERRIS_RIM_R * sin(w),
            w + DX_PI, 1.4,
            img_enemyShotMediumBall[8]); // オレンジ
        p->param_i[0] = FERRIS_WAVE;
    }
}

// ==========================================================================
//  攻撃3: ゴンドラの乗降弾(頂上付近を通過するゴンドラが真下へ重力落下弾を1発)
// ==========================================================================
static void Ferris_TryDrop(sEnemyShotSet* pSet, double hubX, double hubY, double theta)
{
    // 頂上(12時方向)に最も近いゴンドラを探す
    int bestK = 0;
    double bestD = 1e9;
    for (int k = 0; k < FERRIS_SPOKE_NUM; k++) {
        double w = theta + FERRIS_THETA0 + k * (DX_PI / 4.0);
        double d = fabs(Ferris_AngleDiff(w, -DX_PI / 2.0));
        if (d < bestD) { bestD = d; bestK = k; }
    }

    if (bestD < FERRIS_DROP_WIN) {
        double w = theta + FERRIS_THETA0 + bestK * (DX_PI / 4.0);
        double cx = hubX + FERRIS_CAB_R * cos(w);
        double cy = hubY + FERRIS_CAB_R * sin(w);
        // シアン中玉。GetRand(12) は 0〜12 の13種 → x方向の揺らぎ ±6px。
        sEnemyShot* p = Ferris_AddShot(pSet,
            cx + (GetRand(12) - 6), cy,
            DX_PI / 2.0, 0.8,
            img_enemyShotMediumBall[3]); // シアン
        p->param_i[0] = FERRIS_DROP;
        Ferris_PlaySound(sound_enemyShot_light);
    }
}

// ==========================================================================
//  観覧車セットの毎フレーム更新(状態機械+全弾移動)
//
//  sEnemyShotSet の param の使い方:
//    param_i[0] = 相位 0:組立 1:回転 2:乗降停止 3:解体
//    param_i[2] = 停止回数(4回で1周 → 方向反転+内波)
//    param_i[3] = 回転方向 (+1 / -1)
//    param_i[4] = 停止中の残りフレーム
//    param_i[5] = 強化フラグ(HP半分以下)
//    param_i[6] = 解体演出済みフラグ
//    param_d[0] = 観覧車の現在角度(ラジアン、巻き戻さず累積)
//    param_d[2] = 次回停止予定角度
// ==========================================================================
static void FerrisWheel_Update(sEnemyShotSet* pEnemyShotSet)
{
    // 注意: count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
    //       画面外弾の消去はメインルーチンが行うので、ここでは行わない。

    const double hubX = enemy.x;
    const double hubY = enemy.y;

    int& phase = pEnemyShotSet->param_i[0];
    int& stops = pEnemyShotSet->param_i[2];
    int& dir = pEnemyShotSet->param_i[3];
    int& stopT = pEnemyShotSet->param_i[4];
    int& enrage = pEnemyShotSet->param_i[5];
    int& collapse = pEnemyShotSet->param_i[6];
    double& theta = pEnemyShotSet->param_d[0];
    double& nextStop = pEnemyShotSet->param_d[2];

    // ---- 撃破時: 観覧車の解体(全構造弾を外向きの無害...ではなく破片として放散) ----
    if (collapse == 0 && enemy.hp <= 0+10) {
        collapse = 1;
        phase = 3;
        Ferris_PlaySound(sound_enemyShot_extreme);
        for (sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;
            p != pEnemyShotSet->pEnemyShotHead; p = p->next) {
            if (p->param_i[0] == FERRIS_RIM || p->param_i[0] == FERRIS_SPOKE ||
                p->param_i[0] == FERRIS_GONDOLA) {
                // 今いる位置からハブの反対方向へ飛び出す(観覧車が砕け散る演出)。
                // GetRand(30) は 0〜30 の31種 → 速度 3.0〜6.0。
                p->muki = atan2(p->y - hubY, p->x - hubX);
                p->speed = 3.0 + GetRand(30) / 10.0;
                p->param_i[0] = FERRIS_DEBRIS;
            }
        }
    }

    // ---- 強化判定(HP半分以下): 回転加速+乗降弾間隔短縮、予告音 ----
    if (enrage == 0 && phase != 3 && enemy.hp > 0 && enemy.hp <= enemy.maxHp / 2) {
        enrage = 1;
        Ferris_PlaySound(sound_enemyCharge);
    }

    if (pEnemyShotSet->count == 0) {
        // ---- 組立開始 ----
        Ferris_PlaySound(sound_enemyCharge);
        Ferris_BuildStructure(pEnemyShotSet);
    }
    else if (phase == 0) {
        // ---- 組立完了 → 運転開始 ----
        if (pEnemyShotSet->count >= FERRIS_FORM_END) {
            phase = 1;
            Ferris_PlaySound(sound_enemyShot_medium);
        }
    }
    else if (phase == 1 || phase == 2) {
        // ---- 回転と乗降停止の状態機械 ----
        double omega = FERRIS_OMEGA * (enrage ? FERRIS_OMEGA_UP : 1.0) * dir;
        if (phase == 1) {
            theta += omega;
            bool crossed = (dir > 0) ? (theta >= nextStop) : (theta <= nextStop);
            if (crossed) {
                theta = nextStop;
                phase = 2;
                stopT = FERRIS_STOP_TIME;
                stops++;
                Ferris_PlaySound(sound_enemyShot_heavy);
                Ferris_FireTracers(pEnemyShotSet, hubX, hubY, theta);
                if (stops % 4 == 0) {
                    dir = -dir;   // 1周ごとに回転方向を反転
                    Ferris_FireWave(pEnemyShotSet, hubX, hubY, theta);
                    Ferris_PlaySound(sound_enemyShot_extreme);
                }
            }
        }
        else {
            stopT--;
            if (stopT == 52 || stopT == 34) {
                Ferris_FireTracers(pEnemyShotSet, hubX, hubY, theta);
            }
            if (stopT <= 0) {
                phase = 1;
                nextStop += (DX_PI / 2.0) * dir;
            }
        }

        // ---- ゴンドラの乗降弾(回転中・停止中ともに行う) ----
        int dropInterval = enrage ? 18 : 26;
        if (pEnemyShotSet->count % dropInterval == 0) {
            Ferris_TryDrop(pEnemyShotSet, hubX, hubY, theta);
        }
    }

    // ---- 全弾の移動(役割別) ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int role = pShot->param_i[0];
        if (role == FERRIS_RIM || role == FERRIS_SPOKE || role == FERRIS_GONDOLA) {
            // 構造弾: 極座標から毎フレーム再計算(剛体回転)
            if (pShot->param_i[1] == 0) {
                // 組立中: ハブから半径方向へ飛び出して所定の位置へ
                if (pShot->param_i[2] > 0) {
                    pShot->param_i[2]--;
                }
                else {
                    pShot->param_d[4] += pShot->param_d[5];
                    if (pShot->param_d[4] >= pShot->param_d[0]) {
                        pShot->param_d[4] = pShot->param_d[0];
                        pShot->param_i[1] = 1;   // 配置完了
                    }
                }
            }
            double w = theta + pShot->param_d[1];
            double r = pShot->param_d[4];
            pShot->x = hubX + r * cos(w);
            pShot->y = hubY + r * sin(w);
        }
        else if (role == FERRIS_DROP) {
            // 乗降弾: 真下へ重力落下
            pShot->speed += FERRIS_DROP_G;
            if (pShot->speed > FERRIS_DROP_VMAX) pShot->speed = FERRIS_DROP_VMAX;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            // 狙い弾・内波・解体破片: 等速直線運動
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ==========================================================================
//  敵本体のパターン
// ==========================================================================
void EnemyPat_FerrisWheel_Zai()
{
    if (count == 1) {
        // ボス = 観覧車の回転軸(ハブ)。画面中央に配置する。
        enemy.x = 240.0;
        enemy.y = 240.0;
        enemy.maxHp = enemy.hp = 300; // 200から変更しないこと

        // 観覧車全体(構造弾+攻撃弾)を1つの弾セットで管理する
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = FerrisWheel_Update;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 100000; // 撃破まで観覧車を存続させる

        // 状態機械の初期化(param_* はゼロ初期化済みだが、意味を明示しておく)
        pEnemyShotSet->param_i[0] = 0;   // 相位: 0=組立
        pEnemyShotSet->param_i[2] = 0;   // 停止回数
        pEnemyShotSet->param_i[3] = 1;   // 回転方向: 最初は反時計回り
        pEnemyShotSet->param_i[4] = 0;   // 停止残りフレーム
        pEnemyShotSet->param_i[5] = 0;   // 強化フラグ
        pEnemyShotSet->param_i[6] = 0;   // 解体演出済みフラグ
        pEnemyShotSet->param_d[0] = 0.0; // 観覧車の角度
        pEnemyShotSet->param_d[2] = FERRIS_THETA0 + FERRIS_STOP_STEP; // 次回停止角度

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        // ハブ(ボス)は画面中央でわずかに揺れるだけ。
        // 構造弾は毎フレーム enemy.x/enemy.y を軸に再計算されるので、
        // 観覧車全体がボスと一緒にゆったり揺れて「生きた機械」に見える。
        enemy.x = 240.0 + sin(count * 0.017) * 5.0*2;
        enemy.y = 240.0 + cos(count * 0.011) * 4.0/2;
    }
}
