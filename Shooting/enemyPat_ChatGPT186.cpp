#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 珠符「五爪龍の珠」
//   A: 5wayで五芒星を発射。各五芒星は直進しながら自転する。
//   B: ボス位置から小玉を全方位へ発射する。
// ============================================================

namespace {

    constexpr double STAR_LINE_LENGTH = 300.0;
    const double STAR_RADIUS = STAR_LINE_LENGTH / (2.0 * sin(2.0 * DX_PI / 5.0));
    constexpr int STAR_LASERS_PER_LINE = 6;
    constexpr int STAR_LINE_COUNT = 5;
    constexpr int STAR_VERTEX_COUNT = 5;
    constexpr int ALL_DIRECTION_COUNT = 32;

    constexpr int STAR_INTERVAL = 150*10/9;
    constexpr int ALL_DIRECTION_INTERVAL = 18;
    constexpr double STAR_SPEED = 2.0*9/10;
    constexpr double STAR_ROTATION_SPEED = 0.012;
    constexpr double ALL_DIRECTION_SPEED = 2.5;
    constexpr double STAR_MARGIN = 240.0;

    // 弾を弾幕セットの末尾に追加する。
    static sEnemyShot* AddShot(sEnemyShotSet* pEnemyShotSet)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->count = 0;

        pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
        pEnemyShotSet->pEnemyShotHead->prev = pShot;

        return pShot;
    }

    // 弾幕セットを作成して、グローバルリストの末尾に追加する。
    static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc patternFunc,
        double x, double y, double muki)
    {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = patternFunc;
        pEnemyShotSet->x = x;
        pEnemyShotSet->y = y;
        pEnemyShotSet->muki = muki;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        return pEnemyShotSet;
    }

    // 五芒星を構成するレーザーと、5つの頂点の中玉を生成する。
    // param_i[0]: 0 = レーザー、1 = 頂点の中玉
    // param_d[0], [1]: 五芒星の中心を原点としたローカル座標
    // param_d[2]: レーザーのローカル角度
    static void CreateStar(sEnemyShotSet* pEnemyShotSet)
    {
        double vertexX[STAR_VERTEX_COUNT];
        double vertexY[STAR_VERTEX_COUNT];

        for (int i = 0; i < STAR_VERTEX_COUNT; i++) {
            const double angle = -DX_PI / 2.0 + 2.0 * DX_PI * i / STAR_VERTEX_COUNT;
            vertexX[i] = STAR_RADIUS * cos(angle);
            vertexY[i] = STAR_RADIUS * sin(angle);
        }

        // 五芒星の5本の線分。それぞれを短レーザー6個でつなぐ。
        for (int i = 0; i < STAR_LINE_COUNT; i++) {
            const int next = (i + 2) % STAR_VERTEX_COUNT;
            const double dx = vertexX[next] - vertexX[i];
            const double dy = vertexY[next] - vertexY[i];
            const double lineAngle = atan2(dy, dx);

            for (int j = 0; j < STAR_LASERS_PER_LINE; j++) {
                const double t = (j + 0.5) / STAR_LASERS_PER_LINE;
                sEnemyShot* pShot = AddShot(pEnemyShotSet);

                pShot->x = pEnemyShotSet->x;
                pShot->y = pEnemyShotSet->y;
                pShot->speed = 0.0;
                pShot->kind = img_enemyShotLaser[1];
                pShot->margin = STAR_MARGIN;
                pShot->param_i[0] = 0;
                pShot->param_d[0] = vertexX[i] + dx * t;
                pShot->param_d[1] = vertexY[i] + dy * t;
                pShot->param_d[2] = lineAngle;
            }
        }

        // 五芒星の頂点に中玉を配置する。
        for (int i = 0; i < STAR_VERTEX_COUNT; i++) {
            sEnemyShot* pShot = AddShot(pEnemyShotSet);

            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->speed = 0.0;
            pShot->kind = img_enemyShotMediumBall[8];
            pShot->margin = STAR_MARGIN;
            pShot->param_i[0] = 1;
            pShot->param_d[0] = vertexX[i];
            pShot->param_d[1] = vertexY[i];
        }
    }

    // 五芒星全体を移動・回転させる。
    static void ShotStar(sEnemyShotSet* pEnemyShotSet)
    {
        if (pEnemyShotSet->count == 0) {
            CreateStar(pEnemyShotSet);
        }

        // セット作成時の中心座標、進行方向、初期回転角、回転方向を使用する。
        const double age = (double)pEnemyShotSet->count;
        const double baseX = pEnemyShotSet->param_d[0];
        const double baseY = pEnemyShotSet->param_d[1];
        const double moveAngle = pEnemyShotSet->param_d[2];
        const double initialAngle = pEnemyShotSet->param_d[3];
        const double speed = pEnemyShotSet->param_d[4];
        const double rotationSign = (double)pEnemyShotSet->param_i[0];

        pEnemyShotSet->x = baseX + cos(moveAngle) * speed * age;
        pEnemyShotSet->y = baseY + sin(moveAngle) * speed * age;

        const double rotation = initialAngle + rotationSign * STAR_ROTATION_SPEED * age;
        const double cs = cos(rotation);
        const double sn = sin(rotation);

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            const double localX = pShot->param_d[0];
            const double localY = pShot->param_d[1];

            pShot->x = pEnemyShotSet->x + localX * cs - localY * sn;
            pShot->y = pEnemyShotSet->y + localX * sn + localY * cs;

            if (pShot->param_i[0] == 0) {
                pShot->muki = pShot->param_d[2] + rotation;
            }

            pShot = pShot->next;
        }
    }

    // ボス位置から小玉を全方位へ発射する。
    static void ShotAllDirection(sEnemyShotSet* pEnemyShotSet)
    {
        if (pEnemyShotSet->count == 0) {
            for (int i = 0; i < ALL_DIRECTION_COUNT; i++) {
                sEnemyShot* pShot = AddShot(pEnemyShotSet);
                pShot->x = pEnemyShotSet->x;
                pShot->y = pEnemyShotSet->y;
                pShot->muki = pEnemyShotSet->muki + 2.0 * DX_PI * i / ALL_DIRECTION_COUNT;
                pShot->speed = ALL_DIRECTION_SPEED;
                pShot->kind = img_enemyShotSmallBall[0];
            }
        }

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }

} // namespace

