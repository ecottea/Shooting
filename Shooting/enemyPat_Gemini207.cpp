// EnemyPat_QuantumResonance.cpp
// アイデア：「共鳴する未確定存在（シュレーディンガーの弾道）」
// ・自機の移動履歴を観測記録として保持する。
// ・観測軌跡や自機位置に近づくと重ね合わせ弾の確率が収縮し、実体弾へ変化する。
// ・左右の観測スリット通過で干渉縞の位相が反転し、安全地帯と弾道が入れ替わる。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>
#include <algorithm>

namespace {

    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;
    constexpr int    OBS_HISTORY_LEN = 90;     // 1フレーム17ms基準で約1.5秒分の観測履歴
    constexpr int    MAX_ACTIVE_SHOTS = 360;   // PoolAllocator<sEnemyShot, 4096> の枯渇防止用上限
    constexpr double SHOT_MARGIN_LARGE = 160.0; // メインルーチンによる画面外消去を遅らせる大きめのマージン

    // 弾の色番号（0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙）
    constexpr int COLOR_CYAN = 3;
    constexpr int COLOR_BLUE = 4;
    constexpr int COLOR_MAGENTA = 5;
    constexpr int COLOR_WHITE = 6;
    constexpr int COLOR_ORANGE = 8;

    // 弾の役割（pEnemyShot->param_i[0] に格納）
    enum ShotRole : int {
        ROLE_SUPERPOSITION = 0, // 重ね合わせ状態（未確定の波紋弾）
        ROLE_COLLAPSED = 1, // 収縮確定状態（観測を契機に実体化した弾）
        ROLE_SLIT_BEACON = 2  // 観測スリット位置・位相を示すマーカー弾
    };

    // pEnemyShot->param_i の割り当て：
    // [0] : ShotRole（弾の役割）
    // [1] : 色インデックス（0..8）
    // [2] : 初期位相（0 または 1）
    // [3] : 収縮状態フラグ・補助カウンタ
    //
    // pEnemyShot->param_d の割り当て：
    // [0] : 存在確率重み（0.0 .. 1.0）
    // [1] : 基準角度（ラジアン）
    // [2] : 基準速度
    // [3] : 生成時X座標
    // [4] : 生成時Y座標

    struct ObsSample {
        double x = 240.0;
        double y = 360.0;
        int    slitParity = 0; // 通過した観測スリットに応じた位相パリティ（0 または 1）
    };

    static ObsSample g_obsHist[OBS_HISTORY_LEN];
    static int       g_obsHead = 0;
    static int       g_obsCount = 0;
    static int       g_slitParity = 0;
    static int       g_prevSlitSide = 0; // 直前に触れたスリット側（-1:左、+1:右、0:なし）

    // 自機位置と観測スリット通過を記録する
    static void RecordObservation(double px, double py)
    {
        const double slitY = 240.0;
        const double leftSlitX = 72.0;
        const double rightSlitX = 408.0;
        const double slitRadius = 30.0;

        int curSide = 0;
        if (std::hypot(px - leftSlitX, py - slitY) <= slitRadius) {
            curSide = -1;
        }
        else if (std::hypot(px - rightSlitX, py - slitY) <= slitRadius) {
            curSide = 1;
        }

        // 異なる側のスリットを通過したとき干渉位相を反転する
        if (curSide != 0 && curSide != g_prevSlitSide) {
            g_slitParity ^= 1;
            g_prevSlitSide = curSide;
            StopAndPlaySoundMem(sound_enemyCharge);
        }
        else if (curSide == 0) {
            g_prevSlitSide = 0;
        }

        g_obsHist[g_obsHead] = ObsSample{ px, py, g_slitParity };
        g_obsHead = (g_obsHead + 1) % OBS_HISTORY_LEN;
        if (g_obsCount < OBS_HISTORY_LEN) {
            ++g_obsCount;
        }
    }

