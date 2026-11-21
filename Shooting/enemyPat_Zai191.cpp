//=============================================================================
//  弾幕パターン: 回収連鎖「ブーメラン・リターンクロス」
//
//  【アイデア】
//  大型弾をブーメランに見立て、「投擲(減速) → 遠点で一瞬停止 → 敵本体へ帰還」
//  の往復挙動を専用素材なしで表現する。
//   - Phase 1 投擲 : プレイヤー方向を基準にした扇状7方向へ大玉を発射。
//                    等加速度で減速し、遠点で速度0(ブーメランが刺さる瞬間)。
//   - Phase 2 帰還 : 敵本体の「現在位置」へ緩い追尾(8フレーム毎に再照準)で
//                    戻り、本体に近づいたら回収(消滅)。
//   - Phase 3 支援 : 帰還フェーズに合わせ、プレイヤー狙いの3-way中玉を連射。
//                    支援弾を避けて動いた先に、帰還するブーメランの弧が重なる。
//
//  【素材の選択(enemyPat_sampleForAI.cpp の素材一覧より抜粋)】
//   - 弾の種類は8種あるが、往復する軌跡を見せる本弾幕に必要なのは
//     「遠くからでも見える本体」と「直線的な危険を示す狙い弾」の2種のみ。
//   - ブーメラン本体: 大玉(20.0x20.0) 色8:橙 … 最大・最も目立つ弾で往復を強調。
//     中楕円弾も候補だったが、画像が muki で回転される保証が無いため不採用。
//   - 支援弾        : 中玉(7.0x7.0) 色6:白 … 狙い撃ちの定番で視認性が高い。
//     黒(7)は背景が暗い画面では視認できないため不採用。
//   - 効果音        : 投擲=sound_enemyShot_heavy / 支援射撃=sound_enemyShot_light
//
//  【仕様上の留意点】
//   - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと、
//     画面外へ出た弾の消去はメインルーチンが行うため、このファイルでは行わない。
//   - ただし帰還したブーメランは画面外に出ないので自動消去されない。
//     よって本体に到達した弾だけ、パターン関数側でリストから外して delete する。
//   - GetRand(x) は 0〜x の x+1 種を返す。±J の乱数は GetRand(2*J)-J で作る。
//   - 上方向・水平方向へ投げると遠点に達する前に画面外自動消去(margin)で
//     消えて帰還できなくなる。そのため投擲方向は真下±60°の扇に限定し、
//     扇の中心も真下±15°にクランプ、飛距離は真下ほど遠く・横ほど短くしている。
//=============================================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ================== ブーメラン本体のパラメータ(調整つまみ) ==================
static const int    BOOM_FLY_FRAMES = 90;   // Phase1: 減速しながら飛ぶフレーム数
static const int    BOOM_HOLD_FRAMES = 6;    // 遠点で停止して見せるフレーム数
static const int    BOOM_RET_ACCEL = 36;   // Phase2: 帰還速度まで加速するフレーム数
static const double BOOM_RET_SPEED = 5.5;  // 帰還時の最終速度
static const int    BOOM_REAIM_INTERVAL = 8;    // 帰還中の再照準間隔(小さいほど追尾が強い)
static const double BOOM_CATCH_DIST = 30.0; // 本体からこの距離以内で回収(消滅)
static const int    BOOM_RET_TIMEOUT = 300;  // 帰還フェーズの安全タイムアウト

static const double BOOM_OFFSETS_DEG[] = { 0.0, 20.0, -20.0, 40.0, -40.0, 60.0, -60.0 };
// 各投擲方向の飛距離(BOOM_OFFSETS_DEG と順番を対応)。横方向ほど短くする。
// ボスの移動範囲(x:約180〜298, y:40)と投擲角度から、全弾が画面内(x:0〜480)で
// 停止して帰還できるよう逆算した値。画面外に出ると margin で自動消去され、
// 帰還前に消えてブーメランにならないため。
static const double BOOM_DIST_TABLE[] = { 300.0, 260.0, 260.0, 190.0, 190.0, 160.0, 160.0 };
static const int    BOOM_NUM = sizeof(BOOM_OFFSETS_DEG) / sizeof(BOOM_OFFSETS_DEG[0]);
static const int    BOOM_JITTER_DEG = 3;     // 投擲角度のばらつき(±deg)
// 扇の中心のクランプ(真下±15°): ±(60°+3°)の投擲が水平を超えず、
// 中間角度(±20°,±40°)の長距離弾まで画面外に出ないようにするため。
static const double BOOM_BASE_MIN = 75.0 * DX_PI / 180.0;
static const double BOOM_BASE_MAX = 105.0 * DX_PI / 180.0;

// ================== 支援弾のパラメータ ==================
static const int    SUPPORT_START = BOOM_FLY_FRAMES;      // 支援射撃の開始(set count)
static const int    SUPPORT_END = BOOM_FLY_FRAMES + 72; // 支援射撃の終了
static const int    SUPPORT_INTERVAL = 12*2;                   // 支援射撃の間隔(フレーム)
static const double SUPPORT_SPEED = 6.5*0.7;                  // 支援弾の速度
static const double SUPPORT_SPREAD_DEG = 8.0;                  // 3-way の間隔(度)

// ================== 敵パターン側のパラメータ ==================
static const int    VOLLEY_INTERVAL = 55;  // 投擲セットを生成する間隔(フレーム)
static const int    SET_ALIVE = 260; // セットの存在保証フレーム(全弾が消えるまで)

