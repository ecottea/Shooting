// EnemyPat_HexagramEclipse.cpp
// 魔法陣モチーフ弾幕「ヘキサグラム・エクリプス」

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    // 弾の役割（sEnemyShot::param_i[0] に格納）
    enum eRole : int {
        ROLE_RING = 0, // 外周リング弾
        ROLE_STAR = 1  // 六芒星の辺上の弾
    };

    // フェーズ定数（フレーム基準）
    constexpr int PHASE_DRAW_END = 60;  // 0..59: 魔法陣を描き込み（60f ≈ 1.0s）
    constexpr int PHASE_ROTATE_END = 120; // 60..119: 剛体回転（60f ≈ 1.0s）
    // 120以降: 魔力解放（拡散・接線/放射移動）

    constexpr double TWO_PI = 2.0 * DX_PI;

    // 2点 (x1, y1) -> (x2, y2) の線形補間座標を返す
    inline void LerpPos(double x1, double y1, double x2, double y2, double t, double& outX, double& outY) {
        outX = x1 + (x2 - x1) * t;
        outY = y1 + (y2 - y1) * t;
    }

    // 陣の弾をリンクに追加するヘルパー
    void AddShotToSet(sEnemyShotSet* set, double x, double y, double muki, double speed, int kind, int role, double baseAngle, double radius) {
        sEnemyShot* shot = new sEnemyShot;
        shot->x = x;
        shot->y = y;
        shot->muki = muki;
        shot->speed = speed;
        shot->kind = kind;
        shot->param_i[0] = role;
        shot->param_d[0] = baseAngle; // 初期偏角（陣の中心基準）
        shot->param_d[1] = radius;    // 初期半径（陣の中心基準）

        shot->prev = set->pEnemyShotHead->prev;
        shot->next = set->pEnemyShotHead;
        set->pEnemyShotHead->prev->next = shot;
        set->pEnemyShotHead->prev = shot;
    }
}

