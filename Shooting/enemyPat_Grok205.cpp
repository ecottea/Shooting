// enemyPat_Tmp.cpp
// 魔法陣モチーフ弾幕パターン実装
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：魔法陣（召喚陣・回転展開）
// 使用素材：
//   外円   : 中玉 (MediumBall) 青色
//   内円   : 小玉 (SmallBall) 白色
//   放射線 : 中楕円弾 (MediumOval) 黄色
// 効果音  : sound_enemyCharge（陣形成時）、sound_enemyShot_medium（放射時）
static void ShotMagicCircle(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // パラメータ定義
    const int NUM_OUTER = 18*3;          // 外円の弾数
    const int NUM_INNER = 12*3;          // 内円の弾数
    const int NUM_SPOKE = 8;           // 放射線の本数
    const int SPOKE_BULLETS = 3*2;       // 1本あたりの弾数
    const double R_OUTER = 90.0;       // 外円半径
    const double R_INNER = 48.0;       // 内円半径
    const int FORM_END = 90;           // 形成・保持終了フレーム
    const int EXPAND_END = 150;        // 拡大終了＝放射開始フレーム
    const double ROT_SPEED = 0.018;    // 回転速度

    if (pEnemyShotSet->count == 0) {
        // 陣形成開始音
        StopAndPlaySoundMem(sound_enemyCharge);

        // ----- 外円（中玉・青） -----
        for (int i = 0; i < NUM_OUTER; i++) {
            pEnemyShot = new sEnemyShot;
            double ang = 2.0 * DX_PI * (double)i / (double)NUM_OUTER;
            pEnemyShot->x = pEnemyShotSet->x + R_OUTER * cos(ang);
            pEnemyShot->y = pEnemyShotSet->y + R_OUTER * sin(ang);
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotMediumBall[4]; // 青
            pEnemyShot->param_d[0] = R_OUTER;              // 基準半径
            pEnemyShot->param_d[1] = ang;                  // 基準角度
            pEnemyShot->param_i[0] = 0;                    // 種別: 0=外円
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ----- 内円（小玉・白） -----
        for (int i = 0; i < NUM_INNER; i++) {
            pEnemyShot = new sEnemyShot;
            double ang = 2.0 * DX_PI * (double)i / (double)NUM_INNER;
            pEnemyShot->x = pEnemyShotSet->x + R_INNER * cos(ang);
            pEnemyShot->y = pEnemyShotSet->y + R_INNER * sin(ang);
            pEnemyShot->muki = ang;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 白
            pEnemyShot->param_d[0] = R_INNER;
            pEnemyShot->param_d[1] = ang;
            pEnemyShot->param_i[0] = 1;                    // 種別: 1=内円
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ----- 放射線（中楕円弾・黄） -----
        // 各放射線に沿って複数の弾を配置し、線を表現
        for (int s = 0; s < NUM_SPOKE; s++) {
            double baseAng = 2.0 * DX_PI * (double)s / (double)NUM_SPOKE;
            for (int j = 0; j < SPOKE_BULLETS; j++) {
                pEnemyShot = new sEnemyShot;
                // 内円〜外円の間に配置
                double r = R_INNER + 12.0 + (double)j * ((R_OUTER - R_INNER - 12.0) / (SPOKE_BULLETS - 1));
                pEnemyShot->x = pEnemyShotSet->x + r * cos(baseAng);
                pEnemyShot->y = pEnemyShotSet->y + r * sin(baseAng);
                pEnemyShot->muki = baseAng;                // 長軸を放射線方向に
                pEnemyShot->speed = 0.0;
                pEnemyShot->kind = img_enemyShotMediumOval[1]; // 黄
                pEnemyShot->param_d[0] = r;
                pEnemyShot->param_d[1] = baseAng;
                pEnemyShot->param_i[0] = 2;                // 種別: 2=放射線
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 放射開始時に一度だけ発射音を鳴らす
    if (pEnemyShotSet->count == EXPAND_END) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
    }

    // 毎フレーム更新
    // 中心は敵の現在位置に追従させる（敵が動いても陣が付いてくる）
    double centerX = enemy.x;
    double centerY = enemy.y;
    double rot = (double)pEnemyShotSet->count * ROT_SPEED;

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double baseR = pShot->param_d[0];
        double baseAng = pShot->param_d[1];
        double ang = baseAng + rot;

        if (pEnemyShotSet->count < EXPAND_END) {
            // 形成〜拡大フェーズ：位置を強制制御して陣を維持・回転・拡大
            double expand = 0.0;
            if (pEnemyShotSet->count >= FORM_END) {
                // ゆっくり拡大
                expand = (double)(pEnemyShotSet->count - FORM_END) * 0.35;
            }
            double r = baseR + expand;
            pShot->x = centerX + r * cos(ang);
            pShot->y = centerY + r * sin(ang);
            pShot->muki = ang;          // 楕円弾が放射線方向を向くように
            pShot->speed = 0.0;
        }
        else {
            // 放射フェーズ：初回のみ速度を与え、以降は慣性で飛ぶ
            if (pShot->speed <= 0.0) {
                // 外円ほど少し速く、種別に応じて差をつける
                if (pShot->param_i[0] == 0) {          // 外円
                    pShot->speed = 1.9;
                }
                else if (pShot->param_i[0] == 1) {     // 内円
                    pShot->speed = 1.3;
                }
                else {                                 // 放射線
                    pShot->speed = 1.6;
                }
                // 放射瞬間の角度を進行方向に確定
                pShot->muki = ang;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_MagicCircle_Grok()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 110.0+50;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x += 0.7 * (double)muki;
        if (enemy.x < 100.0) muki = 1;
        if (enemy.x > 380.0) muki = -1;
    }

    // 一定間隔で魔法陣を展開
    // 初回は少し遅らせ、以降は約4秒ごと
    if (count == 30 || (count > 30 && (count - 30) % 90 == 0)) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMagicCircle;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 280;    // パターン全体が終わるまでセットを生き残らせる
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
