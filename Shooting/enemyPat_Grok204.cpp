// enemyPat_Tmp_ScarletOppressiveNightmare.cpp
// 夢符「緋色の圧迫悪夢」 (Dream Sign "Scarlet Oppressive Nightmare")
// 東方紺珠伝 3面中ボス ドレミー・スイート のスペルカード再現
//
// 仕組み概要:
//   自機の周囲に赤米弾を全方位で設置し、外側へ拡散させることで
//   自機を画面下方へ押し込む圧迫感のある弾幕を再現する。
//   基準角度はボスから自機への角度を使用し、難易度相当で way 数を調整。
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕パターン: 自機周囲に赤米弾を全方位設置して拡散
static void ShotScarletOppressiveNightmare(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 最初のフレームで弾を生成
    if (pEnemyShotSet->count == 0) {
        // 中程度の発射音
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 自機位置を中心に全方位展開
        // param_i[0] に way 数を入れておく
        const int ways = pEnemyShotSet->param_i[0];
        if (ways <= 0) return;

        // ボスから自機への角度を基準にする（画面隅でのずれも自然に出る）
        const double baseAngle = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        // 自機周囲の半径（設置時の初期距離）
        const double radius = 40.0 + (double)pEnemyShotSet->param_i[1] * 8.0;

        // 弾速（外側へ拡散）
        const double bulletSpeed = 1.6 + (double)pEnemyShotSet->param_i[2] * 0.15;

        for (int i = 0; i < ways; i++) {
            // 等間隔で全方位配置（基準角度を起点にずらす）
            const double angle = baseAngle + (2.0 * DX_PI * (double)i / (double)ways);

            pEnemyShot = new sEnemyShot;
            // 自機位置を中心に円周上へ配置
            pEnemyShot->x = player.x + radius * cos(angle);
            pEnemyShot->y = player.y + radius * sin(angle);
            // 外側へ向かう向き
            pEnemyShot->muki = angle;
            pEnemyShot->speed = bulletSpeed;

            // 赤色の鱗弾（米弾に近い形状）を使用
            // 色一覧: 0:赤
            pEnemyShot->kind = img_enemyShotScale[0];

            // 自由パラメータに初期情報を残しておく（必要なら後で利用）
            pEnemyShot->param_i[0] = i;          // 何番目の弾か
            pEnemyShot->param_d[0] = radius;     // 設置時半径

            // 双方向リストへ追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 毎フレームの弾移動（放射状に拡散）
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
// AI 作成用のため関数名は EnemyPat_AppakuAkumu_Grok とする
void EnemyPat_AppakuAkumu_Grok()
{
    // ゲーム画面は 480x480
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // ゆるやかに左右へ揺れる（圧迫感を演出するため大きく動かさない）
        enemy.x = 240.0 + 50.0 * sin((double)count * 0.02);
        // 少し下へ降りてくる感じを出す
        if (enemy.y < 100.0) {
            enemy.y += 0.15;
        }
    }

    // 一定間隔で弾幕セットを生成
    // Hard/Lunatic 相当の密度を意識して間隔を調整
    if (count >= 30 && count % 28 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotScarletOppressiveNightmare;

        // 発射位置はボス位置
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;

        // ボスから自機への角度（パターン内でも再計算するが初期値として）
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);

        // パラメータ設定
        // param_i[0]: way数（Hard=10, Lunatic=12 相当。ここでは 12 固定で圧迫感を強めに）
        pEnemyShotSet->param_i[0] = 12;
        // param_i[1]: 設置半径のバリエーション用（波ごとに少し変える）
        pEnemyShotSet->param_i[1] = (count / 28) % 4;
        // param_i[2]: 弾速のバリエーション
        pEnemyShotSet->param_i[2] = (count / 28) % 3;

        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 90; // 存在保証フレーム

        // 弾リストのダミーヘッドを用意
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // 敵弾セットリストへ追加
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
