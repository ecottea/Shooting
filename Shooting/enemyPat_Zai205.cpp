// enemyPat_Tmp.cpp
// 敵弾パターン: 星陣『六芒輪転』 ― 敵弾だけで描く回転六芒星の魔法陣
//
// ---------------------------------------------------------------
// [コンセプト]
//   ボスの足元に敵弾だけで六芒星の魔法陣を「召喚」し、外陣と内輪を
//   逆回転させて詠唱 → 発動の瞬間に陣を構成する全弾を一斉に解放する。
//   専用素材は使わず、既存の弾種の「配置と運動」だけで魔法陣を表現する。
//
// [流れ] (pEnemyShotSet->count 基準 / 60fps前提)
//   P0 展開   0〜23f   : 半径0→RをeaseOut補間。魔法陣が広がりながら召喚される
//   P1 詠唱   24〜209f : 外陣 +45°/s、内輪 -90°/s で逆回転(魔法陣の回転演出)
//   P2 発動   210f〜   : ①六芒星の線72発が辺の向きへ一斉滑走
//                       ②ルーン6個が6f間隔で12方向のリング弾に炸裂
//                       ③内輪16発は48f遅れて放射状に脱出(二段攻撃)
//   発動後は300f周期で再詠唱。詠唱後の空き時間には3-way自機狙いの牽制弾。
//
// [素材の選定] (enemyPat_sampleForAI.cpp の一覧から抜粋)
//   中玉・白(6)     : 六芒星の線   … 小玉では線が視認できないため中間サイズを短間隔で並べる
//   中玉・黄(1)     : ルーン(頂点) … 魔法陣の節目。金色で目立たせる
//   中玉・シアン(3) : 内輪         … 白の星と色分けし、逆回転が見えるようにする
//   鱗弾・赤(0)     : リング弾     … 細く速い弾で炸裂感を出す
//   銃弾・橙(8)     : 牽制弾       … 細身で自機狙いに向く
//   効果音: 召喚時 sound_enemyCharge / 発動時 sound_enemyShot_extreme
//           牽制時 sound_enemyShot_light
//
// [仕様上の取り決め]
//   - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//     画面外の弾の消去はメインルーチンの担当。このファイルでは count を参照するだけ
//   - GetRand(x) は 0〜x の x+1 種類を返す。±1 の揺らしには GetRand(2)-1 を使う
//   - 弾はプールから再利用されるため、使用するメンバは生成時に必ず初期化する
// ---------------------------------------------------------------

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  調整パラメータ
// ============================================================
static const int    CAST_INTERVAL = 300-100;     // 再詠唱までの間隔(フレーム)
static const double CIRCLE_Y_OFFSET = 112.0;   // 敵から陣の中心までのオフセット
static const double R_OUTER = 104.0;   // 魔法陣の外周半径(480x480の画面内に収まる範囲)
static const double R_INNER = 45.0;    // 内輪の半径
static const int    N_EDGE_SHOT = 12*2;      // 六芒星の1辺あたりの弾数
static const int    N_INNER_SHOT = 16*2;      // 内輪の弾数
static const int    DEPLOY_FRAMES = 24;      // 展開にかかるフレーム数
static const int    ACTIVATE_FRAME = 210-100;     // 発動フレーム(set count 基準)
static const double OMEGA_OUTER = 45.0 / 60.0 * (DX_PI / 180.0); // 外陣の角速度 rad/frame(+45°/s)
static const double OMEGA_INNER = -90.0 / 60.0 * (DX_PI / 180.0); // 内輪の角速度 rad/frame(-90°/s)
static const double LINE_SPEED = 3.2;     // 星の線の解放速度
static const double RING_SPEED = 4.5;     // ルーンのリング弾の速度
static const double INNER_SPEED = 4.0;     // 内輪の脱出速度
static const int    INNER_DELAY = 48;      // 発動から内輪の解放までの遅延フレーム
static const int    N_RING_SHOT = 12;      // ルーン1個あたりのリング弾数
static const int    RUNE_STAGGER = 6;       // ルーン炸裂の時間差(フレーム)

// ============================================================
//  弾ごとの状態管理(param_i / param_d の用途)
// ============================================================
// param_i[0] : 状態       0=ORBIT(陣に保持されて回転) 1=FREE(等速直進)
// param_i[1] : 役割       0=なし 1=ルーン 2=星の線 3=内輪
// param_i[2] : ルーン番号(0〜5) 発動の時間差に使用
// param_i[3] : 解放済みフラグ
// param_d[0] : 陣内の基準偏角(rad)
// param_d[1] : 陣内の動径
// param_d[2] : 解放方向(星の線: 辺の向き。解放時に回転分を加算)
// param_d[3] : 角速度(rad/frame)

static const int ST_ORBIT = 0;
static const int ST_FREE = 1;

static const int PT_NONE = 0;
static const int PT_RUNE = 1;
static const int PT_LINE = 2;
static const int PT_INNER = 3;

