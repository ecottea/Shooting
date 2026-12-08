// enemyPat_polygraph.cpp
// 反応「妖怪ポリグラフ」風 耐久弾幕パターン

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <algorithm>

namespace {
    // ゲーム画面は 480x480
    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;

    // ポリグラフの基準ライン（画面中央X）
    constexpr double REF_LINE_X = 240.0;

    // 色定数（0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙）
    constexpr int COLOR_RED = 0;
    constexpr int COLOR_YELLOW = 1;
    constexpr int COLOR_GREEN = 2;
    constexpr int COLOR_CYAN = 3;
    constexpr int COLOR_BLUE = 4;
    constexpr int COLOR_MAGENTA = 5;
    constexpr int COLOR_WHITE = 6;
    constexpr int COLOR_ORANGE = 8;

    // 双方向循環リストに弾を追加するヘルパー
    void AppendEnemyShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // 新しい弾幕セットを生成して登録するヘルパー
    sEnemyShotSet* CreateShotSet(
        sEnemyShotSet::PatternFunc func,
        double x,
        double y,
        double muki,
        int kind,
        int aliveFrames = 120
    ) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = func;
        pSet->x = x;
        pSet->y = y;
        pSet->muki = muki;
        pSet->kind = kind;
        pSet->alive = aliveFrames;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
        return pSet;
    }

    // 値を [minVal, maxVal] に収める
    double ClampD(double v, double minVal, double maxVal) {
        if (v < minVal) return minVal;
        if (v > maxVal) return maxVal;
        return v;
    }
}

