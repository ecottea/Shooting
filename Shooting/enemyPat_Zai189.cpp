// ============================================================
//  ブーバ/キキ効果モチーフ弾幕  enemyPat_boubaKiki.cpp
// ------------------------------------------------------------
//  音の印象(ブーバ=丸く柔らかい / キキ=鋭い)を弾の「動きの文法」に
//  翻訳したボス弾幕。専用素材は使わず、既存の弾の種類・色・挙動の
//  組み合わせだけで表現する。
//
//  【動きの文法】
//    ブーバ: 丸い弾 / 曲線 / 発射→減速→漂う(瞬間加速禁止) / レガート / 暖色
//    キキ  : 鋭い弾 / 直線と折れ線 / 静止→猛烈に加速 / 30度刻みの階段回転 /
//            休符入りのスタッカート / 寒色
//
//  【構成】 EnemyPat_BoubaKikiEffect_Zai() 1体をHP段階で3形態に分割して実装
//    第1形態(ブーバ) HP>130:
//      ・泡泡・分裂培養      大玉→中玉→小玉へ細胞分裂のように増える
//      ・うねり・アメーバの壁 中楕円弾の帯がサイン波でうねりながら降下
//      ・円音「ブブブ・ブロッサム」 24弾の花弁が3拍でゆっくり咲く
//    第2形態(キキ) HP>60:
//      ・稲妻・キキッとジグザグ 銃弾4セグメントの「く」の字連結
//      ・破片・グラスシャワー   菱形弾が壁で1回だけ鋭く反射して加速
//      ・鋭音「キキキ・スタッカート」 レーザー予告→一斉発射→階段回転
//    第3形態(共通) HP<=60:
//      ・同じ間隔・同じ弾数のリングを中玉(ブーバ文法)と菱形弾(キキ文法)
//        で交互に撃ち分け、知覚の切り替わりそのものを体感させる
//
//  【素材の選定】 enemyPat_sampleForAI.cpp の素材一覧より抜粋
//    弾種: ブーバ=大玉/中玉/小玉/中楕円弾(丸系のみ、鋭い形は使わない)
//          キキ  =銃弾/菱形弾/短レーザー(細身・角系のみ、丸弾は使わない)
//          鱗弾は中間的な形でどちらの文法にも属さないため不使用
//    色  : ブーバ=1黄/8橙(暖色)+5マゼンタ(花弁)
//          キキ  =3シアン/6白(電子感)+5マゼンタ(レーザー)
//    音  : ブーバ=light/medium(柔らかい音)
//          キキ  =heavy/extreme(鋭い音)
//          予告  =sound_enemyCharge(形態転換とレーザー予告)
//
//  【仕様上の注意】
//    ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//      画面外の弾の消去はメインルーチンが行うため、本ファイルでは行わない。
//      (独自消滅である「泡の分裂で親弾が消える」処理のみ delete を行う)
//    ・GetRand(x) は 0〜x の x+1 種類の整数を返す。
//      例: GetRand(4) は 0〜4 の5値 → 配列番号に使う場合は要素数5が必要
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 補助: 敵弾セットを1つ作ってグローバルリストに繋ぐ
// (enemyPat_sampleForAI.cpp の生成手順と同じ)
// ------------------------------------------------------------
static sEnemyShotSet* SpawnShotSet(sEnemyShotSet::PatternFunc func,
    double x, double y, double muki, int kind)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// ------------------------------------------------------------
