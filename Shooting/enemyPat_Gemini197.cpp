// EnemyPat_Dandelion.cpp
// モチーフ：「春風に舞うタンポポの綿毛」

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;

    // 色インデックス定義（0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙）
    constexpr int COL_YELLOW = 1;
    constexpr int COL_GREEN = 2;
    constexpr int COL_WHITE = 6;
    constexpr int COL_ORANGE = 8;

    // 弾構造体の初期化ヘルパー（PoolAllocator再利用時の残留値対策）
    sEnemyShot* CreateEnemyShot(
        sEnemyShotSet* set,
        double x,
        double y,
        double muki,
        double speed,
        int kind,
        double margin = 20.0
    ) {
        sEnemyShot* shot = new sEnemyShot;
        shot->x = x;
        shot->y = y;
        shot->muki = muki;
        shot->speed = speed;
        shot->count = 0;
        shot->kind = kind;
        shot->margin = margin;
        for (int i = 0; i < 16; ++i) {
            shot->param_i[i] = 0;
            shot->param_d[i] = 0.0;
        }

        shot->prev = set->pEnemyShotHead->prev;
        shot->next = set->pEnemyShotHead;
        set->pEnemyShotHead->prev->next = shot;
        set->pEnemyShotHead->prev = shot;
        return shot;
    }

    // 弾幕セットの生成ヘルパー
    sEnemyShotSet* CreateEnemyShotSet(
        sEnemyShotSet::PatternFunc func,
        double x,
        double y,
        double muki,
        int kind,
        int alive = 60
    ) {
        sEnemyShotSet* set = new sEnemyShotSet;
        set->x = x;
        set->y = y;
        set->muki = muki;
        set->patternFunc = func;
        set->count = 0;
        set->kind = kind;
        set->alive = alive;
        for (int i = 0; i < 16; ++i) {
            set->param_i[i] = 0;
            set->param_d[i] = 0.0;
        }

        set->pEnemyShotHead = new sEnemyShot;
        set->pEnemyShotHead->x = 0.0;
        set->pEnemyShotHead->y = 0.0;
        set->pEnemyShotHead->muki = 0.0;
        set->pEnemyShotHead->speed = 0.0;
        set->pEnemyShotHead->count = 0;
        set->pEnemyShotHead->kind = 0;
        set->pEnemyShotHead->margin = 20.0;
        for (int i = 0; i < 16; ++i) {
            set->pEnemyShotHead->param_i[i] = 0;
            set->pEnemyShotHead->param_d[i] = 0.0;
        }
        set->pEnemyShotHead->prev = set->pEnemyShotHead;
        set->pEnemyShotHead->next = set->pEnemyShotHead;

        set->prev = enemyShotSetHead.prev;
        set->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = set;
        enemyShotSetHead.prev = set;
        return set;
    }

    // 現在の春風の横方向加速度を返す（右→左→右と周期的に変化）
    double GetSpringWindAccel(int t) {
        // 周期240フレーム（約4秒）：前半は右風、後半は左風
        const double phase = std::sin((2.0 * DX_PI * (t % 240)) / 240.0);
        return 0.014 * phase;
    }

    // 1. 茎と葉（ロゼット状の輪郭と、風になびく揺れ）
    // param_d[0]: 基準X, param_d[1]: 基準Y, param_i[0]: 茎の弾数
    static void ShotStemAndLeaves(sEnemyShotSet* pSet) {
        if (pSet->count == 0) {
            pSet->param_d[0] = pSet->x;
            pSet->param_d[1] = pSet->y;

            const double baseX = pSet->param_d[0];
            const double baseY = pSet->param_d[1];
            const double topY = 175.0;
            const int stemCount = 14;
            pSet->param_i[0] = stemCount;

            // 茎：下から上へ等間隔の緑小玉ライン
            for (int i = 0; i < stemCount; ++i) {
                const double rate = static_cast<double>(i) / static_cast<double>(stemCount - 1);
                const double sy = baseY - (baseY - topY) * rate;
                sEnemyShot* s = CreateEnemyShot(pSet, baseX, sy, -DX_PI / 2.0, 0.0, img_enemyShotSmallBall[COL_GREEN]);
                s->param_i[0] = 0; // 0: 茎
                s->param_i[1] = i; // 上昇順インデックス
                s->param_d[0] = baseX;
                s->param_d[1] = sy;
            }

            // 葉：根元から左右斜め下へ広がる弧状の緑鱗弾・小玉
            const int leafPerSide = 6;
            for (int side = -1; side <= 1; side += 2) {
                for (int i = 0; i < leafPerSide; ++i) {
                    const double t = static_cast<double>(i + 1) / static_cast<double>(leafPerSide);
                    const double lx = baseX + side * (16.0 + 78.0 * t);
                    const double ly = baseY - 12.0 + 34.0 * std::sin(t * DX_PI * 0.65) - 10.0 * t;
                    const int kind = (i % 2 == 0) ? img_enemyShotScale[COL_GREEN] : img_enemyShotSmallBall[COL_GREEN];
                    sEnemyShot* s = CreateEnemyShot(pSet, lx, ly, (side > 0) ? 0.0 : DX_PI, 0.0, kind);
                    s->param_i[0] = 1; // 1: 葉
                    s->param_i[1] = i;
                    s->param_d[0] = lx;
                    s->param_d[1] = ly;
                }
            }
        }

        const double wind = GetSpringWindAccel(pSet->count);
        const bool scattering = (pSet->count >= 420);

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (!scattering) {
                // 開花〜浮遊フェーズ：上部ほど風になびいて横へたわむ
                const double heightFactor = (pShot->param_i[0] == 0)
                    ? (static_cast<double>(pShot->param_i[1]) / 13.0)
                    : 0.25;
                const double sway = wind * 950.0 * heightFactor;
                pShot->x = pShot->param_d[0] + sway;
                pShot->y = pShot->param_d[1] + 1.5 * std::sin(pSet->count * 0.05 + pShot->param_i[1] * 0.3);
            }
            else {
                // 終盤：茎・葉がゆっくり下方向へ流れ落ちる
                pShot->param_d[1] += 0.65;
                pShot->param_d[0] += wind * 180.0;
                pShot->x = pShot->param_d[0];
                pShot->y = pShot->param_d[1];
            }
            pShot = pShot->next;
        }
    }

    // 2. 花（黄色い頭花：花芯＋花弁リング、終盤は外側へふわりと花散らし）
    // param_d[0]: 花の中心X, param_d[1]: 花の中心Y
    static void ShotFlowerHead(sEnemyShotSet* pSet) {
        if (pSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
            pSet->param_d[0] = pSet->x;
            pSet->param_d[1] = pSet->y;

            const double cx = pSet->param_d[0];
            const double cy = pSet->param_d[1];

            // 花芯（中央の黄中玉：固定軸）
            sEnemyShot* center = CreateEnemyShot(pSet, cx, cy, 0.0, 0.0, img_enemyShotMediumBall[COL_YELLOW]);
            center->param_i[0] = 0; // 0: 花芯
            center->param_d[0] = 0.0;
            center->param_d[1] = 0.0;

            // 内側・外側の二重花弁リング（黄小玉・橙鱗弾）
            const int petalCount = 16;
            for (int ring = 0; ring < 2; ++ring) {
                const double radius = (ring == 0) ? 16.0 : 28.0;
                const double baseAngle = (ring == 0) ? 0.0 : (DX_PI / petalCount);
                for (int i = 0; i < petalCount; ++i) {
                    const double ang = baseAngle + (2.0 * DX_PI * i) / petalCount;
                    const double px = cx + radius * std::cos(ang);
                    const double py = cy + radius * std::sin(ang);
                    const int kind = (ring == 0)
                        ? img_enemyShotSmallBall[COL_YELLOW]
                        : img_enemyShotScale[(i % 3 == 0) ? COL_ORANGE : COL_YELLOW];

                    sEnemyShot* petal = CreateEnemyShot(pSet, px, py, ang, 0.0, kind);
                    petal->param_i[0] = 1; // 1: 花弁
                    petal->param_d[0] = radius;
                    petal->param_d[1] = ang;
                }
            }
        }

        const double wind = GetSpringWindAccel(pSet->count);
        const bool scatterPhase = (pSet->count >= 420);

        if (!scatterPhase) {
            pSet->param_d[0] += wind * 140.0;
            pSet->param_d[1] += 0.25 * std::sin(pSet->count * 0.04);
        }

        const double cx = pSet->param_d[0];
        const double cy = pSet->param_d[1];

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                pShot->x = cx;
                pShot->y = cy;
            }
            else {
                if (!scatterPhase) {
                    // 花弁がゆっくり回転しつつ、風向きで少し楕円にたわむ
                    pShot->param_d[1] += 0.012;
                    const double r = pShot->param_d[0];
                    const double ang = pShot->param_d[1];
                    pShot->x = cx + r * std::cos(ang) + wind * 260.0;
                    pShot->y = cy + r * std::sin(ang);
                }
                else {
                    // 花散らしフェーズ：外側へふわりと広がりながら風に乗る
                    pShot->param_d[0] += 0.95;
                    const double r = pShot->param_d[0];
                    const double ang = pShot->param_d[1];
                    pShot->x += 0.95 * std::cos(ang) + wind * 220.0;
                    pShot->y += 0.95 * std::sin(ang) + 0.35;
                }
            }
            pShot = pShot->next;
        }
    }

    // 3. 綿毛（春風に舞う浮遊弾・自機狙い寄りの緩やかな軌道・渦変化）
    // param_i[0]: 綿毛バリエーション（0: 浮遊→横風, 1: 緩やかな自機狙い寄り, 2: 小さな渦）
    static void ShotPappusFluff(sEnemyShotSet* pSet) {
        if (pSet->count == 0) {
            const int fluffCount = 10 + GetRand(4); // 10〜14発
            for (int i = 0; i < fluffCount; ++i) {
                const double spreadAng = -DX_PI / 2.0 + (GetRand(120) - 60) / 180.0 * DX_PI;
                const double initSpeed = 0.55 + GetRand(70) / 100.0; // 0.55〜1.25
                const int variant = i % 3;
                const int kind = (variant == 1)
                    ? img_enemyShotDiamond[COL_WHITE]
                    : img_enemyShotSmallBall[COL_WHITE];

                sEnemyShot* shot = CreateEnemyShot(
                    pSet,
                    pSet->x + (GetRand(24) - 12),
                    pSet->y + (GetRand(24) - 12),
                    spreadAng,
                    initSpeed,
                    kind
                );
                shot->param_i[0] = variant;
                shot->param_d[0] = 0.0; // 速度X
                shot->param_d[1] = -initSpeed * 0.7; // 速度Y（最初はふわりと上昇・滞留）

                // 自機狙い寄りの緩やかな基準角を保持
                const double toPlayer = std::atan2(player.y - shot->y, player.x - shot->x);
                shot->param_d[2] = toPlayer;
            }
        }

        // 風向き反転のタイミングで軽い効果音
        if (pSet->count > 0 && pSet->count % 120 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);
        }

        const double windAccel = GetSpringWindAccel(pSet->count);

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            double vx = pShot->speed * std::cos(pShot->muki);
            double vy = pShot->speed * std::sin(pShot->muki);

            if (pShot->count < 35) {
                // 発生直後：ふわりと上昇・滞留
                vy -= 0.018;
            }
            else {
                // 春風の横加速度を受ける
                vx += windAccel * 1.45;
                vy += 0.004 * std::sin(pShot->count * 0.08 + pShot->param_i[0]);

                if (pShot->param_i[0] == 1 && pShot->count >= 45 && pShot->count <= 130) {
                    // 一部は途中で速度を落とし、自機狙い寄りの緩やかな軌道へ変化
                    const double curSpeed = std::hypot(vx, vy);
                    const double targetSpeed = 0.85;
                    const double blendedSpeed = curSpeed + (targetSpeed - curSpeed) * 0.04;
                    const double toPlayer = std::atan2(player.y - pShot->y, player.x - pShot->x);
                    const double curAng = std::atan2(vy, vx);
                    // 角度差を [-PI, PI] に正規化してわずかに寄せる
                    double diff = toPlayer - curAng;
                    while (diff > DX_PI) diff -= 2.0 * DX_PI;
                    while (diff < -DX_PI) diff += 2.0 * DX_PI;
                    const double nextAng = curAng + diff * 0.025;
                    vx = blendedSpeed * std::cos(nextAng);
                    vy = blendedSpeed * std::sin(nextAng);
                }
                else if (pShot->param_i[0] == 2) {
                    // 小さな渦を描く軌道
                    const double swirl = 0.035 * std::cos(pShot->count * 0.07);
                    const double nextAng = std::atan2(vy, vx) + swirl;
                    const double spd = std::hypot(vx, vy);
                    vx = spd * std::cos(nextAng);
                    vy = spd * std::sin(nextAng);
                }
            }

            // 過加速を抑えて漂う感覚を維持
            const double speedMag = std::hypot(vx, vy);
            constexpr double MAX_SPEED = 2.4;
            if (speedMag > MAX_SPEED) {
                vx = vx * (MAX_SPEED / speedMag);
                vy = vy * (MAX_SPEED / speedMag);
            }

            pShot->muki = std::atan2(vy, vx);
            pShot->speed = std::hypot(vx, vy);
            pShot->x += vx;
            pShot->y += vy;

            pShot = pShot->next;
        }
    }
} // namespace