    // 座標 (x, y) から直近の観測軌跡までの最短距離と、その地点でのスリット位相を返す
    static double MinDistanceToObservationTrace(double x, double y, int* outParity)
    {
        if (g_obsCount <= 0) {
            if (outParity) *outParity = 0;
            return std::hypot(x - player.x, y - player.y);
        }

        double bestDistSq = 1e18;
        int bestParity = g_slitParity;

        for (int step = 0; step < g_obsCount; step += 2) {
            int idx = (g_obsHead - 1 - step + OBS_HISTORY_LEN * 4) % OBS_HISTORY_LEN;
            const ObsSample& s = g_obsHist[idx];
            double dx = x - s.x;
            double dy = y - s.y;
            double d2 = dx * dx + dy * dy;
            if (d2 < bestDistSq) {
                bestDistSq = d2;
                bestParity = s.slitParity;
            }
        }

        if (outParity) *outParity = bestParity;
        return std::sqrt(bestDistSq);
    }

    // 現在の全弾セット内の合計弾数を数える
    static int CountTotalShotsInSets()
    {
        int total = 0;
        for (sEnemyShotSet* set = enemyShotSetHead.next; set != &enemyShotSetHead; set = set->next) {
            if (!set->pEnemyShotHead) continue;
            for (sEnemyShot* sh = set->pEnemyShotHead->next; sh != set->pEnemyShotHead; sh = sh->next) {
                ++total;
            }
        }
        return total;
    }

    // 弾をリストから切り離して破棄（PoolAllocatorへ返却）する
    static void UnlinkAndDeleteShot(sEnemyShotSet* pSet, sEnemyShot* pShot)
    {
        (void)pSet;
        pShot->prev->next = pShot->next;
        pShot->next->prev = pShot->prev;
        delete pShot;
    }

