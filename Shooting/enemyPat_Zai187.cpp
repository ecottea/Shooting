//============================================================================
//  爆符「バス・ガス爆発」  ―― 早口言葉モチーフの弾幕パターン
//----------------------------------------------------------------------------
//  【構成】 全4幕・約17秒(60fps想定)。バスや炎の専用素材は使わず、
//           既存の敵弾の「配置・色・動き」の組み合わせだけで表現する。
//
//    第1幕 バス到着(〜129F)    大玉2段x5列の車体+中玉の窓+菱形弾4個が円軌道する
//                              車輪でバスを構築。画面左から滑り込んで中央上段に駐車。
//                              車体両端の大玉は黄⇔橙の色替え点滅で方向指示器を表現。
//    第2幕 ガス漏れ(241F〜)    車体下部から白い中楕円弾(ガス)が24F間隔x8波で噴出。
//                              サイン波で揺らぎながら減速し、画面中央で停滞すると
//                              白⇔赤の点滅で危険を予告。うち6発は手前に残す(ラッシュ組)。
//    第3幕 誘爆(540F〜)        車輪が高速回転して火花を散らし、車体・窓・車輪を一斉に
//                              自機狙いで撃ち出してバスは崩壊。爆心からは抜け道つきの
//                              衝撃波リング3波。ガスは10F間隔の時差着火で6way誘爆していく。
//    第4幕 早口ラッシュ(600F〜) 残存ガス6発が「バ・ス・ガ・ス…」の拍で順番に8way爆発。
//                              拍間隔は34→30→26→22→18→14Fと加速(早口=巻き舌表現)で、
//                              放射の基準角も拍が速くなるほど大きく回転する。
//                              最後の「爆発!」でバス跡から自機狙い5way x3波のフィナーレ。
//
//  【素材選定】 enemyPat_sampleForAI.cpp の一覧から抜粋して使用
//    弾種   : 大玉(車体) / 中玉(窓・フィナーレ) / 菱形弾(車輪) /
//             中楕円弾(ガス・火の玉) / 小玉(火花・衝撃波)
//             ※ 銃弾・鱗弾・短レーザーは本パターンでは不使用
//    色     : 0赤(火花・ガス点滅) 1黄(方向指示器・衝撃波) 3シアン(窓)
//             5マゼンタ(車輪) 6白(ガス) 8橙(車体・火の玉)
//             ※ 7黒は背景に埋もれて視認できないため不使用
//    効果音 : sound_enemyShot_light(ガス噴出・着火の連打音) / _medium(バス崩壊) /
//             _heavy(衝撃波) / _extreme(フィナーレ) / sound_enemyCharge(着火予告)
//
//  【仕様メモ】
//    - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと、
//      画面外の弾の消去はメインルーチン側で行われる前提。本ファイルでは行わない。
//    - GetRand(x) は 0〜x の x+1 種類の整数を返す。±a の乱数は GetRand(2*a)-a で作る。
//    - 弾を自前で消去できないため、役目を終えた弾はすべて画面外へ飛び去る設計。
//      (バス部品は発射、ガスは火の玉に変化して飛散、リングはそのまま拡散)
//    - 駐車中のバス部品は自前では消せないため、すべての弾の中心を常に画面内に
//      収めて生成し、メイン側の画面外消去で即座に消されないようにしている。
//============================================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

//----------------------------------------------------------------------------
// 定数
//----------------------------------------------------------------------------
static const double BUS_START_X = 86.0;    // 登場時のバス中心X(左端の車体弾が画面内に収まる位置)
static const double BUS_X = 240.0;   // 駐車位置(画面中央)
static const double BUS_Y = 130.0;   // バス中心Y
static const double BUS_SLIDE_SPD = 1.2;     // 登場時の移動速度(px/frame)

static const int    BUS_FIRE_FRAME = 540;     // バス崩壊フレーム(バスセット基準)
static const int    GAS_SET_FRAME = 241;     // ガスセット生成フレーム(全体count)
static const int    RING_SET_FRAME = 541;     // 衝撃波セット生成フレーム(全体count)

