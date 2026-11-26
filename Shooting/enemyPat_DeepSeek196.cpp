// enemyPat_tmp.cpp
// 水分子モチーフ弾幕: H2O 三態循環
// 
// 液相: クラスター拡散→自機加速
// 固相: 六方対称リング→水素弾射出
// 気相: 漂い→合体分裂→水素弾放出

#include "gv.h"  // 想定（実際のプロジェクトに合わせて）

// ---- ヘルパー ----

// 水分子1個をセットに追加（酸素1 + 水素2）
static void AddWaterMoleculeToSet(sEnemyShotSet* pSet, double ox, double oy, int molIndex)
{
    // 酸素原子（青の中弾）
    sEnemyShot* pO = new sEnemyShot;
    pO->x = ox;
    pO->y = oy;
    pO->kind = img_enemyShotMediumBall[4]; // 青
    pO->param_i[0] = 0; // 0 = 酸素
    pO->param_i[2] = molIndex;
    pO->prev = pSet->pEnemyShotHead->prev;
    pO->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pO;
    pSet->pEnemyShotHead->prev = pO;

    // 水素原子 x2（白の小弾）
    for (int h = 0; h < 2; h++) {
        sEnemyShot* pH = new sEnemyShot;
        pH->x = ox;
        pH->y = oy;
        pH->kind = img_enemyShotSmallBall[6]; // 白
        pH->param_i[0] = 1; // 1 = 軌道水素
        pH->param_i[1] = h; // 0 or 1
        pH->param_i[2] = molIndex;
        pH->prev = pSet->pEnemyShotHead->prev;
        pH->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pH;
        pSet->pEnemyShotHead->prev = pH;
    }
}

// 飛翔中の水素弾を追加
static void AddFlyingHydrogen(sEnemyShotSet* pSet, double x, double y, double muki, double speed)
{
    sEnemyShot* pH = new sEnemyShot;
    pH->x = x;
    pH->y = y;
    pH->muki = muki;
    pH->speed = speed;
    pH->kind = img_enemyShotSmallBall[6]; // 白
    pH->param_i[0] = 2; // 2 = 飛翔中
    pH->prev = pSet->pEnemyShotHead->prev;
    pH->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pH;
    pSet->pEnemyShotHead->prev = pH;
}

// 結合角: H-O-H = 104.5度 → 各水素は中心から ±52.25度
static const double H_BOND_HALF = 52.25 / 180.0 * DX_PI;
static const double H_BOND_DIST = 12.0;

