#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// バスガス爆発弾幕 : EnemyPat_BasuGasuBakuhatsu_MetaAI
// ------------------------------------------------------------
// コンセプト:
//   停車したバス -> ガス漏れ -> 引火 -> 大爆発 -> 残り火
//   を、既存の敵弾だけで表現する。
//   専用グラフィックは使わない。
//
// 素材の割り当て:
//   大玉(橙/赤)   : バス車体 / 爆発の火球
//   大玉(黒)      : タイヤ
//   中玉(黄/橙/赤): ヘッドライト / 火花 / 炎
//   小玉(白/シアン): ガス漏れ
//   銃弾(橙)      : 爆発で飛ぶ金属片
//   中楕円弾(橙)  : 爆風
//
// 仕様メモ:
//   count, pEnemyShotSet->count, pEnemyShot->count は
//   メインルーチンが自動で +1 するので、ここでは増やさない。
//   GetRand(x) は 0〜x の x+1 種類を返すので、
//   -a〜+a が欲しいときは GetRand(2*a)-a と書く。
//   ゲーム画面は 480x480、敵の位置は (240, 80) で固定。
//
// タイムライン (1周期 900フレーム = 15秒 @60fps):
//   0   - 179 : バス停車・車体表示
//   180 - 479 : ガス漏れ
//   480 - 599 : 引火・小爆発 (車体が点滅)
//   600       : 大爆発 (車体・ガス・火花が一斉に放射)
//   660 - 899 : 残り火
//   900       : 次周期へループ
// ============================================================

// --- 1発分の敵弾をセットのリスト末尾に追加するヘルパー ---
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;
    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// --- 敵弾セットを生成して全体リストにつなぐヘルパー ---
static sEnemyShotSet* CreateShotSet(double x, double y, double muki, int kind, sEnemyShotSet::PatternFunc func)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = muki;
    pSet->kind = kind;
    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// ============================================================
// 1. バス車体
//    大玉を 2行 x 7列で並べてバスにする。
//    count 480〜599 で点滅して引火を知らせる。
//    count 600 で車体そのものが火球・破片になって放射する。
// ============================================================
static void ShotBusBody(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        // 車体: 大玉(橙) 2行 x 7列、横 20間隔 = 幅 140
        for (int row = 0; row < 2; row++) {
            for (int col = 0; col < 7; col++) {
                double x = pSet->x - 60.0 + col * 20.0;
                double y = pSet->y - 10.0 + row * 20.0;
                sEnemyShot* pShot = AddShot(pSet, x, y, 0.0, 0.0, img_enemyShotLargeBall[8]);
                pShot->param_i[0] = 0; // 0:車体
            }
        }
        // ヘッドライト: 中玉(黄) 左右
        {
            sEnemyShot* pL = AddShot(pSet, pSet->x - 70.0, pSet->y + 10.0, 0.0, 0.0, img_enemyShotMediumBall[1]);
            pL->param_i[0] = 1; // 1:ヘッドライト
            sEnemyShot* pR = AddShot(pSet, pSet->x + 70.0, pSet->y + 10.0, 0.0, 0.0, img_enemyShotMediumBall[1]);
            pR->param_i[0] = 1;
        }
        // タイヤ: 大玉(黒) 左右
        {
            sEnemyShot* pL = AddShot(pSet, pSet->x - 40.0, pSet->y + 22.0, 0.0, 0.0, img_enemyShotLargeBall[7]);
            pL->param_i[0] = 2; // 2:タイヤ
            sEnemyShot* pR = AddShot(pSet, pSet->x + 40.0, pSet->y + 22.0, 0.0, 0.0, img_enemyShotLargeBall[7]);
            pR->param_i[0] = 2;
        }
        pSet->param_i[0] = 0; // 0:未爆発 1:爆発済み
    }

    // 爆発の瞬間 (全体周期で 600フレーム目) : 車体を放射弾に変える
    if (pSet->count == 600-300 && pSet->param_i[0] == 0) {
        pSet->param_i[0] = 1;
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            double dx = pShot->x - pSet->x;
            double dy = pShot->y - pSet->y;
            double angle = atan2(dy, dx);
            // 真ん中に重なっていたらランダム方向へ
            if (dx == 0.0 && dy == 0.0) {
                angle = GetRand(360) / 180.0 * DX_PI;
            }
            pShot->muki = angle;
            pShot->speed = 1.8 + GetRand(120) / 100.0;
            // 車体 -> 中玉の火球に、タイヤ -> 銃弾の破片に変化
            if (pShot->param_i[0] == 0) {
                int c = GetRand(2); // 0,1,2
                if (c == 0) pShot->kind = img_enemyShotMediumBall[0]; // 赤
                else if (c == 1) pShot->kind = img_enemyShotMediumBall[8]; // 橙
                else pShot->kind = img_enemyShotMediumBall[1]; // 黄
            }
            else if (pShot->param_i[0] == 1) {
                pShot->kind = img_enemyShotMediumBall[1];
            }
            else {
                pShot->kind = img_enemyShotBullet[8]; // 橙の破片
            }
            pShot = pShot->next;
        }
    }

    // 毎フレームの更新
    {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            // 引火フェーズ: 車体だけ橙 <-> 赤で点滅
            if (pSet->count >= 480-300 && pSet->count < 600-300 && pShot->param_i[0] == 0) {
                if ((pSet->count % 20) < 10) pShot->kind = img_enemyShotLargeBall[0];
                else pShot->kind = img_enemyShotLargeBall[8];
            }
            // 爆発後は少しずつ減速して広がる
            if (pSet->count > 600-300) {
                pShot->speed *= 0.995;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }
}

