#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {

    // 弾の役割識別用（sEnemyShot::param_i[0] に格納）
    enum ShotRole {
        ROLE_CORE_LARGE = 0, // 中心の核（大玉）
        ROLE_CORE_RING = 1, // 核周囲の圧縮リング（中玉）
        ROLE_SWIRL = 2, // 螺旋を描いて公転する渦巻弾（小玉）
        ROLE_WIND = 3  // 外周へねじれながら飛散する螺旋風弾（鱗弾・銃弾）
    };

    // 色定数（0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙）
    constexpr int COLOR_CYAN = 3;
    constexpr int COLOR_BLUE = 4;
    constexpr int COLOR_WHITE = 6;

    // 画面（480x480）内に収めるためのクランプ補助
    inline double ClampVal(double v, double lo, double hi) {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    // リンクリスト末尾へ sEnemyShot を追加する補助
    inline void AppendEnemyShot(sEnemyShotSet* set, sEnemyShot* shot) {
        shot->margin = 480;
        shot->prev = set->pEnemyShotHead->prev;
        shot->next = set->pEnemyShotHead;
        set->pEnemyShotHead->prev->next = shot;
        set->pEnemyShotHead->prev = shot;
    }

    // 螺旋風弾を1発生成する補助
    void SpawnWindShot(sEnemyShotSet* set, double cx, double cy, double angle, double speed, int colorIdx, bool useScale) {
        sEnemyShot* s = new sEnemyShot;
        s->x = cx;
        s->y = cy;
        s->muki = angle;
        s->speed = speed;
        s->kind = useScale ? img_enemyShotScale[colorIdx] : img_enemyShotBullet[colorIdx];
        s->param_i[0] = ROLE_WIND;
        s->param_i[1] = 0; // 拡散遷移済みフラグ
        s->param_d[0] = speed;
        AppendEnemyShot(set, s);
    }

} // namespace

