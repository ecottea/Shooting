// enemyPat_AmplifyEcho.cpp
// 山彦「アンプリファイエコー」実装
// コンパイルには gv.h, DxLib.h, imgSoundLoad.h が必要です。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕パターン関数: アンプリファイエコー
// ============================================================
static void ShotAmplifyEcho(sEnemyShotSet* pEnemyShotSet)
{
    // --- 初回射出処理 ---
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // Hard/Lunaticを想定し、72wayの鱗弾を射出
        const int WAY = 72/2;
        for (int i = 0; i < WAY; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // 射出口の座標（敵の少し下）
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            // 真下（π/2）を中心に扇状に角度を分散
            // GetRandは0以上x以下なので、-30～+30度の範囲でばらつかせる
            double baseAngle = DX_PI / 2.0; // 真下
            double spread = (GetRand(60) - 30) / 180.0 * DX_PI; // -30°～+30°
            pEnemyShot->muki = baseAngle + spread;

            // 初速はやや遅めに設定し、画面外へゆっくり射出
            pEnemyShot->speed = 1.2 + GetRand(80) / 100.0; // 1.2～2.0

            // 弾の種類: 鱗弾 (img_enemyShotScale)
            // 色は巡回させる (0:赤, 1:黄, 2:緑, ...)
            pEnemyShot->kind = img_enemyShotScale[i % 9];

            // 画面外判定用のマージンを大きめに設定
            // （反射処理を行うまでメインルーチンに消されないようにする）
            pEnemyShot->margin = 100.0;

            // param_i[0]: 状態管理用フラグ
            //   0 = 射出中（画面外へ移動中）
            //   1 = 画面外で待機中（タイムラグ）
            //   2 = 反射・帰還中（巨大化済み）
            pEnemyShot->param_i[0] = 0;

            // リストへの挿入
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // --- 毎フレームの弾更新処理 ---
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        switch (pShot->param_i[0]) {
        case 0: // 射出中: 画面外へ移動
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            // 画面外（上下左右）に出たか判定
            // ゲーム画面は480x480。marginを考慮して判定する。
            if (pShot->x < -pShot->margin/2 || pShot->x > 480.0 + pShot->margin/2 ||
                pShot->y < -pShot->margin/2 || pShot->y > 480.0 + pShot->margin/2) {
                // 画面外に出たら待機状態へ遷移
                pShot->param_i[0] = 1;
                pShot->count = 0; // 待機タイマー用にcountをリセット
                // 見えない位置に退避（描画されないように）
                pShot->x = -10.0;
                pShot->y = -10.0;

                // 予告音を鳴らす（反射のタイミングをプレイヤーに知らせる）
                // 多数の弾が同時に画面外に出るため、鳴らしすぎないよう注意
                // ここでは最初の1発のみ鳴らす例
                if (pShot == pEnemyShotSet->pEnemyShotHead->next) {
                    StopAndPlaySoundMem(sound_enemyCharge);
                }
            }
            break;

        case 1: // 待機中（タイムラグ）
            // 一定フレーム待機（例: 90フレーム = 1.5秒）
            if (pShot->count >= 90) {
                // 反射・帰還状態へ遷移
                pShot->param_i[0] = 2;

                // 弾を巨大化: 鱗弾 → 大玉に変更
                // ※ kindを大玉に変更することで、見た目・当たり判定ともに巨大化する
                pShot->kind = img_enemyShotLargeBall[pShot->count % 9];

                // 画面外のランダムな位置から再出現させる
                // 上・左右のいずれかから戻ってくる
                int edge = GetRand(2); // 0:上, 1:左, 2:右
                switch (edge) {
                case 0: // 上から
                    pShot->x = GetRand(480);
                    pShot->y = -20.0;
                    break;
                case 1: // 左から
                    pShot->x = -20.0;
                    pShot->y = GetRand(480);
                    break;
                case 2: // 右から
                    pShot->x = 480.0 + 20.0;
                    pShot->y = GetRand(480);
                    break;
                }

                // プレイヤーの方向を向く
                double dx = player.x - pShot->x;
                double dy = player.y - pShot->y;
                pShot->muki = atan2(dy, dx);

                // 帰還速度はやや速めに設定
                pShot->speed = 2.0 + GetRand(100) / 100.0; // 2.0～3.0
            }
            break;

        case 2: // 反射・帰還中
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            // 再び画面外に出たらメインルーチンが削除する（marginはデフォルトの20.0に戻す）
            // ここでは特に何もしない
            break;
        }

        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン関数
// ============================================================
void EnemyPat_AmplifyEcho_DeepSeek()
{
    static int moveDir;       // 左右移動用
    static int shotTimer;     // 弾幕セット生成タイマー

    if (count == 1) {
        // 初期化
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        shotTimer = 0;
    }
    else {
        // 左右にゆっくり移動
        enemy.x += 0.98 * (double)moveDir;
        if (count % 120 == 60) moveDir *= -1;
    }

    // 一定間隔で弾幕セットを生成（例: 180フレームごと）
    if (count % (180+30) == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;

        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotAmplifyEcho; // 弾幕パターン関数を指定

        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // mukiは初回射出では使用しないが、一応設定しておく
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        pEnemyShotSet->kind = shotTimer++; // 弾の色巡回用

        // 弾幕セットの存在保証フレーム数
        // 射出(約2秒) + 待機(1.5秒) + 帰還(数秒) を考慮して長めに設定
        pEnemyShotSet->alive = 600; // 10秒

        // 弾リストの初期化（ダミーヘッド）
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // 弾幕セットリストへの挿入
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}