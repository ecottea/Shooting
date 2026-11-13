#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕：迷球「ナックル・シーム」
//   中弾(青)  = ナックルボール本体
//   小弾(シアン) = 縫い目（進行方向と垂直に点線状に発生）
//   小弾(白)  = 空気の渦（揺れの端で外側へ剥がれる）
//
//   本体パラメータは sEnemyShot->param_d / param_i を使用：
//     param_d[0] : 初期横速度 (-0.4 ～ +0.4)
//     param_d[1] : 揺れ位相 (0 ～ 2π)
//     param_d[2] : 揺れ周波数 (0.03 ～ 0.05)
//     param_d[3] : 揺れ振幅 (0.8 ～ 1.6)
//     param_d[4] : 急横流れ量 (1.5 ～ 2.0)
//     param_d[5] : 基準進行方向
//     param_i[0] : 0=本体 / 1=小弾（縫い目・渦）
//     param_i[1] : 本体=横流れ方向(+1/-1) / 小弾=寿命
// ============================================================
static void ShotKnuckleball(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* head = pEnemyShotSet->pEnemyShotHead;

    // ---- 初回スポーン ----
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        int n = 3 + GetRand(1)+2; // 3～4個

        for (int i = 0; i < n; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = pEnemyShotSet->muki; // 下向き
            pEnemyShot->speed = 1.8 + GetRand(40) / 100.0; // 1.8～2.2
            pEnemyShot->kind = img_enemyShotMediumBall[4]; // 青

            // ナックル個体パラメータ
            pEnemyShot->param_d[0] = ((double)GetRand(80) - 40.0) / 100.0; // 初期vx -0.4..+0.4
            pEnemyShot->param_d[1] = (double)GetRand(628) / 100.0;         // 位相 0..2π
            pEnemyShot->param_d[2] = 0.03 + GetRand(20) / 1000.0;          // 周波数 0.03..0.05
            pEnemyShot->param_d[3] = 0.8 + GetRand(80) / 100.0;            // 振幅 0.8..1.6
            pEnemyShot->param_d[4] = 1.5 + GetRand(50) / 100.0;            // 横流れ 1.5..2.0
            pEnemyShot->param_d[5] = pEnemyShot->muki;                     // 基準方向
            pEnemyShot->param_i[0] = 0;                                    // 本体
            pEnemyShot->param_i[1] = (GetRand(1) == 0) ? -1 : 1;           // 横流れ方向

            pEnemyShot->prev = head->prev;
            pEnemyShot->next = head;
            head->prev->next = pEnemyShot;
            head->prev = pEnemyShot;
        }
    }

    // ---- 毎フレームの更新 ----
    sEnemyShot* pShot = head->next;
    while (pShot != head) {
        sEnemyShot* pNext = pShot->next;

        if (pShot->param_i[0] == 1) {
            // 小弾（縫い目／空気の渦）
            if (pShot->count >= pShot->param_i[1]) {
                // 寿命切れ：リストから外して解放
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                delete pShot;
            }
            else {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }
        else {
            // 本体：ナックルボール
            double baseVy = pShot->speed * sin(pShot->param_d[5]);

            double phase = pShot->count * pShot->param_d[2] + pShot->param_d[1];
            double osc = sin(phase) * pShot->param_d[3];

            double vx = pShot->param_d[0] + osc;

            // 約70フレーム後に一度だけ「急な横流れ」を加算（以降持続）
            if (pShot->count >= 70) {
                vx += pShot->param_i[1] * pShot->param_d[4];
            }

            // 約120フレーム以降は減衰してほぼ直進
            if (pShot->count > 120-30) {
                vx = pShot->param_d[0] * 0.5
                    + osc * 0.2
                    + pShot->param_i[1] * pShot->param_d[4] * 0.3;
            }

            pShot->x += vx;
            pShot->y += baseVy;

            // ---- 縫い目（シアン小弾）：垂直方向へ左右 ----
            if (pShot->count > 0 && pShot->count % 8 == 0) {
                double perp = pShot->param_d[5] + DX_PI / 2.0;
                for (int s = -1; s <= 1; s += 2) {
                    sEnemyShot* seam = new sEnemyShot;
                    seam->x = pShot->x + cos(perp) * 9.0 * s;
                    seam->y = pShot->y + sin(perp) * 9.0 * s;
                    seam->muki = perp + (s > 0 ? 0.0 : DX_PI); // 外側へ
                    seam->speed = 0.45;
                    seam->kind = img_enemyShotSmallBall[3];    // シアン
                    seam->param_i[0] = 1;                      // 小弾マーカー
                    seam->param_i[1] = 45*2;                     // 寿命45F
                    seam->prev = head->prev;
                    seam->next = head;
                    head->prev->next = seam;
                    head->prev = seam;
                }
            }

            // ---- 空気の渦（白小弾）：sin のピークで外側へ ----
            if (pShot->count > 0) {
                double phasePrev = (pShot->count - 1) * pShot->param_d[2] + pShot->param_d[1];
                double cNow = cos(phase);
                double cPrev = cos(phasePrev);
                // cos の符号反転 = sin の極値
                if (cNow * cPrev < 0.0) {
                    int dir = (sin(phase) >= 0.0) ? 1 : -1;
                    double vDir = pShot->param_d[5] - dir * DX_PI / 2.0;

                    sEnemyShot* vortex = new sEnemyShot;
                    vortex->x = pShot->x + cos(vDir) * 10.0;
                    vortex->y = pShot->y + sin(vDir) * 10.0;
                    vortex->muki = vDir;
                    vortex->speed = 1.0;
                    vortex->kind = img_enemyShotSmallBall[6]; // 白
                    vortex->param_i[0] = 1;
                    vortex->param_i[1] = 40;                  // 寿命40F
                    vortex->prev = head->prev;
                    vortex->next = head;
                    head->prev->next = vortex;
                    head->prev = vortex;
                }
            }
        }

        pShot = pNext;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_KnuckleBall_DeepSeek()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.8 * (double)muki;
        if (count % 150 == 75) muki *= -1;
    }

    // 約120フレームごとにナックル弾幕を発射
    if (count % 120 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKnuckleball;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0; // 真下
        pEnemyShotSet->kind = shot_count++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}