// 弾幕：魔導陣「ヘキサグラム・エクリプス」
static void ShotHexagramEclipse(sEnemyShotSet* pEnemyShotSet) {
    const double cx = pEnemyShotSet->x;
    const double cy = pEnemyShotSet->y;
    const double baseR = (pEnemyShotSet->param_d[0] > 0.0) ? pEnemyShotSet->param_d[0] : 82.0;
    const double rotSpeed = pEnemyShotSet->param_d[1]; // rad / frame
    const int colorMode = pEnemyShotSet->kind % 3;

    // 色セットの選択（外周と六芒星で視認性を分離）
    int ringMainImg = img_enemyShotMediumBall[4]; // 青
    int ringSubImg = img_enemyShotSmallBall[3];  // シアン
    int starImg = img_enemyShotCard[1];       // 黄

    if (colorMode == 1) {
        ringMainImg = img_enemyShotMediumBall[5]; // マゼンタ
        ringSubImg = img_enemyShotSmallBall[6];  // 白
        starImg = img_enemyShotDiamond[3];    // シアン
    }
    else if (colorMode == 2) {
        ringMainImg = img_enemyShotMediumBall[2]; // 緑
        ringSubImg = img_enemyShotSmallBall[1];  // 黄
        starImg = img_enemyShotScale[0];      // 赤
    }

    // 0フレーム目：予告音と外周リング＋六芒星（2つの正三角形）を一括生成
    // 描き込みフェーズ（0..59f）では中心付近または薄く展開し、段階的に形を立ち上げる
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);

        // 1. 外周円（36発）
        constexpr int RING_COUNT = 36;
        for (int i = 0; i < RING_COUNT; ++i) {
            const double ang = TWO_PI * static_cast<double>(i) / static_cast<double>(RING_COUNT);
            const double sx = cx + baseR * std::cos(ang);
            const double sy = cy + baseR * std::sin(ang);
            const int img = (i % 2 == 0) ? ringMainImg : ringSubImg;

            AddShotToSet(pEnemyShotSet, sx, sy, ang, 0.0, img, ROLE_RING, ang, baseR);
        }

        // 2. 六芒星（正三角形A: 0, 120, 240度 / 正三角形B: 60, 180, 300度）
        // 各辺 8 発（頂点重なりを避けるため 0..7 の等間隔）→ 6辺 * 8発 = 48発
        constexpr int EDGE_STEPS = 8*2;
        const double triA_Angles[3] = {
            0.0,
            TWO_PI / 3.0,
            2.0 * TWO_PI / 3.0
        };
        const double triB_Angles[3] = {
            DX_PI / 3.0,
            DX_PI,
            5.0 * DX_PI / 3.0
        };

        const double* triangles[2] = { triA_Angles, triB_Angles };
        for (int t = 0; t < 2; ++t) {
            for (int side = 0; side < 3; ++side) {
                const double a1 = triangles[t][side];
                const double a2 = triangles[t][(side + 1) % 3];

                const double x1 = cx + baseR * std::cos(a1);
                const double y1 = cy + baseR * std::sin(a1);
                const double x2 = cx + baseR * std::sin(a2) * 0.0 + baseR * std::cos(a2);
                const double y2 = cy + baseR * std::sin(a2);

                for (int k = 0; k < EDGE_STEPS; ++k) {
                    const double ratio = static_cast<double>(k) / static_cast<double>(EDGE_STEPS);
                    double px = 0.0, py = 0.0;
                    LerpPos(x1, y1, x2, y2, ratio, px, py);

                    const double dx = px - cx;
                    const double dy = py - cy;
                    const double r = std::hypot(dx, dy);
                    const double ang = std::atan2(dy, dx);

                    AddShotToSet(pEnemyShotSet, px, py, ang, 0.0, starImg, ROLE_STAR, ang, r);
                }
            }
        }
    }

    // 解放の瞬間に効果音（1回だけ再生）
    if (pEnemyShotSet->count == PHASE_ROTATE_END) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    // 現在の陣の回転角（PHASE_DRAW_END..PHASE_ROTATE_END の間だけ回転し、以降は固定または解放）
    double currentRot = 0.0;
    if (pEnemyShotSet->count > PHASE_DRAW_END) {
        const int rotFrames = (pEnemyShotSet->count < PHASE_ROTATE_END)
            ? (pEnemyShotSet->count - PHASE_DRAW_END)
            : (PHASE_ROTATE_END - PHASE_DRAW_END);
        currentRot = rotSpeed * static_cast<double>(rotFrames);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const int role = pShot->param_i[0];
        const double initAng = pShot->param_d[0];
        const double initR = pShot->param_d[1];

        if (pEnemyShotSet->count < PHASE_DRAW_END) {
            // フェーズ1：中心から目標位置へ描き込み展開（イーズアウト）
            const double u = static_cast<double>(pEnemyShotSet->count + 1) / static_cast<double>(PHASE_DRAW_END);
            const double ease = 1.0 - (1.0 - u) * (1.0 - u);
            const double targetX = cx + initR * std::cos(initAng);
            const double targetY = cy + initR * std::sin(initAng);

            pShot->x = cx + (targetX - cx) * ease;
            pShot->y = cy + (targetY - cy) * ease;
            pShot->muki = initAng;
            pShot->speed = 0.0;
        }
        else if (pEnemyShotSet->count < PHASE_ROTATE_END) {
            // フェーズ2：魔法陣の剛体回転
            const double ang = initAng + currentRot;
            pShot->x = cx + initR * std::cos(ang);
            pShot->y = cy + initR * std::sin(ang);
            pShot->muki = ang;
            pShot->speed = 0.0;
        }
        else {
            // フェーズ3：魔力解放（120フレーム到達時に初速・進行方向を設定し、以降は通常移動）
            if (pEnemyShotSet->count == PHASE_ROTATE_END) {
                const double ang = initAng + currentRot;
                pShot->x = cx + initR * std::cos(ang);
                pShot->y = cy + initR * std::sin(ang);

                if (role == ROLE_RING) {
                    // 外周円は外向き放射方向へ拡散
                    pShot->muki = ang;
                    pShot->speed = 1.75;
                }
                else {
                    // 六芒星の辺上の弾は陣の接線方向へ流して渦・星屑の軌跡を作る
                    const double sign = (rotSpeed >= 0.0) ? 1.0 : -1.0;
                    pShot->muki = ang + sign * (DX_PI * 0.5);
                    pShot->speed = 2.15;
                }
            }

            pShot->x += pShot->speed * std::cos(pShot->muki);
            pShot->y += pShot->speed * std::sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_MagicCircle_Gemini() {
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 85.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.85 * static_cast<double>(muki);
        if (enemy.x < 110.0) {
            enemy.x = 110.0;
            muki = 1;
        }
        else if (enemy.x > 370.0) {
            enemy.x = 370.0;
            muki = -1;
        }
    }

    // 150フレームごとに魔法陣を1回展開（形成120f + 解放後の余韻）
    if (count % 150 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotHexagramEclipse;
        pEnemyShotSet->alive = 300;

        // 2回目以降は中心を画面中央付近〜自機寄りにずらしつつ画面内に収める
        if (shot_count == 0) {
            pEnemyShotSet->x = 240.0;
            pEnemyShotSet->y = 195.0;
        }
        else {
            const double offsetX = static_cast<double>(GetRand(120)) - 60.0; // -60..+60
            const double offsetY = static_cast<double>(GetRand(70)) - 35.0;  // -35..+35
            double targetX = 240.0 + offsetX;
            double targetY = 205.0 + offsetY;
            if (targetX < 120.0) targetX = 120.0;
            if (targetX > 360.0) targetX = 360.0;
            if (targetY < 110.0) targetY = 110.0;
            if (targetY > 290.0) targetY = 290.0;
            pEnemyShotSet->x = targetX;
            pEnemyShotSet->y = targetY;
        }

        pEnemyShotSet->muki = std::atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;

        // 陣の半径と回転角速度（時計回り・反時計回りを交互に反転）
        pEnemyShotSet->param_d[0] = 84.0;
        const double dir = (shot_count % 2 == 1) ? 1.0 : -1.0;
        pEnemyShotSet->param_d[1] = dir * (DX_PI / 90.0); // 60フレームで +40度 回転

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}