    // 弾を1発生成してリスト末尾に追加する
    static sEnemyShot* SpawnShot(
        sEnemyShotSet* pSet,
        double x, double y,
        double muki, double speed,
        ShotRole role, int colorIdx, int phaseIdx,
        double prob)
    {
        if (CountTotalShotsInSets() >= MAX_ACTIVE_SHOTS) {
            return nullptr;
        }

        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->count = 0;
        pShot->margin = SHOT_MARGIN_LARGE;

        pShot->param_i[0] = static_cast<int>(role);
        pShot->param_i[1] = std::clamp(colorIdx, 0, 8);
        pShot->param_i[2] = phaseIdx & 1;
        pShot->param_i[3] = 0;

        pShot->param_d[0] = std::clamp(prob, 0.0, 1.0);
        pShot->param_d[1] = muki;
        pShot->param_d[2] = speed;
        pShot->param_d[3] = x;
        pShot->param_d[4] = y;

        // 用途に応じて弾素材を使い分ける
        if (role == ROLE_SUPERPOSITION) {
            pShot->kind = img_enemyShotSmallBall[pShot->param_i[1]];
        }
        else if (role == ROLE_COLLAPSED) {
            pShot->kind = img_enemyShotMediumOval[pShot->param_i[1]];
        }
        else {
            pShot->kind = img_enemyShotLaser[pShot->param_i[1]];
        }

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    // 重ね合わせ弾を観測によって実体弾へ収縮させる
    static void CollapseShot(sEnemyShot* pShot, int traceParity)
    {
        pShot->param_i[0] = ROLE_COLLAPSED;
        pShot->param_i[3] = 1;

        // 干渉帯と観測位相パリティに応じて色を決定する
        int band = static_cast<int>(std::floor(pShot->x / 60.0)) & 1;
        int col = ((band ^ traceParity) == 0) ? COLOR_ORANGE : COLOR_MAGENTA;
        pShot->param_i[1] = col;
        pShot->kind = img_enemyShotMediumOval[col];

        // 過去の観測地点または現在の自機位置へ向けて弾道を確定する
        double targetX = player.x;
        double targetY = player.y;
        if (g_obsCount > 12) {
            int backIdx = (g_obsHead - 1 - 12 + OBS_HISTORY_LEN * 4) % OBS_HISTORY_LEN;
            targetX = g_obsHist[backIdx].x;
            targetY = g_obsHist[backIdx].y;
        }

        double ang = std::atan2(targetY - pShot->y, targetX - pShot->x);
        // GetRand(24) は 0..24 の25通りを返すため -12..+12 になる
        double jitter = (GetRand(24) - 12) / 180.0 * DX_PI;
        pShot->muki = ang + jitter;
        // GetRand(90) は 0..90 の91通りを返す
        pShot->speed = 2.0 + GetRand(90) / 100.0;
        pShot->param_d[1] = pShot->muki;
        pShot->param_d[2] = pShot->speed;
    }

    // 弾幕パターン関数：共鳴する未確定存在
    static void ShotQuantumResonance(sEnemyShotSet* pEnemyShotSet)
    {
        if (!pEnemyShotSet || !pEnemyShotSet->pEnemyShotHead) return;

        // 初回フレーム：左右の観測スリットマーカーと重ね合わせ小玉群を展開
        if (pEnemyShotSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyCharge);

            SpawnShot(pEnemyShotSet, 72.0, 240.0, 0.0, 0.0, ROLE_SLIT_BEACON, COLOR_CYAN, 0, 0.0);
            SpawnShot(pEnemyShotSet, 408.0, 240.0, DX_PI, 0.0, ROLE_SLIT_BEACON, COLOR_BLUE, 1, 0.0);

            const int cols = 12;
            const int rows = 5;
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    double gx = 56.0 + c * (368.0 / (cols - 1));
                    double gy = 85.0 + r * 36.0;
                    int parityBand = ((c + r) ^ g_slitParity) & 1;
                    double initProb = (parityBand == 0) ? 0.50 : 0.30;
                    int col = (parityBand == 0) ? COLOR_CYAN : COLOR_WHITE;

                    SpawnShot(
                        pEnemyShotSet,
                        gx, gy,
                        DX_PI * 0.5,
                        0.22*3,
                        ROLE_SUPERPOSITION,
                        col,
                        parityBand,
                        initProb
                    );
                }
            }
        }

        // 一定間隔で敵位置から新しい重ね合わせ小玉を追加展開する
        if (pEnemyShotSet->count > 0 && pEnemyShotSet->count % 60 == 0) {
            int waveCount = 7;
            for (int i = 0; i < waveCount; ++i) {
                double frac = (waveCount == 1) ? 0.5 : (static_cast<double>(i) / (waveCount - 1));
                double sx = pEnemyShotSet->x + (frac - 0.5) * 180.0;
                double sy = pEnemyShotSet->y + 16.0;
                // GetRand(40) は 0..40 の41通りを返すため -20..+20 になる
                double spread = (GetRand(40) - 20) / 180.0 * DX_PI;
                double ang = DX_PI * 0.5 + spread;
                // GetRand(50) は 0..50 の51通りを返す
                double spd = 0.35*3 + GetRand(50) / 100.0;
                int col = ((i + g_slitParity) & 1) ? COLOR_CYAN : COLOR_WHITE;

                SpawnShot(
                    pEnemyShotSet,
                    sx, sy,
                    ang, spd,
                    ROLE_SUPERPOSITION,
                    col,
                    g_slitParity,
                    0.35
                );
            }
        }

        // 各弾の状態更新
        bool anyCollapsedThisFrame = false;
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            sEnemyShot* pNext = pShot->next;
            pShot->margin = SHOT_MARGIN_LARGE;
            int role = pShot->param_i[0];

            if (role == ROLE_SLIT_BEACON) {
                // 現在のスリット位相パリティに合わせてレーザーの傾きを変化させる
                double baseAng = (pShot->x < SCREEN_W * 0.5) ? 0.0 : DX_PI;
                double wobble = std::sin(pEnemyShotSet->count * 0.12) * 0.25;
                pShot->muki = baseAng + ((g_slitParity == 0) ? wobble : -wobble);
                pShot->speed = 0.0;
            }
            else if (role == ROLE_SUPERPOSITION) {
                int traceParity = 0;
                double distTrace = MinDistanceToObservationTrace(pShot->x, pShot->y, &traceParity);
                double distPlayer = std::hypot(pShot->x - player.x, pShot->y - player.y);

                // スリット位相に応じた空間干渉縞の強度を計算する
                double fringe = 0.5 + 0.5 * std::cos((pShot->x / 28.0) + (g_slitParity ? DX_PI : 0.0));

                double dProb = 0.0;
                if (distTrace < 52.0 || distPlayer < 58.0) {
                    // 観測軌跡または自機近傍では確率が収縮方向へ上昇する
                    dProb += 0.08 * (0.5 + fringe);
                }
                else if (fringe > 0.80 && (pEnemyShotSet->count % 12 == 0)) {
                    // 干渉縞の山（強め合う領域）では緩やかに確率が上昇する
                    dProb += 0.02;
                }
                else {
                    // 観測されていない領域ではごく緩やかに確率が減衰する
                    dProb -= 0.0015;
                }

                pShot->param_d[0] = std::clamp(pShot->param_d[0] + dProb, 0.0, 1.0);

                // 波動らしく緩やかに揺らぎながら移動する
                double waveDrift = std::sin(pEnemyShotSet->count * 0.06 + pShot->x * 0.03) * 0.25;
                pShot->x += pShot->speed * std::cos(pShot->muki + waveDrift);
                pShot->y += pShot->speed * std::sin(pShot->muki + waveDrift * 0.5);

                // 確率が閾値に達したら実体弾へ収縮する
                if (pShot->param_d[0] >= 0.90) {
                    CollapseShot(pShot, traceParity);
                    anyCollapsedThisFrame = true;
                }
                // 確率がほぼ0まで消散したらプールへ返却する
                else if (pShot->param_d[0] <= 0.002) {
                    UnlinkAndDeleteShot(pEnemyShotSet, pShot);
                    pShot = pNext;
                    continue;
                }
            }
            else if (role == ROLE_COLLAPSED) {
                // 一定フレーム経過後に離散的な観測サンプリングを模して進路を折れ曲げる
                if (pShot->count == 24) {
                    // GetRand(2) は 0..2 の3通りを返す
                    double bend = ((GetRand(2) == 0) ? -1.0 : 1.0) * (18.0 / 180.0 * DX_PI);
                    pShot->muki += bend;
                }
                pShot->x += pShot->speed * std::cos(pShot->muki);
                pShot->y += pShot->speed * std::sin(pShot->muki);
            }

            pShot = pNext;
        }

        if (anyCollapsedThisFrame && (pEnemyShotSet->count % 4 == 0)) {
            StopAndPlaySoundMem(sound_enemyShot_light);
        }
    }

} // namespace

