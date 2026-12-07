// enemyPat_Tmp.cpp
// リプレイ弾幕：自機の過去の動きがそのまま弾幕になる
// 記録 -> 弾として描画 -> 一斉に再生 -> 自由飛行へ移行

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 記録するフレーム数
static const int REC_LEN = 150;
// 軌跡表示の待ち時間
static const int SHOW_LEN = 60/2;

// 自機の軌跡（ファイル内でのみ共有、リプレイ用セットだけが使う）
static double g_histX[REC_LEN];
static double g_histY[REC_LEN];

// 等速直線運動だけのShotSetへのポインタ
static sEnemyShotSet* g_pUniformSet = nullptr;

// 弾幕：等速直線運動だけ
static void ShotUniform(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 弾幕：リプレイ
static void ShotReplay(sEnemyShotSet* pEnemyShotSet)
{
    // param_i の割り当て
    // [0] フェーズ 0:記録 1:生成 2:表示 3:再生 4:消散待ち
    // [1] フェーズ内タイマ
    // [2] 記録位置 / 生成位置
    // [3] サイクル数（色を変えるため）

    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->param_i[0] = 0;
        pEnemyShotSet->param_i[1] = 0;
        pEnemyShotSet->param_i[2] = 0;
        pEnemyShotSet->param_i[3] = 0;
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    int phase = pEnemyShotSet->param_i[0];
    int timer = pEnemyShotSet->param_i[1];
    int pos = pEnemyShotSet->param_i[2];
    int cycle = pEnemyShotSet->param_i[3];
    int color = cycle % 9;

    // --------------------------------------------------
    // フェーズ 0：記録
    // 自機の位置を毎フレーム記録する。弾は出さない。
    // --------------------------------------------------
    if (phase == 0) {
        g_histX[pos] = player.x;
        g_histY[pos] = player.y;
        pos++;

        if (pos >= REC_LEN) {
            phase = 1;
            timer = 0;
            pos = 0;
        }
    }
    // --------------------------------------------------
    // フェーズ 1：生成
    // 記録した軌跡上に弾を並べていく。
    // 1フレームに2個ずつ置くことで、線が描かれていくように見せる。
    // --------------------------------------------------
    else if (phase == 1) {
        for (int k = 0; k < 2; k++) {
            if (pos >= REC_LEN) break;

            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = g_histX[pos];
            pEnemyShot->y = g_histY[pos];
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;

            // 弾の役割
            // param_i[0] : 軌跡上のインデックス
            // param_i[1] : 状態 0:待機 1:再生中
            pEnemyShot->param_i[0] = pos;
            pEnemyShot->param_i[1] = 0;

            // 素材選び
            // 基本は小玉で軌跡の線を作る。
            // 始点・終点と、大きく曲がった場所だけ中玉にして
            // 曲がり角が目立つようにする。
            bool isCorner = false;
            if (pos == 0 || pos == REC_LEN - 1) {
                isCorner = true;
            }
            else {
                double vx1 = g_histX[pos] - g_histX[pos - 1];
                double vy1 = g_histY[pos] - g_histY[pos - 1];
                double vx2 = g_histX[pos + 1] - g_histX[pos];
                double vy2 = g_histY[pos + 1] - g_histY[pos];
                double len1 = sqrt(vx1 * vx1 + vy1 * vy1);
                double len2 = sqrt(vx2 * vx2 + vy2 * vy2);
                if (len1 > 0.1 && len2 > 0.1) {
                    double cosA = (vx1 * vx2 + vy1 * vy2) / (len1 * len2);
                    if (cosA < 0.70) isCorner = true;
                }
            }

            if (isCorner) {
                pEnemyShot->kind = img_enemyShotMediumBall[color];
            }
            else {
                pEnemyShot->kind = img_enemyShotSmallBall[color];
            }

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

            pos++;
        }

        if (pos >= REC_LEN) {
            phase = 2;
            timer = 0;
        }
    }
    // --------------------------------------------------
    // フェーズ 2：表示
    // 弾を止めたまま、自分の軌跡が弾幕になった姿を見せる。
    // --------------------------------------------------
    else if (phase == 2) {
        timer++;
        if (timer >= SHOW_LEN) {
            phase = 3;
            timer = 0;
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }
    }
    // --------------------------------------------------
    // フェーズ 3：再生
    // 全ての弾が、記録された自機の動きをなぞって動き出す。
    // 弾ごとに軌跡インデックスを1ずつ進めることで、
    // 過去の自機と同じ速度・向きで移動する。
    // 軌跡を抜けた弾は、ここで元の弾を消して、
    // 等速直線運動ShotSetに、向きをランダムにした弾として追加する。
    // --------------------------------------------------
    else if (phase == 3) {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            sEnemyShot* pNext = pShot->next;

            int idx = pShot->param_i[0] + 1;
            if (idx < REC_LEN) {
                // 1フレーム分だけ軌跡を進む
                double px = pShot->x;
                double py = pShot->y;
                pShot->x = g_histX[idx];
                pShot->y = g_histY[idx];
                // 自由飛行に備えて向きと速さを更新（速度の目安として残す）
                double dx = pShot->x - px;
                double dy = pShot->y - py;
                double dist = sqrt(dx * dx + dy * dy);
                if (dist > 0.01) {
                    pShot->muki = atan2(dy, dx);
                    pShot->speed = dist;
                }
                pShot->param_i[0] = idx;
                pShot->param_i[1] = 1;
            }
            else {
                // 軌跡終了：自由飛行へ移行
                // 元の弾を消して、等速直線運動ShotSetに移す。
                // 向きはランダムにする。速さは元の弾の速さを引き継ぐ。
                if (g_pUniformSet != nullptr) {
                    double newSpeed = pShot->speed;
                    if (newSpeed < 0.5) newSpeed = 1.2;
                    if (newSpeed > 3.5) newSpeed = 3.5;

                    sEnemyShot* pNew = new sEnemyShot;
                    pNew->x = pShot->x;
                    pNew->y = pShot->y;
                    // GetRand(x) は 0 から x までを返すので、0 から 359 までで向きを決める
                    pNew->muki = GetRand(359) / 180.0 * DX_PI;
                    pNew->speed = newSpeed;
                    pNew->kind = pShot->kind;

                    pNew->prev = g_pUniformSet->pEnemyShotHead->prev;
                    pNew->next = g_pUniformSet->pEnemyShotHead;
                    g_pUniformSet->pEnemyShotHead->prev->next = pNew;
                    g_pUniformSet->pEnemyShotHead->prev = pNew;
                }

                // 元の弾を消す
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                delete pShot;
            }

            pShot = pNext;
        }

        timer++;
        if (timer >= REC_LEN) {
            phase = 4;
            timer = 0;
        }
    }
    // --------------------------------------------------
    // フェーズ 4：消散待ち
    // 自由飛行の弾は別のShotSetに移っているので、
    // このセットが空になれば、すぐに次の記録サイクルへ。
    // --------------------------------------------------
    else if (phase == 4) {
        if (pEnemyShotSet->pEnemyShotHead->next == pEnemyShotSet->pEnemyShotHead) {
            phase = 0;
            timer = 0;
            pos = 0;
            cycle++;
            StopAndPlaySoundMem(sound_enemyCharge);
        }
    }

    pEnemyShotSet->param_i[0] = phase;
    pEnemyShotSet->param_i[1] = timer;
    pEnemyShotSet->param_i[2] = pos;
    pEnemyShotSet->param_i[3] = cycle;
}

