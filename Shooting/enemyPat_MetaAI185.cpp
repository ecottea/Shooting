#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================================
// 砂かけ婆モチーフ弾幕：砂かけ婆の「不意打ちの砂かけ」
// ----------------------------------------------------------------------------
// 前回提案の5段階（前触れ → 手前かけ → 足元すくい → 追いかけ砂 → 締め）を
// 1200フレーム（20秒）で1ループするパターン。
//
// 【素材選びの考え方】
//  enemyPat_sampleForAI.cpp の一覧から、砂の表現に必要なものだけ抜粋。
//  ・小玉 (2.5x2.5)   ：砂粒そのもの。大量にばらまく主役。
//  ・大玉 (20.0x20.0) ：砂の塊。ゆっくり上がって破裂し、小玉に分裂する。
//  ・銃弾 (5.0x2.0)   ：細長い＝砂に混じった小石・とげ。速く直線で刺さる。
//  使わなかったもの：中玉・鱗弾・菱形弾・中楕円弾は砂粒としては大きすぎて
//  「砂の群れ」に見えない。短レーザー(64.0x4.0)は長すぎて砂にならない。
//  ・色：砂＝橙(8)を主色、混じりけとして黄(1)を少量。針だけ白(6)にして
//        「危ない弾」だと一目で分かるように分離した。
//
// 【仕様メモ】
//  ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントや
//    画面外の弾の消去はメインルーチン側で行われるため、このファイルでは
//    一切インクリメントしない。読むだけ。
//  ・GetRand(x) は 0〜x の x+1 種類を返す点に注意。
//    例：GetRand(20)-10 → -10〜+10、GetRand(10)-5 → -5〜+5。
// ============================================================================

// --- 弾セット生成の共通処理（サンプルと同じ連結方法） ---
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = 0;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// --- 弾1発追加の共通処理 ---
static void AddShot(sEnemyShotSet* pEnemyShotSet, double x, double y, double muki, double speed, int kind, int flag)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;
    pEnemyShot->param_i[0] = flag; // 0:大玉(分裂前) / 1:分裂後の小玉 など、用途は各関数で定義

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// --- 弾の直進移動の共通処理 ---
static void MoveShots(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================================
// 第1波：手前かけ — 自機狙いの扇形に小玉40発
//  真ん中が少し薄い扇形。正面突破もできるが、左右に逃げると針が待つ形の
//  布石になる。ここは「砂」だけ＝小玉のみで構成する。
// ============================================================================
static void ShotSunakakeFan(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        double baseMuki = pEnemyShotSet->muki; // 生成時に自機方向で固定済み
        for (int i = 0; i < 40*3; i++) {
            // -60度〜+60度に均等に広げる。中心付近ほど少しばらつかせる。
            double offset = (i - 19.5) / 19.5 * (DX_PI / 3.0);
            double muki = baseMuki + offset + (GetRand(10) - 5) / 180.0 * DX_PI;
            double speed = 2.0 + GetRand(100) / 100.0; // 2.0〜3.0
            double x = pEnemyShotSet->x + GetRand(20) - 10;
            double y = pEnemyShotSet->y + GetRand(20) - 10;
            // 4発に1発だけ黄を混ぜて、砂の質感のばらつきを出す
            int kind = (i % 4 == 0) ? img_enemyShotSmallBall[1] : img_enemyShotSmallBall[8];
            AddShot(pEnemyShotSet, x, y, muki, speed, kind, 0);
        }
    }
    MoveShots(pEnemyShotSet);
}

