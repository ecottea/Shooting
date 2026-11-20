#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {
    // ゲーム画面サイズ（480x480）前提の定数
    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;

    // 色インデックス（0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙）
    constexpr int COLOR_RED = 0;
    constexpr int COLOR_YELLOW = 1;
    constexpr int COLOR_GREEN = 2;
    constexpr int COLOR_CYAN = 3;
    constexpr int COLOR_BLUE = 4;
    constexpr int COLOR_MAGENTA = 5;
    constexpr int COLOR_WHITE = 6;
    constexpr int COLOR_BLACK = 7;
    constexpr int COLOR_ORANGE = 8;

    // 弾幕周期（フレーム数）
    constexpr int INTERVAL_PATTERN_A = 240; // 基本パターンA：極太レーザー（かなり長めの間隔）
    constexpr int INTERVAL_PATTERN_B = 28;  // 基本パターンB：遅めの中玉全方位弾（短めの間隔）
    constexpr int INTERVAL_PATTERN_C = 95;  // 基本パターンC：速めの中玉全方位弾（長めの間隔）

    // 極太レーザーのパラメータ
    constexpr int LASER_CHARGE_FRAMES = 36;  // 予告〜発射までの溜め時間
    constexpr int LASER_ACTIVE_FRAMES = 66;  // レーザー照射時間
    constexpr double LASER_HALF_WIDTH = 132.0; // 半幅132px -> 幅約264px（画面幅480pxの半分=240px超）

    // 効果音再生ヘルパー
    void PlayShotSound(int soundHandle) {
        if (CheckSoundMem(soundHandle)) {
            StopSoundMem(soundHandle);
        }
        PlaySoundMem(soundHandle, DX_PLAYTYPE_BACK);
    }

    // リスト末尾へ sEnemyShot を追加するヘルパー
    void AppendEnemyShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // 新しい sEnemyShotSet を生成してグローバルリストへ登録するヘルパー
    sEnemyShotSet* CreateShotSet(
        sEnemyShotSet::PatternFunc func,
        double x,
        double y,
        double muki,
        int kind = 0,
        int alive = 300
    ) {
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
}

