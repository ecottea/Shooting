#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 基本パターンA：珠符「五爪龍の珠」（五芒星レーザー弾幕）
static void ShotPentagram(sEnemyShotSet* pEnemyShotSet)
{
    int t = pEnemyShotSet->count;

    if (t == 0) {
        // 効果音の再生
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        double cx = pEnemyShotSet->x;
        double cy = pEnemyShotSet->y;
        double baseMuki = pEnemyShotSet->muki;
        int wayIndex = pEnemyShotSet->param_i[0]; // 5wayのインデックス (0~4)
        int rotDir = pEnemyShotSet->param_i[1];   // 自転方向 (+1 or -1)

        // 広角5wayの角度オフセット
        double angleOffset = (wayIndex - 2) * 0.24*3;
        double travelMuki = baseMuki + angleOffset;

        pEnemyShotSet->param_d[0] = cx;
        pEnemyShotSet->param_d[1] = cy;
        pEnemyShotSet->param_d[2] = 2.2;            // 移動速度
        pEnemyShotSet->param_d[3] = travelMuki;     // 移動方向
        pEnemyShotSet->param_d[4] = (double)rotDir; // 自転方向

        // 外接円半径を約155に設定すると、一辺の長さが約300の五芒星になる
        double R = 155.0;

        // 五芒星の5つの頂点座標（ローカル）
        double vertices[5][2];
        for (int k = 0; k < 5; k++) {
            double th = k * (2.0 * DX_PI / 5.0) - DX_PI / 2.0;
            vertices[k][0] = R * cos(th);
            vertices[k][1] = R * sin(th);
        }

        // 一筆書きの結び順: 0 -> 2 -> 4 -> 1 -> 3 -> 0
        int path[6] = { 0, 2, 4, 1, 3, 0 };

        // 1. 頂点に中玉を配置 (5個)
        for (int k = 0; k < 5; k++) {
            sEnemyShot* pShot = new sEnemyShot;
            pShot->kind = img_enemyShotMediumBall[0]; // 赤の中玉 (0:赤)
            pShot->margin = 240.0;
            pShot->param_d[0] = vertices[k][0]; // local x
            pShot->param_d[1] = vertices[k][1]; // local y
            pShot->param_i[0] = 0;              // 0: 頂点中玉

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }

        // 2. 線分上に短レーザーを配置 (各線分10個ずつ)
        int laserCountPerSegment = 10;
        for (int s = 0; s < 5; s++) {
            int v1 = path[s];
            int v2 = path[s + 1];
            double xA = vertices[v1][0];
            double yA = vertices[v1][1];
            double xB = vertices[v2][0];
            double yB = vertices[v2][1];

            double segmentMuki = atan2(yB - yA, xB - xA);

            for (int step = 0; step < laserCountPerSegment; step++) {
                double rate = (double)step / (double)laserCountPerSegment;
                double lx = xA + (xB - xA) * rate;
                double ly = yA + (yB - yA) * rate;

                sEnemyShot* pShot = new sEnemyShot;
                pShot->kind = img_enemyShotLaser[5]; // マゼンタの短レーザー (5:マゼンタ)
                pShot->margin = 240.0;
                pShot->param_d[0] = lx;          // local x
                pShot->param_d[1] = ly;          // local y
                pShot->param_d[2] = segmentMuki; // 初期ローカル角度
                pShot->param_i[0] = 1;           // 1: 線分レーザー

                pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                pEnemyShotSet->pEnemyShotHead->prev = pShot;
            }
        }
    }

    // 毎フレームの更新処理（移動と自転の計算）
    double startX = pEnemyShotSet->param_d[0];
    double startY = pEnemyShotSet->param_d[1];
    double speed = pEnemyShotSet->param_d[2];
    double travelMuki = pEnemyShotSet->param_d[3];
    double rotDir = pEnemyShotSet->param_d[4];

    double currentCenterX = startX + speed * t * cos(travelMuki);
    double currentCenterY = startY + speed * t * sin(travelMuki);

    double rotAngle = t * 0.012 * rotDir;

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double localX = pShot->param_d[0];
        double localY = pShot->param_d[1];

        // 座標の自転＆平行移動変換
        double rotatedX = localX * cos(rotAngle) - localY * sin(rotAngle);
        double rotatedY = localX * sin(rotAngle) + localY * cos(rotAngle);

        pShot->x = currentCenterX + rotatedX;
        pShot->y = currentCenterY + rotatedY;

        // レーザーの場合、向きも自転に合わせて回転させる
        if (pShot->param_i[0] == 1) {
            double baseLocalMuki = pShot->param_d[2];
            pShot->muki = baseLocalMuki + rotAngle;
        }

        pShot = pShot->next;
    }
}

// 基本パターンB：小玉全方位弾
static void ShotAllRange(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        int way = 16; // 16way全方位
        double baseMuki = pEnemyShotSet->muki;
        for (int i = 0; i < way; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = baseMuki + (2.0 * DX_PI / way) * i;
            pEnemyShot->speed = 3.2;
            pEnemyShot->kind = img_enemyShotSmallBall[1]; // 黄色の小玉 (1:黄)
            pEnemyShot->margin = 240.0;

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

// 敵本体のパターン（珠符「五爪龍の珠」）
void EnemyPat_Gosoryu_Gemini()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // HPは200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // ボス本体の左右移動
        enemy.x += 1.0 * (double)muki;
        if (enemy.x < 100.0 || enemy.x > 380.0) {
            muki *= -1;
        }
    }

    // 基本パターンA（五芒星弾幕）：長めの間隔（240フレーム毎）
    if (count % 240 == 60) {
        int i_set = shot_count;
        // 自機狙いの広角5way (j = 0, 1, 2, 3, 4)
        for (int j = 0; j < 5; j++) {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotPentagram;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 10.0;
            pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
            pEnemyShotSet->kind = shot_count;

            // iセット目のj番目の自転方向設定：(i + j) % 2 に基づく (0なら+1, 1なら-1)
            pEnemyShotSet->param_i[0] = j;
            pEnemyShotSet->param_i[1] = ((i_set + j) % 2 == 0) ? 1 : -1;

            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
        shot_count++;
    }

    // 基本パターンB（小玉全方位弾）：短めの間隔（35フレーム毎）
    if (count % 35 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotAllRange;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = (double)(count % 360) * 0.02; // 発射ごとに少しずつ回転する全方位
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}