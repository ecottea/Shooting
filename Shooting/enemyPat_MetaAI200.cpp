// enemyPat_AmplifyEcho.cpp
// 山彦「アンプリファイエコー」
// 東方神霊廟 2面ボス 幽谷響子 Hard / Lunatic 版の再現
// 原作の骨格: 叫び(矢頭弾の弧) -> 画面外で音だけ残る -> 側面・天井から大きな弾の波が扇形で返ってくる
// アンプリファイエコーはロングレンジエコーの強化版で、初弾が大幅に高密度になり、
// Hard では最初の2波が紫の中大弾、Lunatic では返し波が全て赤バブル弾になる。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 共通: 弾セット生成ヘルパー
// count, pEnemyShotSet->count, pEnemyShot->count のインクリメントや
// 画面外の弾の消去はメインルーチン側で行われるため、ここでは行わない。
// ------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(double x, double y, double muki, int kind, sEnemyShotSet::PatternFunc func)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// ------------------------------------------------------------
// 叫び: 矢頭弾の弧
// 使う素材: 鱗弾(4.0x3.0) 赤
// 選んだ理由: 既存素材に矢頭弾はないため、尖った形の鱗弾が最も矢頭に近い。
// 下方を除く上半分の弧に放ち、画面外へ消えていく = 音が残るフェーズへの布石。
// ------------------------------------------------------------
static void ShotShout(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 1弧あたりの弾数。アンプリファイエコーは初弾が大幅に高密度。
        const int n = 16*2;
        for (int i = 0; i < n; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // 下方を除く上半分: PI(左) -> 3*PI/2(上) -> 2*PI(右)
            // param_d[0] はセット生成時に決めた弧全体のランダム回転。
            double angle = DX_PI + (i + 0.5) / (double)n * DX_PI + pEnemyShotSet->param_d[0];
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 1.8;

            // 鱗弾・赤 = 矢頭弾の代用
            pEnemyShot->kind = img_enemyShotScale[0];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// エコー返し: 画面端から扇形で返ってくる波
// kind の意味:
//   0 = 中玉 赤 (平均サイズの赤弾)
//   1 = 中楕円弾 紫 (中大弾。Hard の最初の2波)
//   2 = 大玉 赤 (大バブル弾。最後の波 / Lunatic では全波これに相当)
// ------------------------------------------------------------
static void ShotEchoWave(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        int n = 9;
        double speed = 1.3;
        int bulletKind = img_enemyShotMediumBall[0];

        if (pEnemyShotSet->kind == 0) {
            n = 11*2;
            speed = 1.4;
            bulletKind = img_enemyShotMediumBall[0]; // 中玉 赤
        }
        else if (pEnemyShotSet->kind == 1) {
            n = 9*2;
            speed = 1.2;
            bulletKind = img_enemyShotMediumOval[5]; // 中楕円弾 紫(マゼンタ=5)
        }
        else {
            n = 7*2;
            speed = 1.0;
            bulletKind = img_enemyShotLargeBall[0]; // 大玉 赤 = バブル弾
        }

        for (int i = 0; i < n; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // セットの muki を中心に扇形に広げる
            double spread = 0.14;
            double angle = pEnemyShotSet->muki + (i - (n - 1) / 2.0) * spread;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = angle;
            // 扇の端ほど少し遅くし、波に厚みを持たせる
            pEnemyShot->speed = speed - fabs(i - (n - 1) / 2.0) * 0.02;
            pEnemyShot->kind = bulletKind;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// 敵本体
// 1サイクル 360フレーム:
//   0-99    叫び: 20フレームごとに矢頭弾の弧を放つ
//   100-169 ホップ移動 + 音だけが残る間
//   170     エコー返し 第1波 (紫 中楕円弾)
//   220     エコー返し 第2波 (紫 中楕円弾)
//   270     エコー返し 第3波 (赤 大玉)
//   271-359 間合い
// ------------------------------------------------------------
void EnemyPat_AmplifyEcho_MetaAI()
{
    const int CYCLE = 360;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    int local = (count - 1) % CYCLE;

    // --- 叫びフェーズ ---
    if (local < 100 && local % 20 == 0) {
        sEnemyShotSet* pSet = CreateShotSet(enemy.x, enemy.y + 10.0, 0.0, 0, ShotShout);
        // 弧全体を少しだけランダムに回転させる。GetRand(x) は 0..x を返すことに注意。
        // GetRand(20)-10 で -10..10 を作り、/100.0 で -0.10..0.10 rad にする。
        pSet->param_d[0] = (GetRand(20) - 10) / 100.0;
    }

    // --- ホップ移動フェーズ: 音だけが残る間 ---
    // 原作では響子が2回ホップする。ここでは位置を2段階で跳ばせる。
    if (local == 100) {
        // 残響を強調する予告音 / 反響音の代わり
        StopAndPlaySoundMem(sound_enemyShot_light);
    }
    if (local == 110) {
        enemy.x = 170.0;
        enemy.y = 32.0;
    }
    if (local == 140) {
        enemy.x = 310.0;
        enemy.y = 32.0;
    }
    if (local == 170) {
        enemy.x = 240.0;
        enemy.y = 40.0;
    }

    // --- エコー返しフェーズ ---
    // 各波は 左端・天井・右端の3か所から同時に扇形で返ってくる。
    // kind: 第1波=1(紫), 第2波=1(紫), 第3波=2(赤大玉) = Hard の仕様。
    // Lunatic にする場合は第1・第2波の kind も 2 に変えること。
    if (local == 170 || local == 220 || local == 270) {
        int waveKind = 2;
        if (local == 170 || local == 220) waveKind = 1;
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // 左端から右下へ
        CreateShotSet(0.0, 100.0, 0.35, waveKind, ShotEchoWave);
        // 天井から下へ
        CreateShotSet(240.0, 0.0, DX_PI / 2.0, waveKind, ShotEchoWave);
        // 右端から左下へ
        CreateShotSet(480.0, 100.0, DX_PI - 0.35, waveKind, ShotEchoWave);
    }
}