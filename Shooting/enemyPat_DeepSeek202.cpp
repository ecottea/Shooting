// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ペンローズ・タイル用の弾を1発追加する
static void AddPenroseShot(
    sEnemyShotSet* pSet,
    double ang,
    double rad,
    double angSpeed,
    double radSpeed,
    double mukiOffset,
    int kind)
{
    sEnemyShot* p = new sEnemyShot;

    p->x = pSet->x + cos(ang) * rad;
    p->y = pSet->y + sin(ang) * rad;
    p->muki = ang + mukiOffset;
    p->speed = 0.0;
    p->kind = kind;
    p->margin = 120;

    // 極座標で旋回・拡散させるためのパラメータ
    p->param_i[0] = 1;       // 1: 旋回拡散弾
    p->param_d[0] = ang;     // 初期角度
    p->param_d[1] = rad;     // 初期半径
    p->param_d[2] = angSpeed;// 角速度
    p->param_d[3] = radSpeed*4;// 半径方向速度
    p->param_d[4] = mukiOffset; // 弾画像の向き補正

    // 双方向リストの末尾へ追加
    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
}

// 弾幕：ペンローズ・ブルーム
static void ShotPenrose(sEnemyShotSet* pSet)
{
    const double PI = DX_PI;
    const double BASE5 = 2.0 * PI / 5.0;   // 72度
    const double OFFSET5 = PI / 5.0;       // 36度

    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        double baseRot = pSet->param_d[0];
        int dir = pSet->param_i[1];
        if (dir == 0) dir = 1;

        // 中心の花芯
        for (int i = 0; i < 5; i++) {
            double a = baseRot + i * BASE5;

            AddPenroseShot(
                pSet,
                a, 8.0,
                0.0015 * dir, 0.04,
                PI / 2.0,
                img_enemyShotMediumOval[6]); // 白

            AddPenroseShot(
                pSet,
                a + OFFSET5, 14.0,
                0.0010 * dir, 0.05,
                PI / 2.0,
                img_enemyShotDiamond[1]);    // 黄
        }

        // 4層の準周期リング
        for (int layer = 0; layer < 4; layer++) {
            double R = 34.0 + layer * 24.0;
            double layerPhase = baseRot + layer * OFFSET5;
            double layerDir = (layer % 2 == 0) ? dir : -dir;
            double aSpeed = 0.0012 * layerDir;
            double rSpeed = 0.10 + layer * 0.035;

            int colFat = (layer == 0) ? 1 : (layer == 1) ? 8 : (layer == 2) ? 5 : 6;
            int colThin = (layer == 0) ? 3 : (layer == 1) ? 6 : (layer == 2) ? 1 : 3;
            int colEdge = (layer == 0) ? 6 : (layer == 1) ? 3 : (layer == 2) ? 8 : 5;

            for (int i = 0; i < 5; i++) {
                double a = layerPhase + i * BASE5;

                // 胖菱形：中楕円弾を接線方向へ
                AddPenroseShot(
                    pSet,
                    a, R,
                    aSpeed, rSpeed,
                    PI / 2.0,
                    img_enemyShotMediumOval[colFat]);

                // 瘦菱形：菱形弾を少し内側へ
                AddPenroseShot(
                    pSet,
                    a + OFFSET5, R * 0.78,
                    aSpeed * 1.10, rSpeed * 0.92,
                    PI / 2.0,
                    img_enemyShotDiamond[colThin]);

                // タイルの辺：短レーザーを接線方向へ
                AddPenroseShot(
                    pSet,
                    a + OFFSET5, R * 1.10,
                    aSpeed * 0.95, rSpeed * 1.08,
                    PI / 2.0,
                    img_enemyShotLaser[colEdge]);

                // 短い辺：鱗弾
                AddPenroseShot(
                    pSet,
                    a - OFFSET5, R * 0.92,
                    aSpeed * 1.05, rSpeed * 1.02,
                    PI / 2.0,
                    img_enemyShotScale[colEdge]);
            }
        }
    }

    // 旋回拡散の更新
    double t = (double)pSet->count;

    for (sEnemyShot* p = pSet->pEnemyShotHead->next;
        p != pSet->pEnemyShotHead;
        p = p->next) {

        if (p->param_i[0] == 1) {
            double ang = p->param_d[0] + p->param_d[2] * t;
            double rad = p->param_d[1] + p->param_d[3] * t;

            p->x = pSet->x + cos(ang) * rad;
            p->y = pSet->y + sin(ang) * rad;
            p->muki = ang + p->param_d[4];
        }
    }
}

// 敵本体のパターン
void EnemyPat_PenroseTile_DeepSeek()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.8 * (double)muki;

        if (enemy.x < 70.0)  muki = 1;
        if (enemy.x > 410.0) muki = -1;
    }

    // 90フレームごとにペンローズ弾幕を展開
    if (count % 90 == 30) {
        sEnemyShotSet* pSet = new sEnemyShotSet;

        pSet->count = 0;
        pSet->patternFunc = ShotPenrose;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 12.0;
        pSet->muki = -DX_PI / 2.0;
        pSet->kind = shot_count % 5;
        pSet->alive = 260;

        pSet->param_i[0] = shot_count;
        pSet->param_i[1] = (shot_count % 2 == 0) ? 1 : -1;
        pSet->param_d[0] = shot_count * 0.17;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;

        shot_count++;
    }
}