// 敵本体のパターン
void EnemyPat_Dandelion_Gemini() {
    static double flowerX = 240.0;
    static double flowerY = 205.0;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 64.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // ボスは上部で春風に合わせてゆったり揺れる
        const double wind = GetSpringWindAccel(count);
        enemy.x = 240.0 + 75.0 * std::sin(count * 0.018) + wind * 400.0;
        enemy.y = 64.0 + 10.0 * std::cos(count * 0.03);
        if (enemy.x < 60.0) enemy.x = 60.0;
        if (enemy.x > SCREEN_W - 60.0) enemy.x = SCREEN_W - 60.0;
    }

    const int T = 600;
    int countT = count % T;

    if (countT == 1) {
        flowerX = 240.0;
        flowerY = 205.0;

        // 1. 画面下部に茎とロゼット状の葉を生成
        CreateEnemyShotSet(ShotStemAndLeaves, 240.0, 430.0, -DX_PI / 2.0, 0, 600);

        // 2. 茎の先端に黄色い頭花を生成
        CreateEnemyShotSet(ShotFlowerHead, flowerX, flowerY, 0.0, 0, 600);
    }
    else {        
        const double wind = GetSpringWindAccel(countT);
        flowerX = 240.0 + wind * 140.0;
    }

    // 3. 花の中心付近から綿毛弾を定期的に発生させる（序盤〜終盤飛散まで）
    if (countT >= 25 && countT <= 520 && (countT % 28 == 0)) {
        const double spawnX = flowerX + (GetRand(20) - 10);
        const double spawnY = flowerY + (GetRand(16) - 8);
        CreateEnemyShotSet(ShotPappusFluff, spawnX, spawnY, -DX_PI / 2.0, 0, 360);
    }

    // 終盤（420フレーム以降）は風が強まり、綿毛が一斉に横切る
    if (countT == 420) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        for (int i = 0; i < 3; ++i) {
            CreateEnemyShotSet(ShotPappusFluff, flowerX, flowerY - 10.0 + i * 10.0, -DX_PI / 2.0, 0, 360);
        }
    }
}