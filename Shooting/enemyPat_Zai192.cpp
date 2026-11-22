// ============================================================
//  enemyPat_tmp.cpp
//  弾幕パターン: 渦符『螺旋練玉』(螺旋丸モチーフ)
//
//  【構成】(60fps想定 / sEnemyShotSet->count 基準)
//    [集気]   0〜48  : 鱗弾の風が渦を巻いて中心に吸い込まれ、
//                      コア(大玉クラスタ)と外殻(中玉2層)が
//                      回転しながら組み上がる
//    [突進]  49〜197 : 完成した球がプレイヤーへ低速ホーミング。
//                      移動中は小弾の螺旋の尾を回転散布
//    [溜め] 198〜215 : 公転が2倍速に加速し球が収縮(チャージ予告)
//    [爆裂] 216〜227 : 外殻を渦状に慣性放出、コアは消滅して
//                      小弾の螺旋流が全方向へ噴出
//
//  【素材選定】enemyPat_sampleForAI.cpp の一覧より抜粋
//    大玉(20x20)   色4:青     → コア(球体本体のクラスタ)
//    中玉(7x7)     色3:シアン → 内殻(右回り公転)
//    中玉(7x7)     色6:白     → 外殻(左回り公転・色で2層を区別)
//    鱗弾(4x3)     色3:シアン → 集気の吸い込み風(方向性のある破片)
//    小玉(2.5x2.5) 色3/色6    → 突進の螺旋尾と爆裂の螺旋流
//    効果音: sound_enemyCharge(集気と溜めの予告音) /
//            sound_enemyShot_heavy(突進開始) /
//            sound_enemyShot_extreme(爆裂)
//
//  【仕様上の留意】
//    - count / pEnemyShotSet->count / pEnemyShot->count のインクリメント、
//      画面外(margin越え)の弾消去はメインルーチンが行うため、ここでは行わない。
//      (delete は「風の吸収」「爆発時のコア消滅」のようなイベント性の消去のみ)
//    - GetRand(x) は 0以上x以下の x+1種を返す。
//    - 球の接触ダメージ仕様(継続ダメージ/ノックバック等)はメインルーチンの
//      当たり判定に依存するため、このファイルでは扱わない。
//
//  【難易度調整の目安】
//    Easy   : RZ_SHELL_OMEGA を約0.12に、尾の放出を3フレームおきに、
//             RZ_TRAIL_SPEED 2.0 / RZ_BURST_SPEED 3.0
//    Normal : 本ファイルの既定値
//    Hard   : RZ_SHELL_OMEGA を約0.23に、外殻を各6個の3層に増やす、
//             RZ_TRAIL_SPEED 3.0 / RZ_RUSH_TURN を約0.045に
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// パラメータ(難易度調整はここ)
// ------------------------------------------------------------
// フェーズ境界 (sEnemyShotSet->count 基準)
static const int RZ_FORM_END = 48;   // 集気 終了フレーム
static const int RZ_RUSH_END = 198+120;  // 突進 終了フレーム (48 + 150)
static const int RZ_CHARGE_END = 216+120;  // 溜め 終了フレーム (198 + 18)
static const int RZ_BURST_END = 228+120;  // 爆裂放出 終了フレーム (216 + 12)

// 球体の形状
static const double RZ_CORE_R = 12.0;    // コア外周ボールの公転半径
static const double RZ_SHELL_R = 30.0;    // 内殻の公転半径
static const double RZ_SHELL_R_OUT = 38.0;    // 外殻の公転半径
static const double RZ_CORE_SPIN = 0.0262;  // コア自転角速度 rad/frame (約1.5°)
static const double RZ_SHELL_OMEGA = 0.1745;  // 内殻公転角速度 rad/frame (10° 右回り)
static const double RZ_SHELL_OMEGA2 = -0.1396; // 外殻公転角速度 rad/frame (-8° 左回り)
static const double RZ_WIND_R = 60.0;    // 集気風の発生半径

