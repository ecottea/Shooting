#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  弾幕：回帰刃（かいきじん）
//
//  ブーメランを「くの字」に並べた弾の剛体として表現する。
//    ・肘      ：大玉(黄)           … 重心
//    ・腕      ：中楕円弾(橙) 7発×2本 … 長軸を腕の方向に向ける
//    ・刃の縁  ：小玉(黄) 7発×2本   … くの字の内側に寄せて厚みを出す
//  ブーメラン全体は肘を中心に自転し、肘は円軌道を描いて発射位置(=敵)へ戻ってくる。
//    ・往路で円弧の外側を、復路で敵の足元へ収束する弾を避けさせる
//    ・肘が通った跡に小玉(緑)の残像を落とす
//    ・帰還した瞬間に小玉(白)のリングを出す
//
//  1個のブーメラン = 1つの sEnemyShotSet。1ウェーブで BMR_WAY 個を放射状に発射し、
//  BMR_WAVE_INTERVAL フレームごとにウェーブを繰り返す。
//  奇数ウェーブは花弁半枚ぶん基準角をずらし、公転・自転の向きを逆にする。
// ============================================================

// ---------- 弾の色 (img_enemyShotXxx[] の添字) ----------
static const int BMR_COLOR_YELLOW = 1;
static const int BMR_COLOR_GREEN = 2;
static const int BMR_COLOR_WHITE = 6;
static const int BMR_COLOR_ORANGE = 8;

// ---------- 弾の役割 (sEnemyShot::param_i[0]) ----------
enum {
    BMR_ROLE_ELBOW = 0, // 肘（大玉）
    BMR_ROLE_ARM,       // 腕（中楕円弾）
    BMR_ROLE_EDGE,      // 刃の縁（小玉）
    BMR_ROLE_TRAIL,     // 残像（小玉）
    BMR_ROLE_RING,      // 帰還時のリング（小玉）
};

// ---------- 調整用パラメータ ----------
static const double BMR_ENEMY_X = 240.0;                  // 発射中の敵位置
static const double BMR_ENEMY_Y = 215.0;                  // 画面中央寄り（円軌道が画面内に収まる高さ）
static const int    BMR_START_FRAME = 60;                     // 最初のウェーブを撃つフレーム（それまで敵が移動）
static const int    BMR_WAVE_INTERVAL = 40*5;                     // ウェーブ間隔
static const int    BMR_CHARGE_LEAD = 15;                     // 予告音を鳴らす、発射の何フレーム前か
static const int    BMR_WAY = 6;                      // 1ウェーブのブーメラン数（花弁の数）
static const int    BMR_PERIOD = 120*3;                    // 発射から帰還までのフレーム数 (= 2π / BMR_TURN)
static const double BMR_SPEED = 4.0/2;                    // 肘の移動速度 [px/frame]（円の半径 = BMR_SPEED / BMR_TURN ≒ 76px）
static const double BMR_TURN = 3.0 / 180.0 * DX_PI/3;    // 肘の進行方向の回転量 [rad/frame]
static const double BMR_SPIN = 8.0 / 180.0 * DX_PI/3;    // 自転の角速度 [rad/frame]
static const int    BMR_ARM_NUM = 7;                      // 腕1本あたりの弾数
static const double BMR_ARM_START = 20.0;                   // 腕の最初の弾の、肘からの距離（大玉の半径ぶん空ける）
static const double BMR_ARM_STEP = 9.0;                    // 腕の弾の間隔（楕円弾の長さより短くして隙間を埋める）
static const double BMR_ARM_HALF_ANGLE = 55.0 / 180.0 * DX_PI;   // くの字の開き角の半分（開き角110°）
static const double BMR_EDGE_OFFSET = 7.0;                    // 刃の縁をくの字の内側へ寄せる量
static const int    BMR_TRAIL_INTERVAL = 6;                      // 残像を落とす間隔
static const int    BMR_TRAIL_LIFE = 60;                     // 残像の寿命
static const double BMR_TRAIL_SPEED = 0.3;                    // 残像の横流れ速度
static const int    BMR_RING_NUM = 12;                     // 帰還時のリングの弾数（1ブーメランあたり）
static const double BMR_RING_SPEED = 2.2;                    // リングの速度
static const double BMR_RING_STAGGER = 5.0 / 180.0 * DX_PI;    // ブーメランごとのリング角度のずれ

// ---------- sEnemyShotSet のパラメータの使い方 ----------
//   x, y        : 肘の現在位置
//   muki        : 肘の進行方向
//   kind        : ウェーブ番号
//   param_i[0]  : ウェーブ内でのブーメランの番号 (0〜BMR_WAY-1)
//   param_d[0]  : 自転角（くの字の口が向いている方向）
//   param_d[1]  : 自転の角速度 [rad/frame]（符号付き）
//   param_d[2]  : 進行方向の回転量 [rad/frame]（符号付き）
// ---------- sEnemyShot のパラメータの使い方 ----------
//   param_i[0]  : 役割 (BMR_ROLE_*)
//   param_d[0]  : 肘からの距離（腕・刃の縁）
//   param_d[1]  : 腕の角度（自転角からの相対値、±BMR_ARM_HALF_ANGLE）

