#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ==========================================================================
//  砂かけ婆モチーフ弾幕「砂隠し(すなかくれ)」
// --------------------------------------------------------------------------
//  【コンセプト】
//    砂を撒いて視界を奪い(砂煙)、その煙の中から抜き撃つ ― 砂かけ婆の
//    “ズルい”立ち回りを再現した1パターン。専用素材は使わず、
//    既存弾を色替えして組み合わせるだけで表現している。
//
//  【使用素材の選定】(enemyPat_sampleForAI.cpp の素材一覧より抜粋)
//    ・鱗弾(4.0x3.0) 黄[1] … 砂粒。細長い小弾が高密度で飛ぶと
//      “砂のしぶき”に見える → WaveAの扇 / WaveBの抜き撃ち / WaveCの帳
//    ・大玉(20.0x20.0) 橙[8] … 砂煙。最大の玉を8個つなげて“煙の帯”に見せる
//      → WaveBの砂煙
//    ・効果音: sound_enemyCharge   = 砂煙展開の予告音
//              sound_enemyShot_medium = 砂かけ扇
//              sound_enemyShot_heavy  = 砂煙の完成
//              sound_enemyShot_light  = 抜き撃ちの予告(回避の手がかり)
//              sound_enemyShot_extreme = 砂の帳
//
//  【1サイクル = 360フレーム】 phase = (count - 1) % 360
//    phase   0 : WaveA「ひと撒き」 照準5way扇×4回(重力付きの放物線)
//    phase  90 : WaveB「砂煙」     大玉8個の煙帯を展開 → 煙の中から照準抜き撃ち
//    phase 210 : WaveC「砂の帳」   画面幅の鱗弾の壁×3列(隙間が左右に移動)
//    phase 330 : フィナーレ        7wayの大扇ひと撒き
//
//  【仕様上の注意】
//    ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと、
//      画面外に出た弾の消去はメインルーチンが行うので、ここでは一切行わない
//      (margin も触らない)。
//    ・GetRand(x) は 0 以上 x 以下の x+1 種類を返す。
//      「n 個から1つ選ぶ」場合は GetRand(n - 1)、
//      「範囲 min..max の実数」を作る場合は max-min を x に指定する。
// ==========================================================================

// 弾の役割タグ (sEnemyShot::param_i[0] に格納)
enum ShotRole {
    SHOT_ROLE_CLOUD = 0, // 砂煙(大玉・橙)
    SHOT_ROLE_SNEAK = 1, // 煙の中からの抜き撃ち
    SHOT_ROLE_CURTAIN = 2, // 砂の帳
    SHOT_ROLE_SPRAY = 3, // 砂かけ扇(重力あり)
};

// 同名の効果音が鳴っていたら止めてから鳴らす(サンプルの作法に準拠)
static void PlayShotSound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 弾セットを1個生成してグローバルのリストに登録し、ポインタを返す
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func, int aliveFrames)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = enemy.x;
    pSet->y = enemy.y + 10.0;
    pSet->alive = aliveFrames; // 活動期間全体を存在保証させる(全弾が画面外に出るまでセットを維持)
    pSet->kind = 0;

    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// セットに弾を1発追加してポインタを返す
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = muki;
    pShot->speed = speed;
    pShot->kind = kind;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// --------------------------------------------------------------------------