// ============================================================
//  共通ヘルパー
// ============================================================

// 展開中の半径係数(0→1, easeOutCubic: 減速しながら広がる)
static double DeployFactor(int t)
{
    if (t >= DEPLOY_FRAMES) return 1.0;
    double x = (double)t / (double)DEPLOY_FRAMES;
    return 1.0 - (1.0 - x) * (1.0 - x) * (1.0 - x);
}

// 弾を1発生成してセットの連結リスト末尾へ登録する
static sEnemyShot* AddShot(sEnemyShotSet* pEnemyShotSet, double x, double y,
    double muki, double speed, int kind,
    int state, int role, double angle, double radius)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;

    // プールは再利用されるため、使用する項目はすべて明示的に初期化する
    pEnemyShot->count = 0;              // インクリメントはメインルーチン担当
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;
    for (int i = 0; i < 16; i++) {
        pEnemyShot->param_i[i] = 0;
        pEnemyShot->param_d[i] = 0.0;
    }
    pEnemyShot->param_i[0] = state;
    pEnemyShot->param_i[1] = role;
    pEnemyShot->param_d[0] = angle;
    pEnemyShot->param_d[1] = radius;

    // リスト末尾へ追加
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

    return pEnemyShot;
}

// 弾セットを生成して全体リストへ登録する
static sEnemyShotSet* CreateShotSet(double x, double y,
    void (*patternFunc)(sEnemyShotSet*), int alive)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;

    pEnemyShotSet->count = 0;           // インクリメントはメインルーチン担当
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = 0;
    pEnemyShotSet->alive = alive;
    for (int i = 0; i < 16; i++) {
        pEnemyShotSet->param_i[i] = 0;
        pEnemyShotSet->param_d[i] = 0.0;
    }

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    return pEnemyShotSet;
}

// ============================================================
//  弾セットのパターン関数
// ============================================================

