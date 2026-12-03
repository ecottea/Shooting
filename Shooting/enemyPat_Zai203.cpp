// ==========================================================================
//  enemyPat_Tmp.cpp
//  弾幕パターン「聖夜の樹」― クリスマスツリーモチーフの弾幕
//
//  《構成》 既存の敵弾素材の組み合わせだけでツリーを表現し、
//    フェーズ1 形成    … 弾がボスから飛んでいき、下の段から順にツリーが組み上がる
//    フェーズ2 装飾散射 … オーナメント弾が自機狙い3-wayを断続的に放つ
//                          (並行して白い小玉の「雪」が常時降り続く)
//    フェーズ3 星の螺旋 … 頂点の星が回転する2本螺旋を撒く
//    フェーズ4 崩壊     … 樹体の全弾が下段から順に放射状へ飛散する
//    以降は雪だけの静寂期を挟み、周期TREE_CYCLE(1200f)で再びツリーが形成される
//
//  《使用素材》
//    葉           … 緑の小玉   img_enemyShotSmallBall[2]
//    オーナメント  … 赤/黄の中玉 img_enemyShotMediumBall[0] / [1]
//    星           … 黄の大玉   img_enemyShotLargeBall[1]
//    幹・鉢        … 橙の中玉   img_enemyShotMediumBall[8]
//    雪           … 白の小玉   img_enemyShotSmallBall[6]
//    散射弾        … 赤/黄の銃弾 img_enemyShotBullet[0] / [1]
//    螺旋弾        … 黄の菱形弾 img_enemyShotDiamond[1]
//    効果音        … sound_enemyCharge(形成予告) / light(散射) /
//                     medium(螺旋) / extreme(崩壊)
//    (黒[7]は背景に紛れて見えなくなる恐れがあるため不使用)
//
//  《仕様上の注意》
//  - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと、
//    画面外へ出た弾の消去はメインルーチン側で行われるため、ここでは行わない
//  - GetRand(x) は 0〜x の x+1 種類の整数を返すため、範囲指定の際は注意
//    (例: 10 + GetRand(459) → 10〜469)
//  - sEnemyShotSet::alive はメインルーチン側の存在保証フレーム。
//    パターンが動作中・弾が画面内にいる間はここで更新してセットの消失を防ぐ
// ==========================================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ==========================================================================
//  定数
// ==========================================================================

// ---- ツリーの形状 ----
static const double TREE_CX = 240.0;  // ツリー中心X(=爆発中心X)
static const double BURST_CY = 135.0;  // 崩壊時の爆発中心Y
static const double LEAF_GAP_X = 12.0;   // 葉の弾どうしの横間隔
static const double TIER_GAP_Y = 15.0;   // 段どうしの縦間隔
static const int    TIER_NUM = 6;      // 葉の段数
static const int    TIER_W_MIN = 3;      // 最上段の幅(発数)。下の段ほど+2
static const double TIER_Y_TOP = 96.0;   // 最上段のY座標
static const double STAR_Y = 84.0;   // 星のY座標

// ---- 弾カテゴリ(param_i[0]) ----
static const int CAT_TREE = 0;           // 葉・幹・鉢(樹体)
static const int CAT_ORNAMENT = 1;           // オーナメント(樹体+散射元)
static const int CAT_STAR = 2;           // 星(頂点)
static const int CAT_AIMED = 10;          // オーナメント散射弾
static const int CAT_SPIRAL = 11;          // 星の螺旋弾
static const int CAT_SNOW = 20;          // 雪

// ---- スケジュール(ツリーセットのcount基準) ----
static const int TIER_SPAWN_INTERVAL = 24/2;   // 段を生成する間隔
static const int TRUNK_SPAWN_COUNT = 144-60;  // 幹・鉢の生成時刻
static const int STAR_SPAWN_COUNT = 156-60;  // 星の生成時刻
static const int ATTACK_START = 168-60;  // 装飾散射の開始時刻
static const int SPIRAL_START = 660-60;  // 星の螺旋の開始時刻
static const int COLLAPSE_START = 840-60;  // 崩壊の開始時刻
static const int TREE_SET_LIFE = 1050; // 存在保証の更新をやめる時刻

