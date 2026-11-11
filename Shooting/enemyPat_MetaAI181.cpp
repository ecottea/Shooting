#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================================
// 棒人間弾幕：行進する棒人間
// 前回提案したアイデアの実装
//  - 画面右から棒人間3体が横一列で歩いてくる
//  - 中央（x=240）まで来たら停止し、腕だけがプレイヤーへ飛ぶ
//  - 残りの頭・胴体・脚はそのまま下へ落下して消える
//  - 専用スプライトなし。既存の敵弾の組み合わせだけで棒人間を描く
//
// 仕様メモ（メインルーチン側で行うため、ここでは行わないこと）
//  - count / pEnemyShotSet->count / pEnemyShot->count のインクリメント
//  - 画面外の弾の消去（sEnemyShot::margin = 20.0 による）
// ============================================================================

// ----------------------------------------------------------------------------
// 素材選び（enemyPat_sampleForAI.cpp の一覧から抜粋）
//  弾の種類と半径一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、
//                      銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、
//                      中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
//  弾の色一覧: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
//
//  選んだもの:
//   - 頭   : 中玉・白 [img_enemyShotMediumBall[6]]
//            小玉は小さすぎて頭に見えず、大玉は大きすぎて棒人間の
//            バランスが崩れるため、中玉(7.0x7.0)がちょうど良い。
//   - 胴体・腕・脚 : 中楕円弾・白 [img_enemyShotMediumOval[6]]
//            棒人間の線を描けるのは細長い弾だけ。
//            銃弾(5.0x2.0)は短くて細すぎ、鱗弾・菱形弾も短く、
//            短レーザー(64.0)は長すぎて1本で棒人間が埋まる。
//            中楕円弾(10.5x7.0)だけが胴体・手足の長さと太さに合う。
//   - 色は白(6)で統一。背景に対して最も輪郭が読みやすく、
//     1体が1つのキャラクターに見えるため。
//
//  muki について:
//   このエンジンでは muki が「弾の向き＝スプライトの回転角」になる。
//   そのため、通常通り muki 方向に進ませると、胴体・腕・脚が
//   全て同じ向きになってしまい棒人間にならない。
//   そこで、ここでは muki を「見た目の角度」専用に使い、
//   移動は param_d[0] / param_d[1] (vx / vy) で別に与えて分離している。
//   これで全パーツが同じ速度で平行移動しながら、
//   各パーツだけが別角度を向いた棒人間を維持できる。
// ----------------------------------------------------------------------------

// 棒人間1体を構成するパーツID
// param_i[0] に入れて使う
enum StickPart {
    PART_HEAD = 0,  // 頭
    PART_BODY = 1,  // 胴体
    PART_ARM_L = 2, // 腕（左・画面左下向き）
    PART_ARM_R = 3, // 腕（右・画面右下向き）
    PART_LEG_L = 4, // 脚（左）
    PART_LEG_R = 5, // 脚（右）
};