// 敵本体のパターン
void EnemyPat_WorldsFirst_MetaAI()
{
    static int muki;
    static bool shotSetCreated;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shotSetCreated = false;
        g_pUniformSet = nullptr;
    }
    else {
        // ゆっくり左右に動く。弾幕の中心が動きすぎないようにする。
        enemy.x += 0.55 * (double)muki;
        if (count % 240 == 120) muki *= -1;
    }

    if (!shotSetCreated) {
        // 先に等速直線運動だけのShotSetを作る
        {
            sEnemyShotSet* pUniformSet = new sEnemyShotSet;
            pUniformSet->count = 0;
            pUniformSet->patternFunc = ShotUniform;
            pUniformSet->x = enemy.x;
            pUniformSet->y = enemy.y + 10.0;
            pUniformSet->muki = 0.0;
            pUniformSet->kind = 0;
            pUniformSet->alive = 99999;

            pUniformSet->pEnemyShotHead = new sEnemyShot;
            pUniformSet->pEnemyShotHead->prev = pUniformSet->pEnemyShotHead;
            pUniformSet->pEnemyShotHead->next = pUniformSet->pEnemyShotHead;

            pUniformSet->prev = enemyShotSetHead.prev;
            pUniformSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pUniformSet;
            enemyShotSetHead.prev = pUniformSet;

            g_pUniformSet = pUniformSet;
        }

        // リプレイ用のShotSetは1つだけ作り、その中でサイクルを繰り返す。
        // 複数作ると軌跡バッファを奪い合うため。
        {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotReplay;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 10.0;
            pEnemyShotSet->muki = 0.0;
            pEnemyShotSet->kind = 0;
            pEnemyShotSet->alive = 99999;

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }

        shotSetCreated = true;
    }
    else {
        // 弾セットの発生位置だけ敵に追従させる（弾自体は独立して動く）
        sEnemyShotSet* pSet = enemyShotSetHead.next;
        while (pSet != &enemyShotSetHead) {
            if (pSet->patternFunc == ShotReplay) {
                pSet->x = enemy.x;
                pSet->y = enemy.y + 10.0;
            }
            pSet = pSet->next;
        }
    }
}