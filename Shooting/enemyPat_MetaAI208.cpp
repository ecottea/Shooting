// enemyPat_Tmp_youkaiPolygraph.cpp
// 反応「妖怪ポリグラフ」
// 東方地霊殿 Extra こいし 5枚目 / 耐久スペル
//
// 原作の仕組み:
//  ・こいしは画面中央に留まり、背景に溶け込む
//  ・画面を8分割する赤・ピンクのレーザーが反時計回りに回転する
//  ・レーザー上、こいしと自機の距離と同じ距離の位置に、8フレームごとに破片弾が現れる
//  ・破片弾はその場に留まってしばらくして消える
//  ・距離が急変しても弾は徐々にしか追従しない
//  ・スペルが進むほどレーザーの回転が速くなり、弾同士の角度間隔が広がる
//
// この実装への落とし込み (DrawLine 不使用、全て敵弾で表現):
//  ・レーザー: 短レーザー弾を8方向に並べた ShotSet で表現する
//    各レーザー弾は中心からの距離を保持し、毎フレーム角度から位置を置き直して回転する
//    注意: 敵弾で表現するため、原作の無害レーザーと違いレーザー自体にも当たり判定がある
//  ・破片弾: 菱形弾 (破片状) を ShotSet で出す。speed = 0 の等速直線運動でその場に留まる
//  ・距離: 毎フレーム、自機との距離を平滑化して急変をなだらかにする
//  ・生成: 8フレームごとに ShotSet を1つ作り、その ShotSet が8方向に破片を置く
//  ・消滅: 破片は pEnemyShot->count が寿命を超えたらこの patternFunc 内で delete する
//          (count のインクリメントと画面外消去はメインルーチン任せ)

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

static double s_laserAngle; // 現在のレーザー角度 (反時計回りに減る)
static double s_smoothDist; // 平滑化されたこいし-自機距離

// レーザー: 短レーザー弾を並べて回転する線にする
static void ShotPolygraphLaser(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        // レーザーは常駐するガイドなので、生成時の効果音は鳴らさない
        for (int k = 0; k < 8; k++) {
            // 素材選び: 短レーザー (64.0x4.0) … 原作のレーザー線に対応
            // 色は方向で交互に 0:赤、5:マゼンタ (ピンク寄り)
            int color = (k % 2 == 0) ? 0 : 5;
            for (int j = 0; j < 6; j++) {
                double radius = 35.0 + j * 60.0; // 中心からの距離。弾ごとに保持する
                double dir = s_laserAngle + k * DX_PI / 4.0;

                sEnemyShot* pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x + radius * cos(dir);
                pEnemyShot->y = pEnemyShotSet->y + radius * sin(dir);
                pEnemyShot->muki = dir; // レーザーを外向きに向ける
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotLaser[color];
                // param_i[0] = 方向番号、param_d[0] = 中心からの距離
                pEnemyShot->param_i[0] = k;
                pEnemyShot->param_d[0] = radius;
                pEnemyShot->margin = 240;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 回転: 各レーザー弾の位置と向きを現在のレーザー角度から置き直す
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double dir = s_laserAngle + pShot->param_i[0] * DX_PI / 4.0;
        pShot->x = pEnemyShotSet->x + pShot->param_d[0] * cos(dir);
        pShot->y = pEnemyShotSet->y + pShot->param_d[0] * sin(dir);
        pShot->muki = dir;
        pShot = pShot->next;
    }
}

// 破片弾: 留まって消えるだけ
static void ShotPolygraphShard(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        StopAndPlaySoundMem(sound_enemyShot_light);

        // pEnemyShotSet->muki    = 生成時のレーザー角度
        // pEnemyShotSet->param_d[0] = 生成時の平滑化されたこいし-自機距離
        double dist = pEnemyShotSet->param_d[0];

        for (int k = 0; k < 8; k++) {
            double dir = pEnemyShotSet->muki + k * DX_PI / 4.0;
            double bx = pEnemyShotSet->x + dist * cos(dir);
            double by = pEnemyShotSet->y + dist * sin(dir);

            // 画面外は出さない (メインルーチンの画面外消去に頼る前に無駄撃ちを避ける)
            if (bx < 8.0 || bx > 472.0 || by < 8.0 || by > 472.0) continue;
            // 原作: 「自機の縦範囲」に現れる。縦に離れすぎた方向には置かない
            if (fabs(by - player.y) > 150.0) continue;

            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = bx;
            pEnemyShot->y = by;
            pEnemyShot->muki = dir; // 菱形を外向きに向ける
            pEnemyShot->speed = 0.0; // 等速直線運動 (速度0) でその場に留まる

            // 素材選び:
            //  弾の種類: 菱形弾 (4.5x2.5) … 破片 (shard) の形に一番近い
            //  弾の色:   0:赤、4:青 … 原作の赤と青の破片弾に対応。方向で交互に変える
            int color = (k % 2 == 0) ? 0 : 4;
            pEnemyShot->kind = img_enemyShotDiamond[color];

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 寿命で消す。count のインクリメント自体はメインルーチン任せで、ここでは判定と delete だけ行う
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next;
        if (pShot->count > 90*2) {
            pShot->prev->next = pShot->next;
            pShot->next->prev = pShot->prev;
            delete pShot;
        }
        // speed == 0 なので位置更新なし。等速直線運動のまま留まる
        pShot = pNext;
    }
}

// 敵本体のパターン
void EnemyPat_YoukaiPolygraph_MetaAI()
{
    static int spawnIndex;

    if (count == 1) {
        // ゲーム画面は 480x480
        // 原作通り、画面中央に留まる
        enemy.x = 240.0;
        enemy.y = 240.0;
        enemy.maxHp = enemy.hp = 200-100; // 200から変更しないこと
        s_laserAngle = 0.0+DX_PI/8;
        spawnIndex = 0;
        // 初期距離はその時点の自機距離
        s_smoothDist = sqrt((player.x - enemy.x) * (player.x - enemy.x) +
            (player.y - enemy.y) * (player.y - enemy.y));

        // レーザー ShotSet を1つだけ作って常駐させる
        {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotPolygraphLaser;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y;
            pEnemyShotSet->muki = s_laserAngle;
            pEnemyShotSet->kind = 0;

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
        return;
    }

    // こいしは移動しない (中央固定)

    // --- 距離の平滑化: 急変しても徐々にしか追従しない (原作の性質) ---
    {
        double curDist = sqrt((player.x - enemy.x) * (player.x - enemy.x) +
            (player.y - enemy.y) * (player.y - enemy.y));
        s_smoothDist += (curDist - s_smoothDist) * 0.12;
    }

    // --- レーザー回転: 反時計回り、時間経過で加速 ---
    {
        double angSpeed = 0.006 + count * 0.000015;
        if (angSpeed > 0.035-0.015) angSpeed = 0.035-0.015;
        s_laserAngle -= angSpeed/2; // y軸下向き座標で、角度を減らすと反時計回りに見える
    }

    // --- 破片生成: 8フレームごとに1 ShotSet ---
    if (count % 8 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPolygraphShard;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = s_laserAngle;
        pEnemyShotSet->kind = spawnIndex++;
        pEnemyShotSet->param_d[0] = s_smoothDist;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}