// 棒人間1体分の弾を動かすパターン関数
static void ShotStickFigure(sEnemyShotSet* pEnemyShotSet)
{
    // ---- 生成時（このセットの初回フレーム） ----
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium,
        // sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // param_i[0] : 状態 0=行進中 / 1=腕発射済み
        pEnemyShotSet->param_i[0] = 0;

        // 棒人間の基準位置は pEnemyShotSet->x / y。
        // そこからの相対オフセットと、見た目の角度（baseMuki）を定義する。
        // 角度は DxLib 準拠：0=右、PI/2=下、PI=左。y は下がプラス。
        struct PartDef {
            int part;
            double dx, dy;
            double baseMuki;
            int kind;
        };
        const double DOWN = DX_PI / 2.0;
        const double DIAG = DX_PI / 4.0; // 45度

        // 頭は丸なので向きは不問。胴体は縦向き、腕・脚は斜め向き。
        const PartDef parts[6] = {
            { PART_HEAD,   0.0, -16.0, 0.0,            img_enemyShotMediumBall[6] }, // 頭：中玉・白
            { PART_BODY,   0.0,  -3.0, DOWN,           img_enemyShotMediumOval[6] }, // 胴体：中楕円・白・縦
            { PART_ARM_L, -6.0,  -2.0, DOWN + DIAG,    img_enemyShotMediumOval[6] }, // 腕左：左下
            { PART_ARM_R,  6.0,  -2.0, DOWN - DIAG,    img_enemyShotMediumOval[6] }, // 腕右：右下
            { PART_LEG_L, -5.0,   8.0, DOWN + DIAG,    img_enemyShotMediumOval[6] }, // 脚左：左下
            { PART_LEG_R,  5.0,   8.0, DOWN - DIAG,    img_enemyShotMediumOval[6] }, // 脚右：右下
        };

        double v = 0.5 + GetRand(200) / 100.0;
        for (int i = 0; i < 6; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + parts[i].dx;
            pEnemyShot->y = pEnemyShotSet->y + parts[i].dy;
            pEnemyShot->muki = parts[i].baseMuki; // 見た目の角度
            pEnemyShot->speed = 0.0;              // 移動は param_d で行うため未使用
            pEnemyShot->kind = parts[i].kind;
            // param_i[0] = パーツID
            pEnemyShot->param_i[0] = parts[i].part;
            // param_d[0] = vx, param_d[1] = vy : 行進は左へ直進
            pEnemyShot->param_d[0] = -v;
            pEnemyShot->param_d[1] = 0.0;
            // param_d[2] = 見た目の基準角度。歩行アニメで muki を揺らすときの中心。
            pEnemyShot->param_d[2] = parts[i].baseMuki;
            pEnemyShot->margin = 240;

            // サンプルと同じ連結リストへの追加手順
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ---- 攻撃への遷移判定（行進中のみ） ----
    // 頭が x=240（画面中央）に到達したら、一斉に止まって腕を放つ。
    // 開始 x にバラつきがあっても、位置基準なら3体とも同じ x で止まる。
    if (pEnemyShotSet->param_i[0] == 0 && pEnemyShotSet->count > 0) {
        sEnemyShot* pHead = nullptr;
        sEnemyShot* pScan = pEnemyShotSet->pEnemyShotHead->next;
        while (pScan != pEnemyShotSet->pEnemyShotHead) {
            if (pScan->param_i[0] == PART_HEAD) { pHead = pScan; break; }
            pScan = pScan->next;
        }
        if (pHead != nullptr && pHead->count >= 200) {
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

            sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
            while (pShot != pEnemyShotSet->pEnemyShotHead) {
                if (pShot->param_i[0] == PART_ARM_L || pShot->param_i[0] == PART_ARM_R) {
                    // 腕だけが本体から分離してプレイヤーへ。
                    // 右腕は狙いから15度ずらして2方向に分ける。
                    double ang = atan2(player.y - pShot->y, player.x - pShot->x);
                    if (pShot->param_i[0] == PART_ARM_R) ang += 15.0 / 180.0 * DX_PI;
                    pShot->muki = ang; // 楕円の向きも狙い方向に合わせる
                    pShot->param_d[0] = 2.8 * cos(ang);
                    pShot->param_d[1] = 2.8 * sin(ang);
                }
                else {
                    // 頭・胴体・脚はそのまま下へ落下して消える
                    pShot->param_d[0] = 0.0;
                    pShot->param_d[1] = 1.2;
                }
                pShot = pShot->next;
            }
            pEnemyShotSet->param_i[0] = 1; // 攻撃済み
        }
    }

    // ---- 毎フレームの移動 ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 行進中のみ歩行アニメ：脚を前後に振り、腕は逆位相で少し振る。
        // sin で滑らかに振る。count はメイン側で自動加算される。
        if (pEnemyShotSet->param_i[0] == 0) {
            double swing = sin(pEnemyShotSet->count * 0.12) * 0.45;
            if (pShot->param_i[0] == PART_LEG_L) {
                pShot->muki = pShot->param_d[2] + swing;
            }
            else if (pShot->param_i[0] == PART_LEG_R) {
                pShot->muki = pShot->param_d[2] - swing;
            }
            else if (pShot->param_i[0] == PART_ARM_L) {
                pShot->muki = pShot->param_d[2] - swing * 0.5;
            }
            else if (pShot->param_i[0] == PART_ARM_R) {
                pShot->muki = pShot->param_d[2] + swing * 0.5;
            }
        }
        // 移動は muki ではなく param_d (vx, vy) で行う
        pShot->x += pShot->param_d[0];
        pShot->y += pShot->param_d[1];
        pShot = pShot->next;
    }
}

// ----------------------------------------------------------------------------
// 敵本体のパターン
// ----------------------------------------------------------------------------
void EnemyPat_Stickman_MetaAI()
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
        // 本体は上部で左右にゆっくり往復するだけ。棒人間は弾で描く。
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 180フレームごとに、棒人間3体を1波として右端から出現させる。
    // 初回は count==60。3体は縦に並んで行進する（1波で画面の上下を覆う）。
    if (count % 50 == 1) {
        for (int i = 0; i < 3; i++) {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotStickFigure;
            // x は画面右外。i で30ずつずらして重なりを避ける。
            pEnemyShotSet->x = 500.0 + i * 30.0;
            // y は 130 / 210 / 290 を基準に、GetRand で少しだけばらつかせる。
            // GetRand(x) は 0 以上 x 以下の x+1 種類を返すので、
            // GetRand(20)-10 で -10〜+10 の21種類になる点に注意。
            pEnemyShotSet->y = 130.0 + i * 80.0 + (GetRand(20) - 10);
            pEnemyShotSet->muki = 0.0;
            pEnemyShotSet->kind = 0;
            pEnemyShotSet->param_i[0] = 0;
            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
    }
}