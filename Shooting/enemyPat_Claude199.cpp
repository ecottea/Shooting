// enemyPat_karakusa.cpp
//
// 弾幕「蔓延る唐草」
//
//   敵から左右へ伸びた蔓が、S字を描きながら画面を這い、先端が巻きひげ状の渦になって止まる。
//   一定時間後、渦の中心から花が開くように花弁(カード弾)が広がる。茎からは葉(鱗弾)が飛び出す。
//   各段で「正位相の蔓(緑)」と「逆位相の蔓(シアン)」を左右対称に撃ち、蔓同士を絡ませる。
//   角度の異なる3段(浅い→中→ほぼ真下)を時間差で展開する。
//
//   【仕組み】
//     蔓1本 = 1つの sEnemyShotSet。敵位置から2フレームごとに1発ずつ撃ち、
//     全弾が「発射からの経過フレーム」だけで決まる同一軌道を進む。
//     軌道が同じなので弾が連なって1本の曲線に見える。
//       age 0 〜 STEM       : 一定速度で進行方向を sin で揺らす(S字の茎)
//       age STEM 〜 凍結    : 一定角速度で曲がりつつ減速(巻きひげ。約1.6周の内向き渦巻き)
//       凍結後              : 渦の中心で停止して溜まる(蕾)
//       KRK_BLOOM_TIME 以降 : 溜まった弾が輪(リング)ごとに時間差で放射状に開花
//
//   使用素材: 小玉(茎・巻きひげ)、鱗弾(葉)、中玉(蕾・種)、カード弾(花弁)
//   乱数は使用していない(リプレイ安全)。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {

    // ============================================================
    //  定数
    // ============================================================

    // ---- 全体の時間構成 ----
    constexpr int    KRK_TIER_NUM = 3;     // 段数（浅い→中→ほぼ真下）
    constexpr int    KRK_TIER_START = 60;    // 1段目を始めるフレーム
    constexpr int    KRK_TIER_INTERVAL = 100;   // 段と段の間隔フレーム
    constexpr int    KRK_CYCLE = 780-300;   // パターン1周のフレーム数（以降は繰り返し）

    // ---- 蔓（茎）----
    constexpr int    KRK_EMIT_INTERVAL = 2;     // 何フレームごとに1発撃つか（1にすると密度2倍）
    constexpr int    KRK_EMIT_FRAMES = 100;   // 蔓を撃ち続けるフレーム数（弾数 = これ / 間隔）
    constexpr int    KRK_STEM_FRAMES = 100;   // 茎として進むフレーム数
    constexpr double KRK_STEM_SPEED = 2.6;   // 茎の速さ
    constexpr double KRK_WAVE_AMP = 70.0 * DX_PI / 180.0; // S字の振れ幅（進行方向の揺れ角）
    constexpr double KRK_WAVE_PERIOD = 80.0;  // S字1周期のフレーム数

    // ---- 巻きひげ ----
    constexpr double KRK_COIL_OMEGA = 7.0 * DX_PI / 180.0;  // 毎フレームの回転角
    constexpr double KRK_COIL_DECAY = 0.975; // 毎フレームの速度減衰率
    constexpr double KRK_FREEZE_SPEED = 0.3;   // この速度以下になったら停止（蕾に合流）

    // ---- 葉 ----
    constexpr int    KRK_LEAF_AGE_1 = 20;    // 葉を出す茎の経過フレーム（S字の頂点1）
    constexpr int    KRK_LEAF_AGE_2 = 60;    // 同（逆側の頂点）
    constexpr int    KRK_LEAF_STEP = 6;     // 何発に1発の茎弾から葉を出すか
    constexpr double KRK_LEAF_ANGLE = 60.0 * DX_PI / 180.0; // 茎の進行方向からの開き角
    constexpr double KRK_LEAF_SPEED = 1.5;   // 葉の初速
    constexpr double KRK_LEAF_DECAY = 0.985; // 葉の減速率
    constexpr double KRK_LEAF_MIN_SPEED = 0.9;   // 葉の最低速度
    constexpr double KRK_LEAF_FALL = 0.015*0.5; // 葉が真下へ向きを変える割合（毎フレーム）

    // ---- 開花 ----
    constexpr int    KRK_BLOOM_TIME = 300;   // 蔓の発射開始から開花までのフレーム（全弾の凍結後になる値）
    constexpr int    KRK_PETALS = 10;    // 1つの輪あたりの花弁数
    constexpr int    KRK_RING_DELAY = 10;    // 輪ごとの開花の時間差フレーム
    constexpr double KRK_PETAL_SPEED = 2.4;   // 花弁の最高速度
    constexpr double KRK_SEED_SPEED = 3.2;   // 種（蕾の中玉）の最高速度
    constexpr double KRK_BLOOM_START_SPD = 0.4;   // 開花直後の速度
    constexpr double KRK_BLOOM_ACCEL = 0.06;  // 開花後の加速度

    // ============================================================
    //  弾の状態（sEnemyShot::param_i[0]）
    // ============================================================
    enum KrkState {
        KRK_ST_STEM = 0,  // 茎として進行中
        KRK_ST_COIL = 1,  // 巻きひげとして渦を巻き中
        KRK_ST_HOLD = 2,  // 渦の中心で停止して開花待ち
        KRK_ST_BLOOM = 3,  // 開花後に加速して飛んでいく（花弁・種）
        KRK_ST_LEAF = 4,  // 葉
        KRK_ST_BUD = 5,  // 蕾（開花時に種として飛ぶ）
    };

    // ============================================================
    //  パラメータの使い分け
    //   sEnemyShotSet（蔓1本）
    //     muki        : 蔓の基準角（茎が進む大まかな方向）
    //     param_d[0]  : 波の符号(+1 / -1)
    //     param_d[1]  : 開花時の狙い角（開花の瞬間に計算）
    //     param_d[2,3]: 巻きひげの中心(蕾)の座標
    //     param_i[0]  : 茎の色  param_i[1]: 蕾を作成済みか  param_i[2]: 巻きひげの色  param_i[3]: 葉の色
    //   sEnemyShot
    //     param_i[0]  : 状態(KrkState)  param_i[1]: 発射番号
    //     param_d[0]  : 開花後の最高速度
    // ============================================================

    // 弾を ShotSet のリストの末尾に連結する
    void KrkLinkShot(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pEnemyShot)
    {
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    // 弾を1発生成して連結する
    sEnemyShot* KrkNewShot(sEnemyShotSet* pEnemyShotSet, double x, double y,
        double muki, double speed, int kind, int state)
    {
        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = x;
        pEnemyShot->y = y;
        pEnemyShot->muki = muki;
        pEnemyShot->speed = speed;
        pEnemyShot->kind = kind;
        pEnemyShot->param_i[0] = state;
        KrkLinkShot(pEnemyShotSet, pEnemyShot);
        return pEnemyShot;
    }

    // 角度差を -π 〜 π に正規化する
    double KrkNormalizeAngle(double a)
    {
        while (a > DX_PI)  a -= 2.0 * DX_PI;
        while (a < -DX_PI) a += 2.0 * DX_PI;
        return a;
    }

    // 茎の弾の位置から左右に葉（鱗弾）を1枚ずつ出す
    void KrkSpawnLeaves(sEnemyShotSet* pEnemyShotSet, const sEnemyShot* pStem)
    {
        for (int side = -1; side <= 1; side += 2) {
            double leafMuki = pStem->muki + side * KRK_LEAF_ANGLE;
            KrkNewShot(pEnemyShotSet, pStem->x, pStem->y, leafMuki, KRK_LEAF_SPEED,
                img_enemyShotScale[pEnemyShotSet->param_i[3]], KRK_ST_LEAF);
        }
    }

    // ============================================================
    //  弾幕：蔓1本（1つの ShotSet が1本の蔓を担当）
    // ============================================================
    void ShotKarakusaVine(sEnemyShotSet* pEnemyShotSet)
    {
        const double sign = pEnemyShotSet->param_d[0];

        // ---- 蔓の発射 ----
        if (pEnemyShotSet->count < KRK_EMIT_FRAMES && pEnemyShotSet->count % KRK_EMIT_INTERVAL == 0) {
            sEnemyShot* pNew = KrkNewShot(pEnemyShotSet, pEnemyShotSet->x, pEnemyShotSet->y,
                pEnemyShotSet->muki, KRK_STEM_SPEED,
                img_enemyShotSmallBall[pEnemyShotSet->param_i[0]], KRK_ST_STEM);
            pNew->param_i[1] = pEnemyShotSet->count / KRK_EMIT_INTERVAL; // 発射番号
        }

        // ---- 開花の瞬間：効果音と、花の狙い角を決める ----
        if (pEnemyShotSet->count == KRK_BLOOM_TIME) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
            pEnemyShotSet->param_d[1] = atan2(player.y - pEnemyShotSet->param_d[3],
                player.x - pEnemyShotSet->param_d[2]);
        }

        // ---- 各弾の更新 ----
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            int state = pShot->param_i[0];

            // 茎から巻きひげへの切り替え
            if (state == KRK_ST_STEM && pShot->count >= KRK_STEM_FRAMES) {
                state = pShot->param_i[0] = KRK_ST_COIL;
                pShot->kind = img_enemyShotSmallBall[pEnemyShotSet->param_i[2]];
            }

            switch (state) {
            case KRK_ST_STEM: {
                // 経過フレームだけで決まる軌道：進行方向を sin で揺らす（S字）
                int age = pShot->count;
                pShot->muki = pEnemyShotSet->muki
                    + sign * KRK_WAVE_AMP * sin(2.0 * DX_PI * age / KRK_WAVE_PERIOD);
                pShot->speed = KRK_STEM_SPEED;

                // S字の頂点で葉を出す（左右交互に近い位置から）
                int idx = pShot->param_i[1];
                if ((age == KRK_LEAF_AGE_1 && idx % KRK_LEAF_STEP == 0) ||
                    (age == KRK_LEAF_AGE_2 && idx % KRK_LEAF_STEP == KRK_LEAF_STEP / 2)) {
                    KrkSpawnLeaves(pEnemyShotSet, pShot);
                }
                break;
            }

            case KRK_ST_COIL:
                // 一定角速度で曲がりつつ減速：内向きの渦巻きになる
                pShot->muki -= sign * KRK_COIL_OMEGA;
                pShot->speed *= KRK_COIL_DECAY;
                if (pShot->speed <= KRK_FREEZE_SPEED) {
                    // 渦の中心で停止
                    pShot->speed = 0.0;
                    pShot->param_i[0] = KRK_ST_HOLD;
                    if (pEnemyShotSet->param_i[1] == 0) {
                        // 最初に停止した弾の位置を渦の中心とし、蕾（白い中玉）を置く
                        pEnemyShotSet->param_i[1] = 1;
                        pEnemyShotSet->param_d[2] = pShot->x;
                        pEnemyShotSet->param_d[3] = pShot->y;
                        sEnemyShot* pBud = KrkNewShot(pEnemyShotSet, pShot->x, pShot->y, DX_PI / 2.0, 0.0,
                            img_enemyShotMediumBall[6], KRK_ST_BUD);
                        pBud->param_d[0] = KRK_SEED_SPEED;
                    }
                }
                break;

            case KRK_ST_HOLD: {
                // 開花待ち：自分の輪の開花時刻になったら花弁(カード弾)として放射する
                int idx = pShot->param_i[1];
                int ring = idx / KRK_PETALS;
                int j = idx % KRK_PETALS;
                if (pEnemyShotSet->count >= KRK_BLOOM_TIME + ring * KRK_RING_DELAY) {
                    // 1輪目は自機方向が花弁の隙間になるようにずらし、輪ごとに半花弁ずつ回す
                    double petalMuki = pEnemyShotSet->param_d[1]
                        + (j + 0.5 + 0.5 * ring) * (2.0 * DX_PI / KRK_PETALS);
                    pShot->param_i[0] = KRK_ST_BLOOM;
                    pShot->kind = img_enemyShotCard[(ring % 2 == 0) ? 0 : 5]; // 赤・マゼンタ
                    pShot->muki = petalMuki;
                    pShot->speed = KRK_BLOOM_START_SPD;
                    pShot->param_d[0] = KRK_PETAL_SPEED;
                }
                break;
            }

            case KRK_ST_BUD:
                // 蕾：開花と同時に、自機へ向かう種として飛ぶ（1輪目の隙間を通る）
                if (pEnemyShotSet->count >= KRK_BLOOM_TIME) {
                    pShot->param_i[0] = KRK_ST_BLOOM;
                    pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->speed = KRK_BLOOM_START_SPD;
                }
                break;

            case KRK_ST_BLOOM:
                // 開花後：最高速度まで加速
                pShot->speed += KRK_BLOOM_ACCEL;
                if (pShot->speed > pShot->param_d[0]) pShot->speed = pShot->param_d[0];
                break;

            case KRK_ST_LEAF: {
                // 葉：減速しながら、ゆっくり真下へ向きを変えて舞い落ちる
                pShot->speed *= KRK_LEAF_DECAY;
                if (pShot->speed < KRK_LEAF_MIN_SPEED) pShot->speed = KRK_LEAF_MIN_SPEED;
                double diff = KrkNormalizeAngle(DX_PI / 2.0 - pShot->muki);
                pShot->muki += diff * KRK_LEAF_FALL;
                break;
            }
            }

            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            pShot = pShot->next;
        }
    }

    // ============================================================
    //  蔓1本分の ShotSet を生成する
    // ============================================================
    void KrkCreateVine(double baseMuki, double sign, int stemColor, int coilColor, int leafColor)
    {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKarakusaVine;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = baseMuki;
        pEnemyShotSet->alive = KRK_EMIT_FRAMES + 2; // 撃ち終わるまでは確実に存在させる
        pEnemyShotSet->param_d[0] = sign;
        pEnemyShotSet->param_i[0] = stemColor;
        pEnemyShotSet->param_i[2] = coilColor;
        pEnemyShotSet->param_i[3] = leafColor;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 1段分（左右 × 正位相・逆位相の計4本）を生成する
    void KrkCreateTier(int tier)
    {
        // 水平から下向きに何度傾けるか（浅い → 中 → ほぼ真下）
        static const double tierAngleDeg[KRK_TIER_NUM] = { 25.0, 55.0, 85.0 };
        const double a = tierAngleDeg[tier] * DX_PI / 180.0;

        StopAndPlaySoundMem(sound_enemyCharge);

        for (int side = 1; side >= -1; side -= 2) {          // +1: 右, -1: 左
            const double base = (side > 0) ? a : DX_PI - a;   // 左右対称
            for (int s = 1; s >= -1; s -= 2) {               // +1: 正位相(緑), -1: 逆位相(シアン)
                const double sign = (side > 0) ? s : -s;      // 左は鏡像なので符号を反転
                if (s > 0) {
                    KrkCreateVine(base, sign, 2, 1, 2);       // 茎:緑  巻きひげ:黄  葉:緑
                }
                else {
                    KrkCreateVine(base, sign, 3, 8, 8);       // 茎:シアン  巻きひげ:橙  葉:橙
                }
            }
        }
    }

} // namespace

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_Karakusa_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    // 蔓の見た目は敵の位置に依存するので、パターン中は動かさない。
    const int t = count % KRK_CYCLE;
    for (int tier = 0; tier < KRK_TIER_NUM; tier++) {
        if (t == KRK_TIER_START + tier * KRK_TIER_INTERVAL) {
            KrkCreateTier(tier);
        }
    }
}