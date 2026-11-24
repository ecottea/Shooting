#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  パターン名: 「プリンス・ルパートの雫」
//  モチーフ: オランダの涙 = プリンス・ルパートのドロップ
//
//  専用素材は使わない。元々ある敵弾の組み合わせだけで表現する。
//
//  素材の選び方:
//    頭   : 大玉(20.0x20.0) 白(6)   …丸くて硬い頭。叩いても割れない。
//    尻尾 : 銃弾(5.0x2.0)  シアン(3) …細長い針。脆い尻尾の連なり。
//    破片(内側): 小玉(2.5x2.5) 白(6) …遅く広がるガラス片。
//    破片(中間): 菱形弾(4.5x2.5) シアン(3) …鋭いガラス片。
//    破片(外側): 鱗弾(4.0x3.0) シアン(3) …速く飛ぶ鋭いガラス片。
//    狙撃破片 : 小玉(2.5x2.5) 橙(8) …自機狙いの危険な破片。
//
//  流れ:
//    0〜59F   : 雫が落下する。頭の後ろに尻尾が連なる。
//    60〜179F : 雫がホバリングする。尻尾がゆらゆら揺れる。
//    170F     : 予告音。尻尾の揺れが大きくなる。
//    180F     : 尻尾の先端1発だけが自機を狙って高速で飛ぶ = 尻尾を折る。
//    200F     : 頭が破裂する。3重放射 + 自機狙い破片で激しく砕ける。
//    215F     : 遅れて第二波の爆発。隙間を潰して回避を難しくする。
//
//  仕様メモ:
//    count, pEnemyShotSet->count, pEnemyShot->count のインクリメントや
//    画面外の弾の消去はメインルーチンで行われるため、ここでは行わない。
//    GetRand(x) は 0 以上 x 以下の x+1 種類を返すことに注意する。
//    頭・尻尾の消去は、座標を (-1000, -1000) に飛ばして
//    メインルーチンの画面外消去に任せる。
// ============================================================

// param_i[0] の意味 (sEnemyShot ごと):
//   -1 : 頭 (大玉)
//   0〜5 : 尻尾 (銃弾)。数字が大きいほど先端に近い。5 が先端。
//   -2 : 爆発の破片 (小玉 / 菱形弾 / 鱗弾)。通常移動する。
// param_i[1] の意味 (尻尾のみ):
//   0 : 頭に追従中
//   1 : 尻尾を折って自機へ飛翔中

static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind, int param0)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;
    pEnemyShot->param_i[0] = param0;
    pEnemyShot->param_i[1] = 0;

    pEnemyShot->prev = pSet->pEnemyShotHead->prev;
    pEnemyShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pEnemyShot;
    pSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

static void PlayOnce(int soundHandle)
{
    if (CheckSoundMem(soundHandle)) StopSoundMem(soundHandle);
    PlaySoundMem(soundHandle, DX_PLAYTYPE_BACK);
}