// 補助: 敵弾を1つ作ってセットのリスト末尾に繋ぐ
// ------------------------------------------------------------
static sEnemyShot* SpawnShot(sEnemyShotSet* pSet, double x, double y,
    double muki, double speed, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pSet->pEnemyShotHead->prev;
    pEnemyShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pEnemyShot;
    pSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// ------------------------------------------------------------
// 補助: 弾をリストから切り離して解放
// (画面外消去はメインルーチン担当。ここでは分裂時の親弾消滅にのみ使用)
// ------------------------------------------------------------
static void DeleteShot(sEnemyShot* pShot)
{
    pShot->prev->next = pShot->next;
    pShot->next->prev = pShot->prev;
    delete pShot;
}

// ------------------------------------------------------------
// 補助: 効果音を鳴らす(鳴っていたら止めてから再生=サンプル準拠)
// ------------------------------------------------------------
static void PlayShotSound(int handle, int playType)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, playType);
}

// ============================================================
//  【ブーバ1】泡泡・分裂培養
//  大玉→中玉→小玉へと細胞分裂のように増える。全弾ゆっくり漂う。
//  param_i[0]=世代(0:大 1:中 2:小) / param_i[1]=分裂までのフレーム
//  param_d[0]=ふわふわ揺れの位相
// ============================================================
static void ShotBoubaDivision(sEnemyShotSet* pSet)
{
    // 生成フレーム: プレイヤー方向へ大玉(橙)を「ぷくっと」1つ射出
    if (pSet->count == 0) {
        sEnemyShot* p = SpawnShot(pSet, pSet->x, pSet->y, pSet->muki, 1.2,
            img_enemyShotLargeBall[8]);
        p->param_i[0] = 0;                    // 世代0: 大玉
        p->param_i[1] = 90;                   // 90フレーム後に分裂
        p->param_d[0] = GetRand(628) / 100.0; // 揺れの位相 0〜6.28
        PlayShotSound(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next; // 親は消えるので先に保存

        // ブーバ文法: 減速して漂う(瞬間加速はしない)+微小な揺れ
        // (小玉は減速させず等速で画面外へ流す)
        if (pShot->param_i[0] < 2 && pShot->speed > 0.45) pShot->speed *= 0.97;
        pShot->x += pShot->speed * cos(pShot->muki)
            + 0.25 * sin(pShot->count * 0.08 + pShot->param_d[0]);
        pShot->y += pShot->speed * sin(pShot->muki);

        // 一定時刻で「ぷちっ」と4分裂(親は消滅)
        if (pShot->param_i[0] < 2 && pShot->count >= pShot->param_i[1]) {
            double px = pShot->x, py = pShot->y;
            double base = pShot->muki + (GetRand(60) - 30) / 180.0 * DX_PI;
            for (int k = 0; k < 4; k++) {
                if (pShot->param_i[0] == 0) {
                    // 大玉→中玉(黄)
                    sEnemyShot* pChild = SpawnShot(pSet, px, py,
                        base + k * DX_PI / 2, 1.0, img_enemyShotMediumBall[1]);
                    pChild->param_i[0] = 1;
                    pChild->param_i[1] = 60;
                    pChild->param_d[0] = GetRand(628) / 100.0;
                }
                else {
                    // 中玉→小玉(橙) これ以上は分裂しない
                    sEnemyShot* pChild = SpawnShot(pSet, px, py,
                        base + k * DX_PI / 2, 1.7, img_enemyShotSmallBall[8]);
                    pChild->param_i[0] = 2;
                    pChild->param_i[1] = 0;
                    pChild->param_d[0] = GetRand(628) / 100.0;
                }
            }
            DeleteShot(pShot);
        }
        pShot = pNext;
    }
}

// ============================================================
//  【ブーバ2】うねり・アメーバの壁
//  中楕円弾の帯がサイン波でうねりながら降りてくる。
//  各帯には必ず3連続分の「丸い抜け穴」をあける。
//  param_d[0]=揺れの基準x / param_d[1]=揺れの位相
// ============================================================
static void ShotBoubaWave(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        int color = (pSet->kind % 2 == 0) ? 1 : 8; // 黄⇔橙
        int gap = GetRand(10);                     // 0〜10列目から3連続で欠ける
        for (int k = 0; k < 13; k++) {
            if (k >= gap && k < gap + 3) continue; // 抜け穴
            double bx = 20.0 + k * 35.8;
            sEnemyShot* p = SpawnShot(pSet, bx, -10.0, DX_PI / 2, 1.1,
                img_enemyShotMediumOval[color]);
            p->param_d[0] = bx;         // 揺れの基準x
            p->param_d[1] = bx * 0.045; // 位相を位置でずらして帯を波状に
        }
        PlayShotSound(sound_enemyShot_light, DX_PLAYTYPE_BACK);
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        // x=基準+サイン波 / y=等速降下 で帯がうねる
        pShot->x = pShot->param_d[0] + 26.0 * sin(pShot->count * 0.05 + pShot->param_d[1]);
        pShot->y += pShot->speed;
        pShot = pShot->next;
    }
}