// WaveA「ひと撒き」: 砂を放り投げる照準扇状弾(重力付きの放物線)
//   set->param_i[0] : 同時way数
//   set->param_i[1] : 残り扇の回数
//   set->param_i[2] : 扇の発射間隔(フレーム)
//   set->param_d[0] : 扇の全角(ラジアン)
//   shot->param_d[0] / [1] / [2] : 速度vx / 速度vy / 重力加速度
static void ShotSpray(sEnemyShotSet* pSet)
{
    // 扇の発射(発射直前にプレイヤーへ再照準するので、横へ避け続けると弾道に巻き込まれる)
    if (pSet->param_i[1] > 0 && pSet->count % pSet->param_i[2] == 0) {
        pSet->param_i[1]--;
        PlayShotSound(sound_enemyShot_medium);

        double ox = enemy.x;
        double oy = enemy.y + 10.0;
        double aim = atan2(player.y - oy, player.x - ox);
        int way = pSet->param_i[0];
        double half = pSet->param_d[0] * 0.5;
        double step = (way > 1) ? pSet->param_d[0] / (double)(way - 1) : 0.0;

        for (int i = 0; i < way; i++) {
            double a = aim - half + step * (double)i;
            sEnemyShot* pShot = AddShot(pSet, ox, oy, a,
                3.2 + GetRand(60) / 100.0,  // 速さ 3.2〜3.8(小ばらけさせて“砂っぽく”)
                img_enemyShotScale[1]);     // 鱗弾:黄 = 砂粒
            pShot->param_i[0] = SHOT_ROLE_SPRAY;
            pShot->param_d[0] = pShot->speed * cos(a); // vx
            pShot->param_d[1] = pShot->speed * sin(a); // vy
            pShot->param_d[2] = 0.04;                  // 重力(放り投げられた砂の放物線)
        }
    }

    // 移動: vy に重力を加算し、実速度に合わせて muki/speed を更新(描画の回転対策)
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->param_d[1] += pShot->param_d[2];
        pShot->x += pShot->param_d[0];
        pShot->y += pShot->param_d[1];
        pShot->muki = atan2(pShot->param_d[1], pShot->param_d[0]);
        pShot->speed = sqrt(pShot->param_d[0] * pShot->param_d[0] + pShot->param_d[1] * pShot->param_d[1]);
        pShot = pShot->next;
    }
}