static void ShotRupertDrop(sEnemyShotSet* pEnemyShotSet)
{
    const double headX = pEnemyShotSet->x;
    const double headY = pEnemyShotSet->y;

    // --------------------------------------------------------
    //  生成時 (count == 0): 頭1発 + 尻尾6発
    // --------------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        PlayOnce(sound_enemyShot_heavy);

        // 頭: 大玉 白(6)
        AddShot(pEnemyShotSet, headX, headY, DX_PI / 2.0, 0.0,
            img_enemyShotLargeBall[6], -1);

        // 尻尾: 銃弾 シアン(3) を縦に6発連ねる
        // 大玉の半径が 20 なので、頭の下端 +24 から始める。
        for (int i = 0; i < 6; i++) {
            AddShot(pEnemyShotSet, headX, headY + 24.0 + i * 8.0,
                DX_PI / 2.0, 0.0,
                img_enemyShotBullet[3], i);
        }
    }

    // --------------------------------------------------------
    //  予告 (count == 170): 尻尾が折れる直前の予告音
    // --------------------------------------------------------
    if (pEnemyShotSet->count == 170) {
        PlayOnce(sound_enemyCharge);
    }

    // --------------------------------------------------------
    //  爆発 第1波 (count == 200): 3重放射 + 自機狙い破片
    //  旧版の 12方向 x 2重から、20方向 x 3重 + 狙撃5発に強化。
    //  弾の密度と速度を上げ、隙間を狭くしている。
    // --------------------------------------------------------
    const int K = 4;
    if (pEnemyShotSet->count == 200) {
        PlayOnce(sound_enemyShot_extreme);

        // 第二波のために爆発中心を保存する
        pEnemyShotSet->param_d[0] = headX;
        pEnemyShotSet->param_d[1] = headY;

        // GetRand(359) は 0〜359 の 360種類を返す。
        // 360度を均等にカバーする乱数として正しい。
        const double baseAngle = GetRand(359) * DX_PI / 180.0;

        // 内側: 小玉 白(6) 20方向、速度1.4
        for (int i = 0; i < 20*K; i++) {
            const double muki = baseAngle + i * (2.0 * DX_PI / 20.0/K);
            AddShot(pEnemyShotSet, headX, headY, muki, 1.4,
                img_enemyShotSmallBall[6], -2);
        }
        // 中間: 菱形弾 シアン(3) 20方向、速度2.7、半マスずらし
        for (int i = 0; i < 20*K; i++) {
            const double muki = baseAngle + (i + 0.5) * (2.0 * DX_PI / 20.0/K);
            AddShot(pEnemyShotSet, headX, headY, muki, 2.7,
                img_enemyShotDiamond[3], -2);
        }
        // 外側: 鱗弾 シアン(3) 20方向、速度3.8、さらにずらして隙間を潰す
        for (int i = 0; i < 20*K; i++) {
            const double muki = baseAngle + (i + 0.25) * (2.0 * DX_PI / 20.0/K);
            AddShot(pEnemyShotSet, headX, headY, muki, 3.8,
                img_enemyShotScale[3], -2);
        }
        // 狙撃破片: 小玉 橙(8) 5発、自機方向に扇状にばら撒く
        // 放射の隙間に逃げても、狙撃で追い討ちをかける。
        const double aim = atan2(player.y - headY, player.x - headX);
        for (int i = 0; i < 5; i++) {
            const double muki = aim + (i - 2) * 0.12;
            AddShot(pEnemyShotSet, headX, headY, muki, 3.0,
                img_enemyShotSmallBall[8], -2);
        }
    }

    // --------------------------------------------------------
    //  爆発 第2波 (count == 215): 遅れて追い討ち
    //  第1波の隙間に入ったところを、角度を変えた第2波が襲う。
    // --------------------------------------------------------
    if (pEnemyShotSet->count == 215) {
        PlayOnce(sound_enemyShot_heavy);

        const double cx = pEnemyShotSet->param_d[0];
        const double cy = pEnemyShotSet->param_d[1];
        const double baseAngle2 = GetRand(359) * DX_PI / 180.0;

        // 第2波 内側: 小玉 白(6) 18方向、速度2.0
        for (int i = 0; i < 18*K; i++) {
            const double muki = baseAngle2 + i * (2.0 * DX_PI / 18.0/K);
            AddShot(pEnemyShotSet, cx, cy, muki, 2.0,
                img_enemyShotSmallBall[6], -2);
        }
        // 第2波 外側: 菱形弾 シアン(3) 18方向、速度3.4
        for (int i = 0; i < 18*K; i++) {
            const double muki = baseAngle2 + (i + 0.5) * (2.0 * DX_PI / 18.0/K);
            AddShot(pEnemyShotSet, cx, cy, muki, 3.4,
                img_enemyShotDiamond[3], -2);
        }
    }
    if (pEnemyShotSet->count == 215+15) {
        PlayOnce(sound_enemyShot_medium);

        const double cx = pEnemyShotSet->param_d[0];
        const double cy = pEnemyShotSet->param_d[1];
        const double baseAngle2 = GetRand(359) * DX_PI / 180.0;

        // 第2波 内側: 小玉 白(6) 18方向、速度2.0
        for (int i = 0; i < 16 * K; i++) {
            const double muki = baseAngle2 + i * (2.0 * DX_PI / 16.0 / K);
            AddShot(pEnemyShotSet, cx, cy, muki, 1.1,
                img_enemyShotSmallBall[6], -2);
        }
        // 第2波 外側: 菱形弾 シアン(3) 18方向、速度3.4
        for (int i = 0; i < 16 * K; i++) {
            const double muki = baseAngle2 + (i + 0.5) * (2.0 * DX_PI / 16.0 / K);
            AddShot(pEnemyShotSet, cx, cy, muki, 3.0,
                img_enemyShotDiamond[3], -2);
        }
    }

    // --------------------------------------------------------
    //  頭の移動: 落下 → ホバリング → 爆発
    // --------------------------------------------------------
    if (pEnemyShotSet->count < 60) {
        // 落下: ゆっくり落ちる
        pEnemyShotSet->y += 1.2;
    }
    else if (pEnemyShotSet->count < 200) {
        // ホバリング: わずかに上下に漂う
        pEnemyShotSet->y += sin(pEnemyShotSet->count * 0.05) * 0.15;
    }
    // count >= 200 では頭はもう存在しないので移動しない

    // --------------------------------------------------------
    //  各弾の移動
    // --------------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next; // 爆発生成と干渉しないよう次を先に保持

        if (pShot->param_i[0] == -1) {
            // --- 頭 ---
            if (pEnemyShotSet->count < 200) {
                pShot->x = pEnemyShotSet->x;
                pShot->y = pEnemyShotSet->y;
            }
            else {
                // 破裂したので画面外へ飛ばし、メインルーチンに消させる
                pShot->x = -1000.0;
                pShot->y = -1000.0;
            }
        }
        else if (pShot->param_i[0] >= 0) {
            // --- 尻尾 ---
            if (pShot->param_i[1] == 1) {
                // 尻尾を折って飛翔中: 通常移動
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else if (pEnemyShotSet->count == 180 && pShot->param_i[0] == 5) {
                // 尻尾の先端だけが自機を狙って飛ぶ = 尻尾を折る
                PlayOnce(sound_enemyShot_light);
                pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                pShot->speed = 5.5;
                pShot->param_i[1] = 1;
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else if (pEnemyShotSet->count >= 200) {
                // 頭と一緒に粉々になったので画面外へ
                pShot->x = -1000.0;
                pShot->y = -1000.0;
            }
            else {
                // 頭に追従しながら揺れる。先端ほど大きく揺れる。
                // 170F以降は予告として揺れを大きくする。
                double swayAmp = 2.0 + pShot->param_i[0] * 0.6;
                if (pEnemyShotSet->count >= 170) swayAmp *= 2.0;
                const double sway = sin(pEnemyShotSet->count * 0.06 + pShot->param_i[0] * 0.5) * swayAmp;
                pShot->x = pEnemyShotSet->x + sway;
                pShot->y = pEnemyShotSet->y + 24.0 + pShot->param_i[0] * 8.0
                    + sin(pEnemyShotSet->count * 0.08) * 1.0;
            }
        }
        else {
            // --- 爆発の破片 (-2) ---
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pNext;
    }
}

// 敵本体のパターン
void EnemyPat_PrinceRupertsDrop_MetaAI()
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

    // 240Fごとに雫を1つ落とす。前の雫は 215F で第二波まで終わるので、
    // 次の雫と重なりすぎない間隔になっている。
    if (count % 240 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotRupertDrop;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}