// ---- 液相パターン ----
static void ShotWaterLiquid(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        AddWaterMoleculeToSet(pSet, pSet->x, pSet->y, 0);

        // 回転速度
        pSet->param_d[0] = (GetRand(80) - 40) / 100.0 * DX_PI;
        // 拡散速度
        double ang = GetRand(359) / 180.0 * DX_PI;
        double spd = 0.3 + GetRand(70) / 100.0;
        pSet->param_d[1] = cos(ang) * spd;
        pSet->param_d[2] = sin(ang) * spd;
        // 加速方向（後で設定）
        pSet->param_d[3] = 0.0;
        // 現在の回転角
        pSet->param_d[4] = GetRand(359) / 180.0 * DX_PI;

        pSet->alive = 400;
    }

    // 180フレーム後に自機狙い加速開始
    if (pSet->count == 180) {
        pSet->param_d[3] = atan2(player.y - pSet->y, player.x - pSet->x);
    }

    // 位置更新
    if (pSet->count > 180) {
        pSet->x += cos(pSet->param_d[3]) * 1.5;
        pSet->y += sin(pSet->param_d[3]) * 1.5;
    }
    else {
        pSet->x += pSet->param_d[1];
        pSet->y += pSet->param_d[2];
    }

    // 回転角更新
    pSet->param_d[4] += pSet->param_d[0];

    // 弾の位置更新
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 酸素
            pShot->x = pSet->x;
            pShot->y = pSet->y;
        }
        else if (pShot->param_i[0] == 1) {
            // 軌道水素
            double offset = (pShot->param_i[1] == 0 ? H_BOND_HALF : -H_BOND_HALF);
            double ang = pSet->param_d[4] + offset;
            pShot->x = pSet->x + cos(ang) * H_BOND_DIST;
            pShot->y = pSet->y + sin(ang) * H_BOND_DIST;
        }
        else {
            // 飛翔中の水素（液相では発生しないが一応）
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ---- 固相パターン ----
static void ShotWaterSolid(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        // 6個の水分子を六方対称に配置
        for (int i = 0; i < 6; i++) {
            double baseAng = i * 60.0 / 180.0 * DX_PI;
            double mx = pSet->x + cos(baseAng) * 60.0;
            double my = pSet->y + sin(baseAng) * 60.0;
            AddWaterMoleculeToSet(pSet, mx, my, i);
        }
        pSet->param_d[0] = 0.0; // 回転角
        pSet->param_d[1] = 0.003; // 回転速度
        pSet->alive = 600;
    }

    // 回転
    pSet->param_d[0] += pSet->param_d[1];

    // 60フレームごとに各水分子から水素弾を外側へ発射
    if (pSet->count > 60 && pSet->count % 6 == 0 && pSet->count < 540) {
        for (int i = 0; i < 6; i++) {
            int idx = -1;
            double mx = 0, my = 0;
            // 該当する分子の位置を探す（酸素弾を探す）
            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                if (pShot->param_i[0] == 0 && pShot->param_i[2] == i) {
                    mx = pShot->x;
                    my = pShot->y;
                    break;
                }
                pShot = pShot->next;
            }
            double outAng = i * 60.0 / 180.0 * DX_PI + pSet->param_d[0];
            AddFlyingHydrogen(pSet, mx, my, outAng, 2.0);
        }
    }

    // 弾の位置更新
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 環状の酸素: リング中心 + 六方対称位置
            int idx = pShot->param_i[2];
            double baseAng = idx * 60.0 / 180.0 * DX_PI;
            double ang = baseAng + pSet->param_d[0];
            pShot->x = pSet->x + cos(ang) * 60.0;
            pShot->y = pSet->y + sin(ang) * 60.0;
        }
        else if (pShot->param_i[0] == 1) {
            // 環状の水素: 酸素位置 + 結合角オフセット
            int idx = pShot->param_i[2];
            double baseAng = idx * 60.0 / 180.0 * DX_PI;
            double molAng = baseAng + pSet->param_d[0];
            double hOff = (pShot->param_i[1] == 0 ? H_BOND_HALF : -H_BOND_HALF);
            double hAng = molAng + hOff;
            pShot->x = pSet->x + cos(molAng) * 60.0 + cos(hAng) * H_BOND_DIST;
            pShot->y = pSet->y + sin(molAng) * 60.0 + sin(hAng) * H_BOND_DIST;
        }
        else {
            // 飛翔中の水素
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ---- 気相パターン ----
static void ShotWaterGas(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        AddWaterMoleculeToSet(pSet, pSet->x, pSet->y, 0);

        // 漂流速度
        double ang = GetRand(359) / 180.0 * DX_PI;
        double spd = 0.2 + GetRand(50) / 100.0;
        pSet->param_d[0] = cos(ang) * spd;
        pSet->param_d[1] = sin(ang) * spd;
        // 回転
        pSet->param_d[2] = GetRand(359) / 180.0 * DX_PI;
        pSet->param_d[3] = (GetRand(80) - 40) / 100.0 * DX_PI;

        pSet->alive = 400;
    }

    // 漂流
    pSet->x += pSet->param_d[0];
    pSet->y += pSet->param_d[1];
    // 回転
    pSet->param_d[2] += pSet->param_d[3];

    // 合体→分裂: 90フレーム後と180フレーム後に全方位へ水素弾放出
    if (pSet->count == 90 || pSet->count == 180) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        for (int k = 0; k < 8; k++) {
            double ang = k * 45.0 / 180.0 * DX_PI;
            AddFlyingHydrogen(pSet, pSet->x, pSet->y, ang, 1.5);
        }
    }

    // 弾の位置更新
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 酸素
            pShot->x = pSet->x;
            pShot->y = pSet->y;
        }
        else if (pShot->param_i[0] == 1) {
            // 軌道水素
            double offset = (pShot->param_i[1] == 0 ? H_BOND_HALF : -H_BOND_HALF);
            double ang = pSet->param_d[2] + offset;
            pShot->x = pSet->x + cos(ang) * H_BOND_DIST;
            pShot->y = pSet->y + sin(ang) * H_BOND_DIST;
        }
        else {
            // 飛翔中の水素
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ---- セット生成ヘルパー ----
static void CreateSet(sEnemyShotSet::PatternFunc func, double x, double y)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->kind = 0;
    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
}

// ---- 敵本体 ----
void EnemyPat_WaterMolecule_DeepSeek()
{
    static int muki;
    static int phase;
    static int phaseCount;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0+100;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        phase = -1;
        phaseCount = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
        phaseCount++;
    }

    int newPhase = (phaseCount / 300) % 3;
    if (newPhase != phase) {
        phase = newPhase;
    }

    int phaseLocal = phaseCount % 300;

    if (phase == 0) {
        // 液相: 20フレームごとに水分子生成
        if (phaseLocal % 20 == 0) for(int i=0;i<3;i++){
            CreateSet(ShotWaterLiquid,
                enemy.x + GetRand(100) - 50,
                enemy.y + GetRand(40) - 20);
        }
    }
    else if (phase == 1) {
        // 固相: フェーズ開始時に1リング生成
        if (phaseLocal == 0) {
            CreateSet(ShotWaterSolid, 240.0, 150.0);
        }
    }
    else {
        // 気相: 30フレームごとに水分子生成
        if (phaseLocal % 30 == 0) for (int i = 0; i < 3; i++) {
            CreateSet(ShotWaterGas,
                enemy.x + GetRand(150) - 75,
                enemy.y + GetRand(60) - 30);
        }
    }
}