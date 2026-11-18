#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  弾幕：大観覧車 ―Sky Wheel―
//  画面全体を覆う巨大な観覧車を既存弾のみで描画する。
//  リム（外周）とスポーク（放射状の腕）が回転し、
//  プレイヤーはスポーク間の扇形の隙間で戦う。
//
//  ロール (param_i[0]):
//    0 = ハブ       (静止)
//    1 = リム       (静止・対称なので回転不要)
//    2 = スポーク   (回転)
//    3 = ゴンドラ   (回転・攻撃源)
//    4 = 吊り金具   (回転)
//    5 = 攻撃弾     (通常移動)
// ============================================================

#define WHEEL_CX        240.0   // 観覧車中心X（画面中央）
#define WHEEL_CY        240.0   // 観覧車中心Y（画面中央）
#define WHEEL_RIM_R     192.0   // リム半径（画面端まで）
#define WHEEL_HUB_R      24.0   // ハブ半径
#define WHEEL_GONDOLA_R 180.0   // ゴンドラ配置半径

// 弾を1発生成してセットに追加するヘルパー
// ※ プール再利用時に param_* に古い値が残る可能性があるため全フィールド初期化
static sEnemyShot* SpawnShot(sEnemyShotSet* set, double x, double y, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = 0.0;
    p->speed = 0.0;
    p->count = 0;
    p->kind = kind;
    p->margin = 20.0;
    for (int i = 0; i < 16; i++) {
        p->param_i[i] = 0;
        p->param_d[i] = 0.0;
    }
    p->prev = set->pEnemyShotHead->prev;
    p->next = set->pEnemyShotHead;
    set->pEnemyShotHead->prev->next = p;
    set->pEnemyShotHead->prev = p;
    return p;
}