// 弾の役割 (sEnemyShot::param_i[0])
static const int ROLE_BODY_TOP = 0;           // 車体上段(屋根)
static const int ROLE_BODY_LOW = 1;           // 車体下段
static const int ROLE_WINDOW = 2;           // 窓
static const int ROLE_WHEEL = 3;           // 車輪
static const int ROLE_GAS_A = 4;           // ガス(誘爆チェーン組)
static const int ROLE_GAS_B = 5;           // ガス(早口ラッシュ用の残存組)
static const int ROLE_FREE = 6;           // 自由飛行(火花・衝撃波・フィナーレ)

//----------------------------------------------------------------------------
// ヘルパー
//----------------------------------------------------------------------------
// 弾をリスト末尾へ追加(リンク方式は enemyPat_sampleForAI.cpp と同じ)
static sEnemyShot* AddShot(sEnemyShotSet* pSet)
{
    sEnemyShot* p = new sEnemyShot;
    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// 等速直進する自由飛行弾を追加(火花・リング・フィナーレ用)
static void AddFreeShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int img)
{
    sEnemyShot* p = AddShot(pSet);
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = img;
    p->param_i[0] = ROLE_FREE;
    p->param_i[2] = 1;    // 発射済み扱い
}

// 弾幕セット生成(enemyPat_sampleForAI.cpp のリンク方式と同じ)
static void CreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y)
{
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = 0.0;
    pSet->kind = 0;
    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
}

// ガス弾の着火: 自身は橙の火の玉に変化して飛び、周囲に火花を放射する
// ways = 放射方向数(誘爆チェーンは6way、早口ラッシュは8way)
static void IgniteGas(sEnemyShotSet* pSet, sEnemyShot* pGas, int ways)
{
    // 放射の基準角は着火のたびに回転。拍が加速するラッシュほど回転量も大きい
    double base = pSet->param_d[0];
    pSet->param_d[0] += (ways >= 8) ? 0.45 : 0.30;

    // 着火音(連鎖のリズム音)
    if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
    PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

    // ガス弾そのものがオレンジの火の玉になって飛ぶ(消去不可なので変化で表現)
    pGas->param_i[1] = 1;                        // 着火済み
    pGas->kind = img_enemyShotMediumOval[8];     // 白→橙
    pGas->muki = base;
    pGas->speed = 3.4 + GetRand(60) / 100.0;

    // 残りの方向に火花(小玉・赤)を放射 → ways-way の放射爆発
    for (int k = 1; k < ways; k++) {
        double a = base + k * (DX_PI * 2.0 / ways);
        AddFreeShot(pSet, pGas->x, pGas->y, a, 2.4 + GetRand(80) / 100.0, img_enemyShotSmallBall[0]);
    }
}

