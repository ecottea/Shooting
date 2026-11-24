#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕：オランダの涙（Dutch Tear / Prince Rupert's Drop）
//
// コンセプト：
//   頭（大玉）  ：硬い雫の核。ゆっくり直進。
//   尾（小玉）  ：雫の細い尾。一定時間で先端から順に砕ける。
//   尾の破片    ：鱗弾・銃弾が放射状に飛散（ガラス片）。
//   頭の炸裂    ：全尾が砕けた後、頭が菱形弾の大破片に炸裂。
//
// 使用素材（enemyPat_sampleForAI.cpp より抜粋）：
//   大玉  img_enemyShotLargeBall ：雫の頭
//   小玉  img_enemyShotSmallBall ：雫の尾
//   鱗弾  img_enemyShotScale     ：尾が砕けた破片（白）
//   銃弾  img_enemyShotBullet    ：尾が砕けた破片（シアン）
//   菱形弾 img_enemyShotDiamond  ：頭の炸裂破片
// ============================================================
static void ShotDutchTear(sEnemyShotSet* pEnemyShotSet)
{
    const int    TAIL_COUNT = 4;
    const double TAIL_SPACING = 14.0;
    const int    SHATTER_DELAY = 60;  // 尾が砕け始めるまでのフレーム
    const int    SHATTER_STAGGER = 8;   // 尾が1本ずつ砕ける間隔
    const int    HEAD_EXPLODE_DELAY = 40;  // 全尾消滅後、頭が炸裂するまで

    sEnemyShot* pShot;

    // ---- 初期生成 ----
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        double baseAngle = pEnemyShotSet->muki;
        double baseSpeed = 1.2;
        double baseX = pEnemyShotSet->x;
        double baseY = pEnemyShotSet->y;

        // 頭（大玉）
        pShot = new sEnemyShot;
        pShot->x = baseX;
        pShot->y = baseY;
        pShot->muki = baseAngle;
        pShot->speed = baseSpeed;
        pShot->kind = img_enemyShotLargeBall[4]; // 青
        pShot->param_i[0] = 0; // role: head
        pShot->param_i[3] = 0; // 破壊された尾の数
        pShot->param_i[4] = 0; // 炸裂カウントダウン
        pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
        pEnemyShotSet->pEnemyShotHead->prev = pShot;

        // 尾（小玉の連なり）
        for (int i = 0; i < TAIL_COUNT; i++) {
            pShot = new sEnemyShot;
            double offset = TAIL_SPACING * (i + 1);
            pShot->x = baseX - cos(baseAngle) * offset;
            pShot->y = baseY - sin(baseAngle) * offset;
            pShot->muki = baseAngle;
            pShot->speed = baseSpeed;
            pShot->kind = img_enemyShotSmallBall[3]; // シアン
            pShot->param_i[0] = 1;   // role: tail
            pShot->param_i[1] = i;   // 尾のインデックス
            pShot->param_i[2] = 0;   // 0=alive, 1=shattered
            pShot->param_d[1] = -offset; // 頭からの後方オフセット
            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // ---- 頭を探す ----
    sEnemyShot* head = nullptr;
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) { head = pShot; break; }
        pShot = pShot->next;
    }

    // ---- 各弾の更新 ----
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* next = pShot->next;

        if (pShot->param_i[0] == 0) {
            // --- 頭 ---
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            // 全尾が砕けたら、炸裂カウントダウン開始
            if (pShot->param_i[3] >= TAIL_COUNT) {
                if (pShot->param_i[4] == 0) {
                    // 予告音
                    if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
                    PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
                }
                pShot->param_i[4]++;

                if (pShot->param_i[4] > HEAD_EXPLODE_DELAY) {
                    // 菱形弾の大破片を放射状に生成
                    int n = 12*20;
                    for (int j = 0; j < n; j++) {
                        sEnemyShot* frag = new sEnemyShot;
                        frag->x = pShot->x;
                        frag->y = pShot->y;
                        frag->muki = (DX_PI * 2.0 / n) * j;
                        frag->speed = 3.0 + GetRand(150) / 100.0;
                        frag->kind = (j % 2 == 0) ? img_enemyShotDiamond[3]
                            : img_enemyShotDiamond[6];
                        frag->param_i[0] = 2;
                        frag->prev = pEnemyShotSet->pEnemyShotHead->prev;
                        frag->next = pEnemyShotSet->pEnemyShotHead;
                        pEnemyShotSet->pEnemyShotHead->prev->next = frag;
                        pEnemyShotSet->pEnemyShotHead->prev = frag;
                    }
                    // 頭自身も破片に変わる（プレイヤー方向へ）
                    pShot->kind = img_enemyShotDiamond[5]; // マゼンタ
                    pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->speed = 4.0;
                    pShot->param_i[0] = 2;

                    if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
                    PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
                }
            }
        }
        else if (pShot->param_i[0] == 1 && pShot->param_i[2] == 0) {
            // --- 尾（砕ける前） ---
            if (head) {
                pShot->x = head->x + cos(head->muki) * pShot->param_d[1];
                pShot->y = head->y + sin(head->muki) * pShot->param_d[1];
            }
            else {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }

            // 砕けるタイミング（尾の先端から順に）
            int shatterTime = SHATTER_DELAY + (TAIL_COUNT - 1 - pShot->param_i[1]) * SHATTER_STAGGER;
            if (pShot->count > shatterTime) {
                // 元の弾を1つのガラス片に変える
                double baseAngle = pShot->muki;
                pShot->kind = img_enemyShotScale[6]; // 白い鱗弾
                pShot->muki = baseAngle + DX_PI;     // 真後ろへ
                pShot->speed = 3.5;
                pShot->param_i[0] = 2;
                pShot->param_i[2] = 1;

                // 残りの破片を放射状に
                int fragCount = 7*2;
                for (int j = 0; j < fragCount; j++) {
                    sEnemyShot* frag = new sEnemyShot;
                    frag->x = pShot->x;
                    frag->y = pShot->y;
                    frag->muki = baseAngle + (DX_PI * 2.0 / fragCount) * j;
                    frag->speed = 3.0 + GetRand(100) / 100.0;
                    frag->kind = (j % 2 == 0) ? img_enemyShotScale[6]
                        : img_enemyShotBullet[3];
                    frag->param_i[0] = 2;
                    frag->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    frag->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = frag;
                    pEnemyShotSet->pEnemyShotHead->prev = frag;
                }

                if (head) head->param_i[3]++;

                if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
                PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
            }
        }
        else if (pShot->param_i[0] == 2) {
            // --- 破片（ガラス片） ---
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = next;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_PrinceRupertsDrop_DeepSeek()
{
    static int muki;
    static int tear_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        tear_count = 0;
    }
    else {
        // ゆったり左右に移動
        enemy.x += 0.8 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 一定間隔で「涙」を射出
    if (count % 150 == 30) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotDutchTear;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 20.0;

        // 射出方向のバリエーション
        int type = tear_count % 4;
        if (type == 0) {
            // プレイヤー狙い
            pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
        }
        else if (type == 1) {
            // 左下
            pSet->muki = DX_PI * 0.75;
        }
        else if (type == 2) {
            // 右下
            pSet->muki = DX_PI * 0.25;
        }
        else {
            // 真下（少しばらつき）
            pSet->muki = DX_PI * 0.5 + (GetRand(20) - 10) * 0.01;
        }
        pSet->kind = tear_count++;
        pSet->alive = 600; // 全工程（生成→尾砕け→頭炸裂→破片消滅）をカバー

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}