// 牽制弾用: 等速直進
static void ShotStraight(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 魔法陣本体: 配置 → 逆回転の詠唱 → 一斉解放 を管理する
static void ShotMagicCircle(sEnemyShotSet* pEnemyShotSet)
{
    const int t = pEnemyShotSet->count;    // 参照のみ(更新はメインルーチン)
    const double factor = DeployFactor(t);

    // ---- 詠唱の最初のフレーム: 陣を構成する弾を配置する ----
    if (t == 0) {
        const double cx = pEnemyShotSet->x;
        const double cy = pEnemyShotSet->y;
        const double base = pEnemyShotSet->param_d[0];   // 六芒星の基準角度

        // (1) ルーン: 外周の6頂点(中玉・黄)
        for (int k = 0; k < 6; k++) {
            double ang = base + k * (DX_PI / 3.0);
            sEnemyShot* pShot = AddShot(pEnemyShotSet, cx, cy, 0.0, 0.0,
                img_enemyShotMediumBall[1],
                ST_ORBIT, PT_RUNE, ang, R_OUTER);
            pShot->param_i[2] = k;             // ルーン番号(発動の時間差用)
            pShot->param_d[3] = OMEGA_OUTER;   // 外陣と一緒に回転
        }

        // (2) 六芒星の線: 各頂点から2つ隣の頂点へ結んだ6本の辺(中玉・白)
        //     辺の両端はルーンと共有するので端点には置かない
        for (int e = 0; e < 6; e++) {
            double aa = base + e * (DX_PI / 3.0);
            double ab = base + ((e + 2) % 6) * (DX_PI / 3.0);
            double ax = cx + R_OUTER * cos(aa);
            double ay = cy + R_OUTER * sin(aa);
            double bx = cx + R_OUTER * cos(ab);
            double by = cy + R_OUTER * sin(ab);
            double dir = atan2(by - ay, bx - ax);   // 辺の向き(解放方向の基準)

            for (int k = 1; k <= N_EDGE_SHOT; k++) {
                double s = (double)k / (double)(N_EDGE_SHOT + 1);
                double sx = ax + (bx - ax) * s;
                double sy = ay + (by - ay) * s;
                sEnemyShot* pShot = AddShot(pEnemyShotSet, cx, cy, 0.0, 0.0,
                    img_enemyShotMediumBall[6],
                    ST_ORBIT, PT_LINE,
                    atan2(sy - cy, sx - cx),              // 陣内の偏角
                    sqrt((sx - cx) * (sx - cx) + (sy - cy) * (sy - cy))); // 陣内の動径
                pShot->param_d[2] = dir;          // 解放方向(回転分は解放時に加算)
                pShot->param_d[3] = OMEGA_OUTER;
            }
        }

        // (3) 内輪: 星の内側で逆向きに回転する装飾リング(中玉・シアン)
        for (int k = 0; k < N_INNER_SHOT; k++) {
            double ang = base + (DX_PI / 6.0) + k * (2.0 * DX_PI / (double)N_INNER_SHOT);
            sEnemyShot* pShot = AddShot(pEnemyShotSet, cx, cy, 0.0, 0.0,
                img_enemyShotMediumBall[3],
                ST_ORBIT, PT_INNER, ang, R_INNER);
            pShot->param_d[3] = OMEGA_INNER;      // 外陣と逆回転
        }
        return;   // 配置フレームはここで終了(次フレームから回転開始)
    }

    // ---- 発動の瞬間 ----
    if (t == ACTIVATE_FRAME) {
        StopAndPlaySoundMem(sound_enemyShot_extreme);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next;   // 炸裂時に弾を追加するため先に保存

        if (pShot->param_i[0] == ST_ORBIT) {
            // 陣に保持された弾: 中心の周りの極座標から毎フレーム再計算
            // (角度を個別積算しないので陣が歪まない)
            double rad = pShot->param_d[1] * factor;
            double ang = pShot->param_d[0] + pShot->param_d[3] * t;
            pShot->x = pEnemyShotSet->x + rad * cos(ang);
            pShot->y = pEnemyShotSet->y + rad * sin(ang);

            // 解放判定(各弾1回だけ。== ではなく >= なのでフレーム飛ばしにも強い)
            if (pShot->param_i[3] == 0) {
                int releaseAt = ACTIVATE_FRAME;
                if (pShot->param_i[1] == PT_INNER) releaseAt += INNER_DELAY;
                if (pShot->param_i[1] == PT_RUNE)  releaseAt += pShot->param_i[2] * RUNE_STAGGER;

                if (t >= releaseAt) {
                    pShot->param_i[3] = 1;

                    if (pShot->param_i[1] == PT_LINE) {
                        // 星の線: 辺の向きへ一斉滑走(陣の回転分を加算して現在の向きへ)
                        pShot->muki = pShot->param_d[2] + pShot->param_d[3] * t;
                        pShot->speed = LINE_SPEED;
                        pShot->param_i[0] = ST_FREE;
                    }
                    else if (pShot->param_i[1] == PT_INNER) {
                        // 内輪: 現在位置から放射状に脱出(星の抜け道で待つ相手を捉える二段攻撃)
                        pShot->muki = atan2(pShot->y - pEnemyShotSet->y,
                            pShot->x - pEnemyShotSet->x);
                        pShot->speed = INNER_SPEED;
                        pShot->param_i[0] = ST_FREE;
                    }
                    else if (pShot->param_i[1] == PT_RUNE) {
                        // ルーン: 12方向のリング弾に炸裂(自分はその1発目に転用)
                        double phase = pShot->param_i[2] * (20.0 * DX_PI / 180.0);
                        pShot->muki = phase;
                        pShot->speed = RING_SPEED;
                        pShot->kind = img_enemyShotScale[0];
                        pShot->param_i[0] = ST_FREE;

                        for (int k = 1; k < N_RING_SHOT; k++) {
                            AddShot(pEnemyShotSet, pShot->x, pShot->y,
                                phase + k * (2.0 * DX_PI / (double)N_RING_SHOT),
                                RING_SPEED, img_enemyShotScale[0],
                                ST_FREE, PT_NONE, 0.0, 0.0);
                        }
                    }
                }
            }
        }

        if (pShot->param_i[0] == ST_FREE) {
            // 自由飛行: 等速直進(画面外の消去はメインルーチン)
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pNext;
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================

// 敵本体のパターン: 星陣『六芒輪転』
void EnemyPat_MagicCircle_Zai()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200;   // 200から変更しないこと
    }

    // わずかに浮遊(陣の中心は詠唱開始時に固定されるので処理は単純のまま)
    enemy.y = 48.0 + sin(count * 0.02) * 6.0;

    int phase = count % CAST_INTERVAL;   // 1周300フレームの呪文ループ

    // ---- 陣の詠唱開始 ----
    if (phase == 1) {
        sEnemyShotSet* pEnemyShotSet = CreateShotSet(enemy.x, enemy.y + CIRCLE_Y_OFFSET,
            ShotMagicCircle, 360);
        // 六芒星の基準角度: 頂点が真下(プレイヤー側)を向くように
        // GetRand(2) は 0〜2 の 3種類を返すので (GetRand(2)-1) で -1/0/+1 になる
        pEnemyShotSet->param_d[0] = DX_PI / 2.0 + (GetRand(2) - 1) * (10.0 * DX_PI / 180.0);

        StopAndPlaySoundMem(sound_enemyCharge);   // 召喚の予告音
    }

    // ---- 詠唱後の牽制: 3-way自機狙い ----
    if (phase >= ACTIVATE_FRAME + 30 && phase % 24 == 0) {
        sEnemyShotSet* pEnemyShotSet = CreateShotSet(enemy.x, enemy.y + 10.0, ShotStraight, 150);
        double aim = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        for (int i = -1; i <= 1; i++) {
            AddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                aim + i * 0.21, 3.5, img_enemyShotBullet[8],
                ST_FREE, PT_NONE, 0.0, 0.0);
        }
        StopAndPlaySoundMem(sound_enemyShot_light);
    }
}