// 弾幕A：自機X座標と基準ラインの偏差・移動量に応じて弾列を生成し、
// プレイヤーの左右往復移動によって隙間を作れるように流す弾幕
// param_d[0]: 基準ラインX, param_d[1]: 直前フレームの自機X, param_i[0]: 生成間隔(フレーム)
static void ShotPolygraphWave(sEnemyShotSet* pEnemyShotSet) {
    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->param_d[0] = REF_LINE_X;
        pEnemyShotSet->param_d[1] = player.x;
        pEnemyShotSet->param_i[0] = 6;
    }

    const double refX = pEnemyShotSet->param_d[0];
    const double prevPlayerX = pEnemyShotSet->param_d[1];
    const double playerDeltaX = fabs(player.x - prevPlayerX);
    pEnemyShotSet->param_d[1] = player.x;

    // 基準ライン(240.0)からの距離（0.0 ～ 240.0）
    const double distFromRef = fabs(player.x - refX);
    const double normDist = ClampD(distFromRef / 200.0, 0.0, 1.0);

    // 基準線に近いほど生成間隔を短く（密に）、離れるほど少し余裕を持たせる
    // 移動量が大きいときは生成間隔をわずかに広げ、往復で「通り道」を作りやすくする
    const double speedRelief = ClampD(playerDeltaX * 0.4, 0.0, 3.0);
    const int interval = static_cast<int>(ClampD(
        4.0 + normDist * 5.0 + speedRelief,
        4.0,
        11.0
    ));
    pEnemyShotSet->param_i[0] = interval;

    if (pEnemyShotSet->count % interval == 0) {
        // ポリグラフの針のように、基準ラインと自機Xの中間〜自機X付近へ弾を配置
        // ランダムの振れ幅は GetRand(x) で 0..x の整数を返すため中心を差し引く
        const double jitterX = static_cast<double>(GetRand(24)) - 12.0; // -12 .. +12
        const double spawnX = ClampD(player.x + jitterX, 24.0, SCREEN_W - 24.0);
        const double spawnY = ClampD(pEnemyShotSet->y, 20.0, 120.0);

        // 偏差が大きいほど弾速を少し上げ、基準線付近では落ち着いた速度にする
        const double baseSpeed = 1.65 + normDist * 0.65;

        // メインの誘導・波形弾（小玉：青/シアンを交互）
        sEnemyShot* pMain = new sEnemyShot;
        pMain->x = spawnX;
        pMain->y = spawnY;
        pMain->speed = baseSpeed;
        // わずかに左右へ広がる角度（基準線より左なら右へ、右なら左へ少し振る）
        const double biasDir = (spawnX < refX) ? 0.08 : -0.08;
        const double randAngle = (static_cast<double>(GetRand(16)) - 8.0) / 180.0 * DX_PI;
        pMain->muki = DX_PI * 0.5 + biasDir + randAngle;

        const int mainColor = ((pEnemyShotSet->count / interval) % 2 == 0) ? COLOR_CYAN : COLOR_BLUE;
        pMain->kind = img_enemyShotSmallBall[mainColor];
        pMain->param_i[0] = 1; // 種別フラグ: 1=波形小玉
        AppendEnemyShot(pEnemyShotSet, pMain);

        // 一定間隔でアクセントの鱗弾を添え、往復タイミングの視認性を高める
        if ((pEnemyShotSet->count / interval) % 4 == 0) {
            sEnemyShot* pAccent = new sEnemyShot;
            pAccent->x = ClampD(refX + (player.x - refX) * 0.5 + (static_cast<double>(GetRand(20)) - 10.0), 24.0, SCREEN_W - 24.0);
            pAccent->y = spawnY;
            pAccent->speed = 1.45;
            pAccent->muki = DX_PI * 0.5;
            pAccent->kind = img_enemyShotScale[COLOR_MAGENTA];
            pAccent->param_i[0] = 2; // 種別フラグ: 2=基準補助の鱗弾
            AppendEnemyShot(pEnemyShotSet, pAccent);
        }

        StopAndPlaySoundMem(sound_enemyShot_light);
    }

    // 既存弾の移動更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 波形小玉は進行中にごく緩やかな横揺れを与え、固定壁になりすぎないようにする
        if (pShot->param_i[0] == 1) {
            const double sway = sin(static_cast<double>(pShot->count) * 0.06) * 0.012;
            pShot->muki += sway;
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 弾幕B：基準ライン（x = 240.0）の左右境界から内向きに流れるカード弾で
// 「内側に入るほど危険度が増す（または中央ラインを意識させる）」境界演出を作る弾幕
static void ShotPolygraphBoundary(sEnemyShotSet* pEnemyShotSet) {
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 左右から交互にカード弾を送り出し、中央付近で交差・通過するラインを作る
        const int pairCount = 6;
        for (int i = 0; i < pairCount; ++i) {
            const double yPos = 50.0 + static_cast<double>(i) * 48.0;
            const int color = (i % 2 == 0) ? COLOR_RED : COLOR_ORANGE;

            // 左端から右方向へ
            sEnemyShot* pLeft = new sEnemyShot;
            pLeft->x = 16.0;
            pLeft->y = yPos;
            pLeft->speed = 1.35 + static_cast<double>(GetRand(20)) / 100.0; // 1.35 .. 1.55
            pLeft->muki = 0.0 + (static_cast<double>(GetRand(10)) - 5.0) / 180.0 * DX_PI;
            pLeft->kind = img_enemyShotCard[color];
            AppendEnemyShot(pEnemyShotSet, pLeft);

            // 右端から左方向へ
            sEnemyShot* pRight = new sEnemyShot;
            pRight->x = SCREEN_W - 16.0;
            pRight->y = yPos + 24.0;
            pRight->speed = 1.35 + static_cast<double>(GetRand(20)) / 100.0; // 1.35 .. 1.55
            pRight->muki = DX_PI + (static_cast<double>(GetRand(10)) - 5.0) / 180.0 * DX_PI;
            pRight->kind = img_enemyShotCard[color];
            AppendEnemyShot(pEnemyShotSet, pRight);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 基準ライン付近でわずかに下方へ傾け、画面中央に滞留しすぎないようにする
        if (fabs(pShot->x - REF_LINE_X) < 36.0 && pShot->count < 180) {
            if (pShot->muki < DX_PI * 0.5) {
                pShot->muki += 0.004;
            }
            else if (pShot->muki > DX_PI * 0.5) {
                pShot->muki -= 0.004;
            }
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン：反応「妖怪ポリグラフ」
void EnemyPat_YoukaiPolygraph_Gemini() {
    static int moveDir;
    static int waveSeq;

    if (count == 1) {
        enemy.x = REF_LINE_X;
        enemy.y = 56.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        waveSeq = 0;

        // 常駐型の波形生成セットを開始（耐久中ずっと自機位置・基準線に連動）
        CreateShotSet(ShotPolygraphWave, enemy.x, enemy.y + 12.0, DX_PI * 0.5, 0, 9999);
    }
    else {
        // 自機のX座標に緩やかに追従しつつ、基準ライン周辺で揺動する
        const double targetX = ClampD(REF_LINE_X + (player.x - REF_LINE_X) * 0.35, 110.0, SCREEN_W - 110.0);
        const double diffX = targetX - enemy.x;
        enemy.x += ClampD(diffX * 0.03, -1.2, 1.2);

        // わずかな上下浮遊
        enemy.y = 56.0 + sin(static_cast<double>(count) * 0.03) * 6.0;

        if (count % 180 == 0) {
            moveDir *= -1;
        }
    }

    // 定期的に左右からの境界カード弾を送り出し、往復誘導のリズムを作る
    if (count > 30 && count % 150 == 1) {
        CreateShotSet(
            ShotPolygraphBoundary,
            enemy.x,
            enemy.y,
            DX_PI * 0.5,
            waveSeq++,
            240
        );
    }

    // 耐久時間経過（例：30秒 = 1800フレーム）でHPを0にして耐久終了へ誘導する設計
    constexpr int ENDURANCE_FRAMES = 1800;
    if (count >= ENDURANCE_FRAMES && enemy.hp > 0) {
        enemy.hp = 0;
    }
}