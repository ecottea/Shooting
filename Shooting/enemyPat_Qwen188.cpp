#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：巨観輪「グランド・フェリス・ホイール」
static void WheelPatternFunc(sEnemyShotSet* pSet)
{
    // 初回のみ：観覧車の構造を構成する弾を生成
    if (pSet->count == 0) {
        double R = pSet->param_d[0];
        int gondolaNum = pSet->param_i[0];
        int spokeNum = pSet->param_i[1];
        double cx = pSet->x;
        double cy = pSet->y;

        sEnemyShot* head = pSet->pEnemyShotHead;

        // 1. 中心軸 (大玉, マゼンタ)
        sEnemyShot* pCenter = new sEnemyShot;
        pCenter->x = cx;
        pCenter->y = cy;
        pCenter->kind = img_enemyShotLargeBall[5]; // 5:マゼンタ
        pCenter->param_i[0] = 3; // 役割: 中心軸
        pCenter->prev = head->prev;
        pCenter->next = head;
        head->prev->next = pCenter;
        head->prev = pCenter;

        // 2. リム (小玉, 白) - 72個 (5度ごと)
        for (int i = 0; i < 72; i++) {
            sEnemyShot* pRim = new sEnemyShot;
            pRim->param_i[0] = 0; // 役割: リム
            pRim->param_i[1] = i; // インデックス
            pRim->kind = img_enemyShotSmallBall[6]; // 6:白
            pRim->prev = head->prev;
            pRim->next = head;
            head->prev->next = pRim;
            head->prev = pRim;
        }

        // 3. スポーク (短レーザー, 白) - 8本
        for (int i = 0; i < spokeNum; i++) {
            sEnemyShot* pSpoke = new sEnemyShot;
            pSpoke->param_i[0] = 1; // 役割: スポーク
            pSpoke->param_i[1] = i; // インデックス
            pSpoke->kind = img_enemyShotLaser[6]; // 6:白
            pSpoke->prev = head->prev;
            pSpoke->next = head;
            head->prev->next = pSpoke;
            head->prev = pSpoke;
        }

        // 4. ゴンドラ (中楕円弾, 赤) - 12個
        // 中楕円弾(10.5x7.0)は元々横長だが、mukiを下向きにすることで縦長の「ぶら下がるゴンドラ」のように見える
        for (int i = 0; i < gondolaNum; i++) {
            sEnemyShot* pGondola = new sEnemyShot;
            pGondola->param_i[0] = 2; // 役割: ゴンドラ
            pGondola->param_i[1] = i; // インデックス
            pGondola->kind = img_enemyShotMediumOval[0]; // 0:赤
            pGondola->prev = head->prev;
            pGondola->next = head;
            head->prev->next = pGondola;
            head->prev = pGondola;
        }
    }

    double R = pSet->param_d[0];
    int gondolaNum = pSet->param_i[0];
    int spokeNum = pSet->param_i[1];
    double cx = pSet->x;
    double cy = pSet->y;

    // 回転角度の更新
    // リムとゴンドラは時計回り (マイナス方向)、スポークは反時計回り (プラス方向)
    // この回転速度の差が、安全地帯を複雑に変化させる
    double rimAngle = -pSet->count * 0.015;
    double spokeAngle = pSet->count * 0.020*0.5;

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        int role = pShot->param_i[0];
        int idx = pShot->param_i[1];

        if (role == 0) { // リム
            double angle = rimAngle + (idx * 2.0 * DX_PI / 72.0);
            pShot->x = cx + R * cos(angle);
            pShot->y = cy + R * sin(angle);
        }
        else if (role == 1) { // スポーク
            double angle = spokeAngle + (idx * 2.0 * DX_PI / (double)spokeNum);
            double dist = R * 0.5;
            pShot->x = cx + dist * cos(angle);
            pShot->y = cy + dist * sin(angle);
            pShot->muki = angle; // レーザーの向きを中心から外向きに
        }
        else if (role == 2) { // ゴンドラ
            double angle = rimAngle + (idx * 2.0 * DX_PI / (double)gondolaNum);
            pShot->x = cx + R * cos(angle);
            pShot->y = cy + R * sin(angle);

            // ゴンドラは常に下を向く（重力表現）
            pShot->muki = DX_PI / 2.0;

            // ゴンドラの攻撃ロジック (90フレームごとに攻撃)
            // pShot->count はメインルーチンで自動インクリメントされる仕様
            if (pShot->count > 0 && pShot->count % 270 == 30) {
                double gx = pShot->x;
                double gy = pShot->y;

                // 攻撃1: 下方向（外周側）へのリング弾（青）
                // ゴンドラが下を向いていることを利用し、足元（外周）を危険地帯にする
                int ringNum = 12;
                for (int i = 0; i < ringNum; i++) {
                    sEnemyShot* pRing = new sEnemyShot;
                    pRing->x = gx;
                    pRing->y = gy;
                    // 下向き(DX_PI/2.0)を基準にばらつきを持たせる
                    // GetRand(40) は 0〜40 を返すので、-20〜20 の範囲になり、100.0で割って -0.2〜0.2 ラジアンのばらつき
                    pRing->muki = (DX_PI / 2.0) + (i * 2.0 * DX_PI / (double)ringNum) + (GetRand(40) - 20) / 100.0/100000;
                    pRing->speed = 2.5/3;
                    pRing->kind = img_enemyShotSmallBall[4]; // 4:青
                    pRing->param_i[0] = 4; // 役割: 攻撃弾

                    pRing->prev = pSet->pEnemyShotHead->prev;
                    pRing->next = pSet->pEnemyShotHead;
                    pSet->pEnemyShotHead->prev->next = pRing;
                    pSet->pEnemyShotHead->prev = pRing;
                }

                // 攻撃2: プレイヤーに向かって小弾の3way（内側へ）
                double mukiToPlayer = atan2(player.y - gy, player.x - gx);
                for (int i = -1; i <= 1; i++) {
                    sEnemyShot* p3way = new sEnemyShot;
                    p3way->x = gx;
                    p3way->y = gy;
                    p3way->muki = mukiToPlayer + i * 0.25;
                    p3way->speed = 3.0/3;
                    p3way->kind = img_enemyShotSmallBall[0]; // 0:赤
                    p3way->param_i[0] = 4; // 役割: 攻撃弾

                    p3way->prev = pSet->pEnemyShotHead->prev;
                    p3way->next = pSet->pEnemyShotHead;
                    pSet->pEnemyShotHead->prev->next = p3way;
                    pSet->pEnemyShotHead->prev = p3way;
                }
            }
        }
        else if (role == 3) { // 中心軸
            pShot->x = cx;
            pShot->y = cy;
        }
        else if (role == 4) { // 攻撃弾（直進）
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_FerrisWheel_Qwen()
{
    static int muki;
    static bool isInitialized = false;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        isInitialized = false;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 出現後少し待ってから（count 60）、観覧車を展開する
    if (!isInitialized && count >= 60) {
        isInitialized = true;

        sEnemyShotSet* pWheelSet = new sEnemyShotSet;
        pWheelSet->count = 0;
        pWheelSet->patternFunc = WheelPatternFunc;
        pWheelSet->x = 240.0; // 観覧車の中心X
        pWheelSet->y = 240.0; // 観覧車の中心Y
        pWheelSet->muki = 0.0;
        pWheelSet->kind = 0;

        // パラメータに観覧車の設定を保存
        pWheelSet->param_d[0] = 220.0; // 半径 R (画面端すれすれ)
        pWheelSet->param_i[0] = 12;    // ゴンドラ数
        pWheelSet->param_i[1] = 8;     // スポーク数

        pWheelSet->pEnemyShotHead = new sEnemyShot;
        pWheelSet->pEnemyShotHead->prev = pWheelSet->pEnemyShotHead;
        pWheelSet->pEnemyShotHead->next = pWheelSet->pEnemyShotHead;

        pWheelSet->prev = enemyShotSetHead.prev;
        pWheelSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pWheelSet;
        enemyShotSetHead.prev = pWheelSet;

        // 展開予告音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }
}