// ============================================================
// 2. ガス漏れ
//    バス下部から小玉(白/シアン)を漏らし、下に溜める。
//    1セットが周期 180〜600 を担当する。
//    セットcount 420 (=全体 600) で、溜まったガスごと爆発する。
// ============================================================
static void ShotGasLeak(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        pSet->param_i[0] = 0; // 0:未爆発 1:爆発済み
    }

    // 漏れ出し: 12フレームごとに 3発
    if (pSet->count < 300-150 && pSet->count % 12 == 0) {
        for (int i = 0; i < 3; i++) {
            double x = pSet->x + GetRand(20) - 10.0;
            double y = pSet->y + 18.0;
            double muki = DX_PI / 2.0 + (GetRand(40) - 20) / 180.0 * DX_PI;
            double speed = 0.7 + GetRand(60) / 100.0;
            int kind = (GetRand(1) == 0) ? img_enemyShotSmallBall[6] : img_enemyShotSmallBall[3];
            sEnemyShot* pShot = AddShot(pSet, x, y, muki, speed, kind);
            pShot->param_d[0] = (GetRand(100) - 50) / 100.0 * 0.6; // 横への漂い
            pShot->param_i[0] = 0; // 未爆発
        }
    }

    // 爆発: ガスを中玉の炎に変えて放射
    if (pSet->count == 420-150 && pSet->param_i[0] == 0) {
        pSet->param_i[0] = 1;
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            double angle = atan2(pShot->y - pSet->y, pShot->x - pSet->x);
            pShot->muki = angle;
            pShot->speed = 1.0 + GetRand(150) / 100.0;
            pShot->param_i[0] = 1;
            int c = GetRand(2);
            if (c == 0) pShot->kind = img_enemyShotMediumBall[0];
            else if (c == 1) pShot->kind = img_enemyShotMediumBall[8];
            else pShot->kind = img_enemyShotMediumBall[1];
            pShot = pShot->next;
        }
    }

    // 更新
    {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 1) {
                // 爆発後: 放射して減速
                pShot->speed *= 0.9985;
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else {
                if (pShot->count < 70) {
                    // 漏れ始め: 下へ垂れる
                    pShot->x += pShot->speed * cos(pShot->muki);
                    pShot->y += pShot->speed * sin(pShot->muki);
                }
                else {
                    // 溜まり: 横に広がってゆっくり沈む
                    pShot->x += pShot->param_d[0];
                    pShot->y += 0.15;
                }
            }
            pShot = pShot->next;
        }
    }
}

// ============================================================
// 3. 引火・小爆発
//    ガス溜まりから中玉(黄/橙)がパチパチ跳ねる。
//    1セットが周期 480〜600 を担当し、最後に放射する。
// ============================================================
static void ShotIgnition(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        pSet->param_i[0] = 0;
    }

    // 火花: 15フレームごとに 3発、下のガス溜まりから上に跳ねる
    if (pSet->count < 120 && pSet->count % 15 == 0) {
        for (int i = 0; i < 3; i++) {
            double x = pSet->x + GetRand(120) - 60.0;
            double y = pSet->y + 60.0 + GetRand(20);
            double muki = -DX_PI / 2.0 + (GetRand(60) - 30) / 180.0 * DX_PI;
            double speed = 1.2 + GetRand(100) / 100.0;
            int kind = (GetRand(1) == 0) ? img_enemyShotMediumBall[1] : img_enemyShotMediumBall[8];
            sEnemyShot* pShot = AddShot(pSet, x, y, muki, speed, kind);
            pShot->param_d[0] = (GetRand(100) - 50) / 100.0 * 0.5;
            pShot->param_i[0] = 0;
        }
    }

    // 大爆発に合流
    if (pSet->count == 120 && pSet->param_i[0] == 0) {
        pSet->param_i[0] = 1;
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            double angle = atan2(pShot->y - pSet->y, pShot->x - pSet->x);
            pShot->muki = angle;
            pShot->speed = 2.0 + GetRand(150) / 100.0;
            pShot->param_i[0] = 1;
            pShot->kind = img_enemyShotMediumBall[0];
            pShot = pShot->next;
        }
    }

    {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 1) {
                pShot->speed *= 0.985;
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else {
                if (pShot->count < 25) {
                    // 跳ね上がり
                    pShot->x += pShot->speed * cos(pShot->muki);
                    pShot->y += pShot->speed * sin(pShot->muki);
                }
                else {
                    // 落ち着いて横に散る
                    pShot->x += pShot->param_d[0];
                    pShot->y += 0.3;
                }
            }
            pShot = pShot->next;
        }
    }
}