// 突進・尾・爆裂
static const double RZ_RUSH_SPEED = 1.2;     // 球の移動速度 px/frame
static const double RZ_RUSH_TURN = 0.032;   // ホーミング旋回角速度 rad/frame (約1.8°)
static const double RZ_TRAIL_SPEED = 2.5;     // 螺旋尾の速度
static const double RZ_TRAIL_STEP = 0.2618;  // 螺旋尾の放出角ステップ (15°)
static const double RZ_BURST_SPEED = 3.5;     // 外殻爆裂の速度
static const double RZ_FLOW_SPEED = 3.2;     // 爆裂螺旋流(小弾)の速度

// 弾の役割ID (sEnemyShot->param_i[0] に保存)
enum {
    RZ_CORE_CENTER = 0, // コア中心(大玉)
    RZ_CORE_OUTER = 1, // コア外周(大玉6個)
    RZ_SHELL_IN = 2, // 内殻(中玉シアン4個・右回り)
    RZ_SHELL_OUT = 3, // 外殻(中玉白4個・左回り)
    RZ_WIND = 4, // 集気の吸い込み風(鱗弾)
    RZ_FREE = 9  // 自由飛行弾(螺旋尾・爆裂後の外殻・螺旋流)
};

// ------------------------------------------------------------
// 補助関数
// ------------------------------------------------------------
// 0.0〜1.0 をスムーズに補間する(球の組み上げ演出用イージング)
static double RZ_Ease(double t)
{
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    return t * t * (3.0 - 2.0 * t);
}

// 角度差を [-PI, PI] に正規化する
static double RZ_AngleDiff(double target, double current)
{
    double d = target - current;
    while (d > DX_PI) d -= 2.0 * DX_PI;
    while (d < -DX_PI) d += 2.0 * DX_PI;
    return d;
}

// 弾をリンクリストから外して削除する
// ※画面外消去はメインルーチン担当。ここでは吸収・消滅のような
//   パターン上のイベントでのみ使用する
static void RZ_EraseShot(sEnemyShot* pShot)
{
    pShot->prev->next = pShot->next;
    pShot->next->prev = pShot->prev;
    delete pShot;
}

// 弾をセットのリストへ追加する(位置はセット中心で仮初期化)
static sEnemyShot* RZ_CreateShot(sEnemyShotSet* pSet, int role, int slot, int kindImg)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = pSet->x;
    pShot->y = pSet->y;
    pShot->kind = kindImg;
    pShot->param_i[0] = role;
    pShot->param_i[1] = slot;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// ------------------------------------------------------------
