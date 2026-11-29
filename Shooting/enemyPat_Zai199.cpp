// enemyPat_karakusa.cpp
//
// 弾幕『唐草弾・蔓渦(つるうず)』――唐草模様をモチーフにした弾幕パターン
//
// ▼ 構成(すべて既存の汎用弾の組み合わせで表現。新規素材は不要)
//   蔦(つる) : 緑の小玉。「仮想ペン」がS字波に沿って降下しながら弾を落とす。
//               落とされた弾はすべて同じゆるい速度で下へ流れるため、描かれた
//               S字曲線が巻物のように丸ごと下へスクロールする。
//               位相180°ずらした2本で植え、唐草特有の絡み合いを作る。
//   葉       : シアンの中玉。蔓のペンが進行方向の左右対称の位置にペアで落とす。
//   巻きひげ : 白の小玉。仮想ペンが減速しながら旋回して渦を点描し、
//               30frame溜めてから「開花」して渦の玉が一斉に外へ飛び散る。
//               巻く方向は左右対称かつvolleyごとに交互(蔓の巻きひげは交互に巻く)。
//   花       : マゼンタの大玉。渦の出発点に置かれ、開花の合図を兼ねてゆっくり流れる。
//
// ▼ 使用した素材(enemyPat_sampleForAI.cpp の一覧から抜粋)
//   弾 : img_enemyShotSmallBall[2](緑=茎)  img_enemyShotSmallBall[6](白=巻きひげ)
//        img_enemyShotMediumBall[3](シアン=葉)
//        img_enemyShotLargeBall[5](マゼンタ=花)
//        ※ 銃弾・鱗弾・菱形弾・中楕円弾・短レーザー・カード弾は、線や渦を
//          「点描」で描き込むこの方式では不要のため不使用。
//   音 : sound_enemyShot_light  … 蔓を植える時
//        sound_enemyCharge      … 渦が溜まって開花を待つ時(予告)
//        sound_enemyShot_medium … 開花の時
//
// ▼ 仕様上の注意(本ファイル内では行わないこと)
//   - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントは
//     メインルーチン側で行われる
//   - 画面外へ出た弾の消去もメインルーチン側で行われる(margin=20)
//   - GetRand(x) は 0〜x の x+1 種類を返す。範囲をずらす場合は
//     「GetRand(2*r) - r」の形で呼ぶ(例: GetRand(4)-2 で -2〜+2)
//
// ▼ 適用方法
//   このファイルをプロジェクトに追加し、他の敵パターンと同じ要領で
//   EnemyPat_Karakusa_Zai() を呼び出してください。乱数はリプレイのseedで再現できます。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

