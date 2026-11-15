#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕パターン1：砂の投げつけ（扇状に小玉＋中玉をばら撒き、途中で減速して漂う）
// ============================================================
static void ShotSandThrow(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        // 中程度の発射音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 扇状に砂粒（小玉）と砂の塊（中玉）を大量に発射
        // プレイヤー方向を中心に左右約120度程度に広げる
        const int num = 24*3;
        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;

            // 敵の手元付近からランダムに少しずらして出現
            pEnemyShot->x = pEnemyShotSet->x + (GetRand(30) - 15);
            pEnemyShot->y = pEnemyShotSet->y + (GetRand(16) - 8);

            // 基本角度はセットの向き（プレイヤー方向）＋広めのばらつき
            double spread = (GetRand(140) - 70) / 180.0 * DX_PI;
            pEnemyShot->muki = pEnemyShotSet->muki + spread;

            // 速度にばらつきを持たせて「投げた砂」感を出す
            pEnemyShot->speed = 1.8 + GetRand(180) / 100.0;   // 1.8 ～ 3.6

            // 色は砂っぽい橙・黄・白を中心に。稀に赤も混ぜる
            int color;
            int r = GetRand(9);
            if (r < 4)      color = 8;   // 橙
            else if (r < 7) color = 1;   // 黄
            else if (r < 9) color = 6;   // 白
            else            color = 0;   // 赤

            // 約20%の確率で中玉（砂の塊）、それ以外は小玉（砂粒）
            if (GetRand(4) == 0) {
                pEnemyShot->kind = img_enemyShotMediumBall[color];
            }
            else {
                pEnemyShot->kind = img_enemyShotSmallBall[color];
            }

            // 減速タイミングを個別に持たせる（このフレーム数後に速度を落とす）
            pEnemyShot->param_i[0] = 25 + GetRand(25);   // 25～50フレーム後
            pEnemyShot->param_d[0] = pEnemyShot->speed;  // 元の速度を記録
            pEnemyShot->margin = 240;

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 毎フレームの移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 指定フレームになったら減速して「空中に漂う砂」になる
        if (pShot->count == pShot->param_i[0]) {
            pShot->speed *= 0.28;   // 大きく減速
            // わずかに向きを変えて不規則な漂いを演出
            pShot->muki += (GetRand(50) - 25) / 180.0 * DX_PI * 0.6;
        }

        // 減速後はごく弱い下向きの力を加えて自然に落ちていく感じを出す
        if (pShot->count > pShot->param_i[0]) {
            pShot->y += 0.15;
        }

        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// ============================================================
// 弾幕パターン2：舞い上がった砂が降り注ぐ（画面上部から小玉が斜め下に降る）
// ============================================================
static void ShotSandFall(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        // 軽めの発射音
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 画面上部付近から砂粒を降らせる
        const int num = 18;
        for (int i = 0; i < num; i++) {
            pEnemyShot = new sEnemyShot;

            // 画面上部のランダムな位置から出現（セットのxを基準に左右に広げる）
            pEnemyShot->x = pEnemyShotSet->x + (GetRand(420) - 210);
            pEnemyShot->y = -10.0 - GetRand(30);   // 画面外上部

            // ほぼ真下＋少し左右に傾ける
            double spread = (GetRand(80) - 40) / 180.0 * DX_PI;
            pEnemyShot->muki = DX_PI / 2.0 + spread;   // 下方向が基準

            // ゆっくり降る
            pEnemyShot->speed = 1.2 + GetRand(120) / 100.0;   // 1.2 ～ 2.4

            // 砂色（橙・黄・白）
            int color;
            int r = GetRand(8);
            if (r < 4)      color = 8;   // 橙
            else if (r < 7) color = 1;   // 黄
            else            color = 6;   // 白

            pEnemyShot->kind = img_enemyShotSmallBall[color];
            pEnemyShot->margin = 240;

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 単純移動（降るだけ）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体パターン：砂かけ婆モチーフ「砂塵の目つぶし」
// ============================================================
void EnemyPat_SunakakeBaBa_Grok()
{
    static int muki;
    static int phase;          // 攻撃フェーズ管理用
    static int nextThrow;      // 次の投げつけタイミング
    static int nextFall;       // 次の降り注ぎタイミング

    if (count == 1) {
        // 初期配置（ゲーム画面 480x480）
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200;   // 変更禁止
        muki = 1;
        phase = 0;
        nextThrow = 40;        // 最初の投げつけまでの猶予
        nextFall = 70;
    }
    else {
        // 左右にゆっくり往復
        enemy.x += 0.85 * (double)muki;
        if (enemy.x < 80.0)  muki = 1;
        if (enemy.x > 400.0) muki = -1;
    }

    // ----- 予備動作感を出すため、投げつけ直前にチャージ音を鳴らす -----
    if (count == nextThrow - 25) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    // ----- 第1・第3段階相当：砂の投げつけ -----
    if (count == nextThrow) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSandThrow;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        // プレイヤー方向を基本にする
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 150;   // 漂う弾が残る分長めに生存させる
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        // 次の投げつけまでの間隔（ややランダム）
        nextThrow = count + 95 + GetRand(30);
    }

    // ----- 第2段階相当：舞い上がった砂が降り注ぐ -----
    if (count == nextFall) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSandFall;
        pEnemyShotSet->x = 240.0;          // 画面中央基準
        pEnemyShotSet->y = 0.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 1;
        pEnemyShotSet->alive = 90;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        // 次の降り注ぎまでの間隔
        nextFall = count + 70 + GetRand(40);
    }
}
