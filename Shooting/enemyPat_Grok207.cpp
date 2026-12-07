// enemyPat_Tmp.cpp
// 量子重ね合わせ弾幕 (Quantum Superposition Danmaku)
// 世界初アイデア実装：弾は観測されるまで複数の可能性として同時に存在し、
// プレイヤーが近づくと重ね合わせが崩壊して1本の実弾になる。
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// プレイヤー速度の近似値（バイアス用）
static double g_player_vx = 0.0;
static double g_player_vy = 0.0;
static double g_prev_player_x = 0.0;
static double g_prev_player_y = 0.0;

// 観測半径（この距離以内にプレイヤーが来ると崩壊）
static const double OBSERVE_RADIUS = 72.0;

// 量子弾幕パターン関数
static void ShotQuantum(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // ----- 初期生成（count==0 のときのみ） -----
    if (pEnemyShotSet->count == 0) {
        // 発射音
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 1量子あたり 8〜11 本の可能性を生成
        int num = 8 + GetRand(3);

        // 基準角度（プレイヤー方向 or 下方向寄り）
        double base_muki = pEnemyShotSet->muki;

        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 広い角度範囲で可能性をばら撒く（重ね合わせの本質）
            // GetRand(x) は 0〜x の整数を返す
            double spread = (GetRand(200) - 100) / 180.0 * DX_PI; // 約 ±100度
            pEnemyShot->muki = base_muki + spread;

            // 速度にもばらつきを持たせる
            pEnemyShot->speed = 1.4 + GetRand(120) / 100.0; // 1.4〜2.6

            // ゴースト状態：小さなシアン玉で表現（半透明の代わり）
            // 色: 0赤 1黄 2緑 3シアン 4青 5マゼンタ 6白 7黒 8橙
            pEnemyShot->kind = img_enemyShotSmallBall[3]; // シアン小玉

            // param_i[0] : 状態フラグ  1=重ね合わせ(ゴースト)  0=実体化済み
            pEnemyShot->param_i[0] = 1;

            // リンク
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ----- 毎フレーム処理 -----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    sEnemyShot* candidates[16];
    int n_cand = 0;
    bool need_collapse = false;

    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 移動（ゴーストも実体も同じ）
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        if (pShot->param_i[0] == 1) {
            // ゴーストのみ観測判定
            double dx = pShot->x - player.x;
            double dy = pShot->y - player.y;
            double dist = sqrt(dx * dx + dy * dy);

            if (dist < OBSERVE_RADIUS) {
                need_collapse = true;
            }

            // 候補として記録（最大16）
            if (n_cand < 16) {
                candidates[n_cand++] = pShot;
            }
        }

        pShot = pShot->next;
    }

    // 時間経過による強制崩壊（永遠にゴーストのままにしない）
    if (pEnemyShotSet->count > 100 && n_cand > 0) {
        need_collapse = true;
    }

    // ----- 崩壊処理 -----
    if (need_collapse && n_cand > 0) {
        int chosen = 0;

        // バイアス：プレイヤーの移動方向に近い軌道を優先しやすくする
        // （完全ランダムと方向優先を混ぜる）
        if (n_cand > 1 && (fabs(g_player_vx) > 0.3 || fabs(g_player_vy) > 0.3) && GetRand(2) == 0) {
            double player_dir = atan2(g_player_vy, g_player_vx);
            double best_diff = 999.0;
            for (int i = 0; i < n_cand; i++) {
                double diff = fabs(candidates[i]->muki - player_dir);
                if (diff > DX_PI) diff = 2.0 * DX_PI - diff;
                if (diff < best_diff) {
                    best_diff = diff;
                    chosen = i;
                }
            }
        }
        else {
            // 純粋ランダム
            chosen = GetRand(n_cand - 1);
        }

        // 選ばれた1本を実体化、残りを削除
        for (int i = 0; i < n_cand; i++) {
            if (i == chosen) {
                // 実体化
                candidates[i]->param_i[0] = 0;
                // 見た目を変化させて崩壊を強調（中玉・赤）
                candidates[i]->kind = img_enemyShotMediumBall[0];
                // 少し加速
                candidates[i]->speed *= 1.15;
            }
            else {
                // リストから外してプールへ返却
                sEnemyShot* del = candidates[i];
                del->prev->next = del->next;
                del->next->prev = del->prev;
                delete del;
            }
        }
    }
}

// 敵本体のパターン
void EnemyPat_WorldsFirst_Grok()
{
    static int dir = 1;
    static int shot_count = 0;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        dir = 1;
        shot_count = 0;
        g_prev_player_x = player.x;
        g_prev_player_y = player.y;
        g_player_vx = 0.0;
        g_player_vy = 0.0;
    }
    else {
        // 敵の移動（左右にゆっくり往復）
        enemy.x += 0.85 * (double)dir;
        if (enemy.x > 390.0) dir = -1;
        if (enemy.x < 90.0)  dir = 1;

        // プレイヤー速度の近似を更新（崩壊バイアス用）
        g_player_vx = player.x - g_prev_player_x;
        g_player_vy = player.y - g_prev_player_y;
        g_prev_player_x = player.x;
        g_prev_player_y = player.y;
    }

    // 一定間隔で量子弾を発射
    if (count % 38 == 1) for(int i=0;i<50;i++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotQuantum;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        // 基準角度はプレイヤー方向
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 150; // 少し長めに生存保証

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