// ============================================================================
// 第2波：足元すくい — 下から大玉5発が上がり、途中で小玉8発に分裂
//  大玉は param_i[0]==0 で「分裂前」。pEnemyShot->count が 70 に達したら
//  その場で放射状に小玉を出し、大玉自体は連結を外して delete する。
//  画面外消去とは別に、自前で消す必要があるのはこの分裂だけ。
// ============================================================================
static void ShotSunakakeRise(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        for (int i = -5; i <= 5; i++) {
            // 生成時の自機位置を中心に 55px 間隔で並べる
            double x = pEnemyShotSet->x + i * 55.0*0.8 + GetRand(20) - 10;
            double y = pEnemyShotSet->y; // 460付近＝画面下から
            double muki = -DX_PI / 2.0 + (GetRand(20) - 10) / 180.0 * DX_PI; // 真上＋少しばらつき
            double speed = 1.2*2 + GetRand(40*5) / 100.0; // 1.2〜1.6 ゆっくり
            AddShot(pEnemyShotSet, x, y, muki, speed, img_enemyShotLargeBall[8], 0);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next; // delete しても次に進めるように先に保持

        // 分裂条件：大玉かつ、生成から70フレーム経過
        if (pShot->param_i[0] == 0 && pShot->count >= 70) {
            for (int j = 0; j < 8; j++) {
                double muki = j * (DX_PI / 4.0) + (GetRand(20) - 10) / 180.0 * DX_PI;
                double speed = 1.6 + GetRand(60) / 100.0; // 1.6〜2.2
                AddShot(pEnemyShotSet, pShot->x, pShot->y, muki, speed,
                    img_enemyShotSmallBall[8], 1);
            }
            // 大玉を外して消す
            pShot->prev->next = pShot->next;
            pShot->next->prev = pShot->prev;
            delete pShot;
            pShot = pNext;
            continue;
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pNext;
    }
}

// ============================================================================
// 第3波：追いかけ砂 — 針弾1発＋遅れて同じ軌道をなぞる小玉2発
//  1セット＝1回の追撃。EnemyPat_SunakakeBaBa_MetaAI 側が 30フレームごとにセットを生成し、
//  6秒間これを繰り返す。針を避けた軌道に遅れた砂がかぶさるのが狙い。
// ============================================================================
static void ShotSunakakeChase(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 針＝銃弾・白。速くて直線的で、砂と区別できる
        AddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
            pEnemyShotSet->muki, 3.5 + GetRand(50) / 100.0, // 3.5〜4.0
            img_enemyShotBullet[6], 0);

        // 遅れた砂＝小玉・橙。同じ向きだが遅いので、自然に後を追う形になる
        for (int i = 0; i < 2; i++) {
            double muki = pEnemyShotSet->muki + (GetRand(10+50) - 5-25) / 180.0 * DX_PI;
            double speed = 2.4 + GetRand(40) / 100.0; // 2.4〜2.8
            AddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                muki, speed, img_enemyShotSmallBall[8], 0);
        }
    }
    MoveShots(pEnemyShotSet);
}

// ============================================================================
// 締め：婆の笑い声 — 全方位に小玉60発
//  弾速は遅め。落ち着いて隙間を抜けば避けられるが、慌てて動くと被弾する
//  締め方にするため、速度は 1.8〜2.4 に抑えた。
// ============================================================================
static void ShotSunakakeFinale(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        for (int i = 0; i < 60*10; i++) {
            double muki = i * (DX_PI / 30.0/10); // 360度を60分割
            double speed = 1.8 + GetRand(60) / 100.0; // 1.8〜2.4
            int kind = (i % 3 == 0) ? img_enemyShotSmallBall[1] : img_enemyShotSmallBall[8];
            AddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y, muki, speed, kind, 0);
        }
    }
    MoveShots(pEnemyShotSet);
}

// ============================================================================
// 敵本体
//  t = (count-1) % 1200 で 20秒ループを管理する。
//   t  0〜 89 : 前触れ（予告音のみ、弾なし）
//   t 90      : 第1波・扇形
//   t 270     : 第2波・大玉上昇→分裂
//   t 480〜839: 第3波・追いかけ砂（30フレームごと）
//   t 960     : 締め・全方位
//  敵はサインカーブでゆっくり左右に漂い、常に画面上部に留まる。
// ============================================================================
void EnemyPat_SunakakeBaBa_MetaAI()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    int t = (count - 1) % 600;

    // 敵の移動：ループ全体で1往復するゆるやかな横移動
    enemy.x = 240.0 + 80.0 * sin((double)t / 1200.0*2 * 2.0 * DX_PI);
    enemy.y = 40.0;

    // 前触れ：ループ開始時に予告音だけ鳴らす
    if (t == 0) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    // 第1波：手前かけ
    if (t == 90/2) {
        double muki = atan2(player.y - (enemy.y + 10.0), player.x - enemy.x);
        CreateShotSet(ShotSunakakeFan, enemy.x, enemy.y + 10.0, muki);
    }

    // 第2波：足元すくい（画面下 y=460 から打ち上げる）
    if (t == 270/2) {
        CreateShotSet(ShotSunakakeRise, player.x, 460.0, 0.0);
    }

    // 第3波：追いかけ砂（360フレーム＝6秒間、30フレームごとに1セット）
    if (t >= 480/2 && t < 840/2 && (t - 480/2) % 15 == 0) {
        double muki = atan2(player.y - (enemy.y + 10.0), player.x - enemy.x);
        CreateShotSet(ShotSunakakeChase, enemy.x, enemy.y + 10.0, muki);
    }

    // 締め：全方位
    if (t == 960/2) {
        CreateShotSet(ShotSunakakeFinale, enemy.x, enemy.y + 10.0, 0.0);
    }
}