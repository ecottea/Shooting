#include <cmath>
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>



// enemyPat_sampleForAI.cpp で使用できる既存素材のうち、
// 万華鏡の反射面・花弁・光点を表現しやすいものを使用する。
extern int img_enemyShotSmallBall[9];
extern int img_enemyShotDiamond[9];
extern int img_enemyShotMediumOval[9];
extern int sound_enemyShot_medium;
extern int sound_enemyShot_heavy;

static constexpr double KALEIDO_PI = 3.14159265358979323846;

// 弾を弾セットのリスト末尾に追加する。
// turnRate は毎フレームの進行方向の変化量。
static void AddKaleidoShot(
    sEnemyShotSet* pSet,
    double x,
    double y,
    double direction,
    double speed,
    int imageKind,
    double turnRate)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->muki = direction;
    pShot->speed = speed;
    pShot->kind = imageKind;
    pShot->param_d[0] = turnRate;

    pShot->prev = pSet->pEnemyShotHead->prev;
    pShot->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = pShot;
    pSet->pEnemyShotHead->prev = pShot;
}

// 万華鏡弾幕本体。
// 1セットごとに対称模様を生成し、生成後は各弾を少しずつ旋回させる。
static void ShotKaleidoscope(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        const int phase = pSet->kind % 4;
        const int colors[] = { 5, 3, 4, 1, 8, 6, 2, 0 };

        if (phase == 3) {
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
        }
        else {
            if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
            PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        }

        // プレイヤー方向を基準にすることで、模様の一部がプレイヤー側へ伸びる。
        // 交互に対称軸を八分の一回転ずらし、鏡写しの切り替わりを表現する。
        const double aim = std::atan2(player.y - pSet->y, player.x - pSet->x);
        const double axisBase = aim + ((phase % 2 == 0) ? 0.0 : KALEIDO_PI / 8.0);
        const double spinSign = (phase % 2 == 0) ? 1.0 : -1.0;

        // 八方向の鏡映対称を作る。
        // 各軸の左右に同じ弾を対で配置し、角度と旋回方向も左右反転させる。
        for (int sector = 0; sector < 8; ++sector) {
            const double axis = axisBase + sector * KALEIDO_PI / 4.0;

            // 花弁の中心線。
            AddKaleidoShot(
                pSet, pSet->x, pSet->y,
                axis, 2.65,
                img_enemyShotDiamond[colors[(sector + phase) % 8]],
                0.0);

            // 中心線の左右に三重の反射模様を作る。
            for (int layer = 0; layer < 3; ++layer) {
                const double offset = 0.10 + layer * 0.16;
                const double speed = 2.05 + layer * 0.42 + (sector % 2) * 0.12;
                const int color = colors[(sector + layer + phase * 2) % 8];

                for (int side = -1; side <= 1; side += 2) {
                    const double direction = axis + side * offset;
                    const double turnRate = side * spinSign * (0.0010 + layer * 0.00035);

                    if (layer == 0) {
                        // 丸みのある弾で花弁の内側を作る。
                        AddKaleidoShot(pSet, pSet->x, pSet->y, direction, speed,
                            img_enemyShotMediumOval[color], turnRate);
                    }
                    else if (layer == 1) {
                        // 菱形弾で反射面の鋭い輪郭を作る。
                        AddKaleidoShot(pSet, pSet->x, pSet->y, direction, speed,
                            img_enemyShotDiamond[color], turnRate);
                    }
                    else {
                        // 小玉を散らし、模様の細部や光点を表現する。
                        AddKaleidoShot(pSet, pSet->x, pSet->y, direction, speed,
                            img_enemyShotSmallBall[color], turnRate);
                    }
                }
            }
        }

        // 外周の十六方向から中心へ向かう弾列。
        // 中心を通過して反対側へ抜けるため、外向きの花弁と重なって
        // 万華鏡の奥行きと反射の重なりを感じられる。
        for (int i = 0; i < 16; ++i) {
            const double radial = axisBase + i * KALEIDO_PI / 8.0;
            const double startX = pSet->x + std::cos(radial) * 78.0;
            const double startY = pSet->y + std::sin(radial) * 78.0;
            const double direction = radial + KALEIDO_PI;
            const int color = colors[(i + phase + 2) % 8];
            const double turnRate = ((i % 2 == 0) ? 1.0 : -1.0) * spinSign * 0.0007;

            AddKaleidoShot(pSet, startX, startY, direction,
                1.65 + (i % 4) * 0.12,
                img_enemyShotSmallBall[color], turnRate);
        }

        // 四段階目は模様が開き切る演出として、中心から細かな光の筋を追加する。
        if (phase == 3) {
            for (int i = 0; i < 32; ++i) {
                const double direction = axisBase + i * KALEIDO_PI / 16.0;
                const int color = colors[(i + 3) % 8];
                AddKaleidoShot(pSet, pSet->x, pSet->y,
                    direction, 3.15 + (i % 3) * 0.18,
                    img_enemyShotSmallBall[color],
                    spinSign * ((i % 2 == 0) ? 0.0006 : -0.0006));
            }
        }
    }

    // 生成済みの弾を旋回させながら移動させる。
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->muki += pShot->param_d[0];
        pShot->x += pShot->speed * std::cos(pShot->muki);
        pShot->y += pShot->speed * std::sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Kaleidoscope_ChatGPT()
{
    static int shotPhase;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 162.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        shotPhase = 0;
    }
    else {
        // ゆっくり左右に揺れ、万華鏡の中心位置を変化させる。
        enemy.x = 240.0 + 88.0 * std::sin(count * 0.010);
        enemy.y = 162.0 + 8.0 * std::sin(count * 0.006);
    }

    // 模様を少しずつ重ね、対称軸と回転方向の異なる形へ切り替える。
    if (count % 36 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotKaleidoscope;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 8.0;
        pSet->muki = std::atan2(player.y - pSet->y, player.x - pSet->x);
        pSet->kind = shotPhase++;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}