// ============================================================
// 基本パターンA：極太レーザー（自機狙い・通常弾の組み合わせ）
// param_i[0]: 発射フェーズ管理用（0:溜め中, 1:照射中）
// param_d[0]: レーザー進行方向（ラジアン）
// param_d[1]: 進行方向の単位ベクトルX
// param_d[2]: 進行方向の単位ベクトルY
// param_d[3]: 垂直方向の単位ベクトルX（幅方向）
// param_d[4]: 垂直方向の単位ベクトルY（幅方向）
// ============================================================
static void ShotMasterSparkBeam(sEnemyShotSet* pSet) {
    if (pSet->count == 0) {
        PlayShotSound(sound_enemyCharge);

        double angle = pSet->muki;
        pSet->param_d[0] = angle;
        pSet->param_d[1] = cos(angle);
        pSet->param_d[2] = sin(angle);
        // 進行方向に垂直なベクトル（レーザーの幅方向）
        pSet->param_d[3] = -sin(angle);
        pSet->param_d[4] = cos(angle);
        pSet->param_i[0] = 0;
    }

    const double dirX = pSet->param_d[1];
    const double dirY = pSet->param_d[2];
    const double perpX = pSet->param_d[3];
    const double perpY = pSet->param_d[4];

    // 溜めフェーズ：レーザー両端・中心の輪郭を小玉で示して位置を予告
    if (pSet->count < LASER_CHARGE_FRAMES) {
        if (pSet->count % 6 == 0) {
            const double offsets[] = { -LASER_HALF_WIDTH, -LASER_HALF_WIDTH * 0.5, 0.0, LASER_HALF_WIDTH * 0.5, LASER_HALF_WIDTH };
            for (double off : offsets) {
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pSet->x + perpX * off;
                pShot->y = pSet->y + perpY * off;
                pShot->muki = pSet->param_d[0];
                pShot->speed = 2.0 + (pSet->count / (double)LASER_CHARGE_FRAMES) * 3.0;
                pShot->kind = (fabs(off) > LASER_HALF_WIDTH * 0.8)
                    ? img_enemyShotSmallBall[COLOR_ORANGE]
                    : img_enemyShotSmallBall[COLOR_WHITE];
                AppendEnemyShot(pSet, pShot);
            }
        }
    }
    // 照射フェーズ：中玉を密に並べ、外側を大玉・小玉で縁取った極太ビームを連続射出
    else if (pSet->count < LASER_CHARGE_FRAMES + LASER_ACTIVE_FRAMES) {
        if (pSet->param_i[0] == 0) {
            pSet->param_i[0] = 1;
            PlayShotSound(sound_enemyShot_extreme);
        }

        // 2フレームごとに極太の断面を形成（高速弾で線状に伸びる）
        if (pSet->count % 2 == 0) {
            const int pulse = (pSet->count / 2) % 2;
            const double beamSpeed = 14.5;

            // 1) 中心コア＆中玉の密な充填（-112px 〜 +112px を 14px 刻み）
            for (double w = -112.0; w <= 112.0; w += 14.0) {
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pSet->x + perpX * w;
                pShot->y = pSet->y + perpY * w;
                pShot->muki = pSet->param_d[0];
                pShot->speed = beamSpeed;

                if (fabs(w) <= 28.0) {
                    pShot->kind = img_enemyShotMediumBall[pulse == 0 ? COLOR_WHITE : COLOR_YELLOW];
                }
                else if (fabs(w) <= 70.0) {
                    pShot->kind = img_enemyShotMediumBall[pulse == 0 ? COLOR_YELLOW : COLOR_ORANGE];
                }
                else {
                    pShot->kind = img_enemyShotMediumBall[COLOR_ORANGE];
                }
                AppendEnemyShot(pSet, pShot);
            }

            // 2) 両端の極太エッジ（±LASER_HALF_WIDTH = ±132px で幅約264px）を大玉・小玉で強化
            const double edgeOffsets[] = { -LASER_HALF_WIDTH, LASER_HALF_WIDTH };
            for (double ew : edgeOffsets) {
                sEnemyShot* pEdgeLarge = new sEnemyShot;
                pEdgeLarge->x = pSet->x + perpX * ew;
                pEdgeLarge->y = pSet->y + perpY * ew;
                pEdgeLarge->muki = pSet->param_d[0];
                pEdgeLarge->speed = beamSpeed;
                pEdgeLarge->kind = img_enemyShotLargeBall[pulse == 0 ? COLOR_YELLOW : COLOR_ORANGE];
                AppendEnemyShot(pSet, pEdgeLarge);

                // わずかに前後にずらした小玉でビームの輪郭を滑らかにする
                sEnemyShot* pEdgeSmall = new sEnemyShot;
                pEdgeSmall->x = pSet->x + perpX * ew + dirX * 6.0;
                pEdgeSmall->y = pSet->y + perpY * ew + dirY * 6.0;
                pEdgeSmall->muki = pSet->param_d[0];
                pEdgeSmall->speed = beamSpeed;
                pEdgeSmall->kind = img_enemyShotSmallBall[COLOR_WHITE];
                AppendEnemyShot(pSet, pEdgeSmall);
            }
        }
    }

    // 既存弾の移動更新
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// 基本パターンB：遅めの中玉全方位弾（短い間隔で連続展開）
// ============================================================
static void ShotSlowMediumRing(sEnemyShotSet* pSet) {
    if (pSet->count == 0) {
        PlayShotSound(sound_enemyShot_light);

        const int wayCount = 24; // 全方位24方向（15度間隔）
        const double baseSpeed = 1.95;
        const int color = (pSet->kind % 2 == 0) ? COLOR_YELLOW : COLOR_MAGENTA;

        for (int i = 0; i < wayCount; i++) {
            double angle = pSet->muki + (DX_PI * 2.0 * i) / (double)wayCount;
            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = pSet->x;
            pShot->y = pSet->y;
            pShot->muki = angle;
            pShot->speed = baseSpeed;
            pShot->kind = img_enemyShotMediumBall[color];
            AppendEnemyShot(pSet, pShot);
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
// 基本パターンC：速めの中玉全方位弾（長めの間隔で二重リング展開）
// ============================================================
static void ShotFastMediumRing(sEnemyShotSet* pSet) {
    if (pSet->count == 0) {
        PlayShotSound(sound_enemyShot_medium);

        const int wayCount = 28; // 全方位28方向
        const double speeds[2] = { 4.3, 3.4 };
        const int colors[2] = { COLOR_WHITE, COLOR_ORANGE };

        for (int ring = 0; ring < 2; ring++) {
            double offsetAngle = (ring == 0) ? 0.0 : (DX_PI / (double)wayCount);
            for (int i = 0; i < wayCount; i++) {
                double angle = pSet->muki + offsetAngle + (DX_PI * 2.0 * i) / (double)wayCount;
                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pSet->x;
                pShot->y = pSet->y;
                pShot->muki = angle;
                pShot->speed = speeds[ring];
                pShot->kind = img_enemyShotMediumBall[colors[ring]];
                AppendEnemyShot(pSet, pShot);
            }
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
// 敵本体パターン：恋符「マスタースパーク」
// ============================================================
void EnemyPat_MasterSpark_Gemini() {
    static int moveDir = 1;
    static int slowRingStep = 0;
    static int fastRingStep = 0;

    if (count == 1) {
        enemy.x = SCREEN_W * 0.5;
        enemy.y = 72.0;
        enemy.maxHp = enemy.hp = 200; // 仕様通り 200 固定
        moveDir = 1;
        slowRingStep = 0;
        fastRingStep = 0;
    }
    else {
        // 画面中央付近を中心に緩やかに左右移動（480x480 画面内に収める）
        enemy.x += 0.85 * (double)moveDir;
        if (enemy.x < 120.0) {
            enemy.x = 120.0;
            moveDir = 1;
        }
        else if (enemy.x > SCREEN_W - 120.0) {
            enemy.x = SCREEN_W - 120.0;
            moveDir = -1;
        }
        else if (count % 150 == 75) {
            moveDir *= -1;
        }
    }

    // 基本パターンB：遅めの中玉全方位弾（短めの間隔で撃ち続ける）
    if (count % INTERVAL_PATTERN_B == 1) {
        double startAngle = (slowRingStep % 2 == 0) ? 0.0 : (DX_PI / 24.0);
        CreateShotSet(ShotSlowMediumRing, enemy.x, enemy.y, startAngle, slowRingStep++, 360);
    }

    // 基本パターンC：速めの中玉全方位弾（長めの間隔で撃ち続ける）
    if (count % INTERVAL_PATTERN_C == 25) {
        double startAngle = atan2(player.y - enemy.y, player.x - enemy.x) + (fastRingStep * 0.12);
        CreateShotSet(ShotFastMediumRing, enemy.x, enemy.y, startAngle, fastRingStep++, 240);
    }

    // 基本パターンA：極太レーザーを自機狙いで撃つ（かなり長めの間隔で撃ち続ける）
    if (count % INTERVAL_PATTERN_A == 60) {
        double aimAngle = atan2(player.y - enemy.y, player.x - enemy.x);
        CreateShotSet(
            ShotMasterSparkBeam,
            enemy.x,
            enemy.y,
            aimAngle,
            0,
            LASER_CHARGE_FRAMES + LASER_ACTIVE_FRAMES + 240
        );
    }
}