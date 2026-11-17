#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  バスガス爆発 弾幕
//  既存素材のみで表現:
//   大玉   : バスの車体
//   中玉   : 車輪・爆発リング
//   小玉   : 窓・ガス・火の粉
//  count, pEnemyShotSet->count, pEnemyShot->count の
//  インクリメントと画面外弾の削除はメインルーチン任せ。
// ============================================================

// ------------------------------------------------------------
//  弾をセットに追加するヘルパー
//  tag は param_i[0] に格納し、バス本体(0)とガス(1)を区別する
// ------------------------------------------------------------
static void AddShot(sEnemyShotSet* set, double x, double y,
    double muki, double speed, int kind, int tag = 0)
{
    sEnemyShot* s = new sEnemyShot;
    s->x = x;
    s->y = y;
    s->muki = muki;
    s->speed = speed;
    s->kind = kind;
    s->param_i[0] = tag;

    s->prev = set->pEnemyShotHead->prev;
    s->next = set->pEnemyShotHead;
    set->pEnemyShotHead->prev->next = s;
    set->pEnemyShotHead->prev = s;
}

// ------------------------------------------------------------
//  新しい弾幕セットを生成してグローバルリストに繋ぐ
// ------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(double x, double y, double muki, int kind,
    sEnemyShotSet::PatternFunc func)
{
    sEnemyShotSet* set = new sEnemyShotSet;
    set->count = 0;
    set->patternFunc = func;
    set->x = x;
    set->y = y;
    set->muki = muki;
    set->kind = kind;

    set->pEnemyShotHead = new sEnemyShot;
    set->pEnemyShotHead->prev = set->pEnemyShotHead;
    set->pEnemyShotHead->next = set->pEnemyShotHead;

    set->prev = enemyShotSetHead.prev;
    set->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = set;
    enemyShotSetHead.prev = set;

    return set;
}

// ============================================================
//  バス本体パターン
//  - 最初にバスの輪郭を大玉で作る
//  - 下方向へゆっくり降下
//  - 30～180フレームで車体下部からガス(小玉・緑)を放出
//  - 180フレームで爆発: 全パーツが中心から放射状に飛散
//    ガスは橙色に変化して爆風で吹き飛ぶ
// ============================================================
static void ShotBus(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        double cx = pEnemyShotSet->x;
        double cy = pEnemyShotSet->y;
        int colBody = 4; // 青: 車体
        int colWindow = 1; // 黄: 窓
        int colWheel = 7; // 黒: 車輪

        // 屋根(上辺): 大玉8個
        for (int i = 0; i < 8; i++)
            AddShot(pEnemyShotSet, cx - 77 + i * 22, cy - 30, 0, 0, img_enemyShotLargeBall[colBody]);
        // 車体下辺: 大玉8個
        for (int i = 0; i < 8; i++)
            AddShot(pEnemyShotSet, cx - 77 + i * 22, cy + 30, 0, 0, img_enemyShotLargeBall[colBody]);
        // 左右の側面: 大玉3個ずつ
        for (int i = 0; i < 3; i++) {
            AddShot(pEnemyShotSet, cx - 77, cy - 10 + i * 20, 0, 0, img_enemyShotLargeBall[colBody]);
            AddShot(pEnemyShotSet, cx + 77, cy - 10 + i * 20, 0, 0, img_enemyShotLargeBall[colBody]);
        }
        // 窓: 小玉(黄)4個
        for (int i = 0; i < 4; i++)
            AddShot(pEnemyShotSet, cx - 60 + i * 40, cy, 0, 0, img_enemyShotSmallBall[colWindow]);
        // 車輪: 中玉(黒)2個
        AddShot(pEnemyShotSet, cx - 55, cy + 42, 0, 0, img_enemyShotMediumBall[colWheel]);
        AddShot(pEnemyShotSet, cx + 55, cy + 42, 0, 0, img_enemyShotMediumBall[colWheel]);

        pEnemyShotSet->param_i[0] = 0; // 0=通常, 1=爆発中
    }

    if (pEnemyShotSet->param_i[0] == 0) {
        // ---------- 通常フェーズ ----------
        if (pEnemyShotSet->count >= 180) {
            // === 爆発 ===
            pEnemyShotSet->param_i[0] = 1;
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

            double cx = pEnemyShotSet->x;
            double cy = pEnemyShotSet->y + 0.5 * pEnemyShotSet->count; // 現在のバス中心Y
            sEnemyShot* s = pEnemyShotSet->pEnemyShotHead->next;
            while (s != pEnemyShotSet->pEnemyShotHead) {
                double dx = s->x - cx;
                double dy = s->y - cy;
                double dist = sqrt(dx * dx + dy * dy);

                if (s->param_i[0] == 1) {
                    // ガス→火の粉(橙)へ変化
                    s->kind = img_enemyShotSmallBall[8];
                }
                if (dist < 1.0) {
                    s->muki = GetRand(359) / 180.0 * DX_PI;
                }
                else {
                    s->muki = atan2(dy, dx) + (GetRand(30) - 15) / 180.0 * DX_PI;
                }
                s->speed = 2.5 + GetRand(30) / 10.0;
                s = s->next;
            }
        }
        else {
            // 降下 + ガスドリフト
            sEnemyShot* s = pEnemyShotSet->pEnemyShotHead->next;
            while (s != pEnemyShotSet->pEnemyShotHead) {
                if (s->param_i[0] == 0) {
                    s->y += 0.5; // バスはゆっくり降下
                }
                else {
                    s->x += s->speed * cos(s->muki);
                    s->y += s->speed * sin(s->muki);
                    s->speed += 0.005; // ガスは徐々に広がる
                }
                s = s->next;
            }

            // 車体下部からガス(緑小玉)を放出
            if (pEnemyShotSet->count > 30 && pEnemyShotSet->count < 180 &&
                pEnemyShotSet->count % 10 == 0) {
                double gcx = pEnemyShotSet->x;
                double gcy = pEnemyShotSet->y + 0.5 * pEnemyShotSet->count + 42;
                for (int i = 0; i < 1; i++) {
                    double gx = gcx + GetRand(100) - 50;
                    double gmuki = DX_PI / 2 + (GetRand(60) - 30) / 180.0 * DX_PI;
                    double gspeed = 0.5 + GetRand(15) / 10.0;
                    AddShot(pEnemyShotSet, gx, gcy, gmuki, gspeed,
                        img_enemyShotSmallBall[2], 1); // 緑=ガス, tag=1
                }
            }
        }
    }
    else {
        // ---------- 爆発フェーズ ----------
        sEnemyShot* s = pEnemyShotSet->pEnemyShotHead->next;
        while (s != pEnemyShotSet->pEnemyShotHead) {
            s->x += s->speed * cos(s->muki);
            s->y += s->speed * sin(s->muki);
            s = s->next;
        }
    }
}

