// enemyPat_sampleForAI.cpp
// 反応「妖怪ポリグラフ」実装

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

static double enemy_param_d[16];

// ============================================================
// ポリグラフ用ストレス値（心電図）の更新関数
// ============================================================
// 説明: 弾と自機の距離を監視し、「かすり」に近い状態が続くと
//       enemy.param_d[0]（ストレス値: 0.0 ~ 100.0）を上昇させます。
//       メインルーチンの描画処理でこの値を読み取り、波形グラフとして描画してください。
// ============================================================
static void UpdatePolygraphStress()
{
    // ストレスは時間とともに減衰する（心拍が落ち着く表現）
    enemy_param_d[0] *= 0.92;
    if (enemy_param_d[0] < 0.0) enemy_param_d[0] = 0.0;

    sEnemyShotSet* pSet = enemyShotSetHead.next;
    while (pSet != &enemyShotSetHead) {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            double dx = pShot->x - player.x;
            double dy = pShot->y - player.y;
            double dist = sqrt(dx * dx + dy * dy);

            // 大玉(半径10.0)に対する「かすり」判定範囲を 12.0 ~ 28.0 と設定
            // この距離にいると「心を読まれて焦っている」状態とみなす
            if (dist > 12.0 && dist < 28.0) {
                enemy_param_d[0] += 3.5; // ストレス値をスパイク上昇
                if (enemy_param_d[0] > 100.0) {
                    enemy_param_d[0] = 100.0;
                }
            }
            pShot = pShot->next;
        }
        pSet = pSet->next;
    }
}

// ============================================================
// 弾幕パターン：マインドリーディング・ウェーブ
// ============================================================
static void ShotPolygraphWave(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 重厚な発射音で「読み」の重さを表現
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        int numBullets = 14; // 隙間の少ない密集弾

        for (int i = 0; i < numBullets; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // 【マインドリーディング実装】
            // 現在のプレイヤー座標ではなく、「プレイヤーが画面中心(240)からどちらに偏っているか」
            // を加味した「未来の予測座標」を狙う。
            // これにより、プレイヤーが端に逃げようとした瞬間に「読まれていた」と錯覚させる。
            double predictX = player.x + (player.x - 240.0) * 0.7;
            double predictY = player.y + (player.y - 240.0) * 0.7;

            // 扇状に広がるよう角度にオフセットを加える
            double angleOffset = (i - numBullets / 2.0) * 0.18;
            pEnemyShot->muki = atan2(predictY - pEnemyShotSet->y, predictX - pEnemyShotSet->x) + angleOffset;

            // 【低速弾による微細な動きの強制】
            // 弾速を非常に遅く設定し、プレイヤーに「弾の隙間を縫う」微調整を強いる
            pEnemyShot->speed = 0.7 + GetRand(30) / 100.0; // 0.7 ~ 1.0

            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 素材選定: 大玉(20.0x20.0) を使用。色はサトリテーマの「マゼンタ(5)」と「青(4)」を交互に
            // ※配列のインデックスは色番号(0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙)
            if (i % 2 == 0) {
                pEnemyShot->kind = img_enemyShotLargeBall[5]; // マゼンタ
            }
            else {
                pEnemyShot->kind = img_enemyShotLargeBall[4]; // 青
            }

            // 連結リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 弾の移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン（AI作成用エントリポイント）
// ============================================================
void EnemyPat_YoukaiPolygraph_Qwen()
{
    // 1. ポリグラフ用ストレス値の毎フレーム更新
    UpdatePolygraphStress();

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200-50; // 200から変更しないこと

        // ポリグラフ初期化
        enemy_param_d[0] = 0.0;

        // スペルカード宣言用の予告音
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else {
        // 【演出: 心を読むような不気味な浮遊移動】
        // 単純な往復ではなく、複数の正弦波を組み合わせて有機的な動きにする
        enemy.x = 240.0 + sin(count * 0.04) * 120.0 + sin(count * 0.11) * 30.0;
        enemy.y = 60.0 + cos(count * 0.03) * 20.0;
    }

    // 弾幕セットの生成（発射間隔：45フレーム）
    // count > 60 にしているのは、予告音(sound_enemyCharge)の演出時間を確保するため
    if (count > 60 && count % 45 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPolygraphWave;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // 基本の向きはプレイヤー方向（パターン関数内で予測補正がかかる）
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;

        // ヘッダノードの初期化（循環リスト）
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // 全体リストに連結
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}