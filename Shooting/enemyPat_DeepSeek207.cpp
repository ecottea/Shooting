// enemyPat_mirror_history.cpp
//
// 弾幕：鏡像履歴カレイド（自己履歴鏡像弾幕）
//
// 敵本体はほとんど弾を撃たない。
// 代わりに「プレイヤー自身の移動軌跡」を一定時間記録し、
// その軌跡を左右反転・上下反転・180度回転・中心相似（拡大/縮小）で
// 複数の弾列として再生する。
// プレイヤーは敵弾ではなく「自分の過去の移動経路の鏡像」を避けることになる。
//
// 使用素材：
//   画像 : img_enemyShotSmallBall[], img_enemyShotMediumBall[]
//   音   : sound_enemyCharge（記録開始予告）, sound_enemyShot_extreme（再生開始）
//          sound_enemyShot_light は未使用（静かな予兆演出のため）
//   規約 : count, pEnemyShotSet->count, pEnemyShot->count のインクリメント、
//          画面外弾の消去はメインルーチン側で行われる前提。
//          GetRand(x) は 0〜x の x+1 種類の整数を返す点に注意。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// =====================================================================
// 定数
// =====================================================================
static const int TRAJ_MAX = 90;   // 記録サンプル数
static const int TRAJ_INTERVAL = 2;    // 何フレームに1サンプル記録するか
static const int RECORD_END = (TRAJ_MAX - 1) * TRAJ_INTERVAL; // 178
static const int PLAYBACK_START = 190;  // 再生開始（記録終了から少し間を置く）
static const int NUM_GATES = 6;    // 鏡像ゲート数
static const int GATE_STAGGER = 15;   // ゲート出現間隔
static const int BULLET_LIFETIME = 260;  // 弾の寿命（フレーム）

// =====================================================================
// 記録バッファ
// =====================================================================
static double trajX[TRAJ_MAX];
static double trajY[TRAJ_MAX];
static int    trajFilled = 0;   // 記録済みサンプル数

// =====================================================================
// サイクル管理
// =====================================================================
static int cycleStart = 1;
static int gatesSpawned = 0;

// =====================================================================
// 変換の種類
// =====================================================================
enum {
    TR_IDENTITY = 0,   // そのまま
    TR_MIRROR_X,       // 左右反転
    TR_MIRROR_Y,       // 上下反転
    TR_ROTATE_180,     // 180度回転
    TR_SCALE_SMALL,    // 中心相似 0.6倍
    TR_SCALE_LARGE,    // 中心相似 1.4倍
};

// 点の変換（画面 480x480、中心 (240,240) 基準）
static void TransformPoint(double x, double y, int type, double* ox, double* oy)
{
    const double cx = 240.0, cy = 240.0;
    switch (type) {
    case TR_IDENTITY:    *ox = x;                       *oy = y;                       break;
    case TR_MIRROR_X:    *ox = 480.0 - x;               *oy = y;                       break;
    case TR_MIRROR_Y:    *ox = x;                       *oy = 480.0 - y;               break;
    case TR_ROTATE_180:  *ox = 480.0 - x;               *oy = 480.0 - y;               break;
    case TR_SCALE_SMALL: *ox = cx + (x - cx) * 0.6;     *oy = cy + (y - cy) * 0.6;     break;
    case TR_SCALE_LARGE: *ox = cx + (x - cx) * 1.4;     *oy = cy + (y - cy) * 1.4;     break;
    default:             *ox = x;                       *oy = y;                       break;
    }
}

// 方向ベクトルの変換（鏡像は成分反転、相似は方向不変）
static void TransformDir(double dx, double dy, int type, double* odx, double* ody)
{
    switch (type) {
    case TR_IDENTITY:    *odx = dx; *ody = dy; break;
    case TR_MIRROR_X:    *odx = -dx; *ody = dy; break;
    case TR_MIRROR_Y:    *odx = dx; *ody = -dy; break;
    case TR_ROTATE_180:  *odx = -dx; *ody = -dy; break;
    case TR_SCALE_SMALL:
    case TR_SCALE_LARGE:
    default:             *odx = dx; *ody = dy; break;
    }
}