// ---- 攻撃パラメータ ----
static const int    ORN_FULL_CYCLE = 216;    // 1つのオーナメントの射撃周期
static const int    ORN_STAGGER = 18;     // オーナメントごとの射撃ずらし
static const int    ORN_WAY = 3;      // 散射の弾数(奇数)
static const double ORN_SPREAD = 0.22;   // 散射の拡散角(rad)
static const double ORN_SPEED = 2.3;    // 散射弾の速度
static const int    SPIRAL_INTERVAL = 6/3;      // 螺旋の発射間隔
static const double SPIRAL_ROT = 0.075;  // 螺旋の回転速度(rad/frame)
static const double SPIRAL_SPEED = 2.4;    // 螺旋弾の速度
static const int    SNOW_INTERVAL = 5-2;      // 雪の生成間隔
static const double FLY_SPEED = 7.0;    // 形成時の移動速度
static const double SWAY_AMP = 6.0;    // 木揺れの振幅(px)
static const double SWAY_SPEED = 0.021;  // 木揺れの角速度(rad/frame)

static const int TREE_CYCLE = 1200-300;          // ツリー全体のループ周期

// ==========================================================================
//  param の用途メモ
//  sEnemyShot:
//    param_i[0] : 弾カテゴリ(CAT_*。0〜9=樹体、10以上=自由飛行)
//    param_i[1] : 0=樹体(静止中) / 1=形成中(目標へ飛行中) / 2=崩壊後(飛行中)
//    param_i[2] : オーナメントの射撃位相オフセット
//    param_i[3] : 崩壊時の爆発遅延フレーム
//    param_i[4] : オーナメントの色番号(散射弾の色に流用)
//    param_d[0] : (樹体)形成時の目標x / (雪)揺れの位相
//    param_d[1] : (樹体)形成時の目標y
//    param_d[2] : (雪)揺れの振幅
//    param_d[3] : (雪)揺れの角速度
//  sEnemyShotSet(ツリー):
//    param_d[0],[1] : 星の座標(螺旋の発射位置)
//    param_d[2]     : 現在フレームの木揺れオフセット
// ==========================================================================

// ==========================================================================
//  汎用ヘルパー
// ==========================================================================

// 新しい弾を作ってセットのリスト末尾に登録する
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y,
    double muki, double speed, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// 新しい弾セットを作って敵のセットリストに登録する
static sEnemyShotSet* AddShotSet(sEnemyShotSet::PatternFunc patternFunc,
    double x, double y)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = patternFunc;
    pSet->x = x;
    pSet->y = y;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// ==========================================================================
//  ツリーの生成
// ==========================================================================

// 段t(0=最下段)の葉とオーナメントを生成する
static void TreeSpawnTier(sEnemyShotSet* pSet, int t)
{
    int w = TIER_W_MIN + (TIER_NUM - 1 - t) * 2;   // この段の幅(発数)
    double y = TIER_Y_TOP + t * TIER_GAP_Y;        // この段のY座標
    int col = (t % 2 == 0) ? 0 : 1;                // 段ごとに赤/黄を交互に

    for (int i = 0; i < w; i++) {
        double x = TREE_CX + ((w - 1) / 2.0 - i) * LEAF_GAP_X;
        bool isEdge = (i == 0 || i == w - 1);      // 両端をオーナメントにする

        sEnemyShot* p = AddShot(pSet, enemy.x, enemy.y, 0.0, 0.0,
            isEdge ? img_enemyShotMediumBall[col]  // オーナメント=中玉(赤/黄)
            : img_enemyShotSmallBall[2]);   // 葉=緑の小玉
        p->param_i[0] = isEdge ? CAT_ORNAMENT : CAT_TREE;
        p->param_i[1] = 1;                         // 目標位置へ飛行中
        p->param_i[2] = (t * 2 + (i == w - 1 ? 1 : 0)) * ORN_STAGGER; // 射撃位相
        p->param_i[3] = t * 12;                    // 崩壊は下の段から順に
        p->param_i[4] = col;
        p->param_d[0] = x;                         // 目標座標
        p->param_d[1] = y;
    }
}