//-----------------------------------------------------------------------------
// ブーメラン弾幕の毎フレーム処理
// param_i[0] = 0: ブーメラン本体 / 1: 支援弾
// param_d[0] = ブーメラン本体の毎フレーム減速度
//-----------------------------------------------------------------------------
static void ShotBoomerang(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // ---------- Phase 1: 投擲(set 生成フレームに扇状7方向へ発射) ----------
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 扇の中心は生成時に sEnemyShotSet->muki へ保存したプレイヤー方向。
        // 水平より上へは投げない(画面外自動消去で帰還前に消えるため)ようクランプ。
        double base = pEnemyShotSet->muki;
        if (base < BOOM_BASE_MIN) base = BOOM_BASE_MIN;
        if (base > BOOM_BASE_MAX) base = BOOM_BASE_MAX;

        for (int k = 0; k < BOOM_NUM; k++) {
            double off = BOOM_OFFSETS_DEG[k];
            double dist = BOOM_DIST_TABLE[k];                             // 横方向ほど短い
            double v0 = 2.0 * dist / BOOM_FLY_FRAMES;                   // 等加速度減速の初速
            double dec = v0 / BOOM_FLY_FRAMES;                           // 毎フレームの減少量

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;
            // GetRand(x) は 0〜x の x+1 種を返すので、±BOOM_JITTER_DEG にするには
            // GetRand(BOOM_JITTER_DEG*2) - BOOM_JITTER_DEG とする(0〜6 の7値 - 3 = -3〜+3)
            pEnemyShot->muki = base + off * DX_PI / 180.0
                + (GetRand(BOOM_JITTER_DEG * 2) - BOOM_JITTER_DEG) * DX_PI / 180.0;
            pEnemyShot->speed = v0*1.2;
            pEnemyShot->param_d[0] = dec;                  // 減速度(毎フレーム)
            pEnemyShot->param_i[0] = 0;                    // ブーメラン本体
            pEnemyShot->kind = img_enemyShotLargeBall[8]; // 大玉・橙

            // リンクリストへ追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ---------- Phase 3: 支援射撃(帰還フェーズに合わせて3-way狙い弾) ----------
    if (pEnemyShotSet->count >= SUPPORT_START && pEnemyShotSet->count <= SUPPORT_END
        && pEnemyShotSet->count % SUPPORT_INTERVAL == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        double aim = atan2(player.y - enemy.y, player.x - enemy.x); // 本体の現在位置から狙う
        for (int j = -1; j <= 1; j++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = enemy.x;
            pEnemyShot->y = enemy.y + 10.0;
            pEnemyShot->muki = aim + j * SUPPORT_SPREAD_DEG * DX_PI / 180.0;
            pEnemyShot->speed = SUPPORT_SPEED;
            pEnemyShot->param_i[0] = 1;                     // 支援弾(直進のみ)
            pEnemyShot->kind = img_enemyShotMediumBall[6]; // 中玉・白

            // リンクリストへ追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ---------- 毎フレームの移動 ----------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next; // 削除される場合に備えて先に保存

        if (pShot->param_i[0] == 1) {
            // 支援弾: 直進(画面外に出たらメインルーチンが自動で消去する)
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else if (pShot->count < BOOM_FLY_FRAMES) {
            // Phase 1: 等加速度で減速しながら飛び、遠点で速度0
            pShot->speed -= pShot->param_d[0];
            if (pShot->speed < 0.0) pShot->speed = 0.0;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else if (pShot->count < BOOM_FLY_FRAMES + BOOM_HOLD_FRAMES) {
            // 遠点で一瞬停止(ブーメランが「刺さった」ように見せる。次の照準更新まで動かない)
            pShot->speed = 0.0;
        }
        else {
            // Phase 2: 帰還(本体の現在位置へ緩い追尾。8フレーム毎の再照準で自然な弧になる)
            int ret = pShot->count - (BOOM_FLY_FRAMES + BOOM_HOLD_FRAMES);
            if (ret == 0 || pShot->count % BOOM_REAIM_INTERVAL == 0) {
                pShot->muki = atan2(enemy.y - pShot->y, enemy.x - pShot->x);
            }
            double spd = BOOM_RET_SPEED * (double)ret / BOOM_RET_ACCEL; // 0→最終速度へ等加速
            if (spd > BOOM_RET_SPEED) spd = BOOM_RET_SPEED;
            pShot->speed = spd;
            pShot->x += spd * cos(pShot->muki);
            pShot->y += spd * sin(pShot->muki);

            // 回収判定: 本体に接近したら消滅。
            // (画面外消去はメインルーチン担当のため、画面内で消す弾はここで自前で消す)
            double dx = enemy.x - pShot->x;
            double dy = enemy.y - pShot->y;
            if (dx * dx + dy * dy <= BOOM_CATCH_DIST * BOOM_CATCH_DIST
                || ret > BOOM_RET_TIMEOUT) {
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                delete pShot;
                pShot = pNext;
                continue;
            }
        }

        pShot = pNext;
    }
}

//-----------------------------------------------------------------------------
// 敵本体のパターン
//-----------------------------------------------------------------------------
void EnemyPat_Boomerang_Zai()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 一定間隔でブーメラン投擲セットを生成(前の波が帰還中に次の投擲が始まる)
    if (count % VOLLEY_INTERVAL == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBoomerang;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = SET_ALIVE; // 全弾が消滅するまで存在を保証

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}