// 敵本体の弾幕パターン
void EnemyPat_Gosoryu_ChatGPT()
{
    static int moveDirection;
    static int starVolleyIndex;
    static int allDirectionVolleyIndex;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;

        moveDirection = 1;
        starVolleyIndex = 0;
        allDirectionVolleyIndex = 0;
    }
    else {
        enemy.x += 0.98 * (double)moveDirection;
        if (count % 120 == 60) {
            moveDirection *= -1;
        }
    }

    // 基本パターンA：自機狙いの広角5wayで五芒星を発射する。
    if (count % STAR_INTERVAL == 1) {
        if (CheckSoundMem(sound_enemyShot_heavy)) {
            StopSoundMem(sound_enemyShot_heavy);
        }
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        const double originX = enemy.x;
        const double originY = enemy.y + 10.0;
        const double targetAngle = atan2(player.y - originY, player.x - originX);
        const int volleyIndex = starVolleyIndex++;

        for (int j = 0; j < 5; j++) {
            // 5way全体で90度の広角になるように配置する。
            const double angle = targetAngle + (j - 2) * (DX_PI / 8.0)*2;
            sEnemyShotSet* pEnemyShotSet = CreateShotSet(ShotStar, originX, originY, angle);

            pEnemyShotSet->param_d[0] = originX;
            pEnemyShotSet->param_d[1] = originY;
            pEnemyShotSet->param_d[2] = angle;
            pEnemyShotSet->param_d[3] = 0.0;
            pEnemyShotSet->param_d[4] = STAR_SPEED;
            pEnemyShotSet->param_i[0] = ((volleyIndex + j) % 2 == 0) ? 1 : -1;
            pEnemyShotSet->param_i[1] = j;
        }
    }

    // 基本パターンB：小玉を全方位へ短い間隔で発射する。
    if (count % ALL_DIRECTION_INTERVAL == 1) {
        if (CheckSoundMem(sound_enemyShot_light)) {
            StopSoundMem(sound_enemyShot_light);
        }
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        const double rotationOffset = allDirectionVolleyIndex++ * 0.11;
        CreateShotSet(ShotAllDirection, enemy.x, enemy.y + 10.0, rotationOffset);
    }
}