// 幹と鉢を生成する
static void TreeSpawnBase(sEnemyShotSet* pSet)
{
    double baseY = TIER_Y_TOP + TIER_NUM * TIER_GAP_Y;   // 最下段より下

    // 幹: 橙の中玉を縦に2発
    for (int i = 0; i < 2; i++) {
        sEnemyShot* p = AddShot(pSet, enemy.x, enemy.y, 0.0, 0.0,
            img_enemyShotMediumBall[8]);
        p->param_i[0] = CAT_TREE;
        p->param_i[1] = 1;
        p->param_i[3] = 6;
        p->param_d[0] = TREE_CX;
        p->param_d[1] = baseY + 10.0 + i * 7.0;
    }
    // 鉢: 橙の中玉を横に5発
    for (int i = 0; i < 5; i++) {
        sEnemyShot* p = AddShot(pSet, enemy.x, enemy.y, 0.0, 0.0,
            img_enemyShotMediumBall[8]);
        p->param_i[0] = CAT_TREE;
        p->param_i[1] = 1;
        p->param_i[3] = 6;
        p->param_d[0] = TREE_CX + (2 - i) * 15.0;
        p->param_d[1] = baseY + 28.0;
    }
}

// 頂点の星を生成する
static void TreeSpawnStar(sEnemyShotSet* pSet)
{
    sEnemyShot* p = AddShot(pSet, enemy.x, enemy.y, 0.0, 0.0,
        img_enemyShotLargeBall[1]);            // 黄の大玉=星
    p->param_i[0] = CAT_STAR;
    p->param_i[1] = 1;                         // 目標位置へ飛行中
    p->param_i[3] = 84;                        // 崩壊時はいちばん最後に爆発
    p->param_d[0] = TREE_CX;
    p->param_d[1] = STAR_Y;

    pSet->param_d[0] = TREE_CX;                // 螺旋の発射位置としても使う
    pSet->param_d[1] = STAR_Y;
}

// ==========================================================================
//  雪: 常時降り注ぐ白い小玉
// ==========================================================================
static void ShotSnow(sEnemyShotSet* pSet)
{
    // 雪は戦闘中ずっと降り続けるので存在保証を更新し続ける
    pSet->alive = 60;

    // 既存の雪を揺らしながら落とす
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->y += pShot->speed;
        pShot->x += sin(pShot->param_d[0]) * pShot->param_d[2];
        pShot->param_d[0] += pShot->param_d[3];
        pShot = pShot->next;
    }

    // 一定間隔で新しい雪を画面上端に生成する
    if (pSet->count % SNOW_INTERVAL == 0) {
        sEnemyShot* p = AddShot(pSet,
            10.0 + GetRand(459),               // x = 10〜469
            -12.0,
            DX_PI / 2,                         // 真下へ
            1.0 + GetRand(60) / 100.0,         // 速度 1.0〜1.6
            img_enemyShotSmallBall[6]);        // 白の小玉=雪
        p->param_i[0] = CAT_SNOW;
        p->param_d[0] = GetRand(628) / 100.0;         // 揺れ位相 0〜6.28
        p->param_d[2] = 0.3 + GetRand(40) / 100.0;    // 揺れ振幅 0.3〜0.7
        p->param_d[3] = 0.02 + GetRand(30) / 1000.0;  // 揺れ角速度 0.02〜0.05
    }
}