// 観覧車パターン本体
static void ShotFerrisWheel(sEnemyShotSet* set)
{
    int t = set->count;

    // ============ 組み立てフェーズ ============
    if (t == 0) {
        // ハブ：中玉8個（半径24・赤）
        for (int i = 0; i < 8; i++) {
            double a = i * DX_PI / 4.0;
            sEnemyShot* p = SpawnShot(set,
                WHEEL_CX + WHEEL_HUB_R * cos(a),
                WHEEL_CY + WHEEL_HUB_R * sin(a),
                img_enemyShotMediumBall[0]);
            p->param_i[0] = 0;
        }
        // リム：小玉60個（半径192・シアン）
        for (int i = 0; i < 60*2; i++) {
            double a = i * DX_PI / 30.0/2;
            sEnemyShot* p = SpawnShot(set,
                WHEEL_CX + WHEEL_RIM_R * cos(a),
                WHEEL_CY + WHEEL_RIM_R * sin(a),
                img_enemyShotSmallBall[3]);
            p->param_i[0] = 1;
        }
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    if (t == 20) {
        // スポーク：8本 × 10個（半径24〜168・青小玉）
        for (int arm = 0; arm < 8; arm++) {
            double a = arm * DX_PI / 4.0;
            for (int j = 0; j < 10; j++) {
                double r = 24.0 + j * 16.0;
                double lx = r * cos(a);
                double ly = r * sin(a);
                sEnemyShot* p = SpawnShot(set,
                    WHEEL_CX + lx, WHEEL_CY + ly,
                    img_enemyShotSmallBall[4]);
                p->param_i[0] = 2;
                p->param_d[0] = lx;
                p->param_d[1] = ly;
            }
        }
    }

    if (t == 40) {
        // ゴンドラ：8基 × (中玉3 + 吊り金具1)
        for (int arm = 0; arm < 8; arm++) {
            double a = arm * DX_PI / 4.0;
            double tipX = WHEEL_GONDOLA_R * cos(a);
            double tipY = WHEEL_GONDOLA_R * sin(a);
            double perpX = -sin(a);   // スポークに垂直な方向
            double perpY = cos(a);

            // 中玉3個（黄）をスポークに垂直に並べる
            for (int k = -1; k <= 1; k++) {
                double lx = tipX + perpX * k * 11.0;
                double ly = tipY + perpY * k * 11.0;
                sEnemyShot* p = SpawnShot(set,
                    WHEEL_CX + lx, WHEEL_CY + ly,
                    img_enemyShotMediumBall[1]);
                p->param_i[0] = 3;
                p->param_i[1] = (k == 0) ? 1 : 0;   // 中央弾のみ1
                p->param_d[0] = lx;
                p->param_d[1] = ly;
            }
            // 吊り金具（白小玉）
            double hlx = (WHEEL_GONDOLA_R - 10.0) * cos(a);
            double hly = (WHEEL_GONDOLA_R - 10.0) * sin(a);
            sEnemyShot* h = SpawnShot(set,
                WHEEL_CX + hlx, WHEEL_CY + hly,
                img_enemyShotSmallBall[6]);
            h->param_i[0] = 4;
            h->param_d[0] = hlx;
            h->param_d[1] = hly;
        }
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
    }

    // ============ 回転角の更新 ============
    // set->param_d[2] に累積回転角（ラジアン）を保持
    if (t >= 90) {
        double omegaDeg;
        if (t < 480) omegaDeg = 0.5;   // 通常回転（12秒/周）
        else if (t < 960) omegaDeg = 0.75;  // 加速（8秒/周）
        else if (t < 1320) omegaDeg = -0.75;  // 逆転
        else               omegaDeg = 0.3;   // 余韻
        set->param_d[2] += omegaDeg * DX_PI / 180.0;
    }
    double cosR = cos(set->param_d[2]);
    double sinR = sin(set->param_d[2]);

    // ============ 位置更新 ============
    {
        sEnemyShot* p = set->pEnemyShotHead->next;
        while (p != set->pEnemyShotHead) {
            int type = p->param_i[0];
            if (type >= 2 && type <= 4) {
                // 回転パーツ：ローカル座標を回転行列で変換
                double lx = p->param_d[0];
                double ly = p->param_d[1];
                p->x = WHEEL_CX + lx * cosR - ly * sinR;
                p->y = WHEEL_CY + lx * sinR + ly * cosR;
            }
            else if (type == 5) {
                // 攻撃弾：通常移動
                p->x += p->speed * cos(p->muki);
                p->y += p->speed * sin(p->muki);
            }
            p = p->next;
        }
    }

    // ============ ゴンドラからの攻撃 ============
    if (t >= 120) {
        int interval, ways;
        double spreadDeg, speed;
        if (t < 480) { interval = 120; ways = 3; spreadDeg = 30; speed = 1.5; }
        else if (t < 960) { interval = 90; ways = 5; spreadDeg = 45; speed = 1.7; }
        else { interval = 75; ways = 5; spreadDeg = 60; speed = 1.9; }

        if (t % interval == 0) {
            if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
            PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

            // 各ゴンドラ中央の中玉から内向きに n-way 射撃
            sEnemyShot* g = set->pEnemyShotHead->next;
            while (g != set->pEnemyShotHead) {
                if (g->param_i[0] == 3 && g->param_i[1] == 1) {
                    double baseMuki = atan2(WHEEL_CY - g->y, WHEEL_CX - g->x);
                    for (int k = 0; k < ways; k++) {
                        double offset = (ways > 1)
                            ? ((double)k - (ways - 1) / 2.0) / (ways - 1)
                            * spreadDeg * DX_PI / 180.0
                            : 0.0;
                        sEnemyShot* b = SpawnShot(set, g->x, g->y,
                            img_enemyShotSmallBall[0]);
                        b->muki = baseMuki + offset;
                        b->speed = speed;
                        b->param_i[0] = 5;
                    }
                }
                g = g->next;
            }
        }
    }
}

// ============================================================
//  敵本体パターン
// ============================================================
void EnemyPat_FerrisWheel_DeepSeek()
{
    if (count == 1) {
        // 敵＝観覧車のハブ（画面中央に固定）
        enemy.x = WHEEL_CX;
        enemy.y = WHEEL_CY;
        enemy.maxHp = enemy.hp = 100;

        // 観覧車用の弾幕セットを1つだけ生成
        sEnemyShotSet* set = new sEnemyShotSet;
        set->count = 0;
        set->patternFunc = ShotFerrisWheel;
        set->x = WHEEL_CX;
        set->y = WHEEL_CY;
        set->kind = 0;
        set->alive = 5000;    // 長寿命（プール再利用の残留対策）
        for (int i = 0; i < 16; i++) {
            set->param_i[i] = 0;
            set->param_d[i] = 0.0;
        }

        set->pEnemyShotHead = new sEnemyShot;
        set->pEnemyShotHead->prev = set->pEnemyShotHead;
        set->pEnemyShotHead->next = set->pEnemyShotHead;

        set->prev = enemyShotSetHead.prev;
        set->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = set;
        enemyShotSetHead.prev = set;
    }
}