// ============================================================
// 4. 大爆発
//    周期 600 で一斉に放射する本命の弾幕。
//    中玉16方向 + 銃弾32方向 + 大玉8方向 + 中楕円弾8方向
//    速度差で自然に隙間ができる。
// ============================================================
static void ShotExplosion(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        // 中玉: 炎 16方向、やや遅め
        for (int i = 0; i < 16; i++) {
            double angle = i * 2.0 * DX_PI / 16.0;
            double speed = 2.6 + GetRand(80) / 100.0;
            int c = GetRand(2);
            int kind = (c == 0) ? img_enemyShotMediumBall[0] : (c == 1) ? img_enemyShotMediumBall[8] : img_enemyShotMediumBall[1];
            AddShot(pSet, pSet->x, pSet->y, angle, speed, kind);
        }
        // 銃弾: 金属片 32方向、速めで隙間を縫う
        for (int i = 0; i < 32; i++) {
            double angle = i * 2.0 * DX_PI / 32.0 + DX_PI / 32.0;
            double speed = 4.2 + GetRand(120) / 100.0;
            int kind = (i % 3 == 0) ? img_enemyShotBullet[0] : img_enemyShotBullet[8];
            AddShot(pSet, pSet->x, pSet->y, angle, speed, kind);
        }
        // 大玉: 火球 8方向、ゆっくり広がる
        for (int i = 0; i < 8; i++) {
            double angle = i * 2.0 * DX_PI / 8.0;
            double speed = 1.3 + GetRand(60) / 100.0;
            int kind = (GetRand(1) == 0) ? img_enemyShotLargeBall[8] : img_enemyShotLargeBall[0];
            AddShot(pSet, pSet->x, pSet->y, angle, speed, kind);
        }
        // 中楕円弾: 爆風 8方向、中玉の隙間を埋める
        for (int i = 0; i < 8; i++) {
            double angle = i * 2.0 * DX_PI / 8.0 + DX_PI / 8.0;
            double speed = 3.2 + GetRand(40) / 100.0;
            AddShot(pSet, pSet->x, pSet->y, angle, speed, img_enemyShotMediumOval[8]);
        }
    }

    // 更新: 全体を少しずつ減速させて爆発らしくする
    {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            pShot->speed *= 0.985;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }
}

// ============================================================
// 5. 残り火
//    周期 660〜900、20フレームごとに 2発ずつ
//    中玉がふらふら上昇して消えていく余韻。
// ============================================================
static void ShotResidual(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
    }

    if (pSet->count < 240 && pSet->count % 20 == 0) {
        for (int i = 0; i < 2; i++) {
            double x = pSet->x + GetRand(80) - 40.0;
            double y = pSet->y + GetRand(40) - 20.0;
            int kind = (GetRand(1) == 0) ? img_enemyShotMediumBall[8] : img_enemyShotMediumBall[0];
            sEnemyShot* pShot = AddShot(pSet, x, y, -DX_PI / 2.0, 0.55, kind);
            pShot->param_d[0] = GetRand(360) / 180.0 * DX_PI; // ふらつきの位相
        }
    }

    {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            // 上昇 + サイン波で左右にふらつく
            pShot->x += sin(pShot->count * 0.10 + pShot->param_d[0]) * 0.35;
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }
}

// ============================================================
// 敵本体
// ============================================================
void EnemyPat_BasuGasuBakuhatsu_MetaAI()
{
    const int CYCLE = 900-500; // 1周期

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 180.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // バスは停車したまま動かない
        enemy.x = 240.0;
        enemy.y = 180.0;
    }

    int cycle = (count - 1) % CYCLE;

    if (cycle == 0) {
        // 1. バス停車
        CreateShotSet(enemy.x, enemy.y, 0.0, 0, ShotBusBody);
    }
    else if (cycle == 180-150) {
        // 2. ガス漏れ開始
        CreateShotSet(enemy.x, enemy.y, 0.0, 1, ShotGasLeak);
    }
    else if (cycle == 480-300) {
        // 3. 引火・予告音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        CreateShotSet(enemy.x, enemy.y, 0.0, 2, ShotIgnition);
    }
    else if (cycle == 600-300) {
        // 4. 大爆発
        CreateShotSet(enemy.x, enemy.y, 0.0, 3, ShotExplosion);
    }
    else if (cycle == 660-300) {
        // 5. 残り火
        CreateShotSet(enemy.x, enemy.y, 0.0, 4, ShotResidual);
    }
}