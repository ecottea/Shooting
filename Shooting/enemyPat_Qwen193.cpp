#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 夢幻「幻光天極」用弾幕更新関数
static void Shot_KakkoTenshi(sEnemyShotSet* pSet)
{
    // 全体の変換パラメータ（回転と平行移動）
    double theta = pSet->param_d[0] + count * 0.005; // 中速の回転
    double DX = pSet->param_d[1] + count * 0.2;      // X方向の平行移動
    double DY = pSet->param_d[2] + count * 0.1;      // Y方向の平行移動

    double cos_t = cos(theta);
    double sin_t = sin(theta);

    const double R = 173.20508; // 100 * sqrt(3), 一辺300の正三角形の重心から頂点までの距離

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        int type = pShot->param_i[0];   // 0:菱形, 1:楕円, 2:大玉
        int is_down = pShot->param_i[3]; // 0:上向き, 1:下向き

        double rx = pShot->param_d[0];
        double ry = pShot->param_d[1];
        double rvx = pShot->param_d[2];
        double rvy = pShot->param_d[3];

        // 弾の種類ごとの相対座標・速度の更新
        if (type == 2) { // 大玉: 正三角形内部を移動し、辺で鏡面反射
            rx += rvx;
            ry += rvy;

            // 辺0 (右上): 法線 (sqrt(3)/2, 1/2), 基準点 (0, R)
            double d0 = (rx - 0.0) * 0.866025 + (ry - R) * 0.5;
            if (d0 > 0) {
                double dot = rvx * 0.866025 + rvy * 0.5;
                rvx -= 2.0 * dot * 0.866025;
                rvy -= 2.0 * dot * 0.5;
                rx -= d0 * 0.866025; // めり込み防止
                ry -= d0 * 0.5;
            }

            // 辺1 (底辺): 法線 (0, -1), 基準点 (150, -R/2)
            double d1 = -(ry - (-R / 2.0));
            if (d1 > 0) {
                rvy = -rvy;
                ry = -R / 2.0; // めり込み防止
            }

            // 辺2 (左下): 法線 (-sqrt(3)/2, 1/2), 基準点 (-150, -R/2)
            double d2 = (rx - (-150.0)) * (-0.866025) + (ry - (-R / 2.0)) * 0.5;
            if (d2 > 0) {
                double dot = rvx * (-0.866025) + rvy * 0.5;
                rvx -= 2.0 * dot * (-0.866025);
                rvy -= 2.0 * dot * 0.5;
                rx -= d2 * (-0.866025); // めり込み防止
                ry -= d2 * 0.5;
            }

            pShot->param_d[0] = rx;
            pShot->param_d[1] = ry;
            pShot->param_d[2] = rvx;
            pShot->param_d[3] = rvy;

        }
        else if (type == 1) { // 楕円弾: 辺上を低速で循環移動
            double t = pShot->param_d[4];
            t += 0.015; // 低速移動 (約4.5px/frame)
            if (t >= 3.0) t -= 3.0;
            pShot->param_d[4] = t;

            int current_edge = (int)t;
            double frac = t - current_edge;

            if (current_edge == 0) {
                rx = 150.0 * frac;
                ry = R - 1.5 * R * frac;
                rvx = 2.25;
                rvy = -3.897114; // -1.5 * R * 0.015
            }
            else if (current_edge == 1) {
                rx = 150.0 - 300.0 * frac;
                ry = -R / 2.0;
                rvx = -4.5;
                rvy = 0.0;
            }
            else {
                rx = -150.0 + 150.0 * frac;
                ry = -R / 2.0 + 1.5 * R * frac;
                rvx = 2.25;
                rvy = 3.897114; // 1.5 * R * 0.015
            }
            pShot->param_d[0] = rx;
            pShot->param_d[1] = ry;
            pShot->param_d[2] = rvx;
            pShot->param_d[3] = rvy;
        }

        // 下向き三角形の場合は、Y座標（およびY方向速度）を反転させて鏡像を表現
        double tx = rx;
        double ty = is_down ? -ry : ry;
        double tvx = rvx;
        double tvy = is_down ? -rvy : rvy;

        // 格子重心の計算 (基底ベクトル: u=(150, R/2), v=(0, R))
        int grid_i = pShot->param_i[1];
        int grid_j = pShot->param_i[2];
        double gx = 150.0 * grid_i;
        double gy = (R / 2.0) * grid_i + R * grid_j;

        // 相対座標に格子重心を加算
        double wx = tx + gx;
        double wy = ty + gy;

        // 全体の変換（回転＋平行移動）を適用して画面座標を決定
        double sx = wx * cos_t - wy * sin_t + DX;
        double sy = wx * sin_t + wy * cos_t + DY;

        pShot->x = sx;
        pShot->y = sy;

        // ワールド座標系での瞬間速度ベクトルを計算 (回転による接線速度 + 平行移動速度 + 相対速度)
        double dtheta = 0.005;
        double svx = tvx * cos_t - tvy * sin_t - wx * sin_t * dtheta - wy * cos_t * dtheta + 0.2;
        double svy = tvx * sin_t + tvy * cos_t + wx * cos_t * dtheta - wy * sin_t * dtheta + 0.1;

        pShot->speed = sqrt(svx * svx + svy * svy);

        // 弾の向き(muki)の適切設定
        if (type == 0) {
            // 菱形弾: 辺の向きに沿って配置されているため、グローバルな drift 速度ではなく「辺の向き」を向かせる
            int edge = pShot->param_i[4];
            double base_angle = 0.0;
            if (edge == 0) {
                base_angle = is_down ? (DX_PI / 3.0) : (-DX_PI / 3.0);
            }
            else if (edge == 1) {
                base_angle = DX_PI;
            }
            else if (edge == 2) {
                base_angle = is_down ? (-DX_PI / 3.0) : (DX_PI / 3.0);
            }
            pShot->muki = base_angle + theta;
        }
        else {
            // 楕円弾・大玉: 実際の移動方向を向かせる
            pShot->muki = atan2(svy, svx);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン：夢幻「幻光天極」
void EnemyPat_GenkoTenkyoku_Qwen()
{
    static int initialized = 0;

    if (count == 1) {
        initialized = 0;
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
    }

    if (!initialized && count > 1) {
        initialized = 1;

        // 効果音再生
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = Shot_KakkoTenshi;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;

        // 全体変換の初期オフセット
        pEnemyShotSet->param_d[0] = 0.0; // 回転初期角
        pEnemyShotSet->param_d[1] = 0.0; // X移動初期値
        pEnemyShotSet->param_d[2] = 0.0; // Y移動初期値

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        const double R = 173.20508;

        // 正三角形格子による平面充填 (画面全体を覆う範囲)
        for (int i = -4; i <= 5; i++) {
            for (int j = -4; j <= 5; j++) {
                int is_down = ((i + j) % 2 != 0) ? 1 : 0;

                // 1. 菱形弾の配置 (各辺に4個ずつ、計12個)
                for (int edge = 0; edge < 3; edge++) {
                    for (int k = 0; k < 4*2; k++) {
                        sEnemyShot* pShot = new sEnemyShot;
                        pShot->kind = img_enemyShotDiamond[3]; // 3:シアン
                        pShot->margin = 9999.0; // 画面外判定で消えないように極めて大きく設定
                        pShot->param_i[0] = 0; // type: 菱形
                        pShot->param_i[1] = i;
                        pShot->param_i[2] = j;
                        pShot->param_i[3] = is_down;
                        pShot->param_i[4] = edge; // 辺のインデックスを保存 (muki計算用)
                        pShot->param_d[2] = 0.0; // rvx
                        pShot->param_d[3] = 0.0; // rvy

                        double t = k / 4.0/2;
                        if (edge == 0) { // 辺0
                            pShot->param_d[0] = 0.0 + t * 150.0;
                            pShot->param_d[1] = R + t * (-1.5 * R);
                        }
                        else if (edge == 1) { // 辺1
                            pShot->param_d[0] = 150.0 + t * (-300.0);
                            pShot->param_d[1] = -R / 2.0;
                        }
                        else { // 辺2
                            pShot->param_d[0] = -150.0 + t * 150.0;
                            pShot->param_d[1] = -R / 2.0 + t * (1.5 * R);
                        }

                        pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                        pShot->next = pEnemyShotSet->pEnemyShotHead;
                        pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                        pEnemyShotSet->pEnemyShotHead->prev = pShot;
                    }
                }

                // 2. 楕円弾の配置 (各三角形に1個)
                {
                    sEnemyShot* pShot = new sEnemyShot;
                    pShot->kind = img_enemyShotMediumOval[1]; // 1:黄
                    pShot->margin = 9999.0;
                    pShot->param_i[0] = 1; // type: 楕円
                    pShot->param_i[1] = i;
                    pShot->param_i[2] = j;
                    pShot->param_i[3] = is_down;
                    pShot->param_d[2] = 0.0; // rvx (更新時に計算)
                    pShot->param_d[3] = 0.0; // rvy
                    pShot->param_d[4] = GetRand(300) / 100.0; // 0.0 ~ 3.0 のランダムな初期位置

                    pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pShot->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                    pEnemyShotSet->pEnemyShotHead->prev = pShot;
                }

                // 3. 大玉の配置 (各三角形に1個)
                {
                    sEnemyShot* pShot = new sEnemyShot;
                    pShot->kind = img_enemyShotLargeBall[5]; // 5:マゼンタ
                    pShot->margin = 9999.0;
                    pShot->param_i[0] = 2; // type: 大玉
                    pShot->param_i[1] = i;
                    pShot->param_i[2] = j;
                    pShot->param_i[3] = is_down;

                    // 重心付近からランダムな方向に発射
                    pShot->param_d[0] = (double)(GetRand(100) - 50); // rx
                    pShot->param_d[1] = (double)(GetRand(100) - 50); // ry

                    double muki = (double)GetRand(360) * DX_PI / 180.0;
                    double speed = 1.2 + (double)GetRand(60) / 100.0; // 1.2 ~ 1.8 の遅めの速度
                    pShot->param_d[2] = speed * cos(muki); // rvx
                    pShot->param_d[3] = speed * sin(muki); // rvy

                    pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pShot->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                    pEnemyShotSet->pEnemyShotHead->prev = pShot;
                }
            }
        }

        // リストに接続
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 敵本体のわずかな揺れ動き
    if (count > 1) {
        enemy.x = 240.0 + sin(count * 0.02) * 30.0;
        enemy.y = 40.0 + cos(count * 0.03) * 15.0;
    }
}