// =====================================================================
// 記録フェーズ中の誘導弾（プレイヤーを動かし、軌跡に多様性を与える）
// =====================================================================
static void ShotAimedSimple(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = pEnemyShotSet->muki;
        pEnemyShot->speed = 1.6;
        pEnemyShot->kind = img_enemyShotSmallBall[4]; // 青の小玉
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// =====================================================================
// 鏡像履歴の再生パターン
//   ゲートごとに1セット。param_i[0] に変換種類、param_i[1] に逆再生フラグ。
//   2フレームに1サンプルずつ弾として射出し、移動と寿命管理を行う。
// =====================================================================
static void ShotMirrorHistory(sEnemyShotSet* pEnemyShotSet)
{
    int type = pEnemyShotSet->param_i[0];
    int reverse = pEnemyShotSet->param_i[1];

    // ---- 新しいサンプルを弾として射出 ----
    if (pEnemyShotSet->count % 2 == 0 && trajFilled > 0) {
        int idx = pEnemyShotSet->count / 2;
        if (idx < trajFilled) {
            int actual = reverse ? (trajFilled - 1 - idx) : idx;
            int next = reverse ? (actual - 1) : (actual + 1);

            double sx = trajX[actual];
            double sy = trajY[actual];

            // 局所的な進行方向
            double vx = 0.0, vy = 1.0;
            if (next >= 0 && next < trajFilled) {
                vx = trajX[next] - sx;
                vy = trajY[next] - sy;
            }
            double mag = sqrt(vx * vx + vy * vy);
            if (mag < 0.05) {
                // 動きのないサンプル：中心から外向きに逃がす
                vx = sx - 240.0;
                vy = sy - 240.0;
                mag = sqrt(vx * vx + vy * vy);
                if (mag < 0.5) {
                    // 完全に中心付近：ランダム方向でスタック回避
                    int r = GetRand(7); // 0〜7 の 8 方向
                    vx = cos(r * DX_PI / 4.0);
                    vy = sin(r * DX_PI / 4.0);
                    mag = 1.0;
                }
            }
            vx /= mag;
            vy /= mag;

            // 位置と方向を変換
            double px, py, dvx, dvy;
            TransformPoint(sx, sy, type, &px, &py);
            TransformDir(vx, vy, type, &dvx, &dvy);

            // 微小ジッタで完全スタックを防ぐ（±1px）
            px += (GetRand(20) - 10) * 0.1;
            py += (GetRand(20) - 10) * 0.1;

            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = px;
            pEnemyShot->y = py;
            pEnemyShot->muki = atan2(dvy, dvx);
            pEnemyShot->speed = 1.4;

            // 変換ごとに見た目（色・弾種）を変える
            switch (type) {
            case TR_IDENTITY:    pEnemyShot->kind = img_enemyShotSmallBall[6];  break; // 白
            case TR_MIRROR_X:    pEnemyShot->kind = img_enemyShotMediumBall[3]; break; // シアン
            case TR_MIRROR_Y:    pEnemyShot->kind = img_enemyShotMediumBall[5]; break; // マゼンタ
            case TR_ROTATE_180:  pEnemyShot->kind = img_enemyShotSmallBall[1];  break; // 黄
            case TR_SCALE_SMALL: pEnemyShot->kind = img_enemyShotSmallBall[2];  break; // 緑
            case TR_SCALE_LARGE: pEnemyShot->kind = img_enemyShotSmallBall[8];  break; // 橙
            default:             pEnemyShot->kind = img_enemyShotSmallBall[6];  break;
            }

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ---- 移動 + 寿命管理 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* nextShot = pShot->next;

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // pShot->count はメインルーチンが毎フレーム +1 する
        if (pShot->count > BULLET_LIFETIME) {
            pShot->prev->next = pShot->next;
            pShot->next->prev = pShot->prev;
            delete pShot;
        }
        pShot = nextShot;
    }
}

// =====================================================================
// セット生成ヘルパー（enemyShotSetHead への挿入をまとめる）
// =====================================================================
static sEnemyShotSet* SpawnSet(sEnemyShotSet::PatternFunc func, int alive, int kind)
{
    sEnemyShotSet* p = new sEnemyShotSet;
    p->count = 0;
    p->patternFunc = func;
    p->x = enemy.x;
    p->y = enemy.y;
    p->muki = 0.0;
    p->kind = kind;
    p->alive = alive;

    p->pEnemyShotHead = new sEnemyShot;
    p->pEnemyShotHead->prev = p->pEnemyShotHead;
    p->pEnemyShotHead->next = p->pEnemyShotHead;

    p->prev = enemyShotSetHead.prev;
    p->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = p;
    enemyShotSetHead.prev = p;
    return p;
}

// =====================================================================
// 敵本体パターン
// =====================================================================
void EnemyPat_WorldsFirst_DeepSeek()
{
    if (count == 1) {
        cycleStart = 1;
        gatesSpawned = 0;
        trajFilled = 0;
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しない
    }

    // 敵は常にゆっくり左右に振動
    enemy.x = 240.0 + 80.0 * sin(count * 0.02);
    enemy.y = 60.0;

    int lc = count - cycleStart; // サイクル内のローカル時間

    // =================================================================
    // 記録フェーズ
    // =================================================================
    if (lc <= RECORD_END) {
        if (lc == 0) {
            StopAndPlaySoundMem(sound_enemyCharge); // 予告音
        }

        // 2フレームごとに自機座標をサンプリング
        if (lc % TRAJ_INTERVAL == 0) {
            int idx = lc / TRAJ_INTERVAL;
            if (idx < TRAJ_MAX) {
                trajX[idx] = player.x;
                trajY[idx] = player.y;
                if (idx + 1 > trajFilled) trajFilled = idx + 1;
            }
        }

        // プレイヤーを動かすための誘導弾（軌跡に多様性を与える）
        if (lc >= 20 && lc % 40 == 20) {
            sEnemyShotSet* pSet = SpawnSet(ShotAimedSimple, 240, 0);
            pSet->y = enemy.y + 10.0;
            pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
        }
    }

    // =================================================================
    // 再生フェーズ（鏡像ゲートを1つずつ出現させる）
    // =================================================================
    if (lc >= PLAYBACK_START && gatesSpawned < NUM_GATES) {
        int target = (lc - PLAYBACK_START) / GATE_STAGGER + 1;
        while (gatesSpawned < NUM_GATES && gatesSpawned < target) {
            if (gatesSpawned == 0) {
                StopAndPlaySoundMem(sound_enemyShot_extreme); // 再生開始音
            }

            sEnemyShotSet* pSet = SpawnSet(ShotMirrorHistory, 400, gatesSpawned);

            static const int types[NUM_GATES] = {
                TR_IDENTITY,
                TR_MIRROR_X,
                TR_MIRROR_Y,
                TR_ROTATE_180,
                TR_SCALE_SMALL,
                TR_SCALE_LARGE,
            };
            pSet->param_i[0] = types[gatesSpawned];
            pSet->param_i[1] = 0; // 逆再生は使わない（拡張用に枠だけ確保）

            gatesSpawned++;
        }
    }

    // =================================================================
    // サイクル終了 → 次の記録フェーズへ
    //   旧ゲートの弾・セットが十分消えたタイミングで次のサイクルへ。
    // =================================================================
    int cycleLen = PLAYBACK_START + NUM_GATES * GATE_STAGGER + TRAJ_MAX * 2 + 300-300;
    if (lc > cycleLen) {
        cycleStart = count;
        trajFilled = 0;
        gatesSpawned = 0;
    }
}