// ==========================================================================
//  聖夜の樹: 形成 → 装飾散射 → 星の螺旋 → 崩壊
// ==========================================================================
static void ShotTree(sEnemyShotSet* pSet)
{
    int c = pSet->count;

    // 崩壊後の弾が画面外に出るまではセットを存続させる
    if (c < TREE_SET_LIFE) pSet->alive = 60;

    // ---- 木揺れオフセットを更新(樹体は毎フレームこの差分だけ動く) ----
    double sway = sin(c * SWAY_SPEED) * SWAY_AMP;
    double swayDD = sway - pSet->param_d[2];
    pSet->param_d[2] = sway;

    // ---- 1. 移動パス ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] >= CAT_AIMED) {
            // 散射弾・螺旋弾: 等速直線移動
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else if (pShot->param_i[1] == 1) {
            // 形成中: ボス位置から目標座標へ向かう
            double dx = pShot->param_d[0] - pShot->x;
            double dy = pShot->param_d[1] - pShot->y;
            double d = sqrt(dx * dx + dy * dy);
            if (d <= FLY_SPEED) {
                pShot->x = pShot->param_d[0] + sway;  // 到着(現在の揺れも反映)
                pShot->y = pShot->param_d[1];
                pShot->param_i[1] = 0;
            }
            else {
                pShot->x += dx / d * FLY_SPEED;
                pShot->y += dy / d * FLY_SPEED;
            }
        }
        else if (pShot->param_i[1] == 2) {
            // 崩壊後: 放射方向へ直進
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            // 樹体(静止中): 木揺れのみ
            pShot->x += swayDD;
        }
        pShot = pShot->next;
    }

    // ---- 2. 崩壊パス: 遅延時刻が来た樹体弾を放射状に飛ばす ----
    if (c == COLLAPSE_START) StopAndPlaySoundMem(sound_enemyShot_extreme);

    if (c >= COLLAPSE_START) {
        pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] < CAT_AIMED
                && pShot->param_i[1] == 0
                && c >= COLLAPSE_START + pShot->param_i[3]) {
                if (pShot->param_i[0] == CAT_STAR) {
                    pShot->muki = -DX_PI / 2;   // 星だけはそのまま空へ帰る
                    pShot->speed = 5.0;
                }
                else {
                    // 樹の中心からの放射方向へ
                    pShot->muki = atan2(pShot->y - BURST_CY, pShot->x - TREE_CX);
                    pShot->speed = 3.2 + GetRand(120) / 100.0;   // 3.2〜4.4
                }
                pShot->param_i[1] = 2;
            }
            pShot = pShot->next;
        }
    }

    // ---- 3. 生成パス ----

    // 形成開始の予告音
    if (c == 0) StopAndPlaySoundMem(sound_enemyCharge);

    // 段を下から順に生成(0, 24, 48, ... 120フレーム目)
    if (c < ATTACK_START
        && c % TIER_SPAWN_INTERVAL == 0
        && c / TIER_SPAWN_INTERVAL < TIER_NUM) {
        TreeSpawnTier(pSet, c / TIER_SPAWN_INTERVAL);
    }
    if (c == TRUNK_SPAWN_COUNT) TreeSpawnBase(pSet);
    if (c == STAR_SPAWN_COUNT)  TreeSpawnStar(pSet);

    // 装飾散射: 各オーナメントが位相をずらして自機狙い3-wayを放つ
    // (オーナメント自体は樹体に残り続けるので形は崩れない)
    if (c >= ATTACK_START && c < SPIRAL_START) {
        bool fired = false;
        pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == CAT_ORNAMENT
                && pShot->param_i[1] == 0     // 配置が完了している弾のみ
                && (c + pShot->param_i[2]) % ORN_FULL_CYCLE == 0) {
                double aim = atan2(player.y - pShot->y, player.x - pShot->x);
                for (int k = 0; k < ORN_WAY; k++) {
                    double m = aim + (k - (ORN_WAY - 1) / 2.0) * ORN_SPREAD;
                    sEnemyShot* p = AddShot(pSet, pShot->x, pShot->y, m,
                        ORN_SPEED,
                        img_enemyShotBullet[pShot->param_i[4]]);  // 銃弾(赤/黄)
                    p->param_i[0] = CAT_AIMED;
                }
                fired = true;
            }
            pShot = pShot->next;
        }
        if (fired) StopAndPlaySoundMem(sound_enemyShot_light);
    }

    // 星の螺旋: 頂点から回転する2本螺旋
    if (c >= SPIRAL_START && c < COLLAPSE_START && c % SPIRAL_INTERVAL == 0) {
        if (c == SPIRAL_START) StopAndPlaySoundMem(sound_enemyShot_medium);
        double rot = (c - SPIRAL_START) * SPIRAL_ROT;
        for (int a = 0; a < 2; a++) {
            sEnemyShot* p = AddShot(pSet,
                pSet->param_d[0], pSet->param_d[1],
                rot + a * DX_PI, SPIRAL_SPEED,
                img_enemyShotDiamond[1]);      // 黄の菱形弾
            p->param_i[0] = CAT_SPIRAL;
        }
    }
}

// ==========================================================================
//  敵本体のパターン
// ==========================================================================
void EnemyPat_ChristmasTree_Zai()
{
    static int cycle_count;   // 次のツリー生成までの残りフレーム

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 42.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        cycle_count = TREE_CYCLE;

        AddShotSet(ShotSnow, enemy.x, enemy.y);   // 雪(以後ずっと降り続く)
        AddShotSet(ShotTree, enemy.x, enemy.y);   // 1本目のツリー
    }
    else {
        // ボスはその場でほんの少し浮遊する
        enemy.y = 42.0 + sin(count * 0.05) * 3.0;

        cycle_count--;
        if (cycle_count == 0) {
            AddShotSet(ShotTree, enemy.x, enemy.y);   // 次の木を植える
            cycle_count = TREE_CYCLE;
        }
    }
}