// 敵本体パターン関数
void EnemyPat_WorldsFirst_Gemini()
{
    static int moveDir = 1;
    static int patternSpawned = 0;

    if (count == 1) {
        enemy.x = SCREEN_W * 0.5;
        enemy.y = 44.0;
        enemy.maxHp = enemy.hp = 200; // HPは200固定
        moveDir = 1;
        patternSpawned = 0;
        g_obsHead = 0;
        g_obsCount = 0;
        g_slitParity = 0;
        g_prevSlitSide = 0;
    }
    else {
        enemy.x += 1.05 * static_cast<double>(moveDir);
        if (enemy.x < 110.0) {
            enemy.x = 110.0;
            moveDir = 1;
        }
        else if (enemy.x > SCREEN_W - 110.0) {
            enemy.x = SCREEN_W - 110.0;
            moveDir = -1;
        }
    }

    // 自機位置を観測履歴へ記録する
    RecordObservation(player.x, player.y);

    // 開始直後に弾幕セットを1つ生成する
    if (patternSpawned == 0 && count >= 10) {
        patternSpawned = 1;
        StopAndPlaySoundMem(sound_enemyShot_medium);

        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotQuantumResonance;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 12.0;
        pSet->muki = DX_PI * 0.5;
        pSet->kind = 0;
        pSet->alive = 3600;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}