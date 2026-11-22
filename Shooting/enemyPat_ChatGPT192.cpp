#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 螺旋丸：大玉を中心に中玉・小玉が渦を巻き、突進後に全方位へ弾ける。
namespace {
    const int RASENGAN_CHARGE_FRAMES = 42;
    const int RASENGAN_FLIGHT_FRAMES = 52;
    const int RASENGAN_BURST_FRAME = RASENGAN_CHARGE_FRAMES + RASENGAN_FLIGHT_FRAMES;
    const int RASENGAN_SPIRAL_COUNT = 24*6;
    const int RASENGAN_BURST_COUNT = 24*6;

    // 弾を弾セットのリスト末尾へ追加する。count類はメインルーチン側で管理する。
    static sEnemyShot* AddRasenganShot(
        sEnemyShotSet* pSet,
        double x, double y,
        int image,
        int role,
        int index)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = 0.0;
        pShot->speed = 0.0;
        pShot->kind = image;
        pShot->param_i[0] = role;
        pShot->param_i[1] = index;
        pShot->margin = 240;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    // 螺旋丸本体と、その表面を走る二本の螺旋を生成する。
    static void CreateRasengan(sEnemyShotSet* pSet)
    {
        // 中心の青い大玉。
        AddRasenganShot(
            pSet, pSet->x, pSet->y,
            img_enemyShotLargeBall[4], 0, 0);

        // 二本の螺旋を交差させ、球の表面に渦が巻いているように見せる。
        for (int i = 0; i < RASENGAN_SPIRAL_COUNT; i++) {
            int image;

            if (i % 3 == 0) {
                image = img_enemyShotMediumBall[3];
            }
            else {
                image = img_enemyShotSmallBall[(i % 2 == 0) ? 6 : 3];
            }

            AddRasenganShot(
                pSet, pSet->x, pSet->y,
                image, 1, i);
        }
    }

    // 弾セットのパターン関数。
    static void ShotRasengan(sEnemyShotSet* pSet)
    {
        if (pSet->count == 0) {
            CreateRasengan(pSet);
            pSet->param_d[0] = cos(pSet->muki);
            pSet->param_d[1] = sin(pSet->muki);

            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }

        // 充填中から突進中までは、中心の大玉と螺旋弾を一体として動かす。
        if (pSet->count < RASENGAN_BURST_FRAME) {
            if (pSet->count >= RASENGAN_CHARGE_FRAMES) {
                // 溜め終わった螺旋丸が、発射時に狙った方向へ突進する。
                pSet->x += 5.8 * pSet->param_d[0];
                pSet->y += 5.8 * pSet->param_d[1];
            }

            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                const int role = pShot->param_i[0];

                if (role == 0) {
                    // 中心の大玉は常に螺旋丸の中心に固定。
                    pShot->x = pSet->x;
                    pShot->y = pSet->y;
                }
                else if (role == 1) {
                    const int index = pShot->param_i[1];
                    const int segment = index / 2;
                    const int arm = index % 2;
                    const double t = (double)pSet->count;
                    const double chargeRate = (pSet->count < RASENGAN_CHARGE_FRAMES)
                        ? t / (double)RASENGAN_CHARGE_FRAMES
                        : 1.0;

                    // 内側から外側へ伸びる二本の螺旋。突進中も回転を続ける。
                    const double baseAngle = pSet->muki
                        + arm * DX_PI
                        + segment * 0.52
                        + t * 0.23;
                    const double radius = (4.0 + segment * 1.65)
                        * (0.65 + 0.35 * chargeRate)
                        + 1.2 * sin(t * 0.16 + segment * 0.7);

                    pShot->x = pSet->x + radius * cos(baseAngle);
                    pShot->y = pSet->y + radius * 0.72 * sin(baseAngle);
                }

                pShot = pShot->next;
            }
        }
        else if (pSet->count == RASENGAN_BURST_FRAME) {
            // 螺旋丸が弾ける瞬間。渦を構成していた弾も外向きに解き放つ。
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                if (pShot->param_i[0] == 0) {
                    // 中心は少し小さな青玉となって、正面へ抜けていく。
                    pShot->kind = img_enemyShotMediumBall[4];
                    pShot->muki = pSet->muki;
                    pShot->speed = 2.8;
                    pShot->param_i[0] = 2;
                }
                else if (pShot->param_i[0] == 1) {
                    const int index = pShot->param_i[1];
                    const double dx = pShot->x - pSet->x;
                    const double dy = pShot->y - pSet->y;
                    const double radialAngle = atan2(dy, dx);

                    // 螺旋の回転方向を少し残しながら、外側へ飛び散る。
                    pShot->muki = radialAngle + ((index % 2 == 0) ? 0.28 : -0.28);
                    pShot->speed = 2.6 + (index % 6) * 0.18;
                    pShot->param_i[0] = 2;
                }

                pShot = pShot->next;
            }

            // 外周には青と白の小玉を均等に放ち、弾ける衝撃を作る。
            for (int i = 0; i < RASENGAN_BURST_COUNT; i++) {
                const double angle = pSet->muki
                    + (2.0 * DX_PI * i / (double)RASENGAN_BURST_COUNT);
                const int color = (i % 3 == 0) ? 6 : 3;
                sEnemyShot* pShot = AddRasenganShot(
                    pSet,
                    pSet->x, pSet->y,
                    img_enemyShotSmallBall[color],
                    2, i);
                pShot->muki = angle;
                pShot->speed = 3.1 + (i % 4) * 0.35;
            }
        }
        else {
            // 爆発後は、各弾を設定済みの向きと速度で直進させる。
            sEnemyShot* pShot = pSet->pEnemyShotHead->next;
            while (pShot != pSet->pEnemyShotHead) {
                if (pShot->param_i[0] == 2) {
                    pShot->x += pShot->speed * cos(pShot->muki);
                    pShot->y += pShot->speed * sin(pShot->muki);
                }
                pShot = pShot->next;
            }
        }
    }
}

// 敵本体のパターン。
void EnemyPat_Rasengan_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200;
    }
    else {
        // 画面上部を左右にゆっくり移動する。
        enemy.x = 240.0 + 105.0 * sin(count * 0.012);
        enemy.y = 48.0 + 8.0 * sin(count * 0.006);
    }

    // 螺旋丸を一定間隔で生成する。
    if (count % 180 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotRasengan;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 30.0;
        pEnemyShotSet->muki = atan2(
            player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x);

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
