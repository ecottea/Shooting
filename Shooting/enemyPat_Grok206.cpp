// enemyPat_Tmp.cpp
// 魔方陣モチーフ弾幕「封印円・七星陣」
// 既存弾素材のみで構成（小玉・中玉・菱形・カード・短レーザーなど）
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 定数
static const double PI = DX_PI;
static const double TWO_PI = DX_PI * 2.0;
static const int OUTER_NUM = 36;          // 外円の弾数
static const int INNER_NUM = 24;          // 内円の弾数
static const int STAR_POINTS = 6;         // 六芒星
static const double OUTER_R = 160.0;      // 外円半径
static const double INNER_R = 90.0;       // 内円半径
static const double STAR_R = 140.0;       // 星の頂点半径

// 弾を1発追加するヘルパー
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->count = 0;
    p->margin = 230.0;
    // リンク
    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// 魔方陣メインパターン
static void ShotMagicCircle(sEnemyShotSet* pSet)
{
    // 中心座標はセット作成時の敵位置を使用（param_dに保存）
    double cx = pSet->param_d[0];
    double cy = pSet->param_d[1];
    int c = pSet->count;

    //--------------------------------------------------
    // フェーズ0: 予告・初期化
    //--------------------------------------------------
    if (c == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);
        pSet->alive = 480;               // 長めに生存させる
        pSet->param_i[0] = 0;            // フェーズ管理用
        pSet->param_d[2] = 0.0;          // 全体回転角度
        pSet->param_d[3] = 1.0;          // 半径スケール（脈動用）
        return;
    }

    //--------------------------------------------------
    // フェーズ1: 外円形成 (c == 20)
    //--------------------------------------------------
    if (c == 20) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        for (int i = 0; i < OUTER_NUM; i++) {
            double ang = TWO_PI * i / OUTER_NUM;
            sEnemyShot* p = AddShot(pSet,
                cx + OUTER_R * cos(ang),
                cy + OUTER_R * sin(ang),
                ang, 0.0, img_enemyShotSmallBall[4]); // 青
            // 個別データ: 0=半径, 1=基準角度, 2=タイプ(0=外円)
            p->param_d[0] = OUTER_R;
            p->param_d[1] = ang;
            p->param_i[0] = 0;
        }
    }

    //--------------------------------------------------
    // フェーズ2: 内円形成 (c == 40)
    //--------------------------------------------------
    if (c == 40) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        for (int i = 0; i < INNER_NUM; i++) {
            double ang = TWO_PI * i / INNER_NUM + PI / INNER_NUM; // 少しずらす
            sEnemyShot* p = AddShot(pSet,
                cx + INNER_R * cos(ang),
                cy + INNER_R * sin(ang),
                ang, 0.0, img_enemyShotSmallBall[3]); // シアン
            p->param_d[0] = INNER_R;
            p->param_d[1] = ang;
            p->param_i[0] = 1; // 内円
        }
    }

    //--------------------------------------------------
    // フェーズ3: 放射線（6本）形成 (c == 55)
    //--------------------------------------------------
    if (c == 55) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        for (int i = 0; i < STAR_POINTS; i++) {
            double ang = TWO_PI * i / STAR_POINTS - PI / 2.0;
            // 放射線上に数発配置
            for (int k = 1; k <= 5; k++) {
                double r = 30.0 + k * 22.0;
                sEnemyShot* p = AddShot(pSet,
                    cx + r * cos(ang),
                    cy + r * sin(ang),
                    ang, 0.0, img_enemyShotDiamond[5]); // マゼンタ菱形
                p->param_d[0] = r;
                p->param_d[1] = ang;
                p->param_i[0] = 2; // 放射線
            }
        }
    }

    //--------------------------------------------------
    // フェーズ4: 六芒星の頂点と辺 (c == 70)
    //--------------------------------------------------
    if (c == 70) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
        // 頂点
        for (int i = 0; i < STAR_POINTS; i++) {
            double ang = TWO_PI * i / STAR_POINTS - PI / 2.0;
            sEnemyShot* p = AddShot(pSet,
                cx + STAR_R * cos(ang),
                cy + STAR_R * sin(ang),
                ang, 0.0, img_enemyShotMediumBall[1]); // 黄中玉
            p->param_d[0] = STAR_R;
            p->param_d[1] = ang;
            p->param_i[0] = 3; // 星頂点
        }
        // 六芒星の辺（各頂点から隣々の頂点へ）
        for (int i = 0; i < STAR_POINTS; i++) {
            double ang1 = TWO_PI * i / STAR_POINTS - PI / 2.0;
            double ang2 = TWO_PI * ((i + 2) % STAR_POINTS) / STAR_POINTS - PI / 2.0;
            // 辺上に点をいくつか置く
            for (int k = 1; k <= 4; k++) {
                double t = k / 5.0;
                double x = cx + STAR_R * ((1.0 - t) * cos(ang1) + t * cos(ang2));
                double y = cy + STAR_R * ((1.0 - t) * sin(ang1) + t * sin(ang2));
                double r = sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
                double ang = atan2(y - cy, x - cx);
                sEnemyShot* p = AddShot(pSet, x, y, ang, 0.0, img_enemyShotSmallBall[1]); // 黄小玉
                p->param_d[0] = r;
                p->param_d[1] = ang;
                p->param_i[0] = 4; // 星辺
            }
        }
    }

    //--------------------------------------------------
    // フェーズ5: 簡易7セグ風数字配置 (c == 90)
    // 12時=1, 3時=3, 6時=6, 9時=9 を点弾で近似
    //--------------------------------------------------
    if (c == 90) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        // 数字の位置（外円のさらに外側）
        const double numR = OUTER_R + 28.0;
        // 各数字の相対オフセット（簡易7セグ風）
        // 1 (縦棒)
        {
            double baseAng = -PI / 2.0; // 12時
            double bx = cx + numR * cos(baseAng);
            double by = cy + numR * sin(baseAng);
            for (int k = -2; k <= 2; k++) {
                sEnemyShot* p = AddShot(pSet, bx, by + k * 6.0, 0.0, 0.0, img_enemyShotSmallBall[6]); // 白
                p->param_d[0] = numR; // 後で回転させるため大まかに
                p->param_d[1] = baseAng;
                p->param_d[2] = 0.0;      // ローカルxオフセット
                p->param_d[3] = k * 6.0;  // ローカルyオフセット
                p->param_i[0] = 5;        // 数字タイプ
            }
        }
        // 3 (右側の簡易形)
        {
            double baseAng = 0.0; // 3時
            double bx = cx + numR * cos(baseAng);
            double by = cy + numR * sin(baseAng);
            // 縦に3点 + 横に少し
            for (int k = -2; k <= 2; k++) {
                sEnemyShot* p = AddShot(pSet, bx + 4.0, by + k * 5.5, 0.0, 0.0, img_enemyShotSmallBall[6]);
                p->param_d[0] = numR;
                p->param_d[1] = baseAng;
                p->param_d[2] = 4.0;
                p->param_d[3] = k * 5.5;
                p->param_i[0] = 5;
            }
        }
        // 6 (下)
        {
            double baseAng = PI / 2.0;
            double bx = cx + numR * cos(baseAng);
            double by = cy + numR * sin(baseAng);
            for (int k = -2; k <= 2; k++) {
                sEnemyShot* p = AddShot(pSet, bx + (k % 2) * 5.0, by + k * 5.0, 0.0, 0.0, img_enemyShotSmallBall[6]);
                p->param_d[0] = numR;
                p->param_d[1] = baseAng;
                p->param_d[2] = (k % 2) * 5.0;
                p->param_d[3] = k * 5.0;
                p->param_i[0] = 5;
            }
        }
        // 9 (左)
        {
            double baseAng = PI;
            double bx = cx + numR * cos(baseAng);
            double by = cy + numR * sin(baseAng);
            for (int k = -2; k <= 2; k++) {
                sEnemyShot* p = AddShot(pSet, bx - 3.0, by + k * 5.5, 0.0, 0.0, img_enemyShotSmallBall[6]);
                p->param_d[0] = numR;
                p->param_d[1] = baseAng;
                p->param_d[2] = -3.0;
                p->param_d[3] = k * 5.5;
                p->param_i[0] = 5;
            }
        }
    }

    //--------------------------------------------------
    // フェーズ6以降: 回転 + 脈動 + 攻撃弾発射
    //--------------------------------------------------
    if (c >= 110) {
        // 全体回転速度
        pSet->param_d[2] += 0.012; // ゆっくり時計回り

        // 脈動（半径スケール）
        double pulse = 1.0 + 0.08 * sin(c * 0.07);
        pSet->param_d[3] = pulse;

        // 一定間隔で頂点から追加弾を放つ（攻撃フェーズ）
        if ((c - 110) % 45 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);
            for (int i = 0; i < STAR_POINTS; i++) {
                double ang = TWO_PI * i / STAR_POINTS - PI / 2.0 + pSet->param_d[2];
                // 頂点位置から自機狙い＋拡散
                double sx = cx + STAR_R * pulse * cos(ang);
                double sy = cy + STAR_R * pulse * sin(ang);
                double aim = atan2(player.y - sy, player.x - sx);
                // メイン狙い
                sEnemyShot* p1 = AddShot(pSet, sx, sy, aim, 2.8, img_enemyShotMediumBall[0]); // 赤中玉
                p1->param_i[0] = 10; // 自由弾（位置更新不要）
                // 左右に少し拡散
                sEnemyShot* p2 = AddShot(pSet, sx, sy, aim + 0.18, 2.4, img_enemyShotSmallBall[0]);
                p2->param_i[0] = 10;
                sEnemyShot* p3 = AddShot(pSet, sx, sy, aim - 0.18, 2.4, img_enemyShotSmallBall[0]);
                p3->param_i[0] = 10;
            }
        }

        // さらに後半で中心からも放射
        if (c >= 200 && (c - 200) % 60 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
            for (int i = 0; i < 12; i++) {
                double ang = TWO_PI * i / 12.0 + pSet->param_d[2];
                sEnemyShot* p = AddShot(pSet, cx, cy, ang, 1.8 + (i % 3) * 0.3, img_enemyShotScale[4]); // 青鱗弾
                p->param_i[0] = 10;
            }
        }
    }

    //--------------------------------------------------
    // 毎フレーム: 形成弾の位置を更新（回転・脈動）
    //--------------------------------------------------
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        int type = pShot->param_i[0];
        if (type >= 0 && type <= 5) { // 形成弾（固定配置系）
            double baseR = pShot->param_d[0];
            double baseAng = pShot->param_d[1];
            double rot = pSet->param_d[2];
            double scale = pSet->param_d[3];

            if (type == 5) {
                // 数字はローカルオフセット付きで回転
                double localX = pShot->param_d[2];
                double localY = pShot->param_d[3];
                double ang = baseAng + rot;
                // 数字全体を円周上に置き、ローカルオフセットを回転させる
                double ox = localX * cos(ang) - localY * sin(ang);
                double oy = localX * sin(ang) + localY * cos(ang);
                pShot->x = cx + (baseR * scale) * cos(ang) + ox;
                pShot->y = cy + (baseR * scale) * sin(ang) + oy;
            }
            else {
                // 通常の円・星・放射線
                double ang = baseAng + rot;
                pShot->x = cx + baseR * scale * cos(ang);
                pShot->y = cy + baseR * scale * sin(ang);
            }
            pShot->speed = 0.0; // 動かない
        }
        else if (type == 10) {
            // 攻撃用自由弾：普通に速度で進む
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 敵本体パターン
void EnemyPat_MagicSquare_Grok()
{
    static int phase = 0;
    static int wait = 0;

    if (count == 1) {
        // 初期化
        enemy.x = 240.0;
        enemy.y = 100.0;
        enemy.maxHp = enemy.hp = 200;
        phase = 0;
        wait = 0;
    }
    else {
        // 敵はほぼ静止（微かに上下）
        enemy.y = 100.0 + 8.0 * sin(count * 0.03);
    }

    // 一定間隔で魔方陣を展開（最初は早めに、以降は間隔を空ける）
    if (count == 30 || (count > 30 && (count - 30) % 520 == 0)) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotMagicCircle;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = 0.0;
        pSet->kind = 0;
        pSet->alive = 500;
        // 中心座標を保存
        pSet->param_d[0] = enemy.x;
        pSet->param_d[1] = enemy.y + 20.0; // 少し下にずらして見やすく

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}