// --------------------------------------------------------------------------
// WaveB「砂煙」: 大玉(橙)をつないだ“砂煙の帯”を展開し、
//                煙が完成したら煙の中から黄鱗弾の抜き撃ちを行う
//   shot->param_i[0] : 役割タグ(CLOUD / SNEAK)
//   煙弾: param_d[0] = 揺れ位相 / param_d[1] = 揺れ幅 / param_d[2] = 下降速度
static void ShotCloud(sEnemyShotSet* pSet)
{
    // 砂煙の展開: 6フレームおきに1個、計8個(横40〜440の帯にふわふわ出現)
    if (pSet->count <= 42 && pSet->count % 6 == 0) {
        if (pSet->count == 0) PlayShotSound(sound_enemyCharge); // 展開の予告音

        sEnemyShot* pShot = AddShot(pSet,
            40.0 + GetRand(400),                        // x = 40..440(GetRand(400)は0..400の401種に注意)
            90.0 + GetRand(60),                         // y = 90..150
            DX_PI / 2.0,
            0.0,                                        // speedは未使用(移動は直接加算)
            img_enemyShotLargeBall[8]);                 // 大玉:橙 = 砂煙
        pShot->param_i[0] = SHOT_ROLE_CLOUD;
        pShot->param_d[0] = GetRand(628) / 100.0;       // 揺れ位相 0..6.28[rad]
        pShot->param_d[1] = 0.25 + GetRand(20) / 100.0; // 揺れ幅 0.25..0.45
        pShot->param_d[2] = 0.50 + GetRand(20) / 100.0; // 下降速度 0.50..0.70

        if (pSet->count == 42) PlayShotSound(sound_enemyShot_heavy); // 煙の完成
    }

    // 抜き撃ち: 煙が完成してからの間、30フレームおきに1発
    if (pSet->count >= 60 && pSet->count <= 240 && pSet->count % 30 == 0) {
        // 発射元にできる砂煙弾(画面下部すぎない位置)を数える
        int n = 0;
        for (sEnemyShot* p = pSet->pEnemyShotHead->next; p != pSet->pEnemyShotHead; p = p->next) {
            if (p->param_i[0] == SHOT_ROLE_CLOUD && p->y <= 340.0) n++;
        }
        if (n > 0) {
            int pick = GetRand(n - 1); // n個の中から1つ → GetRand(n-1) で 0..n-1
            int idx = 0;
            sEnemyShot* pFrom = pSet->pEnemyShotHead->next;
            while (pFrom != pSet->pEnemyShotHead) {
                if (pFrom->param_i[0] == SHOT_ROLE_CLOUD && pFrom->y <= 340.0) {
                    if (idx == pick) break;
                    idx++;
                }
                pFrom = pFrom->next;
            }
            if (pFrom != pSet->pEnemyShotHead) {
                // 砂煙の中からプレイヤーへ向けた高速弾(音も回避の手がかりになる)
                double aim = atan2(player.y - pFrom->y, player.x - pFrom->x);
                sEnemyShot* pShot = AddShot(pSet, pFrom->x, pFrom->y, aim,
                    5.5 + GetRand(100) / 100.0, // 速さ 5.5〜6.5
                    img_enemyShotScale[1]);     // 鱗弾:黄 = 砂粒
                pShot->param_i[0] = SHOT_ROLE_SNEAK;
                PlayShotSound(sound_enemyShot_light);
            }
        }
    }

    // 移動: 煙弾はゆっくり下降+サイン波で揺れる / 抜き撃ちは直進
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == SHOT_ROLE_CLOUD) {
            pShot->x += pShot->param_d[1] * sin(pShot->count * 0.045 + pShot->param_d[0]);
            pShot->y += pShot->param_d[2];
        }
        else {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// --------------------------------------------------------------------------
// WaveC「砂の帳」: 画面幅いっぱいの鱗弾の壁を3列、上から降らせる。
//                  壁には幅130pxの隙間が1つあり、その位置がサイン波で左右に移動する。
//   set->param_d[0] : 隙間の揺れ位相(セット生成時にランダム決定)
static void ShotCurtain(sEnemyShotSet* pSet)
{
    // 3列: count 0 / 45 / 90 に出現(上端の見えない位置から降りてくる)
    if (pSet->count <= 90 && pSet->count % 45 == 0) {
        PlayShotSound(sound_enemyShot_extreme);

        double gap = 240.0 + 120.0 * sin(pSet->count * 0.022 + pSet->param_d[0]);
        for (int i = 0; i < 20*2; i++) {
            double x = 12.0 + 24.0 * i/2;
            if (fabs(x - gap) <= 65.0) continue; // 隙間(幅130px)は弾を置かない
            sEnemyShot* pShot = AddShot(pSet, x, -5.0, DX_PI / 2.0, 2.5, img_enemyShotScale[1]);
            pShot->param_i[0] = SHOT_ROLE_CURTAIN;
        }
    }

    // 移動(直進)
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// --------------------------------------------------------------------------
// 敵本体: 砂かけ婆
//  ・1サイクル360フレームで WaveA → WaveB → WaveC → フィナーレ を繰り返す
//  ・ふらふらと左右に揺れながら移動する(扇の発射位置が自然にブレる)
void EnemyPat_SunakakeBaBa_Zai()
{
    // 初期化(HPは200から変更しないこと)
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200;
    }

    // ふらふらした動き(横: 周期360フレーム / 縦: 周期90フレーム)
    enemy.x = 240.0 + 150.0 * sin((count - 1) * 2.0 * DX_PI / 360.0);
    enemy.y = 50.0 + 10.0 * sin((count - 1) * 2.0 * DX_PI / 90.0);

    int phase = (count - 1) % 360;
    sEnemyShotSet* pSet;

    switch (phase) {
    case 0: // WaveA「ひと撒き」: 照準5way×4回・扇の全角24°
        pSet = CreateShotSet(ShotSpray, 220);
        pSet->param_i[0] = 5;   // way数
        pSet->param_i[1] = 4;   // 扇の回数
        pSet->param_i[2] = 24;  // 発射間隔
        pSet->param_d[0] = 24.0 / 180.0 * DX_PI;
        break;

    case 90: // WaveB「砂煙」: 予告音 → 大玉8個の煙 → 煙からの抜き撃ち
        CreateShotSet(ShotCloud, 850);
        break;

    case 210: // WaveC「砂の帳」: 隙間が移動する壁×3列
        pSet = CreateShotSet(ShotCurtain, 320);
        pSet->param_d[0] = GetRand(628) / 100.0; // 隙間の揺れ位相 0..6.28[rad]
        break;

    case 330: // フィナーレ: 7way・全角30°の大扇ひと撒き
        pSet = CreateShotSet(ShotSpray, 220);
        pSet->param_i[0] = 7;   // way数
        pSet->param_i[1] = 1;   // 扇の回数
        pSet->param_i[2] = 24;  // 発射間隔(1回のみなので実質不使用)
        pSet->param_d[0] = 30.0 / 180.0 * DX_PI;
        break;
    }
}

// ==========================================================================
//  【数値調整の目安】
//    ・難しくする: param_i[0](way数)を増やす / param_i[2](間隔)を減らす /
//      抜き撃ちの間隔(count % 30)を細くする / 帳の隙間(65.0)を狭くする
//    ・易しくする: その逆。重力(0.04)を強めると砂が「降りかかる」感じが増す
//    ・弾種・色の変更例: 砂粒を菱形弾(img_enemyShotDiamond[1])にすると
//      ザラつき感が増す。砂煙を中楕円弾(img_enemyShotMediumOval[8])にすると
//      細かい煙になるが視認性は下がる
// ==========================================================================