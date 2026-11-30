// ============================================================
//  enemyPat_amplifyEcho.cpp
//  東方神霊廟 2面BOSS 幽谷響子
//  山彦「アンプリファイエコー」(Hard / Lunatic) の再現実装
//
//  【原作の仕組み(調査結果)】
//   ・響子はまず画面の外側へ向かって弾(鱗弾)を連続的に放つ
//   ・画面の外へ消えた弾は、しばらくすると画面の端から「こだま」として
//     反射して戻ってくる (=遠距離の山彦)
//   ・Easy/Normal の「ロングレンジエコー」と同枠で、Hard/Lunatic の
//     「アンプリファイエコー」は戻ってくるこだまが「増幅」しており、
//     帰還時にさらに弾が飛び散って画面が火の網になる
//
//  【実装方法】
//   ・EnemyPat_AmplifyEcho_Zai() が一定間隔で「咆哮」のセットを生成する
//   ・セットのパターン関数 ShotAmplifyEcho() が、弾を画面の外
//     (端から REFLECT_MARGIN = 12px 先) まで飛ばしてから反射させ帰還させる
//     ※ メインルーチンは画面外へ margin(=20px) 出た弾を自動消去するため、
//        12px 先で反射させれば消される前にこだまとして戻せる
//   ・画面内へ帰還した瞬間にこだま弾(分身)を増幅発生させる
//     「戻ってきた音が大きくなる」= 弾数が増える+弾速が上がる、で表現
//   ・放射中はシアン、帰還後はマゼンタ、こだまは白と色を変え、
//     どの段階の弾か見分けやすくしている
//
//  【使用素材(enemyPat_sampleForAI.cpp の素材一覧から選定)】
//   ・弾種: 鱗弾(4.0x3.0) … 原作のこの符卡で使われる弾。
//           数が多くなる火の網を小さな弾で構成するのに適する。
//           小玉は識別性が低く、大玉(20x20)は画面480x480では過大なため不採用。
//           銃弾/菱形弾/中楕円弾/短レーザー/カード弾は音波・こだまの
//           丸いイメージと合わないため不採用。
//   ・弾の色: 3:シアン(放射中) → 5:マゼンタ(帰還・増幅後) → 6:白(こだま)
//   ・効果音: sound_enemyCharge(開幕の予告音=声を溜める)
//            sound_enemyShot_medium(咆哮=弾の放射)
//            sound_enemyShot_light(こだまの帰還音・間引き再生)
//   ・自由パラメータ: pEnemyShot->param_i[0]=弾の役割 / param_i[1]=こだま発生待ち
//                    pEnemyShotSet->param_i[0]=こだま音の間引き用フレーム
//
//  【仕様上の注意】
//   ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントは
//     メインルーチンが行う仕様のため、ここでは読み取りにのみ使用する
//   ・画面外に出た弾の消去はメインルーチンが行うため、このファイルでは
//     弾を delete しない(すべての弾は最終的に画面外へ出て自動消去される)
//   ・GetRand(x) は 0 以上 x 以下の x+1 種類の整数を返すので、
//     こだまの速度の乱数で使用する際は範囲に注意している
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ================= 調整用定数(ここをいじって難易度調整) =================
#define WAVE_INTERVAL   50      // 咆哮(セット生成)の間隔(フレーム)
#define WAVE_NUM        7*7       // 1回の咆哮で放つ弾の数
#define WAVE_SPREAD     (DX_PI * 5.0 / 12.0) // 放射の扇の半角(75度)
#define WAVE_SPEED      3.2     // 放射時の弾速
#define REFLECT_MARGIN  12.0    // 画面端の外どこで反射させるか(margin=20より小さく!)
#define AMPLIFY_RATE    1.35    // 反射(帰還)時の弾速の増幅率
#define ECHO_NUM        2       // 帰還時に増幅して飛び出すこだま弾の数
#define ECHO_ANGLE      (DX_PI / 7.0)        // こだまの広がり角
#define ECHO_SPEED      1.6     // こだま弾の最低速度(乱数で若干ばらす)
#define ECHO_SOUND_WAIT 12      // こだま音を鳴らす最小間隔(フレーム)

// pEnemyShot->param_i[0] : 弾の役割
#define ROLE_OUT    0           // 放射中(画面の外へ飛んでいく弾)
#define ROLE_BACK   1           // 反射して帰還中(こだま発生待ち)
#define ROLE_ECHO   2           // 増幅で生まれたこだま弾(反射しない)

// 弾の色(0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙)
#define COLOR_OUT   3           // シアン  = 放射中の弾
#define COLOR_BACK  5           // マゼンタ = 帰還した弾(増幅後)
#define COLOR_ECHO  6           // 白      = こだま(分身)

