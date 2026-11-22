#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  螺旋丸モチーフ弾幕：螺旋収束弾（Spiral Convergence）
//  使用弾素材：
//    - 中玉 (img_enemyShotMediumBall) … 核
//    - 小玉 (img_enemyShotSmallBall)  … 回転粒子
//  色：シアン(3) / 青(4) を基調
// ============================================================

// 螺旋収束弾のパターン関数
static void ShotSpiralConvergence(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // -------------------------------------------------------
    //  初期化（count == 0 のとき一度だけ）
    // -------------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        // 予兆音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // パラメータ初期化
        // param_i[0] : フェーズ管理 (0:集束, 1:回転圧縮, 2:解放)
        // param_i[1] : 集束用に生成した弾数
        // param_d[0] : 中心X
        // param_d[1] : 中心Y
        // param_d[2] : 現在の回転半径
        // param_d[3] : 回転角速度（ラジアン/フレーム）
        // param_d[4] : 解放時の進行方向
        pEnemyShotSet->param_i[0] = 0;          // フェーズ0：集束
        pEnemyShotSet->param_i[1] = 0;
        pEnemyShotSet->param_d[0] = pEnemyShotSet->x;
        pEnemyShotSet->param_d[1] = pEnemyShotSet->y;
        pEnemyShotSet->param_d[2] = 90.0;       // 初期回転半径
        pEnemyShotSet->param_d[3] = 0.18;       // 回転速度
        pEnemyShotSet->param_d[4] = pEnemyShotSet->muki; // プレイヤー方向

        // 中心核（中玉・シアン）を1発生成
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->param_d[0];
        pEnemyShot->y = pEnemyShotSet->param_d[1];
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotMediumBall[3]; // シアン
        pEnemyShot->param_i[0] = 1; // 核フラグ
        pEnemyShot->param_d[0] = 0.0; // 角度
        pEnemyShot->param_d[1] = 0.0; // 半径
        pEnemyShot->margin = 480;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 回転粒子（小玉）を円周上に配置
        const int particleNum = 18+(int)(pEnemyShotSet->param_d[15]*2);
        for (int i = 0; i < particleNum; i++) {
            double angle = (DX_PI * 2.0 / particleNum) * i;
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->param_d[0] + cos(angle) * pEnemyShotSet->param_d[2];
            pEnemyShot->y = pEnemyShotSet->param_d[1] + sin(angle) * pEnemyShotSet->param_d[2];
            pEnemyShot->muki = angle;
            pEnemyShot->speed = 0.0;
            // シアンと青を交互に
            pEnemyShot->kind = (i % 2 == 0) ? img_enemyShotSmallBall[3] : img_enemyShotSmallBall[4];
            pEnemyShot->param_i[0] = 0; // 粒子フラグ
            pEnemyShot->param_d[0] = angle;                 // 現在角度
            pEnemyShot->param_d[1] = pEnemyShotSet->param_d[2]; // 現在半径
            pEnemyShot->margin = 480;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        pEnemyShotSet->param_i[1] = particleNum;
    }

    // -------------------------------------------------------
    //  毎フレーム処理
    // -------------------------------------------------------
    int phase = pEnemyShotSet->param_i[0];
    double centerX = pEnemyShotSet->param_d[0];
    double centerY = pEnemyShotSet->param_d[1];
    double radius = pEnemyShotSet->param_d[2];
    double angVel = pEnemyShotSet->param_d[3];

    // フェーズ遷移
    if (phase == 0 && pEnemyShotSet->count >= 40) {
        // 集束 → 回転圧縮
        pEnemyShotSet->param_i[0] = 1;
        phase = 1;
    }
    else if (phase == 1 && pEnemyShotSet->count >= 90) {
        // 回転圧縮 → 解放
        pEnemyShotSet->param_i[0] = 2;
        phase = 2;

        // 解放音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 核と粒子を螺旋を保ったまま前方へ押し出す準備
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 1) {
                // 核：プレイヤー方向へ直進
                pShot->muki = pEnemyShotSet->param_d[4];
                pShot->speed = 4.5;
            }
            else {
                // 粒子：核を中心に螺旋を描きながら同じ方向へ
                // 進行方向 + 回転成分を持たせる
                double baseMuki = pEnemyShotSet->param_d[4];
                pShot->muki = baseMuki;
                pShot->speed = 4.5;
                // 螺旋用に相対角度を保持
                pShot->param_d[2] = pShot->param_d[0]; // 初期相対角度を保存
            }
            pShot = pShot->next;
        }
    }

    // -------------------------------------------------------
    //  弾の移動処理
    // -------------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (phase == 0 || phase == 1) {
            // 集束・回転圧縮フェーズ：中心周りを回転しながら半径を縮める
            if (pShot->param_i[0] == 0) { // 粒子のみ
                // 半径を徐々に縮小
                double targetRadius = (phase == 0) ? 55.0-7 : 18.0;
                targetRadius *= pEnemyShotSet->param_d[15];
                pShot->param_d[1] += (targetRadius - pShot->param_d[1]) * 0.08;

                // 回転
                pShot->param_d[0] += angVel;

                // 位置更新
                pShot->x = centerX + cos(pShot->param_d[0]) * pShot->param_d[1];
                pShot->y = centerY + sin(pShot->param_d[0]) * pShot->param_d[1];
            }
            // 核は固定（中心に留める）
            else {
                pShot->x = centerX;
                pShot->y = centerY;
            }

            // 回転速度を徐々に上げる（勢いを出す）
            if (phase == 1) {
                pEnemyShotSet->param_d[3] += 0.003;
            }
        }
        else if (phase == 2) {
            // 解放フェーズ：螺旋を保ったまま前進
            if (pShot->param_i[0] == 1) {
                // 核：単純直進
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else {
                // 粒子：進行方向へ進みつつ、核からの相対位置を回転させる
                // まず進行
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);

                // 螺旋の回転成分を追加（見た目の螺旋感を維持）
                // 進行方向に垂直な成分を少し加える
                double spiralStrength = 1.8;
                double perpMuki = pShot->muki + DX_PI / 2.0;
                pShot->x += spiralStrength * cos(perpMuki + pShot->param_d[2] * 2.0);
                pShot->y += spiralStrength * sin(perpMuki + pShot->param_d[2] * 2.0);

                // 相対角度も更新して螺旋を継続
                pShot->param_d[2] += 0.25;
            }
        }

        pShot = pShot->next;
    }

    // 中心位置をわずかにプレイヤー方向へ寄せる（自然な追従感）
    if (phase < 2) {
        double toPlayer = atan2(player.y - centerY, player.x - centerX);
        pEnemyShotSet->param_d[0] += cos(toPlayer) * 0.35;
        pEnemyShotSet->param_d[1] += sin(toPlayer) * 0.35;
    }
}

// ============================================================
//  敵本体パターン
// ============================================================
void EnemyPat_Rasengan_Grok()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 左右にゆっくり往復
        enemy.x += 0.7 * (double)muki;
        if (enemy.x < 80.0 || enemy.x > 400.0) {
            muki *= -1;
        }
    }

    // 一定間隔で螺旋収束弾を発生
    // 最初の発生を少し遅らせ、以降は間隔を空けて出す
    if (count >= 90 && (count - 90) % 160 == 0) for(int i=1;i<10;i++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSpiralConvergence;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 15.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 180; // 存在保証フレームを長めに
        pEnemyShotSet->param_d[15]=i;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
