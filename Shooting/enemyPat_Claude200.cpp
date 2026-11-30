// enemyPat_amplifyEcho.cpp
// 山彦「アンプリファイエコー」（東方神霊廟 幽谷響子 / Hard・Lunatic 相当）
//
// 【弾幕の流れ】
//  1. 響子が「下以外」の方向へ、鱗弾を全方位弾として撃つ（72way × 3列）
//  2. 鱗弾は画面外に見えない壁があるものとして反射する。反射した弾は
//     「大玉」に巨大化して、画面の外周（上・左・右）から時間差で戻ってくる
//  3. 響子の位置によって壁までの距離が変わるため、寄った側の弾が先に戻ってくる
//  4. 撃ち終わると響子は別の位置へ移動し、次の波を撃つ
//
// 【実装方針】
//  sEnemyShot::margin（既定20.0）は変更せず、画面外の消去はメインルーチンに任せる。
//  そのため仮想壁での反射は実際の弾として飛ばさず、「いつ・どこに・どの向きで
//  戻ってくるか」を折り返し展開で解析的に計算し、その時刻に大玉を生成する。
//  計算は乱数を使わない純関数なので、リプレイでも再現できる。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {

    // ---------------- 調整用パラメータ ----------------
    constexpr int    RINGS = 3;                           // 弾の列数（速度違いで時間差をつける）
    constexpr int    WAY = 72;                          // 1列あたりの発射数
    constexpr double RING_SPEED[RINGS] = { 3.6, 3.1, 2.6 };   // 列ごとの弾速（戻りの弾も同じ速さ）
    constexpr int    SCALE_COLOR[RINGS] = { 3, 4, 5 };    // 往路の鱗弾の色（シアン・青・マゼンタ）
    constexpr int    ECHO_COLOR[RINGS] = { 0, 8, 1 };    // 戻りの大玉の色（赤・橙・黄）

    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;
    constexpr double SIDE_WALL_DIST = 300.0;   // 左右の仮想壁が画面端から何px外側か
    constexpr double TOP_WALL_DIST = 390.0;   // 上の仮想壁が画面端から何px外側か（左右と戻り時刻が揃う値）
    constexpr double ENTRY_OFFSET = 19.0;    // 戻りの弾の出現位置（画面端から何px外側か）。margin(20.0)より内側にすること

    constexpr int    CYCLE = 300;         // 1波の周期（フレーム）
    constexpr int    FIRE_PHASE = 30;          // 周期内で発射するタイミング
    constexpr double ENEMY_Y = 60.0;

    // 仮想壁の座標
    constexpr double WALL_L = -SIDE_WALL_DIST;
    constexpr double WALL_R = SCREEN_W + SIDE_WALL_DIST;
    constexpr double WALL_T = -TOP_WALL_DIST;

    // 戻りの弾1発分の情報
    struct sEcho {
        int    frame;   // 出現するフレーム（ShotSet の count 基準）
        double x, y;    // 出現位置
        double muki;    // 進行方向
    };

    // i番目の弾の発射角。真下を中心とした90度の範囲を除いた270度に等間隔で並べる
    // （y軸は下向き正なので、135度 = 左下、405度 = 右下）。
    // offset は -0.5〜0.5 の位相ずれで、波ごとの弾道のばらつきに使う
    double ShotAngle(int i, double offset)
    {
        return 0.75 * DX_PI + 1.5 * DX_PI * ((i + 0.5 + offset) / (double)WAY);
    }

    // 弾を1発作ってShotSetのリストに追加する
    void AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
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
    }

    // 鱗弾(ring, i)が仮想壁で反射し、画面内へ戻ってくる時刻・位置・向きを計算する。
    // 戻ってこない（画面に入らない）弾は false を返す。
    // 反射は壁に対する折り返し展開で求めるため、状態を持たず、毎フレーム同じ結果になる。
    bool CalcEcho(int ring, int i, double x0, double y0, double offset, sEcho* pEcho)
    {
        const double sp = RING_SPEED[ring];
        const double a = ShotAngle(i, offset);
        const double vx = sp * cos(a);
        const double vy = sp * sin(a);

        // 各壁へ到達するまでの時間（下側に壁はない）
        const double INF = 1e9;
        double tx = INF, ty = INF;
        if (vx < -1e-9)      tx = (x0 - WALL_L) / (-vx);
        else if (vx > 1e-9)  tx = (WALL_R - x0) / vx;
        if (vy < -1e-9)      ty = (y0 - WALL_T) / (-vy);
        if (tx >= INF && ty >= INF) return false;

        if (tx <= ty) {
            // 左右どちらかの壁に先に当たる。x方向の速度だけ反転して戻る
            const double afterWall = (SIDE_WALL_DIST - ENTRY_OFFSET) / fabs(vx);
            const int    f = (int)ceil(tx + afterWall);
            const double y = y0 + vy * f;
            if (y < 0.0 || y > SCREEN_H) return false;   // 画面の高さに入ってこない
            const double x = (vx < 0.0) ? WALL_L + fabs(vx) * (f - tx)
                : WALL_R - fabs(vx) * (f - tx);
            pEcho->frame = f;
            pEcho->x = x;
            pEcho->y = y;
            pEcho->muki = atan2(vy, -vx);
        }
        else {
            // 上の壁に先に当たる。y方向の速度だけ反転して戻る
            const double afterWall = (TOP_WALL_DIST - ENTRY_OFFSET) / fabs(vy);
            const int    f = (int)ceil(ty + afterWall);
            const double x = x0 + vx * f;
            if (x < 0.0 || x > SCREEN_W) return false;   // 画面の幅に入ってこない
            const double y = WALL_T + fabs(vy) * (f - ty);
            pEcho->frame = f;
            pEcho->x = x;
            pEcho->y = y;
            pEcho->muki = atan2(-vy, vx);
        }
        return true;
    }

    // 1波のうち、最後の戻り弾が出現するフレーム（ShotSet の存在期間の決定に使う）
    int CalcMaxEchoFrame(double x0, double y0, double offset)
    {
        int maxFrame = 0;
        sEcho echo;
        for (int ring = 0; ring < RINGS; ring++) {
            for (int i = 0; i < WAY; i++) {
                if (CalcEcho(ring, i, x0, y0, offset, &echo) && echo.frame > maxFrame) {
                    maxFrame = echo.frame;
                }
            }
        }
        return maxFrame;
    }

    // 弾幕：アンプリファイエコー（1波分）
    // pSet->x, y     : 発射位置（響子の位置）
    // pSet->param_d[0]: 発射角の位相ずれ（-0.5〜0.5）
    void AmplifyEcho(sEnemyShotSet* pSet)
    {
        const double offset = pSet->param_d[0];

        // 既存の弾を動かす（往路の鱗弾も戻りの大玉も等速直線運動）
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }

        // 往路：下以外へ鱗弾を撃つ
        if (pSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);
            for (int ring = 0; ring < RINGS; ring++) {
                for (int i = 0; i < WAY; i++) {
                    const double a = ShotAngle(i, offset);
                    AddShot(pSet, pSet->x, pSet->y, a, RING_SPEED[ring], img_enemyShotScale[SCALE_COLOR[ring]]);
                }
            }
        }

        // 復路：反射して巨大化した弾を、戻り時刻に画面の外周から出す
        bool spawned = false;
        sEcho echo;
        for (int ring = 0; ring < RINGS; ring++) {
            for (int i = 0; i < WAY; i++) {
                if (CalcEcho(ring, i, pSet->x, pSet->y, offset, &echo) && echo.frame == pSet->count) {
                    AddShot(pSet, echo.x, echo.y, echo.muki, RING_SPEED[ring], img_enemyShotLargeBall[ECHO_COLOR[ring]]);
                    spawned = true;
                }
            }
        }
        if (spawned && pSet->count % 8 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);
        }
    }

    // ShotSet を作ってリストに追加する
    void CreateAmplifyEcho(double x, double y)
    {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = AmplifyEcho;
        pSet->x = x;
        pSet->y = y;
        pSet->param_d[0] = GetRand(99) / 100.0 - 0.5;   // リプレイ再現可能な乱数

        // 弾が一時的に0個になっても、最後の戻り弾が出るまでは消されないようにする
        int lastFrame = CalcMaxEchoFrame(x, y, pSet->param_d[0]) + 2;
        if (lastFrame > pSet->alive) pSet->alive = lastFrame;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

} // namespace

// 敵本体のパターン
void EnemyPat_AmplifyEcho_Claude()
{
    static double targetX;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = ENEMY_Y;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        targetX = 240.0;
    }

    const int phase = (count - 1) % CYCLE;

    // 予告音 → 発射
    if (phase == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    if (phase == FIRE_PHASE) {
        CreateAmplifyEcho(enemy.x, enemy.y + 10.0);
    }

    // 撃ち終わったら別の位置へ移動（次の波の戻り時刻が変わる）
    if (phase == FIRE_PHASE + 20) {
        targetX = 60.0 + GetRand(360);
    }
    enemy.x += (targetX - enemy.x) * 0.04;
}