// 弾幕: 螺旋練玉
// ワークの割り当て:
//   pSet->param_d[1] : 内殻の累積回転角
//   pSet->param_d[2] : 外殻の累積回転角
//   pSet->param_d[3] : コアの累積自転角
//   pSet->param_i[1] : 螺旋尾の放出カウンタ(放出ごとに+1)
//   pShot->param_i[0]: 役割ID / pShot->param_i[1]: スロット番号
// ------------------------------------------------------------
static void ShotRasengan(sEnemyShotSet* pSet)
{
    if (pSet->pEnemyShotHead == nullptr) return;

    const int c = pSet->count;

    // 回転角の蓄積(溜め中は2倍速で「練り」が加速する)
    double spinMul = (c >= RZ_RUSH_END && c < RZ_CHARGE_END) ? 2.0 : 1.0;
    pSet->param_d[1] += RZ_SHELL_OMEGA * spinMul;
    pSet->param_d[2] += RZ_SHELL_OMEGA2 * spinMul;
    pSet->param_d[3] += RZ_CORE_SPIN * spinMul;

    // 溜め中は球が収縮する(チャージ感を出す)
    double compress = 1.0;
    if (c >= RZ_RUSH_END) compress = 1.0 - 0.18 * RZ_Ease((c - RZ_RUSH_END) / 18.0);

    // ---------- フェーズごとの生成・遷移処理 ----------
    if (c <= RZ_FORM_END) {
        // ===== 集気: チャクラを練り上げて球を組み上げる =====
        if (c == 2) {
            // 予告音
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

            RZ_CreateShot(pSet, RZ_CORE_CENTER, 0, img_enemyShotLargeBall[4]); // 大玉・青
        }
        // コア外周(大玉6個)を4フレームおきに起動
        if (c >= 6 && c <= 26 && (c - 6) % 4 == 0) {
            RZ_CreateShot(pSet, RZ_CORE_OUTER, (c - 6) / 4, img_enemyShotLargeBall[4]);
        }
        // 内殻(中玉シアン4個)を4フレームおきに起動
        if (c >= 30 && c <= 42 && (c - 30) % 4 == 0) {
            RZ_CreateShot(pSet, RZ_SHELL_IN, (c - 30) / 4, img_enemyShotMediumBall[3]);
        }
        // 外殻(中玉白4個)を4フレームおきに起動
        if (c >= 34 && c <= 46 && (c - 34) % 4 == 0) {
            RZ_CreateShot(pSet, RZ_SHELL_OUT, (c - 34) / 4, img_enemyShotMediumBall[6]);
        }
        // 吸い込みの風(鱗弾シアン): 外周から渦を描いて中心へ吸い込まれる
        if (c > 0 && c < 42 && c % 3 == 0) {
            // GetRand(x)は0以上x以下を返すので (GetRand(40)-20) は -20〜20 の41種
            double wa = c * 0.1745 + (GetRand(40) - 20) * (DX_PI / 180.0);
            sEnemyShot* pWind = RZ_CreateShot(pSet, RZ_WIND, 0, img_enemyShotScale[3]);
            pWind->x = pSet->x + RZ_WIND_R * cos(wa);
            pWind->y = pSet->y + RZ_WIND_R * sin(wa);
            pWind->muki = atan2(pSet->y - pWind->y, pSet->x - pWind->x) + 0.8;
            pWind->speed = 5.0;
        }
    }
    else if (c < RZ_RUSH_END) {
        // ===== 突進: 球ごとプレイヤーへ低速ホーミング =====
        if (c == RZ_FORM_END + 1) {
            pSet->muki = atan2(player.y - pSet->y, player.x - pSet->x);
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
        }
        // 追尾(旋回角速度を制限して回避余地を残す)
        double target = atan2(player.y - pSet->y, player.x - pSet->x);
        double diff = RZ_AngleDiff(target, pSet->muki);
        if (diff > RZ_RUSH_TURN) diff = RZ_RUSH_TURN;
        if (diff < -RZ_RUSH_TURN) diff = -RZ_RUSH_TURN;
        pSet->muki += diff;
        pSet->x += RZ_RUSH_SPEED * cos(pSet->muki);
        pSet->y += RZ_RUSH_SPEED * sin(pSet->muki);

        // 螺旋の尾: 2フレームおきに放出角を15°ずつ回す回転散布(全周に螺旋の谷ができる)
        if (c % 2 == 0) {
            pSet->param_i[1]++;
            double ta = pSet->muki + pSet->param_i[1] * RZ_TRAIL_STEP;
            sEnemyShot* pTrail = RZ_CreateShot(pSet, RZ_FREE, 0,
                (pSet->param_i[1] % 2 == 0) ? img_enemyShotSmallBall[6] : img_enemyShotSmallBall[3]);
            pTrail->muki = ta;
            pTrail->speed = RZ_TRAIL_SPEED;
        }
    }
    else if (c < RZ_CHARGE_END) {
        // ===== 溜め: 回転加速と収縮は冒頭の共通処理が担当(ここでは予告音のみ) =====
        if (c == RZ_RUSH_END) {
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }
    }
    else if (c < RZ_BURST_END) {
        // ===== 爆裂 =====
        if (c == RZ_CHARGE_END) {
            // 外殻を自由弾に変換する。公転の運動を接線方向へ受け渡すイメージで
            // 進行方向を公転角から45°傾けて放出し、渦がほどけるように飛ばす
            // コアは消滅させる(吸い込みの風はこの時点で存在しない)
            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                sEnemyShot* pNext = pShot->next;
                int role = pShot->param_i[0];
                if (role == RZ_SHELL_IN || role == RZ_SHELL_OUT) {
                    double base = (role == RZ_SHELL_IN) ? pSet->param_d[1]
                        : pSet->param_d[2] + DX_PI / 4.0;
                    double a = base + pShot->param_i[1] * DX_PI / 2.0;
                    pShot->muki = a + ((role == RZ_SHELL_IN) ? DX_PI / 4.0 : -DX_PI / 4.0);
                    // GetRand(x)は0以上x以下を返すので 0.90〜1.10倍(±10%)の個体差で輪を歪める
                    pShot->speed = RZ_BURST_SPEED * (0.9 + GetRand(20) / 100.0);
                    pShot->param_i[0] = RZ_FREE;
                }
                else if (role == RZ_CORE_CENTER || role == RZ_CORE_OUTER) {
                    RZ_EraseShot(pShot);
                }
                pShot = pNext;
            }

            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        }
        // コアの代わりに小弾の螺旋流を全方向へ(12フレームで1回転)
        double fa = (c - RZ_CHARGE_END) * (DX_PI / 6.0);
        sEnemyShot* pFlow = RZ_CreateShot(pSet, RZ_FREE, 0,
            (c % 2 == 0) ? img_enemyShotSmallBall[3] : img_enemyShotSmallBall[6]);
        pFlow->muki = fa;
        pFlow->speed = RZ_FLOW_SPEED;
    }
    else {
        // ===== 終了: 自由弾の飛行更新のみ、下の共通処理で継続する =====
        // ※自由弾の位置更新はこのパターン関数が担当するため、
        //   関数ポインタを外したり return したりしてはいけない
    }

    // ---------- 毎フレーム共通: 弾の位置更新 ----------
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next;
        int role = pShot->param_i[0];

        if (role == RZ_CORE_CENTER) {
            // コア中心はセット位置に固定
            pShot->x = pSet->x;
            pShot->y = pSet->y;
        }
        else if (role == RZ_CORE_OUTER) {
            // コア外周: 6個の大玉がゆっくり自転 → 球が「練られている」ように見える
            double a = pSet->param_d[3] + pShot->param_i[1] * (DX_PI / 3.0);
            double r = RZ_CORE_R * compress * RZ_Ease(pShot->count / 15.0);
            pShot->x = pSet->x + r * cos(a);
            pShot->y = pSet->y + r * sin(a);
        }
        else if (role == RZ_SHELL_IN || role == RZ_SHELL_OUT) {
            // 外殻2層: 逆回転の公転で螺旋丸の乱れた渦を表現
            double base = (role == RZ_SHELL_IN) ? pSet->param_d[1]
                : pSet->param_d[2] + DX_PI / 4.0;
            double rBase = (role == RZ_SHELL_IN) ? RZ_SHELL_R : RZ_SHELL_R_OUT;
            double r = rBase * compress * RZ_Ease(pShot->count / 12.0);
            double a = base + pShot->param_i[1] * DX_PI / 2.0;
            pShot->x = pSet->x + r * cos(a);
            pShot->y = pSet->y + r * sin(a);
        }
        else if (role == RZ_WIND) {
            // 吸い込みの風: 中心へ向かう向きを0.8rad逸らして渦を作り、減速しながら吸収される
            double dx = pSet->x - pShot->x;
            double dy = pSet->y - pShot->y;
            double dist = sqrt(dx * dx + dy * dy);
            pShot->muki = atan2(dy, dx) + 0.8;
            pShot->speed = 5.0 * (1.0 - pShot->count / 30.0);
            if (pShot->speed < 0.0) pShot->speed = 0.0;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            // 画面外消去はメインルーチン担当のため、ここでは吸収判定でのみ削除する
            if (pShot->count >= 30 || dist < 12.0) {
                RZ_EraseShot(pShot);
            }
        }
        else { // RZ_FREE: 通常飛行
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pNext;
    }
}

// ============================================================
// 敵本体のパターン
// ============================================================
void EnemyPat_Rasengan_Zai()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 螺旋練玉を165フレーム間隔で発射する
    // (1球あたり 集気48+突進150+溜め18+爆裂12 ≒ 230フレーム + 飛散時間のため
    //  最大2球が同時進行する)
    if (count % 165 == 30) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotRasengan;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;

        // ワークの初期化(param_* は {} でゼロ初期化されるが明示しておく)
        pEnemyShotSet->param_d[1] = 0.0; // 内殻回転角
        pEnemyShotSet->param_d[2] = 0.0; // 外殻回転角
        pEnemyShotSet->param_d[3] = 0.0; // コア自転角
        pEnemyShotSet->param_i[1] = 0;   // 螺旋尾カウンタ

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