// 効果音（連打時は鳴らし直す）
static void BmrPlaySound(int handle)
{
    if (CheckSoundMem(handle)) StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

// 弾を1発生成して、ShotSetの弾リストの末尾に追加する
static sEnemyShot* BmrAddShot(sEnemyShotSet* pEnemyShotSet, int kind, double x, double y, double muki, double speed, int role)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;
    pEnemyShot->param_i[0] = role;
    pEnemyShot->margin = 240;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

// 弾を1発リストから外して解放する（自前で消す弾のみ。画面外の消去はメインルーチン側）
static void BmrRemoveShot(sEnemyShot* pEnemyShot)
{
    pEnemyShot->prev->next = pEnemyShot->next;
    pEnemyShot->next->prev = pEnemyShot->prev;
    delete pEnemyShot;
}

// ブーメラン本体の弾（肘・腕・刃の縁）を、現在の肘位置と自転角から配置し直す
static void BmrPlaceBodyShot(sEnemyShot* pEnemyShot, const sEnemyShotSet* pEnemyShotSet)
{
    double spin = pEnemyShotSet->param_d[0];

    switch (pEnemyShot->param_i[0]) {
    case BMR_ROLE_ELBOW:
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = spin;
        break;
    case BMR_ROLE_ARM: {
        double armMuki = spin + pEnemyShot->param_d[1];
        pEnemyShot->x = pEnemyShotSet->x + pEnemyShot->param_d[0] * cos(armMuki);
        pEnemyShot->y = pEnemyShotSet->y + pEnemyShot->param_d[0] * sin(armMuki);
        pEnemyShot->muki = armMuki; // 楕円弾の長軸を腕に沿わせる
        break;
    }
    case BMR_ROLE_EDGE: {
        double armMuki = spin + pEnemyShot->param_d[1];
        pEnemyShot->x = pEnemyShotSet->x + pEnemyShot->param_d[0] * cos(armMuki) + BMR_EDGE_OFFSET * cos(spin);
        pEnemyShot->y = pEnemyShotSet->y + pEnemyShot->param_d[0] * sin(armMuki) + BMR_EDGE_OFFSET * sin(spin);
        pEnemyShot->muki = armMuki;
        break;
    }
    }
}

// 弾幕：ブーメラン1個ぶん
static void ShotBoomerang(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pHead = pEnemyShotSet->pEnemyShotHead;

    if (pEnemyShotSet->count == 0) {
        // 発射音（同時に6個生成されるので、0番だけが鳴らす）
        if (pEnemyShotSet->param_i[0] == 0) BmrPlaySound(sound_enemyShot_heavy);

        double spin = pEnemyShotSet->param_d[0];

        // 肘（大玉）。腕や刃の縁より先に追加して、下に描画させる
        BmrAddShot(pEnemyShotSet, img_enemyShotLargeBall[BMR_COLOR_YELLOW],
            pEnemyShotSet->x, pEnemyShotSet->y, spin, 0.0, BMR_ROLE_ELBOW);

        // 腕と刃の縁（左右の腕）
        for (int side = 0; side < 2; side++) {
            double armAngle = (side == 0 ? 1.0 : -1.0) * BMR_ARM_HALF_ANGLE;
            for (int i = 0; i < BMR_ARM_NUM; i++) {
                double r = BMR_ARM_START + BMR_ARM_STEP * i;

                sEnemyShot* pArm = BmrAddShot(pEnemyShotSet, img_enemyShotMediumOval[BMR_COLOR_ORANGE],
                    pEnemyShotSet->x, pEnemyShotSet->y, spin + armAngle, 0.0, BMR_ROLE_ARM);
                pArm->param_d[0] = r;
                pArm->param_d[1] = armAngle;

                sEnemyShot* pEdge = BmrAddShot(pEnemyShotSet, img_enemyShotSmallBall[BMR_COLOR_YELLOW],
                    pEnemyShotSet->x, pEnemyShotSet->y, spin + armAngle, 0.0, BMR_ROLE_EDGE);
                pEdge->param_d[0] = r;
                pEdge->param_d[1] = armAngle;
            }
        }
    }
    else if (pEnemyShotSet->count <= BMR_PERIOD) {
        // 公転（進行方向を毎フレーム回しながら進む → 円軌道）と自転
        pEnemyShotSet->x += BMR_SPEED * cos(pEnemyShotSet->muki);
        pEnemyShotSet->y += BMR_SPEED * sin(pEnemyShotSet->muki);
        pEnemyShotSet->muki += pEnemyShotSet->param_d[2];
        pEnemyShotSet->param_d[0] += pEnemyShotSet->param_d[1];

        if (pEnemyShotSet->count < BMR_PERIOD) {
            // 残像：肘の位置に小玉を落とし、進行方向の左右どちらかへゆっくり流す
            if (pEnemyShotSet->count % BMR_TRAIL_INTERVAL == 0) {
                // GetRand(1) は 0 か 1 を返す。リプレイ再現性あり。
                double side = GetRand(1) * 2 - 1;
                double trailMuki = pEnemyShotSet->muki + side * DX_PI / 2.0;
                BmrAddShot(pEnemyShotSet, img_enemyShotSmallBall[BMR_COLOR_GREEN],
                    pEnemyShotSet->x, pEnemyShotSet->y, trailMuki, BMR_TRAIL_SPEED, BMR_ROLE_TRAIL);
            }
        }
        else {
            // 帰還：敵の位置から小玉のリングを放つ（ブーメラン本体はこのフレームで消える）
            if (pEnemyShotSet->param_i[0] == 0) BmrPlaySound(sound_enemyShot_light);

            double ringBase = pEnemyShotSet->muki + pEnemyShotSet->param_i[0] * BMR_RING_STAGGER;
            for (int i = 0; i < BMR_RING_NUM; i++) {
                double ringMuki = ringBase + 2.0 * DX_PI * i / BMR_RING_NUM;
                BmrAddShot(pEnemyShotSet, img_enemyShotSmallBall[BMR_COLOR_WHITE],
                    pEnemyShotSet->x, pEnemyShotSet->y, ringMuki, BMR_RING_SPEED, BMR_ROLE_RING);
            }
        }
    }

    // 各弾の更新
    sEnemyShot* pShot = pHead->next;
    while (pShot != pHead) {
        sEnemyShot* pNext = pShot->next; // 削除に備えて先に控える

        switch (pShot->param_i[0]) {
        case BMR_ROLE_ELBOW:
        case BMR_ROLE_ARM:
        case BMR_ROLE_EDGE:
            if (pEnemyShotSet->count >= BMR_PERIOD) {
                BmrRemoveShot(pShot); // 帰還したブーメランは消える
            }
            else {
                BmrPlaceBodyShot(pShot, pEnemyShotSet);
            }
            break;
        case BMR_ROLE_TRAIL:
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            if (pShot->count >= BMR_TRAIL_LIFE) BmrRemoveShot(pShot);
            break;
        case BMR_ROLE_RING:
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            break;
        }

        pShot = pNext;
    }
}

// 1ウェーブ（ブーメランBMR_WAY個）を発射する
static void BmrLaunchWave(int wave)
{
    int    parity = wave % 2;
    double sign = (parity == 0) ? 1.0 : -1.0; // +1:時計回り(画面上) / -1:反時計回り

    // 基準角は自機狙い。奇数ウェーブは花弁半枚ぶんずらして、偶数ウェーブの隙間を埋める
    double aim = atan2(player.y - enemy.y, player.x - enemy.x);
    double base = aim + parity * (DX_PI / BMR_WAY);

    for (int k = 0; k < BMR_WAY; k++) {
        // 円軌道の中心（＝花弁の先端）が向く方向
        double centerMuki = base + 2.0 * DX_PI * k / BMR_WAY;
        // その方向へ円を描くために必要な、発射時の進行方向
        double launchMuki = centerMuki - sign * DX_PI / 2.0;

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBoomerang;
        pEnemyShotSet->alive = BMR_PERIOD + 10; // 帰還するまでは確実に存在させる
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = launchMuki;
        pEnemyShotSet->kind = wave;
        pEnemyShotSet->param_i[0] = k;
        pEnemyShotSet->param_d[0] = launchMuki;       // 自転角の初期値
        pEnemyShotSet->param_d[1] = sign * BMR_SPIN;  // 自転の角速度
        pEnemyShotSet->param_d[2] = sign * BMR_TURN;  // 進行方向の回転量

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}

// 敵本体のパターン
void EnemyPat_Boomerang_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }

    // 発射開始までに、画面中央寄りの発射位置へ滑らかに移動する（以降は動かない）
    if (count >= 1 && count <= BMR_START_FRAME) {
        double t = (double)count / BMR_START_FRAME;
        double ease = t * t * (3.0 - 2.0 * t);
        enemy.x = BMR_ENEMY_X;
        enemy.y = 40.0 + (BMR_ENEMY_Y - 40.0) * ease;
    }

    // 予告音
    int chargeStart = BMR_START_FRAME - BMR_CHARGE_LEAD;
    if (count >= chargeStart && (count - chargeStart) % BMR_WAVE_INTERVAL == 0) {
        //BmrPlaySound(sound_enemyCharge);
    }

    // ウェーブ発射
    if (count >= BMR_START_FRAME && (count - BMR_START_FRAME) % BMR_WAVE_INTERVAL == 0) {
        BmrLaunchWave((count - BMR_START_FRAME) / BMR_WAVE_INTERVAL);
    }
}