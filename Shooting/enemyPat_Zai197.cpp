// ============================================================
//  enemyPat_tmp.cpp
//  弾幕パターン「タンポポ・ブロウ」(開花 → 綿毛化 → 風に散る種)
//
//  [コンセプト]
//    タンポポの「開花 → 綿毛になって風に飛ばされる」という一生を
//    1回の攻撃ループとして表現する。
//
//  [流れ]
//    つぼみ  : 敵は茎のようにゆらゆら揺れている。揺れは風と同位相なので
//              敵の傾きが「風の予報」になる。開花45フレーム前に予告音。
//    開花    : 敵の周囲へ黄の大玉16発(外周)と橙の中玉16発(内周)を
//              渦を描きつつ放射。減速弾なので花びらが空中で静止し、
//              二重の花が咲く(外周 約79px / 内周 約50px、約83フレームで開き切る)。
//    綿毛化  : セット開始150フレーム後、花びらをその場で白い弾に差し替える。
//              外周→白の中玉(種)、内周→白の小玉(綿毛の塵)。花がふわっと崩れる。
//    散布    : 綿毛は 画面共通の横風(サイン波・約4秒周期で反転) +
//              個体ごとの揺れ + ごく弱い自機狙い を受けながらゆっくり落下する。
//              風の反転タイミングを読んで避けるのがこの弾幕の攻略鍵。
//
//  [素材の選択] (enemyPat_sampleForAI.cpp の素材一覧から抜粋)
//    弾   : 大玉[黄]  = 花びらの外周 (20x20 の大玉が花弁の塊に見える)
//           中玉[橙]  = 花びらの内周 (中心ほど濃い色 = タンポポの中心部)
//           中玉[白]  = 綿毛の種     (外周の花びらが変化)
//           小玉[白]  = 綿毛の塵     (内周の花びらが変化)
//           ※ 銃弾/鱗弾/菱形弾/カード弾/短レーザーは形状が直線的・機械的で
//             花・綿毛の柔らかさに出ないため不使用
//    音   : sound_enemyCharge     = 開花の予告
//           sound_enemyShot_heavy = 開花(花が弾ける)
//           sound_enemyShot_light = 綿毛化(ふわっと崩れる)
//    色   : 添字1=黄(花びら) / 添字8=橙(内周) / 添字6=白(綿毛)
//
//  [設計上の注意]
//    - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//      画面外に出た弾の消去はメインルーチンが行うため、ここでは一切行わない。
//      全ての弾は最終的に画面外へ流出して自動消去される設計にしている。
//    - 弾を途中で消す(寿命で消す)こともしないため、綿毛の尾(冠毛)の残滓弾は
//      実装せず、粒の違う2種類の綿毛 + 個体揺れでふわふら感を表現した。
//    - GetRand(x) は 0〜x の x+1 種類を返すので範囲指定の際は注意
//      (例: 0.25 + GetRand(30)/100.0 は 0.25〜0.55 になる)。
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ---- 調整用パラメータ ----
static const double ENEMY_BASE_X = 240.0;  // 敵の左右揺れの中心
static const double ENEMY_Y = 110.0;  // 敵のy (半径約80の花が画面内に収まる高さ)
static const double ENEMY_SWAY = 22.0;   // 敵の左右揺れ幅 (風と同位相 = 風の予報)

static const int    BLOOM_CYCLE = 240;    // 開花の周期(フレーム) = 4秒
static const int    BUD_FRAMES = 121-60;    // 周期内で開花するフレーム(冒頭のつぼみ期間を兼ねる)
static const int    CHARGE_LEAD = 45;     // 開花の何フレーム前に予告音を鳴らすか

static const int    FLUFF_FRAME = 150;    // セット開始から綿毛化までのフレーム

static const double WIND_OMEGA = 0.026;  // 風の角速度(周期 ≒ 242フレーム ≒ 4秒)
static const double WIND_STR = 1.1;    // 風の強さ(毎フレームの最大横流れ)