//----------------------------------------------------------------------------
// 第1〜3幕: バスの構築・登場・駐車・崩壊
// セット状態: param_d[5] = 車輪の積算回転角
//----------------------------------------------------------------------------
static void ShotSetBus(sEnemyShotSet* pSet)
{
    // ---- 車体・窓・車輪の構築(初回フレーム) ----
    if (pSet->count == 0) {
        static const double ox[5] = { -56.0, -28.0, 0.0, 28.0, 56.0 };
        // 車体: 大玉(橙) 2段x5列
        for (int row = 0; row < 2; row++) {
            double oy = (row == 0) ? -26.0 : 10.0;
            for (int i = 0; i < 5; i++) {
                sEnemyShot* p = AddShot(pSet);
                p->kind = img_enemyShotLargeBall[8];
                p->param_i[0] = (row == 0) ? ROLE_BODY_TOP : ROLE_BODY_LOW;
                p->param_i[2] = 0;              // 未発射
                p->param_d[0] = ox[i];          // バス中心からのオフセットX
                p->param_d[1] = oy;             // 同Y
                if (row == 0 && (i == 0 || i == 4)) {
                    p->param_i[1] = (i == 0) ? 1 : 2;   // 1:左方向指示器 2:右方向指示器
                }
            }
        }
        // 窓: 中玉(シアン) 4枚
        for (int i = 0; i < 4; i++) {
            sEnemyShot* p = AddShot(pSet);
            p->kind = img_enemyShotMediumBall[3];
            p->param_i[0] = ROLE_WINDOW;
            p->param_i[2] = 0;
            p->param_d[0] = ox[i] + 14.0;       // -42,-14,14,42
            p->param_d[1] = -8.0;
        }
        // 車輪: 菱形弾(マゼンタ) 各4個が円軌道して自転を表現
        for (int w = 0; w < 2; w++) {
            for (int k = 0; k < 4; k++) {
                sEnemyShot* p = AddShot(pSet);
                p->kind = img_enemyShotDiamond[5];
                p->param_i[0] = ROLE_WHEEL;
                p->param_i[2] = 0;
                p->param_d[0] = (w == 0) ? -40.0 : 40.0;   // 車輪中心(バス中心基準)
                p->param_d[1] = 34.0;
                p->param_d[2] = 11.0;                      // 軌道半径
                p->param_d[3] = k * (DX_PI / 2.0);         // 軌道位相
            }
        }
    }

    // ---- 発火フレーム: バス部品を一斉に撃ち出して崩壊させる ----
    if (pSet->count == BUS_FIRE_FRAME) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        double wheelAng = pSet->param_d[5];     // 車輪の現在回転角
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[2] == 0) {       // 未発射のバス部品のみ
                if (pShot->param_i[0] == ROLE_WHEEL) {
                    pShot->muki = pShot->param_d[3] + wheelAng;    // 軌道の外側へ飛ぶ
                    pShot->speed = 4.2;
                }
                else if (pShot->param_i[0] == ROLE_WINDOW) {
                    double aim = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->muki = aim + (GetRand(30) - 15) / 180.0 * DX_PI;   // ±15°に散らす
                    pShot->speed = 3.8;
                }
                else {                          // 車体
                    double aim = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->muki = aim;
                    pShot->speed = 2.7 + GetRand(60) / 100.0;              // 爆散感を出す速度差
                }
                pShot->param_i[2] = 1;          // 発射済み → 以降は自由飛行
            }
            pShot = pShot->next;
        }
    }

    // ---- バスの現在位置(登場→駐車、微かなアイドリング振動) ----
    double busX = pSet->x + pSet->count * BUS_SLIDE_SPD;
    if (busX > BUS_X) busX = BUS_X;
    double busY = pSet->y + sin(pSet->count * 0.05) * 2.0;

    // ---- 発火直前: 車輪が高速回転して火花を散らす(点火プラグ) ----
    double wheelMult = 1.0;
    if (pSet->count >= 500 && pSet->count < BUS_FIRE_FRAME) wheelMult = 3.0;
    if (wheelMult > 1.0 && pSet->count % 4 == 0) {
        for (int w = 0; w < 2; w++) {
            double wx = busX + ((w == 0) ? -40.0 : 40.0);
            double wy = busY + 34.0;
            // GetRand(628)/100.0 → 0〜6.28rad の全方向火花
            AddFreeShot(pSet, wx, wy, GetRand(628) / 100.0, 1.5 + GetRand(150) / 100.0,
                img_enemyShotSmallBall[0]);
        }
    }
    pSet->param_d[5] += 0.11 * wheelMult;       // 車輪回転角の積算

    // ---- 移動 ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[2] == 1) {
            // 発射済み(火花含む): 自由飛行
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else if (pShot->param_i[0] == ROLE_WHEEL) {
            // 車輪: 円軌道で自転を表現
            double ang = pShot->param_d[3] + pSet->param_d[5];
            pShot->x = busX + pShot->param_d[0] + cos(ang) * pShot->param_d[2];
            pShot->y = busY + pShot->param_d[1] + sin(ang) * pShot->param_d[2];
            pShot->muki = ang + DX_PI / 2;
        }
        else {
            // 車体・窓: バスに固定
            pShot->x = busX + pShot->param_d[0];
            pShot->y = busY + pShot->param_d[1];
            // 方向指示器: 左右交互に黄⇔橙で点滅
            if (pShot->param_i[1] == 1) pShot->kind = (pSet->count / 16 % 2 == 0) ? img_enemyShotLargeBall[1] : img_enemyShotLargeBall[8];
            if (pShot->param_i[1] == 2) pShot->kind = (pSet->count / 16 % 2 == 0) ? img_enemyShotLargeBall[8] : img_enemyShotLargeBall[1];
        }
        pShot = pShot->next;
    }
}