// ================= 増幅: こだま弾(分身)の追加 =================
// 帰還弾の位置に、進行方向の左右対称に広がるこだまをリスト末尾へ追加する
static void SpawnEcho(sEnemyShotSet* pEnemyShotSet, double x, double y, double muki)
{
    sEnemyShot* pEcho;
    for (int i = 0; i < ECHO_NUM; i++) {
        pEcho = new sEnemyShot;
        pEcho->x = x;
        pEcho->y = y;
        // 帰還弾の進行方向を中心に左右対称へ広げる
        pEcho->muki = muki + (i - (ECHO_NUM - 1) / 2.0) * (ECHO_ANGLE * 2.0 / ECHO_NUM);
        // GetRand(80) は 0～80 の 81 種類を返す → 速度は 1.60～2.40 になる
        pEcho->speed = ECHO_SPEED + GetRand(80) / 100.0;
        pEcho->kind = img_enemyShotScale[COLOR_ECHO]; // 白の鱗弾
        pEcho->param_i[0] = ROLE_ECHO; // こだまは反射も増幅もしない

        pEcho->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEcho->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEcho;
        pEnemyShotSet->pEnemyShotHead->prev = pEcho;
    }
}

// ================= 反射(こだまとして帰還する) =================
// 位置と向きの反転は呼び出し側で行い、ここで「増幅」を適用する
static void ReflectShot(sEnemyShot* pShot)
{
    pShot->speed *= AMPLIFY_RATE;                     // 増幅: 音が大きくなる=速くなる
    pShot->kind = img_enemyShotScale[COLOR_BACK];     // 帰還弾はマゼンタへ
    pShot->param_i[0] = ROLE_BACK;
    pShot->param_i[1] = 1;                            // 帰還時にこだまを発生させる
}

// ================= 咆哮のセット: 放射→反射→増幅 =================
static void ShotAmplifyEcho(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    if (pEnemyShotSet->count == 0) {
        // 咆哮: プレイヤーとは逆の「画面の外側」へ扇状に鱗弾を放つ
        StopAndPlaySoundMem(sound_enemyShot_medium);

        for (int i = 0; i < WAVE_NUM; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // 真上(-90度)を中心にした扇状(原作どおり画面外へ放つ)
            pEnemyShot->muki = pEnemyShotSet->muki
                + ((WAVE_NUM - 1) / -2.0 + i) * (WAVE_SPREAD * 2.0 / (WAVE_NUM - 1));
            pEnemyShot->speed = WAVE_SPEED;
            pEnemyShot->kind = img_enemyShotScale[COLOR_OUT]; // シアンの鱗弾
            pEnemyShot->param_i[0] = ROLE_OUT;
            pEnemyShot->param_i[1] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 弾の移動・反射・増幅処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        if (pShot->param_i[0] == ROLE_OUT) {
            // 放射中の弾だけが画面の外で反射する(=山彦のこだま)
            // 左右の壁(x) / 奥(y) のどれか1面のみ反射し、残りは次フレームで判定
            if (pShot->x < -REFLECT_MARGIN && cos(pShot->muki) < 0.0) {
                pShot->x = -REFLECT_MARGIN;             // 左の谷の壁で反射
                pShot->muki = DX_PI - pShot->muki;      // 水平成分を反転
                ReflectShot(pShot);
            }
            else if (pShot->x > 480.0 + REFLECT_MARGIN && cos(pShot->muki) > 0.0) {
                pShot->x = 480.0 + REFLECT_MARGIN;      // 右の谷の壁で反射
                pShot->muki = DX_PI - pShot->muki;
                ReflectShot(pShot);
            }
            else if (pShot->y < -REFLECT_MARGIN && sin(pShot->muki) < 0.0) {
                pShot->y = -REFLECT_MARGIN;             // 奥(画面の外)で反射
                pShot->muki = -pShot->muki;             // 垂直成分を反転
                ReflectShot(pShot);
            }
        }
        else if (pShot->param_i[0] == ROLE_BACK && pShot->param_i[1] == 1) {
            // 帰還弾が画面内へ戻ってきた瞬間に、こだまを「増幅」させる
            if (pShot->x >= 0.0 && pShot->x <= 480.0 && pShot->y >= 0.0 && pShot->y <= 480.0) {
                pShot->param_i[1] = 0; // こだまの発生は1回だけ

                SpawnEcho(pEnemyShotSet, pShot->x, pShot->y, pShot->muki);

                // こだまの帰還音(毎フレーム鳴らないよう間引いて再生)
                if (pEnemyShotSet->count - pEnemyShotSet->param_i[0] >= ECHO_SOUND_WAIT) {
                    StopAndPlaySoundMem(sound_enemyShot_light);
                    pEnemyShotSet->param_i[0] = pEnemyShotSet->count;
                }
            }
        }

        // 画面外へ出た弾の消去はメインルーチンが行うため、ここでは何もしない
        pShot = pShot->next;
    }
}

// ================= 敵本体のパターン: 山彦「アンプリファイエコー」 =================
void EnemyPat_AmplifyEcho_Zai()
{
    static int muki;       // 左右移動の向き
    static int shot_count; // 咆哮した回数

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0+100;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;

        // 開幕の予告音(声を溜めているイメージ)
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    else {
        // 響子は画面上部を往復する(位置によってこだまの帰還する壁が変わる)
        enemy.x += 0.6 * (double)muki;
        if (enemy.x > 400.0) muki = -1;
        if (enemy.x < 80.0)  muki = 1;
    }

    // 一定間隔で「咆哮」のセットを生成する
    if (count % WAVE_INTERVAL == 30) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotAmplifyEcho;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        // 放射の基準方向は真上(=プレイヤーと逆の画面外側)
        pEnemyShotSet->muki = -DX_PI / 2.0;
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 600; // こだまの帰還が続くため存在保証は長めに確保

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}