// ============================================================
//  【ブーバ・スペカ】円音「ブブブ・ブロッサム」
//  ボス中心に24弾の花弁(中玉マゼンタ)を配置し、
//  「ぽん、ぽん、ぽん」と3拍に分けてゆっくり開花させる。
// ============================================================
static void ShotBoubaBlossom(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        for (int k = 0; k < 24; k++) {
            double a = pSet->muki + k * DX_PI / 12; // 15度間隔
            SpawnShot(pSet,
                pSet->x + 14.0 * cos(a), pSet->y + 14.0 * sin(a),
                a, 0.0, img_enemyShotMediumBall[5]);
        }
        PlayShotSound(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }
    else if (pSet->count == 30 || pSet->count == 70 || pSet->count == 110) {
        // 3拍の開花: 全弾が一斉に、ゆっくりと加速する(レガート)
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            pShot->speed += 0.7;
            pShot = pShot->next;
        }
        PlayShotSound(sound_enemyShot_light, DX_PLAYTYPE_BACK);
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  【キキ1】稲妻・キキッとジグザグ
//  銃弾を4セグメントの「く」の字に瞬時に振って連結し稲妻を作る。
//  発射は休符入り(4〜6フレーム間隔)のスタッカート。
//  set param_i[0]=発射済みセグメント数 / param_i[1]=次発射までのカウンタ
//  set param_i[2]=折れ方向 / param_d[0],[1]=先端位置 / param_d[2]=進行角
//  bullet param_d[0]=最終速度
// ============================================================
static void ShotKikiZigzag(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        pSet->param_i[0] = 0;
        pSet->param_i[1] = 0;
        pSet->param_i[2] = (pSet->kind % 2 == 0) ? 1 : -1; // 左右交互
        pSet->param_d[0] = pSet->x;   // 発射先端x
        pSet->param_d[1] = pSet->y;   // 発射先端y
        pSet->param_d[2] = pSet->muki; // 現在の進行角
        PlayShotSound(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
    }

    // セグメント発射: 前の弾の先端から30度カクッと振って折れ線に繋ぐ
    if (pSet->param_i[0] < 4 && pSet->param_i[1] <= 0) {
        sEnemyShot* p = SpawnShot(pSet, pSet->param_d[0], pSet->param_d[1],
            pSet->param_d[2], 3.0,
            img_enemyShotBullet[(pSet->kind % 2 == 0) ? 3 : 6]);
        p->param_d[0] = 7.0; // 最終速度(発射直後に猛烈に加速)
        pSet->param_d[0] += 35.0 * cos(pSet->param_d[2]); // 先端を進める
        pSet->param_d[1] += 35.0 * sin(pSet->param_d[2]);
        pSet->param_d[2] += pSet->param_i[2] * DX_PI / 6.0; // 次は30度鋭角に振る
        pSet->param_i[0]++;
        pSet->param_i[1] = 4 + GetRand(2); // 4〜6フレーム後に次へ(スタッカート)
    }
    if (pSet->param_i[1] > 0) pSet->param_i[1]--;

    // 弾の移動: 静止→猛烈に加速(キキ文法)
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->speed < pShot->param_d[0]) {
            pShot->speed *= 1.18;
            if (pShot->speed > pShot->param_d[0]) pShot->speed = pShot->param_d[0];
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  【キキ2】破片・グラスシャワー
//  画面端から菱形弾を斜めに撃ち込み、壁で1回だけ鋭く反射。
//  反射後は加速して跳ね回る。水平/垂直の角度は使わない。
//  bullet param_i[0]=反射済み回数
// ============================================================
static void ShotKikiGlass(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        int n = GetRand(3) + 1; // 1〜4発 (GetRand(3)は0〜3を返すので+1)
        for (int k = 0; k < n; k++) {
            double x, y, muki;
            int edge = GetRand(2); // 0:上 1:左 2:右 (GetRand(2)は0〜2の3値)
            if (edge == 0) {
                x = 20.0 + GetRand(440); y = -12.0;
                muki = DX_PI / 2 + (GetRand(50) - 25) * DX_PI / 180.0;
            }
            else if (edge == 1) {
                x = -12.0; y = 30.0 + GetRand(400);
                muki = (GetRand(70) - 35) * DX_PI / 180.0;
            }
            else {
                x = 492.0; y = 30.0 + GetRand(400);
                muki = DX_PI + (GetRand(70) - 35) * DX_PI / 180.0;
            }
            sEnemyShot* p = SpawnShot(pSet, x, y, muki, 3.0,
                img_enemyShotDiamond[(pSet->kind % 2 == 0) ? 3 : 6]);
            p->param_i[0] = 0; // まだ反射していない
        }
        if (pSet->kind % 2 == 0) PlayShotSound(sound_enemyShot_light, DX_PLAYTYPE_BACK);
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // 最初の1回だけ鋭く反射(入射角=反射角)。2回目は反射せず画面外へ
        if (pShot->param_i[0] == 0) {
            int bounced = 0;
            if (pShot->x < 6.0 && cos(pShot->muki) < 0.0) { pShot->muki = DX_PI - pShot->muki; bounced = 1; }
            else if (pShot->x > 474.0 && cos(pShot->muki) > 0.0) { pShot->muki = DX_PI - pShot->muki; bounced = 1; }
            else if (pShot->y < 6.0 && sin(pShot->muki) < 0.0) { pShot->muki = -pShot->muki;   bounced = 1; }
            else if (pShot->y > 474.0 && sin(pShot->muki) > 0.0) { pShot->muki = -pShot->muki;   bounced = 1; }
            if (bounced) {
                pShot->param_i[0] = 1;
                pShot->speed *= 1.15; // 反射して鋭く加速
            }
        }
        pShot = pShot->next;
    }
}

// ============================================================
//  【キキ・スペカ】鋭音「キキキ・スタッカート」
//  短レーザー8本を0.3秒予告表示(静止)→一斉発射→
//  25フレームごとに30度刻みでカクッと回転→6回転後に一気に加速して散る。
//  set param_i[2]=回転方向 / bullet param_i[0]=回転数 / param_i[1]=発射済み
// ============================================================
static void ShotKikiStaccato(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        // 予告(「キッ」の休符): レーザーを速度0で静止表示して読ませる
        pSet->param_i[2] = (pSet->kind % 2 == 0) ? 1 : -1; // 波ごとに回転方向反転
        for (int k = 0; k < 8; k++) {
            double a = pSet->muki + k * DX_PI / 4; // 45度間隔(十字+斜め)
            sEnemyShot* p = SpawnShot(pSet,
                pSet->x + 40.0 * cos(a), pSet->y + 40.0 * sin(a),
                a, 0.0, img_enemyShotLaser[5]);
            p->param_i[0] = 0; // 回転数
            p->param_i[1] = 0; // 未発射
        }
        PlayShotSound(sound_enemyCharge, DX_PLAYTYPE_BACK); // 予告音
    }
    else if (pSet->count == 20) {
        // 予告0.3秒後: 一斉発射(「カッ!」)
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            pShot->param_i[1] = 1;
            pShot->speed = 0.9;
            pShot = pShot->next;
        }
        PlayShotSound(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
    }
    else if (pSet->count > 20 && (pSet->count - 20) % 25 == 0) {
        // 30度刻みの階段回転(連続回転はしない=カクカク)
        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            pShot->param_i[0]++;
            if (pShot->param_i[0] >= 6) {
                pShot->speed = 7.0; // 6回転したら一気に加速して画面外へ
            }
            else {
                pShot->muki += pSet->param_i[2] * DX_PI / 6.0;
            }
            pShot = pShot->next;
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  【共通弾幕】円と菱形の交互リング
//  同じ間隔・同じ16弾のリングを、ブーバ文法(中玉・レガート加速)と
//  キキ文法(菱形・等速スタート)で交互に撃つ。
//  bullet param_i[0]=文法(0:ブーバ 1:キキ)
// ============================================================
static void ShotFinaleRing(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        pSet->param_i[0] = pSet->kind % 2; // 0:ブーバ輪 1:キキ輪
        for (int k = 0; k < 16; k++) {
            double a = pSet->muki + k * DX_PI / 8; // 22.5度間隔
            if (pSet->param_i[0] == 0) {
                sEnemyShot* p = SpawnShot(pSet,
                    pSet->x + 14.0 * cos(a), pSet->y + 14.0 * sin(a),
                    a, 0.5, img_enemyShotMediumBall[8]);
                p->param_i[0] = 0;
            }
            else {
                sEnemyShot* p = SpawnShot(pSet,
                    pSet->x + 14.0 * cos(a), pSet->y + 14.0 * sin(a),
                    a, 3.4, img_enemyShotDiamond[3]);
                p->param_i[0] = 1;
            }
        }
        // 音でも交互に: ブーバ輪=柔らかい音 / キキ輪=鋭い音
        if (pSet->param_i[0] == 0) PlayShotSound(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        else                       PlayShotSound(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        // ブーバ輪はゆるやかに伸びる(レガート)、キキ輪は等速のまま鋭く
        if (pShot->param_i[0] == 0 && pShot->speed < 1.8) pShot->speed *= 1.006;
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体のパターン
//  第1形態: ブーバ(丸く・柔らかく・密)
//  第2形態: キキ(細く・鋭く・速い)
//  第3形態: 共通弾幕(同じリズムを丸と菱形で交互に)
//  敵の移動も文法に合わせる: ブーバ=滑らかな遊泳 / キキ=瞬間移動
// ============================================================
void EnemyPat_BoubaKikiEffect_Zai()
{
    static int phase = 1;    // 現在の形態
    static int wait = 0;     // 形態転換後の余韻(撃たない時間)
    static int setKind = 0;  // セット生成カウンタ(色や向きのばらしに使用)
    static int ringKind = 0; // 共通リングの文法カウンタ(奇偶でブーバ/キキ)
    static int accent = 0;   // 第3形態のアクセント交代用

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+50;
        enemy.x2 = -9999;
        enemy.y2 = -9999;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        phase = 1;
        wait = 0;
        setKind = 0;
        ringKind = 0;
        accent = 0;
    }

    // 形態判定: HP65%でブーバ→キキ、HP30%で共通弾幕へ
    int newPhase = (enemy.hp > 130) ? 1 : ((enemy.hp > 60) ? 2 : 3);
    if (count > 1 && newPhase != phase) {
        phase = newPhase;
        wait = 45; // 既存の弾が流れるまで撃たない(転換の余韻)
        PlayShotSound(sound_enemyCharge, DX_PLAYTYPE_BACK); // 転換の予告音
    }

    // --- 敵の移動 ---
    if (phase == 1) {
        // ブーバ: なめらかな正弦遊泳(曲線・レガート)
        enemy.x = 240.0 + 90.0 * sin(count * 0.012);
        enemy.y = 40.0 + 12.0 * sin(count * 0.020 + 1.0)+50;
        enemy.x2 = -9999;
        enemy.y2 = -9999;
    }
    else if (phase == 2) {
        // キキ: 40フレームごとにカクッと瞬間移動(スタッカート)
        // GetRand(4) は 0〜4 の5値を返すので要素数5の配列と一致
        static const double xs[5] = { 100.0, 170.0, 240.0, 310.0, 380.0 };
        if (count % 40 == 0) enemy.x2 = xs[GetRand(4)];
        enemy.y2 = 40.0+50;
        enemy.x = -9999;
        enemy.y = -9999;
    }
    else {
        // 共通: 小さく揺れる
        enemy.x = 240.0 + 60.0 * sin(count * 0.010)-100;
        enemy.y = 40.0 + 10.0 * sin(count * 0.017 + 2.0)+50;
        enemy.x2 = 240.0 + 60.0 * sin(count * 0.010)+100;
        enemy.y2 = 40.0 + 10.0 * sin(count * 0.017 + 2.0)+50;
    }

    // --- 弾幕セットの排出 ---
    if (wait > 0) {
        wait--;
    }
    else {
        switch (phase) {
        case 1: // ブーバ: 遅くて密、隙間は丸い
            if (count % 90 == 10) {
                // 泡泡・分裂培養
                SpawnShotSet(ShotBoubaDivision, enemy.x, enemy.y + 10.0,
                    atan2(player.y - enemy.y, player.x - enemy.x), setKind++);
            }
            if (count % 80 == 45) {
                // うねり・アメーバの壁
                SpawnShotSet(ShotBoubaWave, 0.0, 0.0, 0.0, setKind++);
            }
            if (count % 200 == 120) {
                // 円音「ブブブ・ブロッサム」(開花ごとに15度の半歩ずつ回す)
                double offset = (setKind % 2) * DX_PI / 24.0;
                SpawnShotSet(ShotBoubaBlossom, enemy.x, enemy.y, offset, setKind++);
            }
            break;

        case 2: // キキ: 速くて疎、隙間は鋭い
            if (count % 45 == 5) {
                // 稲妻・キキッとジグザグ
                SpawnShotSet(ShotKikiZigzag, enemy.x2, enemy.y2 + 10.0,
                    atan2(player.y - enemy.y2, player.x - enemy.x2), setKind++);
            }
            if (count % 26 == 18) {
                // 破片・グラスシャワー
                SpawnShotSet(ShotKikiGlass, 0.0, 0.0, 0.0, setKind++);
            }
            if (count % 110 == 60) {
                // 鋭音「キキキ・スタッカート」(45度間隔の半歩ずつ回す)
                double offset = (setKind % 2) * DX_PI / 16.0;
                SpawnShotSet(ShotKikiStaccato, enemy.x2, enemy.y2, offset, setKind++);
            }
            break;

        case 3: // 共通弾幕
            if (count % 25 == 10) {
                // 円と菱形の交互リング(22.5度間隔の半歩ずつ回す)
                double offset = (ringKind % 2) * DX_PI / 16.0;
                SpawnShotSet(ShotFinaleRing, enemy.x2-ringKind%2*200, enemy.y, offset, ringKind++);
            }
            if (count % 40 == 15) {
                // アクセント: 両形態の弾幕を交互に思い出させる
                if (accent % 2 == 0) {
                    double a = atan2(player.y - enemy.y, player.x - enemy.x);
                    SpawnShotSet(ShotBoubaDivision, enemy.x, enemy.y + 10.0, a, setKind++);
                }
                else {
                    double a = atan2(player.y - enemy.y2, player.x - enemy.x2);
                    SpawnShotSet(ShotKikiZigzag, enemy.x2, enemy.y2 + 10.0, a, setKind++);
                }
                accent++;
            }
            break;
        }
    }
}