//----------------------------------------------------------------------------
// 第2〜4幕: ガス漏れ → 誘爆チェーン → 早口ラッシュ → フィナーレ
// セット状態: param_d[0]=放射基準角  param_i[3]=ラッシュのカーソル
//             param_i[4]=次の拍     param_i[6]=現在の拍間隔
//             param_i[8]=フィナーレ済み波数  param_i[9]=フィナーレ開始フレーム
//----------------------------------------------------------------------------
static void ShotSetGas(sEnemyShotSet* pSet)
{
    // ---- セット状態の初期化 ----
    if (pSet->count == 0) {
        pSet->param_d[0] = 0.0;
        pSet->param_i[3] = 0;
        pSet->param_i[4] = 600;     // 最初のラッシュ拍
        pSet->param_i[6] = 34;      // 初期拍間隔
        pSet->param_i[8] = 0;
        pSet->param_i[9] = 0;
    }

    // ---- ガス噴出: 24F間隔 x 8波 x 3発 ----
    //      波0〜5(18発)は誘爆チェーン組、波6〜7(6発)は手前に残るラッシュ組
    if (pSet->count <= 168 && pSet->count % 24 == 0) {
        int wave = pSet->count / 24;                    // 0〜7
        bool isB = (wave >= 6);
        for (int j = 0; j < 3; j++) {
            sEnemyShot* p = AddShot(pSet);
            p->kind = img_enemyShotMediumOval[6];       // 白: ガス
            p->param_i[0] = isB ? ROLE_GAS_B : ROLE_GAS_A;
            p->param_i[1] = 0;                          // 未着火
            if (isB) {
                p->x = pSet->x + GetRand(320) - 160;    // -160〜+160 に広く散らす
                p->param_i[2] = 150 + GetRand(30);      // 減速停止フレーム(長め=手前まで流れる)
                p->param_d[0] = 1.3 + GetRand(40) / 100.0;
            }
            else {
                p->x = pSet->x + GetRand(112) - 56;     // バスの真下 -56〜+56
                p->param_i[2] = 110 + GetRand(30);
                p->param_d[0] = 1.3 + GetRand(50) / 100.0;
                int idx = wave * 3 + j;                 // 0〜17
                p->param_i[3] = 320 + idx * 10;         // 着火フレーム(時差誘爆のスケジュール)
            }
            p->y = pSet->y + GetRand(10);
            p->param_d[1] = 0.25 + GetRand(20) / 100.0; // 揺らぎ振幅(rad)
            p->param_d[2] = 0.05 + GetRand(4) / 100.0;  // 揺らぎ周波数
            p->param_d[3] = GetRand(628) / 100.0;       // 揺らぎ位相
            p->speed = p->param_d[0];
            p->muki = DX_PI / 2.0;                      // まずは下方向へ
        }
        // 噴出音(1波おき)
        if (wave % 2 == 0) {
            if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
            PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        }
    }

    // ---- 着火予告音(誘爆チェーンの直前) ----
    if (pSet->count == 280) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    // ---- 誘爆チェーン(グループA): 10F間隔で1個ずつ時差着火、6way誘爆 ----
    if (pSet->count >= 320 && pSet->count <= 500) {
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == ROLE_GAS_A && pShot->param_i[1] == 0 &&
                pSet->count >= pShot->param_i[3]) {
                IgniteGas(pSet, pShot, 6*3);
                break;                          // 1フレーム1着火
            }
            pShot = pShot->next;
        }
    }

    // ---- 早口ラッシュ(グループB): 拍間隔を詰めながら8way爆発(巻き舌表現) ----
    if (pSet->count >= 600 && pSet->param_i[3] < 6 && pSet->count >= pSet->param_i[4]) {
        // 残存ガスは生成順に並んでいるので「先頭の未着火」を順番に爆発させる
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == ROLE_GAS_B && pShot->param_i[1] == 0) {
                IgniteGas(pSet, pShot, 8*3);
                pSet->param_i[3]++;             // 爆発済み数
                pSet->param_i[6] -= 4;          // 早口アクセル: 拍間隔を詰める
                if (pSet->param_i[6] < 10) pSet->param_i[6] = 10;
                pSet->param_i[4] += pSet->param_i[6];
                if (pSet->param_i[3] == 6) {
                    pSet->param_i[9] = pSet->param_i[4] + 40;   // 一拍置いてフィナーレ
                }
                break;
            }
            pShot = pShot->next;
        }
    }

    // ---- フィナーレ「爆発!」: バス跡から自機狙い5way x 3波 ----
    if (pSet->param_i[9] > 0 && pSet->param_i[8] < 3 &&
        pSet->count >= pSet->param_i[9] + pSet->param_i[8] * 8) {
        if (pSet->param_i[8] == 0) {
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        }
        double aim = atan2(player.y - BUS_Y, player.x - BUS_X);
        for (int k = -2*5; k <= 2*5; k++) {
            AddFreeShot(pSet, BUS_X, BUS_Y, aim + k * 0.13, 4.2, img_enemyShotMediumBall[8]);
        }
        pSet->param_i[8]++;
    }

    // ---- 移動 ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if ((pShot->param_i[0] == ROLE_GAS_A || pShot->param_i[0] == ROLE_GAS_B) &&
            pShot->param_i[1] == 0) {
            // 未着火ガス: 減速しながら揺らいで漂い、停滞したら白⇔赤で点滅して危険予告
            double t = (double)pShot->count;
            double sp = pShot->param_d[0];
            if (t < (double)pShot->param_i[2]) sp *= 1.0 - t / (double)pShot->param_i[2];
            else                               sp = 0.0;
            pShot->speed = sp;
            pShot->muki = DX_PI / 2.0 + sin(t * pShot->param_d[2] + pShot->param_d[3]) * pShot->param_d[1];
            if (t >= (double)pShot->param_i[2]) {
                pShot->kind = ((int)t / 12 % 2 == 0) ? img_enemyShotMediumOval[0]    // 赤
                    : img_enemyShotMediumOval[6];   // 白
            }
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

//----------------------------------------------------------------------------
// 第3幕: 衝撃波リング(同心円3波・速度差あり・抜け道つき)
//----------------------------------------------------------------------------
static void ShotSetRings(sEnemyShotSet* pSet)
{
    // ---- 16F間隔で3波の衝撃波。各リングに2箇所の抜け道(2スロット分の隙間) ----
    if (pSet->count <= 32 && pSet->count % 16 == 0) {
        int wave = pSet->count / 16;            // 0〜2
        double speed = 3.4 - 0.6 * wave;        // 3.4 / 2.8 / 2.2
        int gap1 = GetRand(24);
        int gap2 = GetRand(24);                 // 抜け道の位置は毎回ランダム
        for (int k = 0; k < 24; k++) {
            if (k == gap1 || k == (gap1 + 1) % 24 || k == gap2 || k == (gap2 + 1) % 24) continue;
            AddFreeShot(pSet, pSet->x, pSet->y, k * (DX_PI * 2.0 / 24.0), speed,
                img_enemyShotSmallBall[1]);
        }
        if (wave == 0) {
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
        }
    }

    // ---- 移動(全弾等速直進) ----
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

//----------------------------------------------------------------------------
// 敵本体のパターン: 爆符「バス・ガス爆発」
//----------------------------------------------------------------------------
void EnemyPat_BasuGasuBakuhatsu_Zai()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 300; // 200から変更しないこと
    }

    // 本体は上空で微かに浮遊。バス・ガス・爆発の演出はすべて敵弾で構築する
    enemy.x = 240.0 + sin(count * 0.02) * 8.0;
    enemy.y = 40.0 + sin(count * 0.031) * 4.0;

    // ---- 弾幕セットの生成スケジュール ----
    if (count%600 == 1) {
        CreateShotSet(ShotSetBus, BUS_START_X, BUS_Y);    // バス(左から滑り入れ)
    }
    if (count%600 == GAS_SET_FRAME) {
        CreateShotSet(ShotSetGas, BUS_X, 172.0);          // ガス(駐車したバスの真下から噴出)
    }
    if (count%600 == RING_SET_FRAME) {
        CreateShotSet(ShotSetRings, BUS_X, BUS_Y);        // 衝撃波(バス駐車位置=爆心)
    }
}