//----------------------------------------------------------------
// 弾を生成してセットの弾リストの末尾に繋ぐ(リンク操作はサンプル準拠)
//----------------------------------------------------------------
static sEnemyShot* CreateShot(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

//----------------------------------------------------------------
// 弾セットを生成して敵弾セットのリストの末尾に繋ぐ(リンク操作はサンプル準拠)
//----------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(void (*patternFunc)(sEnemyShotSet*), double x, double y)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

//----------------------------------------------------------------
// 唐草の「蔓」: ペンがS字を描いて降下し、茎(緑小玉)と葉(シアン中玉)を落とす
//   pEnemyShotSet->param_d[0] : S字の位相(もう1本の蔓とπずらして絡み合わせる)
//----------------------------------------------------------------
static void ShotKarakusaVine(sEnemyShotSet* pEnemyShotSet)
{
    const double SCROLL_SPD = 0.9;                    // 描いた模様全体が流れる速さ
    const double PEN_SPD = 2.0*2;                    // ペンの移動速度
    const double AMP = 35.0 * DX_PI / 180.0*2;   // S字の振れ幅
    const double PERIOD = 120.0;                  // S字の周期(frame)
    const int    DRAW_END = 240;                    // ペンが描画をやめるフレーム(画面下端付近)
    const double LEAF_OFF = 16.0;                   // 茎から葉までのオフセット距離

    // --- ペンを進める(下向き基準で左右に揺れるS字波に沿う) ---
    double dir = DX_PI / 2.0
        + AMP * sin(2.0 * DX_PI * pEnemyShotSet->count / PERIOD + pEnemyShotSet->param_d[0]);

    if (pEnemyShotSet->count < DRAW_END) {
        pEnemyShotSet->x += PEN_SPD * cos(dir);
        pEnemyShotSet->y += PEN_SPD * sin(dir);

        // 茎: 2frameごとに緑小玉を落とす(±2pxの揺らぎで手描き感を出す)
        if (pEnemyShotSet->count % 2 == 0) {
            sEnemyShot* pEnemyShot = CreateShot(pEnemyShotSet);
            pEnemyShot->x = pEnemyShotSet->x + (GetRand(4) - 2)*2;  // GetRand(4)=0〜4 → -2〜+2
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = SCROLL_SPD;
            pEnemyShot->kind = img_enemyShotSmallBall[2];          // 緑小玉 = 茎
        }

        // 葉: 20frameごとに進行方向の左右対称の位置へシアン中玉のペアを落とす
        if (pEnemyShotSet->count % 20 == 0) {
            for (int side = -1; side <= 1; side += 2) {
                sEnemyShot* pEnemyShot = CreateShot(pEnemyShotSet);
                pEnemyShot->x = pEnemyShotSet->x + LEAF_OFF * cos(dir + side * DX_PI / 2.0);
                pEnemyShot->y = pEnemyShotSet->y + LEAF_OFF * sin(dir + side * DX_PI / 2.0);
                pEnemyShot->muki = DX_PI / 2.0;
                pEnemyShot->speed = SCROLL_SPD;
                pEnemyShot->kind = img_enemyShotMediumBall[3];     // シアン中玉 = 葉
            }
        }
    }

    // 落とした弾はすべて共通速度で下へ流れる → 描いた模様が丸ごとスクロールする
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

//----------------------------------------------------------------
// 唐草の「巻きひげ」: ペンが減速旋回して白小玉で渦を描き、溜めてから開花する
//   pEnemyShotSet->x, y, muki : ペンの位置と向き(描画中は毎frame旋回・減速)
//   pEnemyShotSet->param_i[0] : 巻く方向 +1/-1(左右で逆向き、volleyごとに交互)
//   pEnemyShotSet->param_i[2] : 自身の左右(+1=右側。効果音を1回だけ鳴らす判定に使用)
//   pEnemyShotSet->param_d[1] : ペンの現在速度(毎frame減衰)
//   pEnemyShotSet->kind       : volley番号
//   弾の param_i[1]==2        : 花(開花の対象外)
//----------------------------------------------------------------
static void ShotKarakusaTendril(sEnemyShotSet* pEnemyShotSet)
{
    const int    CURL_END = 46;                      // 渦を描き終えるフレーム
    const int    BLOOM = CURL_END + 30;           // 開花フレーム(30frame溜める)
    const double TURN = 5.0 * DX_PI / 180.0;     // ペンの1frameあたりの旋回角
    const double DECAY = 0.955;                   // ペン速度の減衰率
    const double DOT_SPD = 0.2;                     // 描画中の渦の玉の流れる速さ
    const double BLOOM_SPD = 2.1;                     // 開花で飛び出す速さ

    // --- 花: 出発点にマゼンタ大玉を置く(開花の合図を兼ねてゆっくり流れる) ---
    if (pEnemyShotSet->count == 0) {
        sEnemyShot* pEnemyShot = CreateShot(pEnemyShotSet);
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = pEnemyShotSet->muki;
        pEnemyShot->speed = 1.0;
        pEnemyShot->kind = img_enemyShotLargeBall[5];  // マゼンタ大玉 = 花
        pEnemyShot->param_i[1] = 2;                          // 花フラグ(開花対象外)
    }

    // --- ペン: 減速しながら旋回し、2frameごとに白小玉を落として渦を点描する ---
    if (pEnemyShotSet->count < CURL_END) {
        pEnemyShotSet->muki += pEnemyShotSet->param_i[0] * TURN;
        pEnemyShotSet->param_d[1] *= DECAY;
        pEnemyShotSet->x += pEnemyShotSet->param_d[1] * cos(pEnemyShotSet->muki);
        pEnemyShotSet->y += pEnemyShotSet->param_d[1] * sin(pEnemyShotSet->muki);

        if (pEnemyShotSet->count % 2 == 0) {
            sEnemyShot* pEnemyShot = CreateShot(pEnemyShotSet);
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            pEnemyShot->muki = DX_PI / 2.0;
            pEnemyShot->speed = DOT_SPD;
            pEnemyShot->kind = img_enemyShotSmallBall[6];       // 白小玉 = 巻きひげ
        }
    }

    // --- 溜め: 開花を待つ30frame(予告音を鳴らす) ---
    if (pEnemyShotSet->count == CURL_END) {
        if (pEnemyShotSet->param_i[2] == 1) {
            StopAndPlaySoundMem(sound_enemyCharge);              // volleyごとに1回
        }
    }

    // --- 開花: 渦の玉がペンの最終位置(渦の中心)から一斉に外へ飛び出す ---
    if (pEnemyShotSet->count == BLOOM) {
        if (pEnemyShotSet->param_i[2] == 1) {
            StopAndPlaySoundMem(sound_enemyShot_medium);         // volleyごとに1回
        }
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[1] == 0) {                        // 巻きひげの玉のみ(花は除く)
                pShot->muki = atan2(pShot->y - pEnemyShotSet->y, pShot->x - pEnemyShotSet->x);
                pShot->speed = BLOOM_SPD;
            }
            pShot = pShot->next;
        }
    }

    // 移動(花は等速直線/渦の玉は描画中ゆっくり流れ、開花後はその方向へ直進)
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

//----------------------------------------------------------------
// 敵本体のパターン: ゆっくり左右に揺れながら、蔓2本と巻きひげを植え続ける
//----------------------------------------------------------------
void EnemyPat_Karakusa_Zai()
{
    static int volley;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        volley = 0;
    }
    else {
        // 480frame周期で±70pxに揺れ、唐草が流れる位置をゆっくり変える
        enemy.x = 240.0 + 70.0 * sin(2.0 * DX_PI * count / 480.0);
    }

    // --- 蔦: 250frameごとに位相180°違いの2本を植える(絡み合う唐草帯) ---
    if (count % 220 == 1) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        for (int i = 0; i < 2; i++) {
            sEnemyShotSet* pEnemyShotSet = CreateShotSet(ShotKarakusaVine, enemy.x, enemy.y + 10.0);
            pEnemyShotSet->param_d[0] = i * DX_PI;   // S字の位相差(0 と π)
        }
    }

    // --- 巻きひげ: 150frameごとに左右1本ずつ、巻く方向はvolleyごとに交互 ---
    if (count % 120 == 1) {
        for (int side = -1; side <= 1; side += 2) {
            sEnemyShotSet* pEnemyShotSet = CreateShotSet(ShotKarakusaTendril,
                enemy.x + side * 95.0 + GetRand(16) - 8, // GetRand(16)=0〜16 → -8〜+8
                enemy.y + 55.0);
            pEnemyShotSet->muki = (side > 0) ? DX_PI * 0.25 : DX_PI * 0.75;   // 外側下向きから巻き始める
            pEnemyShotSet->param_i[0] = -side * ((volley % 2 == 0) ? 1 : -1); // 巻く方向(左右対称&交互)
            pEnemyShotSet->param_i[2] = side;                                 // 効果音判定用(右側=+1)
            pEnemyShotSet->param_d[1] = 4.0;                                  // ペン初速
            pEnemyShotSet->kind = volley;
        }
        volley++;
    }
}