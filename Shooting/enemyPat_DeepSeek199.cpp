// enemyPat_tmp.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  唐草『蔓輪の花園』
//    小玉(緑) = 蔓
//    鱗弾(緑) = 葉
//    大玉(黄) = 花
//    小玉(白) = 花びら（開花リング）
// ============================================================

// 蔓：左右対称の螺旋で緑小弾を置き、節目に緑鱗弾を葉として配置
static void ShotVine(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        pEnemyShotSet->param_d[0] = 0.0;   // 螺旋角度
        pEnemyShotSet->param_d[1] = 12.0;  // 螺旋半径
        pEnemyShotSet->param_i[0] = 0;     // 蔓の粒カウンタ
        pEnemyShotSet->param_i[1] = 1;     // 巻き方向（+1 / -1）
    }

    // 96フレームの間、4フレームごとに左右対称に1粒ずつ置く
    if (pEnemyShotSet->count < 96 && pEnemyShotSet->count % (4/4) == 0) {
        double ang = pEnemyShotSet->param_d[0];
        double rad = pEnemyShotSet->param_d[1];
        int    cnt = pEnemyShotSet->param_i[0];

        for (int side = 0; side < 2; side++) {
            double a = (side == 0) ? ang : -ang;
            double ex = pEnemyShotSet->x + cos(a) * rad;
            double ey = pEnemyShotSet->y + sin(a) * rad;

            //if (ex < -30.0 || ex > 510.0 || ey < -30.0 || ey > 510.0) continue;

            // 蔓：緑小玉、外向き極低速
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = ex;
            pEnemyShot->y = ey;
            pEnemyShot->muki = a;
            pEnemyShot->speed = 0.35;
            pEnemyShot->kind = img_enemyShotSmallBall[2]; // 緑
            pEnemyShot->param_i[0] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

            // 葉：8粒ごとに緑鱗弾
            if (cnt % 8 == 0) {
                sEnemyShot* leaf = new sEnemyShot;
                leaf->x = ex + cos(a) * 6.0;
                leaf->y = ey + sin(a) * 6.0;
                leaf->muki = a;
                leaf->speed = 0.20;
                leaf->kind = img_enemyShotScale[2]; // 緑

                leaf->prev = pEnemyShotSet->pEnemyShotHead->prev;
                leaf->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = leaf;
                pEnemyShotSet->pEnemyShotHead->prev = leaf;
            }
        }

        // 螺旋パラメータ更新
        pEnemyShotSet->param_d[0] += 0.32 * (double)pEnemyShotSet->param_i[1]/4;
        pEnemyShotSet->param_d[1] += 6.0/3;
        pEnemyShotSet->param_i[0]++;

        // 20粒ごとに巻き方向反転（S字の連続を作る）
        if (pEnemyShotSet->param_i[0] % (20*4) == 0) {
            pEnemyShotSet->param_i[1] *= -1;
        }
    }

    // 弾移動
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 花：中心と90°ごとの大玉、0.8秒後に白小弾リングで開花
static void ShotFlower(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        double cx = pEnemyShotSet->x;
        double cy = pEnemyShotSet->y;
        double off = 80.0;
        double pos[5][2] = {
            { cx,       cy       }, // 中心
            { cx,       cy - off }, // 上
            { cx + off, cy       }, // 右
            { cx,       cy + off }, // 下
            { cx - off, cy       }  // 左
        };

        for (int i = 0; i < 5; i++) {
            if (pos[i][0] < 20.0 || pos[i][0] > 460.0) continue;
            if (pos[i][1] < 20.0 || pos[i][1] > 460.0) continue;

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pos[i][0];
            pEnemyShot->y = pos[i][1];
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotLargeBall[1]; // 黄色
            pEnemyShot->param_i[0] = 0; // 開花前

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 開花：0.8秒（48フレーム）後
    if (pEnemyShotSet->count == 48) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->kind == img_enemyShotLargeBall[1] && pShot->param_i[0] == 0) {
                pShot->param_i[0] = 1;

                for (int j = 0; j < 12*4; j++) {
                    double a = (double)j * DX_PI * 2.0 / 12.0/4;
                    sEnemyShot* bloom = new sEnemyShot;
                    bloom->x = pShot->x;
                    bloom->y = pShot->y;
                    bloom->muki = a;
                    bloom->speed = 2.2+j%2;
                    bloom->kind = img_enemyShotSmallBall[6]; // 白い花びら

                    bloom->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    bloom->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = bloom;
                    pEnemyShotSet->pEnemyShotHead->prev = bloom;
                }
            }
            pShot = pShot->next;
        }
    }

    // 移動と開花済み大玉の削除
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->kind == img_enemyShotLargeBall[1] && pShot->param_i[0] == 1) {
            sEnemyShot* next = pShot->next;
            pShot->prev->next = pShot->next;
            pShot->next->prev = pShot->prev;
            delete pShot;
            pShot = next;
            continue;
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体
// ============================================================
void EnemyPat_Karakusa_DeepSeek()
{
    static int muki;
    static int vineSeq;
    static int flowerSeq;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        vineSeq = 0;
        flowerSeq = 0;
    }
    else {
        enemy.x += 1.0 * (double)muki;
        if (enemy.x > 380.0) { enemy.x = 380.0; muki = -1; }
        if (enemy.x < 100.0) { enemy.x = 100.0; muki = 1; }
    }

    // 240フレームごとに、蔓と花を同じ位置に発生させる
    if (count % 240 == 1) {
        // ---- 蔓 ----
        {
            sEnemyShotSet* set = new sEnemyShotSet;
            set->count = 0;
            set->patternFunc = ShotVine;
            set->x = enemy.x;
            set->y = enemy.y + 80.0;
            set->muki = 0.0;
            set->kind = vineSeq++;
            set->alive = 800; // 全弾が画面外に出るまで

            set->pEnemyShotHead = new sEnemyShot;
            set->pEnemyShotHead->prev = set->pEnemyShotHead;
            set->pEnemyShotHead->next = set->pEnemyShotHead;

            set->prev = enemyShotSetHead.prev;
            set->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = set;
            enemyShotSetHead.prev = set;
        }

        // ---- 花（螺旋中心と90°ごと）----
        {
            sEnemyShotSet* set = new sEnemyShotSet;
            set->count = 0;
            set->patternFunc = ShotFlower;
            set->x = enemy.x;
            set->y = enemy.y + 80.0;
            set->muki = 0.0;
            set->kind = flowerSeq++;
            set->alive = 240; // 開花＋リングが消えるまで

            set->pEnemyShotHead = new sEnemyShot;
            set->pEnemyShotHead->prev = set->pEnemyShotHead;
            set->pEnemyShotHead->next = set->pEnemyShotHead;

            set->prev = enemyShotSetHead.prev;
            set->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = set;
            enemyShotSetHead.prev = set;
        }
    }
}