// ---- 花びらのリングを1周分生成する ----
// num        : 弾数
// angleOffset: 開始角度 (内周は半ピッチずらして二重の花にする)
// speed0     : 初速
// radius     : 減速して静止する距離 (= 花びらの半径)
// swirl      : 開花中の渦 (毎フレーム muki に加算する量)
// kindImg    : 弾の画像ハンドル (配列の添字で色を選ぶ)
// ring       : リング番号 (0=外周/1=内周。綿毛化後の弾種分岐に使用)
static void SpawnPetalRing(sEnemyShotSet* pSet, int num, double angleOffset,
    double speed0, double radius, double swirl,
    int kindImg, int ring)
{
    for (int i = 0; i < num; i++) {
        sEnemyShot* pEnemyShot = new sEnemyShot;

        pEnemyShot->x = pSet->x;
        pEnemyShot->y = pSet->y;
        pEnemyShot->muki = angleOffset + i * (DX_PI * 2.0 / num);
        pEnemyShot->speed = speed0;
        pEnemyShot->kind = kindImg;

        pEnemyShot->param_i[0] = 0;                      // 状態 0=花びら(減速中) 1=綿毛
        pEnemyShot->param_i[1] = ring;

        // 幾何級数減速: 初速speed0・減衰率rの総移動距離は speed0/(1-r) なので
        // r = 1 - speed0/radius とすると丁度 radius の距離で静止する
        pEnemyShot->param_d[0] = 1.0 - speed0 / radius;

        // GetRand(x) は 0〜x の x+1 種類を返すので注意！
        pEnemyShot->param_d[1] = GetRand(360) / 180.0 * DX_PI;  // 綿毛の個体揺れの位相
        pEnemyShot->param_d[2] = 0.25 + GetRand(30) / 100.0;    // 個体揺れの幅 0.25〜0.55
        pEnemyShot->param_d[3] = 0.50 + GetRand(40) / 100.0;    // 綿毛の落下速度 0.50〜0.90
        pEnemyShot->param_d[4] = swirl;

        pEnemyShot->prev = pSet->pEnemyShotHead->prev;
        pEnemyShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pEnemyShot;
        pSet->pEnemyShotHead->prev = pEnemyShot;
    }
}

// ---- 弾幕: タンポポ・ブロウ (1セット = 1回の開花と、その綿毛の一生) ----
static void ShotDandelion(sEnemyShotSet* pEnemyShotSet)
{
    // ---- 開花: 外周の花びら (黄の大玉16発) ----
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        // 渦の向きは開花ごとに左右交互 (kind には周期の通し番号が入っている)
        double dir = (pEnemyShotSet->kind % 2 == 0) ? 1.0 : -1.0;
        SpawnPetalRing(pEnemyShotSet, 16, 0.0, 4.5, 85.0*1.5, 0.008 * dir,
            img_enemyShotLargeBall[1], 0);
    }

    // ---- 開花: 内周の花びら (橙の中玉16発・半ピッチずらし) ----
    if (pEnemyShotSet->count == 14) {
        double dir = (pEnemyShotSet->kind % 2 == 0) ? 1.0 : -1.0;
        SpawnPetalRing(pEnemyShotSet, 16, DX_PI / 16.0, 3.4, 55.0*1.5, 0.011 * dir,
            img_enemyShotMediumBall[8], 1);
    }

    // ---- 綿毛化: 花びらをその場で白い弾に差し替える ----
    if (pEnemyShotSet->count == FLUFF_FRAME) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                pShot->param_i[0] = 1;  // 花びら → 綿毛
                if (pShot->param_i[1] == 0) {
                    pShot->kind = img_enemyShotMediumBall[6];  // 外周の種 = 白中玉
                }
                else {
                    pShot->kind = img_enemyShotSmallBall[6];   // 内周の塵 = 白小玉
                }
            }
            pShot = pShot->next;
        }
    }

    // ---- 毎フレームの移動 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 0) {
            // 花びら: 渦を巻きながら減速して静止し、花の形になる
            pShot->muki += pShot->param_d[4];
            pShot->speed *= pShot->param_d[0];
            if (pShot->speed < 0.05) pShot->speed = 0.0;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            // 綿毛: 画面共通の風 + 個体の揺れ + ごく弱い自機狙いでゆっくり落下
            double wind = sin(count * WIND_OMEGA) * WIND_STR;   // 全セット共通の風(敵の揺れと同位相)
            double sway = sin((pShot->count + pShot->param_d[1]) * 0.05) * pShot->param_d[2];
            double aim = (player.x - pShot->x) * 0.001;        // わずかにプレイヤーへ寄る
            pShot->x += wind + sway + aim;
            pShot->y += pShot->param_d[3];
        }
        pShot = pShot->next;
    }
}

// ---- 敵本体のパターン ----
void EnemyPat_Dandelion_Zai()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = ENEMY_BASE_X;
        enemy.y = ENEMY_Y;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // 茎のようにゆらゆら揺れる。風と同位相なので敵の傾きが「風の予報」になる
        enemy.x = ENEMY_BASE_X + sin(count * WIND_OMEGA) * ENEMY_SWAY;
    }

    // 開花の予告音
    if (count % BLOOM_CYCLE == BUD_FRAMES - CHARGE_LEAD) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // 開花 (弾セットの生成)
    if (count % BLOOM_CYCLE == BUD_FRAMES) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotDandelion;
        pEnemyShotSet->x = enemy.x;                 // 開花の中心はその瞬間の敵位置
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = count / BLOOM_CYCLE;  // 周期の通し番号(渦の左右交互に使用)

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}