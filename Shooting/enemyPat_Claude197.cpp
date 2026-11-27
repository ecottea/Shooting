// enemyPat_dandelion.cpp
// 弾幕「綿毛の旅立ち ― タンポポ」
//
// 構成（kCycleFrames フレームで1周期、ループする）
//   第1段 開花 : 敵本体を「花」に見立て、黄の花びら・橙の芯・緑の茎と葉を作る
//   第2段 風   : 花が綿毛に変わって飛び立ち、風に乗って漂いながら降下する
//   第3段 発芽 : 着地した種から芽が伸び、小さなタンポポが次々に咲く
//   仕上げ     : 黄・橙の大玉をゆっくり広げ、白い綿毛（小玉）を舞い上げる
//
// 使用素材
//   小玉     ... 茎・花の芯・綿毛の房・芽・舞い上がる綿毛
//   中楕円弾 ... 花びら
//   銃弾     ... 綿毛の冠毛・くちばし・種
//   鱗弾     ... 葉脈
//   菱形弾   ... 葉の縁（ギザギザ）・葉先
//   大玉     ... 仕上げの大輪
//   ※短レーザーは半径64と大きく、綿毛の冠毛には長すぎるため使用しない

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace dandelion_pat {

    // ============================================================
    //  定数
    // ============================================================
    constexpr double kTwoPi = DX_PI * 2.0;

    // 弾の色インデックス（0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙）
    constexpr int kColYellow = 1;
    constexpr int kColGreen = 2;
    constexpr int kColWhite = 6;
    constexpr int kColBlack = 7;
    constexpr int kColOrange = 8;

    // ---- 全体 ----
    constexpr int    kCycleFrames = 1250;  // 1周期のフレーム数（終わったら第1段に戻る）
    constexpr double kFlowerX = 240.0; // 花（敵本体）の基準位置
    constexpr double kFlowerY = 80.0;

    // ---- 第1段：開花 ----
    constexpr int    kBloomStart = 60;     // 最初の開花波が出るフレーム
    constexpr int    kBloomWaves = 3;      // 開花波の数
    constexpr int    kBloomInterval = 40;     // 開花波の間隔
    constexpr int    kPetalRays = 32;     // 花びらの本数
    constexpr int    kPetalLenLong = 5;      // 花びら1本あたりの弾数（偶数番）
    constexpr int    kPetalLenShort = 4;      // 同（奇数番。短くしてギザギザの花に）
    constexpr double kPetalStartR = 14.0;   // 花びらの根元の半径
    constexpr double kPetalPitch = 9.0;    // 花びら内の弾の間隔
    constexpr double kPetalSpeed = 1.5;
    constexpr double kPetalSwirl = 0.0035; // 花びらの回転（ラジアン/フレーム）。波ごとに向きを反転
    constexpr int    kCoreCount = 30;     // 花の芯（橙）の数

    constexpr int    kStemStart = 70;     // 茎の発射開始フレーム
    constexpr int    kStemFrames = 330;    // 茎を出し続けるフレーム数
    constexpr double kStemSpeed = 2.0;
    constexpr double kStemAmp = 34.0;   // 茎のくねりの振幅
    constexpr double kStemOmega = kTwoPi / 110.0; // 茎のくねりの角速度
    constexpr double kStemOriginDy = 8.0;    // 敵の位置からの茎の出始めのずれ

    constexpr int    kLeafFirst = 150;    // 最初の葉が出るフレーム
    constexpr int    kLeafInterval = 50;     // 葉の対が出る間隔
    constexpr int    kLeafPairs = 5;      // 葉の対の数
    constexpr int    kLeafSteps = 12;     // 葉を根元から伸ばしていくフレーム数
    constexpr double kLeafAnchorY = 220.0;  // 葉が茎から生える高さ
    constexpr double kLeafDriftX = 0.45;   // 葉が茎から離れていく横速度

    // ---- 第2段：風 ----
    constexpr int    kWindStart = 430;   // 綿毛が飛び立つフレーム
    constexpr int    kFluffCount = 18;    // 綿毛の数
    constexpr int    kFluffInterval = 9;     // 綿毛を放つ間隔
    constexpr double kFluffBurstSpeed = 5.2;   // 飛び立つ瞬間の初速
    constexpr double kFluffRelax = 0.035; // 初速から漂う速度へ落ち着く割合
    constexpr double kWindAmp = 1.1;   // 風の強さ
    constexpr double kWindPeriod = 260.0; // 風向きが一巡するフレーム数
    constexpr double kFluffWallLeft = 40.0;  // これより外に出たら押し戻す
    constexpr double kFluffWallRight = 440.0;
    constexpr int    kSwayFrames = 240;   // 風の間、敵本体が左右にゆれるフレーム数
    constexpr double kSwayAmp = 70.0;
    constexpr int    kBristleRays = 9;     // 冠毛の本数
    constexpr double kBristleMargin = 0.30;  // 冠毛の扇の左右の余白（ラジアン）
    constexpr double kBeakR = 5.0;   // くちばし（白）の位置
    constexpr double kSeedR = 14.0;  // 種（黒）の位置

    // ---- 第3段：発芽 ----
    constexpr int    kSproutStart = 3;     // 着地してから芽が伸び始めるフレーム
    constexpr int    kSproutShots = 12;    // 芽の弾数
    constexpr double kSproutSpeed = 2.6;
    constexpr int    kMiniBloomDelay = 22;    // 着地から小さな花が咲くまでのフレーム数
    constexpr int    kMiniPetals = 14;
    constexpr int    kMiniCore = 10;
    constexpr double kMiniPetalSpeed = 1.4;
    constexpr double kMiniCoreSpeed = 0.7;

    // ---- 仕上げ ----
    constexpr int    kFinaleStart = 1000;
    constexpr int    kFinaleBalls = 14;   // 大玉1輪あたりの数
    constexpr int    kFinaleRingInterval = 30;  // 2輪目が出るまでのフレーム数
    constexpr double kFinaleSpeed = 0.8;
    constexpr int    kFinaleFloatFrames = 90;   // 白い綿毛を舞い上げ続けるフレーム数

    // ============================================================
    //  共通ヘルパー
    // ============================================================
    // 弾セットを生成して連結リストに登録する
    sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y,
        double muki, int kind, int alive)
    {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = func;
        pSet->x = x;
        pSet->y = y;
        pSet->muki = muki;
        pSet->kind = kind;
        pSet->alive = alive;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
        return pSet;
    }

    // 弾を1発生成して弾セットの末尾に登録する
    sEnemyShot* AddShot(sEnemyShotSet* pSet, int kind, double x, double y, double muki, double speed)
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

    // 弾を連結リストから外して解放し、次の弾を返す（ループ中に安全に消すため）
    sEnemyShot* RemoveShot(sEnemyShot* pShot)
    {
        sEnemyShot* pNext = pShot->next; // プールの空きリストが next を流用するので先に退避
        pShot->prev->next = pShot->next;
        pShot->next->prev = pShot->prev;
        delete pShot;
        return pNext;
    }

    double Clamp(double v, double lo, double hi)
    {
        return (v < lo) ? lo : (v > hi) ? hi : v;
    }

    // 速度ベクトル(speed, muki)で進める共通処理
    void MoveByMuki(sEnemyShotSet* pSet)
    {
        sEnemyShot* pHead = pSet->pEnemyShotHead;
        for (sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
    }

    // ============================================================
    //  第1段：花びら＋花の芯
    //    pSet->kind : 開花波の番号
    //    弾の param_d[0] : 回転速度（muki への加算量）
    // ============================================================
    void ShotBloom(sEnemyShotSet* pSet)
    {
        sEnemyShot* pHead = pSet->pEnemyShotHead;

        if (pSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);

            const int    wave = pSet->kind;
            const double omega = ((wave % 2 == 0) ? 1.0 : -1.0) * kPetalSwirl;
            const double baseAngle = (wave % 2 == 0) ? 0.0 : kTwoPi / kPetalRays / 2.0; // 波ごとに半ピッチずらす

            // 花びら：根元から先端へ向けて黄の中楕円弾を並べた細長いライン
            for (int i = 0; i < kPetalRays; i++) {
                const double angle = baseAngle + kTwoPi * i / kPetalRays;
                const int    len = (i % 2 == 0) ? kPetalLenLong : kPetalLenShort;
                for (int j = 0; j < len; j++) {
                    const double r = kPetalStartR + kPetalPitch * j;
                    sEnemyShot* pShot = AddShot(pSet, img_enemyShotMediumOval[kColYellow],
                        pSet->x + r * cos(angle), pSet->y + r * sin(angle), angle, kPetalSpeed);
                    pShot->param_d[0] = omega;
                }
            }

            // 花の芯：橙の小玉。速度を交互に変えて二重の輪にする
            for (int i = 0; i < kCoreCount; i++) {
                const double angle = baseAngle + kTwoPi * i / kCoreCount;
                const double speed = (i % 2 == 0) ? 0.7 : 1.0;
                AddShot(pSet, img_enemyShotSmallBall[kColOrange],
                    pSet->x + 6.0 * cos(angle), pSet->y + 6.0 * sin(angle), angle, speed);
            }
        }

        for (sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
            pShot->muki += pShot->param_d[0];
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
    }

    // ============================================================
    //  第1段：茎
    //    敵の真下へ緑の小玉を2列で連射する。
    //    発射位置を sin 波で左右にゆらすと、弾は真下へ進むので
    //    くねった茎の形がそのまま下へ流れていく。
    // ============================================================
    void ShotStem(sEnemyShotSet* pSet)
    {
        if (pSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);
        }

        if (pSet->count < kStemFrames && pSet->count % 2 == 0) {
            const double offset = kStemAmp * sin(kStemOmega * pSet->count);
            for (int side = -1; side <= 1; side += 2) {
                AddShot(pSet, img_enemyShotSmallBall[kColGreen],
                    pSet->x + offset + 3.0 * side, pSet->y, DX_PI / 2.0, kStemSpeed);
            }
        }

        MoveByMuki(pSet);
    }

    // ============================================================
    //  第1段：葉
    //    pSet->x, y   : 葉の付け根（茎と同じ速度で下へ動く）
    //    pSet->muki   : 葉の軸の向き
    //    pSet->param_d[0] : 葉の長さ
    //    pSet->param_d[1] : 葉の最大幅（軸から片側）
    //    pSet->param_d[2], [3] : 葉全体の速度(vx, vy)
    //
    //    根元から先端へ向けて kLeafSteps フレームかけて伸ばす。
    //    葉脈＝緑の鱗弾、縁＝緑の菱形弾（山）と小玉（谷）の交互配置でギザギザにする。
    //    弾の移動は muki ではなく葉全体の速度で行い、muki は形に合わせた向きにする。
    // ============================================================
    void ShotLeaf(sEnemyShotSet* pSet)
    {
        const double vx = pSet->param_d[2];
        const double vy = pSet->param_d[3];
        const double speed = sqrt(vx * vx + vy * vy);

        if (pSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);
        }

        if (pSet->count < kLeafSteps) {
            const int    j = pSet->count;
            const double length = pSet->param_d[0];
            const double width = pSet->param_d[1];
            const double axis = pSet->muki;
            const double ca = cos(axis);
            const double sa = sin(axis);
            const double s = length * (j + 1) / kLeafSteps;  // 付け根からの距離
            const double bx = pSet->x + ca * s;
            const double by = pSet->y + sa * s;

            if (j == kLeafSteps - 1) {
                // 葉先
                AddShot(pSet, img_enemyShotDiamond[kColGreen], bx, by, axis, speed);
            }
            else {
                // 葉脈
                AddShot(pSet, img_enemyShotScale[kColGreen], bx, by, axis, speed);

                // 縁：偶数番は山（菱形弾）、奇数番は谷（小玉。幅を狭める）
                const bool   tooth = (j % 2 == 0);
                const double halfWidth = width * sin(DX_PI * s / length) * (tooth ? 1.0 : 0.55);
                for (int edge = -1; edge <= 1; edge += 2) {
                    const double px = bx - sa * edge * halfWidth; // 軸の法線は (-sin, cos)
                    const double py = by + ca * edge * halfWidth;
                    if (tooth) {
                        // 山は外側かつ先端側へ尖らせる
                        AddShot(pSet, img_enemyShotDiamond[kColGreen], px, py, axis + edge * DX_PI / 3.0, speed);
                    }
                    else {
                        AddShot(pSet, img_enemyShotSmallBall[kColGreen], px, py, axis, speed);
                    }
                }
            }
        }

        // 弾も付け根も同じ速度で動かす（葉の形を保つ）
        sEnemyShot* pHead = pSet->pEnemyShotHead;
        for (sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
            pShot->x += vx;
            pShot->y += vy;
        }
        pSet->x += vx;
        pSet->y += vy;
    }

    // ============================================================
    //  第2段・第3段：綿毛1個
    //    1個の綿毛＝1つの弾セット。ライフサイクルは
    //      飛び立ち → 風に乗って漂う → 着地（冠毛が消える）→ 芽が伸びる → 小さな花が咲く
    //
    //    pSet->kind        : 綿毛の番号
    //    pSet->x, y        : 綿毛の中心
    //    pSet->param_i[0]  : 生成時の周期内フレーム（風の位相の基準）
    //    pSet->param_i[1]  : 状態（0:飛行中 1:着地後）
    //    pSet->param_i[2]  : 着地してからの経過フレーム
    //    pSet->param_d[0]  : vx            pSet->param_d[1] : vy
    //    pSet->param_d[2]  : 風への乗りやすさ（倍率）
    //    pSet->param_d[3]  : 漂う降下速度
    //    pSet->param_d[4]  : 揺れの位相   pSet->param_d[5] : 傾き
    //    pSet->param_d[6]  : 着地する高さ
    //
    //    弾のパラメータ
    //      param_i[0] : 役割（0:綿毛に付随する弾 1:自由に飛ぶ弾）
    //      param_i[1] : 1なら冠毛（着地時に消す）
    //      付随する弾 param_d[0] : 中心からの距離  param_d[1] : 中心から見た角度
    //      自由な弾   param_d[2] : vx              param_d[3] : vy
    // ============================================================
    void ShotFluff(sEnemyShotSet* pSet)
    {
        enum { kVx = 0, kVy, kDriftMul, kTargetVy, kBobPhase, kTilt, kLandY };
        enum { kRoleAttached = 0, kRoleFree = 1 };

        sEnemyShot* pHead = pSet->pEnemyShotHead;
        int& state = pSet->param_i[1];

        // ---- 生成：冠毛（白）・くちばし（白）・種（黒） ----
        if (pSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);

            // 冠毛：上半球へ扇状に放射する。根元側は銃弾、先端は小玉
            for (int k = 0; k < kBristleRays; k++) {
                const double angle = -DX_PI + kBristleMargin
                    + (DX_PI - 2.0 * kBristleMargin) * k / (kBristleRays - 1);
                for (int n = 0; n < 3; n++) {
                    const double r = 9.0 + 9.0 * n;
                    const int kind = (n < 2) ? img_enemyShotBullet[kColWhite] : img_enemyShotSmallBall[kColWhite];
                    sEnemyShot* pShot = AddShot(pSet, kind, pSet->x, pSet->y, angle, 0.0);
                    pShot->param_i[0] = kRoleAttached;
                    pShot->param_i[1] = 1;
                    pShot->param_d[0] = r;
                    pShot->param_d[1] = angle;
                }
            }
            // くちばし（白）と種（黒）：真下へ伸びる
            sEnemyShot* pBeak = AddShot(pSet, img_enemyShotBullet[kColWhite], pSet->x, pSet->y, DX_PI / 2.0, 0.0);
            pBeak->param_i[0] = kRoleAttached;
            pBeak->param_d[0] = kBeakR;
            pBeak->param_d[1] = DX_PI / 2.0;
            sEnemyShot* pSeed = AddShot(pSet, img_enemyShotBullet[kColBlack], pSet->x, pSet->y, DX_PI / 2.0, 0.0);
            pSeed->param_i[0] = kRoleAttached;
            pSeed->param_d[0] = kSeedR;
            pSeed->param_d[1] = DX_PI / 2.0;
        }

        if (state == 0) {
            // ---- 飛行中：初速から、風に乗って漂う速度へ落ち着いていく ----
            const double tNow = pSet->param_i[0] + pSet->count;
            double targetVx = kWindAmp * sin(kTwoPi * (tNow - kWindStart) / kWindPeriod) * pSet->param_d[kDriftMul];
            if (pSet->x < kFluffWallLeft)       targetVx += 0.8;
            else if (pSet->x > kFluffWallRight) targetVx -= 0.8;
            const double targetVy = pSet->param_d[kTargetVy];

            pSet->param_d[kVx] += (targetVx - pSet->param_d[kVx]) * kFluffRelax;
            pSet->param_d[kVy] += (targetVy - pSet->param_d[kVy]) * kFluffRelax;

            const double bobPhase = pSet->param_d[kBobPhase];
            pSet->x += pSet->param_d[kVx];
            pSet->y += pSet->param_d[kVy] + 0.35 * sin(0.08 * pSet->count + bobPhase); // ふわふわ上下

            // 横へ流れる向きに傾く＋ゆらゆら揺れる
            const double tiltTarget = Clamp(pSet->param_d[kVx] * 0.2, -0.45, 0.45)
                + 0.08 * sin(0.07 * pSet->count + bobPhase);
            pSet->param_d[kTilt] += (tiltTarget - pSet->param_d[kTilt]) * 0.1;

            if (pSet->y > pSet->param_d[kLandY]) {
                state = 1;
                pSet->param_i[2] = 0;
            }
        }
        else {
            // ---- 着地後：冠毛が消え、種から芽が伸びて小さな花が咲く ----
            const int    lc = pSet->param_i[2]++;
            const double tilt = pSet->param_d[kTilt];
            const double seedX = pSet->x + kSeedR * cos(DX_PI / 2.0 + tilt);
            const double seedY = pSet->y + kSeedR * sin(DX_PI / 2.0 + tilt);

            if (lc == 0) {
                StopAndPlaySoundMem(sound_enemyShot_light);
                // 冠毛だけを消す。種とくちばしはその場に残る
                for (sEnemyShot* pShot = pHead->next; pShot != pHead; ) {
                    if (pShot->param_i[0] == kRoleAttached && pShot->param_i[1] == 1) {
                        pShot = RemoveShot(pShot);
                    }
                    else {
                        pShot = pShot->next;
                    }
                }
            }

            // 芽：種から真上へ緑の小玉を細く速く伸ばす
            if (lc >= kSproutStart && lc < kSproutStart + kSproutShots) {
                sEnemyShot* pShot = AddShot(pSet, img_enemyShotSmallBall[kColGreen],
                    seedX, seedY, -DX_PI / 2.0, kSproutSpeed);
                pShot->param_i[0] = kRoleFree;
                pShot->param_d[2] = 0.0;
                pShot->param_d[3] = -kSproutSpeed;
            }

            // 小さな花：芽の先端で黄の花びらと橙の芯を炸裂させる。種は役目を終えて消える
            if (lc == kMiniBloomDelay) {
                StopAndPlaySoundMem(sound_enemyShot_medium);

                const double tipX = seedX;
                const double tipY = seedY - kSproutSpeed * (kMiniBloomDelay - kSproutStart + 1);
                const double rot = pSet->kind * 0.37; // 綿毛ごとに向きをずらす

                for (int i = 0; i < kMiniPetals; i++) {
                    const double angle = rot + kTwoPi * i / kMiniPetals;
                    sEnemyShot* pShot = AddShot(pSet, img_enemyShotMediumOval[kColYellow],
                        tipX, tipY, angle, kMiniPetalSpeed);
                    pShot->param_i[0] = kRoleFree;
                    pShot->param_d[2] = kMiniPetalSpeed * cos(angle);
                    pShot->param_d[3] = kMiniPetalSpeed * sin(angle);
                }
                for (int i = 0; i < kMiniCore; i++) {
                    const double angle = rot + kTwoPi * (i + 0.5) / kMiniCore;
                    sEnemyShot* pShot = AddShot(pSet, img_enemyShotSmallBall[kColOrange],
                        tipX, tipY, angle, kMiniCoreSpeed);
                    pShot->param_i[0] = kRoleFree;
                    pShot->param_d[2] = kMiniCoreSpeed * cos(angle);
                    pShot->param_d[3] = kMiniCoreSpeed * sin(angle);
                }

                for (sEnemyShot* pShot = pHead->next; pShot != pHead; ) {
                    if (pShot->param_i[0] == kRoleAttached) {
                        pShot = RemoveShot(pShot);
                    }
                    else {
                        pShot = pShot->next;
                    }
                }
            }
        }

        // ---- 弾の位置更新 ----
        const double tilt = pSet->param_d[kTilt];
        for (sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
            if (pShot->param_i[0] == kRoleAttached) {
                // 綿毛に付随する弾：中心の位置と傾きから毎フレーム再計算する（muki は放射方向）
                const double angle = pShot->param_d[1] + tilt;
                pShot->x = pSet->x + pShot->param_d[0] * cos(angle);
                pShot->y = pSet->y + pShot->param_d[0] * sin(angle);
                pShot->muki = angle;
            }
            else {
                pShot->x += pShot->param_d[2];
                pShot->y += pShot->param_d[3];
            }
        }
    }

    // ============================================================
    //  仕上げ：黄・橙の大玉の輪＋舞い上がる白い綿毛
    //    弾の param_i[0] : 役割（0:大玉 1:舞い上がる綿毛）
    //    舞い上がる綿毛 param_d[0] : 横ゆれの位相
    // ============================================================
    void ShotFinale(sEnemyShotSet* pSet)
    {
        sEnemyShot* pHead = pSet->pEnemyShotHead;

        // 大玉：2輪を少しずらして出す
        if (pSet->count == 0 || pSet->count == kFinaleRingInterval) {
            StopAndPlaySoundMem(sound_enemyShot_extreme);

            const int    ring = (pSet->count == 0) ? 0 : 1;
            const double offset = ring * kTwoPi / kFinaleBalls / 2.0;
            for (int i = 0; i < kFinaleBalls; i++) {
                const double angle = offset + kTwoPi * i / kFinaleBalls;
                const int    color = (i % 2 == 0) ? kColYellow : kColOrange;
                sEnemyShot* pShot = AddShot(pSet, img_enemyShotLargeBall[color],
                    pSet->x + 14.0 * cos(angle), pSet->y + 14.0 * sin(angle), angle, kFinaleSpeed);
                pShot->param_i[0] = 0;
            }
        }

        // 白い小玉：画面下から舞い上がる。自機のすぐ近くには出さない
        if (pSet->count < kFinaleFloatFrames) {
            for (int n = 0; n < 2; n++) {
                const double bx = GetRand(480);
                const double vy = 0.9 + GetRand(90*2) / 100.0;
                const double phase = GetRand(628) / 100.0;
                const double by = 476.0;

                const double dx = bx - player.x;
                const double dy = by - player.y;
                //if (dx * dx + dy * dy < 40.0 * 40.0) continue;

                sEnemyShot* pShot = AddShot(pSet, img_enemyShotSmallBall[kColWhite],
                    bx, by, -DX_PI / 2.0, vy);
                pShot->param_i[0] = 1;
                pShot->param_d[0] = phase;
            }
        }

        for (sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
            if (pShot->param_i[0] == 1) {
                pShot->y -= pShot->speed;
                pShot->x += 0.45 * sin(0.05 * pSet->count + pShot->param_d[0]);
            }
            else {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }
    }

} // namespace dandelion_pat

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_Dandelion_Claude()
{
    using namespace dandelion_pat;

    if (count == 1) {
        enemy.x = kFlowerX;
        enemy.y = kFlowerY;
        enemy.maxHp = enemy.hp = 200;
    }

    // 周期内の経過フレーム（count == 1 のとき 0）
    const int t = (count - 1) % kCycleFrames;

    // 風の間だけ、敵本体（花）が左右にゆれる。それ以外は花の位置に戻す
    enemy.y = kFlowerY;
    if (t >= kWindStart && t <= kWindStart + kSwayFrames) {
        enemy.x = kFlowerX + kSwayAmp * sin(kTwoPi * (t - kWindStart) / kSwayFrames);
    }
    else {
        enemy.x = kFlowerX;
    }

    // 各段の予告音
    if (t == kBloomStart - 30 || t == kWindStart - 30 || t == kFinaleStart - 30) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // ---- 第1段：開花（花びら・芯） ----
    for (int wave = 0; wave < kBloomWaves; wave++) {
        if (t == kBloomStart + wave * kBloomInterval) {
            CreateShotSet(ShotBloom, enemy.x, enemy.y, 0.0, wave, 60);
        }
    }

    // ---- 第1段：茎 ----
    if (t == kStemStart) {
        CreateShotSet(ShotStem, enemy.x, enemy.y + kStemOriginDy, 0.0, 0, kStemFrames + 60);
    }

    // ---- 第1段：葉（左右1対ずつ、大小を交互に） ----
    if (t >= kLeafFirst && (t - kLeafFirst) % kLeafInterval == 0) {
        const int k = (t - kLeafFirst) / kLeafInterval;
        if (k < kLeafPairs) {
            // 葉の付け根の高さにある茎の中心x。その高さの茎は (高さの差/速度) フレーム前に出た弾
            const double tauNow = t - kStemStart;
            const double tauEmit = tauNow - (kLeafAnchorY - (kFlowerY + kStemOriginDy)) / kStemSpeed;
            const double anchorX = kFlowerX + kStemAmp * sin(kStemOmega * tauEmit);

            const bool   big = (k % 2 == 0);
            const double length = big ? 92.0 : 70.0;
            const double width = big ? 22.0 : 17.0;

            for (int side = -1; side <= 1; side += 2) {
                // 茎から斜め上へ開く。右は -(0.5〜0.7)rad、左は π + (0.5〜0.7)rad
                double axis;
                if (side > 0) axis = -(0.50 + 0.10 * (k % 3));
                else          axis = DX_PI + (0.50 + 0.10 * ((k + 1) % 3));

                sEnemyShotSet* pLeaf = CreateShotSet(ShotLeaf, anchorX, kLeafAnchorY, axis, k, 60);
                pLeaf->param_d[0] = length;
                pLeaf->param_d[1] = width;
                pLeaf->param_d[2] = side * kLeafDriftX;
                pLeaf->param_d[3] = kStemSpeed;
            }
        }
    }

    // ---- 第2段：綿毛の飛び立ち ----
    for (int i = 0; i < kFluffCount; i++) {
        if (t != kWindStart + i * kFluffInterval) continue;

        // GetRand は引数の評価順に依存しないよう、1文ずつ呼ぶ（リプレイの再現性のため）
        const double jitter = (GetRand(20) - 10) / 100.0;
        const double driftMul = 0.7 + GetRand(60) / 100.0;
        const double targetVy = 0.7 + GetRand(40) / 100.0;
        const double bobPhase = GetRand(628) / 100.0;
        const double landY = 330.0 + GetRand(90);

        // 下半分の扇状に、左から右へ順に飛ばす
        const double angle = DX_PI * (0.12 + 0.76 * (double)i / (kFluffCount - 1)) + jitter;

        sEnemyShotSet* pFluff = CreateShotSet(ShotFluff, enemy.x, enemy.y, 0.0, i, 60);
        pFluff->param_i[0] = t;
        pFluff->param_i[1] = 0;
        pFluff->param_i[2] = 0;
        pFluff->param_d[0] = kFluffBurstSpeed * cos(angle);
        pFluff->param_d[1] = kFluffBurstSpeed * sin(angle);
        pFluff->param_d[2] = driftMul;
        pFluff->param_d[3] = targetVy;
        pFluff->param_d[4] = bobPhase;
        pFluff->param_d[5] = 0.0;
        pFluff->param_d[6] = landY;
    }

    // ---- 仕上げ ----
    if (t == kFinaleStart) {
        CreateShotSet(ShotFinale, enemy.x, enemy.y, 0.0, 0, kFinaleFloatFrames + 60);
    }
}