// 弾幕：チャクラ螺旋球 〜 渦巻く圧縮弾 〜
// pEnemyShotSet->param_i[0] : 回転方向（+1 または -1）
// pEnemyShotSet->param_d[0] : 現在の渦中心X
// pEnemyShotSet->param_d[1] : 現在の渦中心Y
// pEnemyShotSet->param_d[2] : 突進方向（ラジアン）
static void ShotChakraRasengan(sEnemyShotSet* pEnemyShotSet) {
    constexpr int CHARGE_FRAMES = 28; // 練り込み・回転フェーズ
    constexpr int RUSH_FRAMES = 52; // 押し出し・突進フェーズ（以降は拡散・開放）

    const int dir = (pEnemyShotSet->param_i[0] >= 0) ? 1 : -1;

    // 初期生成（t == 0）
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        pEnemyShotSet->alive = 600;
        pEnemyShotSet->param_d[0] = pEnemyShotSet->x;
        pEnemyShotSet->param_d[1] = pEnemyShotSet->y;
        pEnemyShotSet->param_d[2] = pEnemyShotSet->muki;

        // 1. 核（大玉・青）
        {
            sEnemyShot* core = new sEnemyShot;
            core->x = pEnemyShotSet->param_d[0];
            core->y = pEnemyShotSet->param_d[1];
            core->muki = pEnemyShotSet->muki;
            core->speed = 0.0;
            core->kind = img_enemyShotLargeBall[COLOR_BLUE];
            core->param_i[0] = ROLE_CORE_LARGE;
            AppendEnemyShot(pEnemyShotSet, core);
        }

        // 2. 核周囲の圧縮リング（中玉・シアン/白）
        constexpr int RING_COUNT = 6;
        for (int i = 0; i < RING_COUNT; ++i) {
            const double baseAng = (DX_TWO_PI * i) / RING_COUNT;
            const double r = 14.0;
            sEnemyShot* ring = new sEnemyShot;
            ring->x = pEnemyShotSet->param_d[0] + r * cos(baseAng);
            ring->y = pEnemyShotSet->param_d[1] + r * sin(baseAng);
            ring->muki = baseAng + dir * (DX_PI * 0.5);
            ring->speed = 0.0;
            ring->kind = (i % 2 == 0) ? img_enemyShotMediumBall[COLOR_CYAN] : img_enemyShotMediumBall[COLOR_WHITE];
            ring->param_i[0] = ROLE_CORE_RING;
            ring->param_d[0] = baseAng; // 公転基準角
            ring->param_d[1] = r;       // 公転半径
            AppendEnemyShot(pEnemyShotSet, ring);
        }

        // 3. 渦巻弾（小玉・2重螺旋で16発）
        constexpr int SWIRL_COUNT = 16;
        for (int i = 0; i < SWIRL_COUNT; ++i) {
            const int arm = i % 2;
            const double frac = static_cast<double>(i) / SWIRL_COUNT;
            const double ang = frac * DX_TWO_PI * 2.0 + arm * DX_PI;
            const double radius = 18.0 + frac * 22.0;

            sEnemyShot* swirl = new sEnemyShot;
            swirl->x = pEnemyShotSet->param_d[0] + radius * cos(ang);
            swirl->y = pEnemyShotSet->param_d[1] + radius * sin(ang);
            swirl->muki = ang + dir * (DX_PI * 0.5);
            swirl->speed = 0.0;

            if (i % 4 == 0) {
                swirl->kind = img_enemyShotSmallBall[COLOR_WHITE];
            }
            else if (arm == 0) {
                swirl->kind = img_enemyShotSmallBall[COLOR_CYAN];
            }
            else {
                swirl->kind = img_enemyShotSmallBall[COLOR_BLUE];
            }

            swirl->param_i[0] = ROLE_SWIRL;
            swirl->param_d[0] = ang;    // 現在の渦位相角
            swirl->param_d[1] = radius; // 現在の渦半径
            AppendEnemyShot(pEnemyShotSet, swirl);
        }
    }

    const int t = pEnemyShotSet->count;
    double& cx = pEnemyShotSet->param_d[0];
    double& cy = pEnemyShotSet->param_d[1];
    double& rushAngle = pEnemyShotSet->param_d[2];

    // フェーズ判定
    const bool isCharging = (t < CHARGE_FRAMES);
    const bool isRushing = (t >= CHARGE_FRAMES && t < CHARGE_FRAMES + RUSH_FRAMES);
    const bool isReleased = (t >= CHARGE_FRAMES + RUSH_FRAMES);

    // 押し出し開始時の効果音と進路微調整
    if (t == CHARGE_FRAMES) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 押し出し瞬間に自機方向へわずかに寄せる（過度に鋭角にならないよう制限）
        const double toPlayer = atan2(player.y - cy, player.x - cx);
        double diff = toPlayer - rushAngle;
        while (diff > DX_PI)  diff -= DX_TWO_PI;
        while (diff < -DX_PI) diff += DX_TWO_PI;
        rushAngle += ClampVal(diff * 0.45, -0.35, 0.35);
    }

    // 開放・拡散開始時の効果音
    if (t == CHARGE_FRAMES + RUSH_FRAMES) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    // 渦中心の移動制御
    if (isCharging) {
        // 練り込み中はボス前方でわずかに浮かせる
        cx = pEnemyShotSet->x + cos(rushAngle) * (6.0 + t * 0.25);
        cy = pEnemyShotSet->y + sin(rushAngle) * (6.0 + t * 0.25);
    }
    else if (isRushing) {
        const int rt = t - CHARGE_FRAMES;
        // 加速しながら押し出し、わずかに螺旋カーブを描く
        const double rushSpeed = 2.6 + rt * 0.045;
        const double curveRate = dir * 0.008;
        rushAngle += curveRate;
        cx += rushSpeed * cos(rushAngle);
        cy += rushSpeed * sin(rushAngle);

        // 突進中に後ろ斜め方向へ螺旋風の飛沫を放出
        if (rt % 4 == 0) {
            const int jitterDeg = GetRand(24) - 12; // -12..+12 deg
            const double windAng = rushAngle + DX_PI + dir * 0.55 + (jitterDeg / 180.0) * DX_PI;
            const double windSpd = 1.6 + GetRand(90) / 100.0;
            const int col = (GetRand(2) == 0) ? COLOR_CYAN : COLOR_BLUE;
            SpawnWindShot(pEnemyShotSet, cx, cy, windAng, windSpd, col, true);
        }
    }

    // 練り込み〜突進中の螺旋風弾放出
    if (!isReleased && (t % 6 == 2)) {
        const double baseSpin = t * 0.35 * dir;
        for (int k = 0; k < 2; ++k) {
            const double emitAng = baseSpin + k * DX_PI + dir * 0.45;
            const double spd = 2.1 + (k * 0.45) + GetRand(40) / 100.0;
            const int col = (k == 0) ? COLOR_CYAN : COLOR_WHITE;
            SpawnWindShot(
                pEnemyShotSet,
                cx + cos(emitAng) * 18.0,
                cy + sin(emitAng) * 18.0,
                emitAng,
                spd,
                col,
                false
            );
        }
    }

    // 各弾の更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const int role = pShot->param_i[0];

        if (role == ROLE_CORE_LARGE) {
            if (!isReleased) {
                pShot->x = cx;
                pShot->y = cy;
                pShot->muki = rushAngle;
                pShot->speed = 0.0;
            }
            else {
                // 開放後は前方へ推進しつつ減速
                if (pShot->param_i[1] == 0) {
                    pShot->param_i[1] = 1;
                    pShot->muki = rushAngle;
                    pShot->speed = 3.2;
                }
                pShot->speed = ClampVal(pShot->speed * 0.965, 0.8, 4.5);
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }
        else if (role == ROLE_CORE_RING) {
            double& ang = pShot->param_d[0];
            double& rad = pShot->param_d[1];

            if (!isReleased) {
                const double omega = dir * (0.14 + t * 0.0025);
                ang += omega;
                // 練り込みで少し締まり、突進でわずかに脈動
                const double targetRad = isCharging ? (16.0 - t * 0.12) : (12.0 + sin(t * 0.25) * 3.0);
                rad += (targetRad - rad) * 0.2;
                pShot->x = cx + rad * cos(ang);
                pShot->y = cy + rad * sin(ang);
                pShot->muki = ang + dir * (DX_PI * 0.5);
            }
            else {
                // 開放時に接線＋外向きの勢いで弾ける
                if (pShot->param_i[1] == 0) {
                    pShot->param_i[1] = 1;
                    const double vx = cos(rushAngle) * 1.4 + cos(ang) * 1.5 - sin(ang) * dir * 1.3;
                    const double vy = sin(rushAngle) * 1.4 + sin(ang) * 1.5 + cos(ang) * dir * 1.3;
                    pShot->muki = atan2(vy, vx);
                    pShot->speed = sqrt(vx * vx + vy * vy);
                }
                pShot->speed = ClampVal(pShot->speed * 0.98, 1.0, 5.0);
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }
        else if (role == ROLE_SWIRL) {
            double& ang = pShot->param_d[0];
            double& rad = pShot->param_d[1];

            if (!isReleased) {
                // 角速度を徐々に上げて螺旋のねじれを強める
                const double omega = dir * (0.16 + ClampVal(t * 0.003, 0.0, 0.14));
                ang += omega;

                if (isCharging) {
                    rad = ClampVal(rad - 0.18, 12.0, 42.0);
                }
                else {
                    // 突進中に螺旋ピッチを広げつつ波打たせる
                    const int rt = t - CHARGE_FRAMES;
                    const double baseR = 16.0 + (rt * 0.35) + sin(ang * 2.0) * 4.0;
                    rad += (ClampVal(baseR, 12.0, 46.0) - rad) * 0.18;
                }

                pShot->x = cx + rad * cos(ang);
                pShot->y = cy + rad * sin(ang);
                pShot->muki = ang + dir * (DX_PI * 0.5);
            }
            else {
                // 開放時は渦の回転方向へねじれながら外周へ拡散
                if (pShot->param_i[1] == 0) {
                    pShot->param_i[1] = 1;
                    const double outAng = ang + dir * 0.65;
                    const double spd = 1.9 + (rad / 46.0) * 1.4;
                    pShot->muki = outAng;
                    pShot->speed = spd;
                }
                pShot->muki += dir * 0.012;
                pShot->x += pShot->speed * cos(pShot->muki)*0.7;
                pShot->y += pShot->speed * sin(pShot->muki)*0.7;
            }
        }
        else if (role == ROLE_WIND) {
            // 風弾は放出後の軌道を維持しつつ、一部は緩やかにカーブして余韻を残す
            if (pShot->count > 12) {
                pShot->muki += dir * 0.006;
                pShot->speed = ClampVal(pShot->speed * 0.992, 1.1, 4.0);
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Rasengan_Gemini() {
    static int moveDir = 1;
    static int waveCount = 0;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 56.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        waveCount = 0;
    }
    else {
        // 画面上部（480x480）でゆったり左右に往復
        enemy.x += 0.85 * static_cast<double>(moveDir);
        if (enemy.x < 120.0) {
            enemy.x = 120.0;
            moveDir = 1;
        }
        else if (enemy.x > 360.0) {
            enemy.x = 360.0;
            moveDir = -1;
        }
    }

    // 一定間隔でチャクラ螺旋球を生成（交互に渦の回転方向を反転）
    if (count % 110 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotChakraRasengan;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 22.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = waveCount;
        pEnemyShotSet->param_i[0] = (waveCount % 2 == 0) ? 1 : -1;
        ++waveCount;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}