// ============================================================
//  爆発リングパターン
//  - 生成時に中玉(橙)20発のリングを放射
//    安全地帯(隙間)は lower-right / down / lower-left をサイクル毎にローテーション
//  - 20フレーム後に小玉(橙)16発の第2リング
//  - 火の粉(赤小玉)をランダム方向へ高速放射
// ============================================================
static void ShotExplosion(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 第1リング: 20発 (18度間隔)
        const int ringN = 20*3;
        // kind(=サイクル番号)で隙間位置を 3(54度)/5(90度)/7(126度) とローテーション
        int gapCenter = 3 + (pEnemyShotSet->kind % 3) * 2;
        for (int i = 0; i < ringN; i++) {
            if (i == gapCenter*3 || i == (gapCenter*3 + 1) % ringN) continue; // 2発分の隙間
            double ang = i * 2.0 * DX_PI / ringN;
            AddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                ang, 3.0, img_enemyShotMediumBall[8]); // 橙中玉
        }

        // 火の粉: 赤小玉をランダム方向へ高速放射
        for (int i = 0; i < 8*10; i++) {
            double ang = GetRand(359) / 180.0 * DX_PI;
            double spd = 4.0 + GetRand(40) / 10.0;
            AddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                ang, spd, img_enemyShotSmallBall[0]); // 赤小玉
        }
    }

    // 第2リング: 20フレーム後に小玉(橙)16発
    if (pEnemyShotSet->count == 20) {
        const int ringN = 16*3;
        int gapIdx = (pEnemyShotSet->kind * 2 + 5) % ringN;
        for (int i = 0; i < ringN; i++) {
            if (i == gapIdx*3) continue;
            double ang = i * 2.0 * DX_PI / ringN;
            AddShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                ang, 2.0, img_enemyShotSmallBall[8]); // 橙小玉
        }
    }

    // 全弾移動
    sEnemyShot* s = pEnemyShotSet->pEnemyShotHead->next;
    while (s != pEnemyShotSet->pEnemyShotHead) {
        s->x += s->speed * cos(s->muki);
        s->y += s->speed * sin(s->muki);
        s = s->next;
    }
}

// ============================================================
//  敵本体パターン
//  - 画面上部を左右に往復
//  - 30フレーム目から420フレーム周期でバスを出現
//  - バス出現から180フレーム後に爆発リングを生成
// ============================================================
void EnemyPat_BasuGasuBakuhatsu_DeepSeek()
{
    static int    muki;
    static double busX;
    static double busY;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        muki = 1;
        busX = 0.0;
        busY = 0.0;
    }
    else {
        enemy.x += 0.98 * muki;
        if (enemy.x < 80)  muki = 1;
        if (enemy.x > 400) muki = -1;
    }

    // バスサイクル: count 30 から 420 フレーム周期
    int lt = count - 30;
    if (lt < 0) return;
    int cycleLt = lt % 181;
    int cycleIdx = lt / 181;

    // バス出現
    if (cycleLt == 0) {
        busX = 120 + GetRand(240); // 120～360 の範囲でランダム
        busY = 40.0;
        CreateShotSet(busX, busY, 0.0, 0, ShotBus);
    }

    // 爆発リング生成 (バス爆発と同じタイミング)
    if (cycleLt == 180) {
        CreateShotSet(busX, busY + 90.0, 0.0, cycleIdx, ShotExplosion);
    }
}