// EnemyPat_ScarletOppressiveNightmare.cpp
// 夢符「緋色の圧迫悪夢」実装ファイル
// 画面サイズ: 480x480 / HP固定: 200

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    constexpr double FIELD_W = 480.0;
    constexpr double FIELD_H = 480.0;
    constexpr double TWO_PI = DX_PI * 2.0;

    // 緋色（赤=0）を基調とし、悪夢の揺らぎとしてマゼンタ(5)・橙(8)を混ぜる
    int PickScarletColor(int index) {
        switch (index % 4) {
        case 0:
        case 1:
            return 0; // 赤（緋色メイン）
        case 2:
            return 5; // マゼンタ
        default:
            return 8; // 橙
        }
    }

    // 弾幕セットを生成して enemyShotSetHead の末尾へ連結する共通ヘルパー
    sEnemyShotSet* SpawnShotSet(
        sEnemyShotSet::PatternFunc func,
        double x,
        double y,
        double muki,
        int kind = 0,
        int alive = 600)
    {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->x = x;
        pSet->y = y;
        pSet->muki = muki;
        pSet->patternFunc = func;
        pSet->count = 0;
        pSet->kind = kind;
        pSet->alive = alive;
        for (int i = 0; i < 16; ++i) {
            pSet->param_i[i] = 0;
            pSet->param_d[i] = 0.0;
        }

        // 双方向循環リスト用のダミー先頭ノード
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;

        return pSet;
    }

    // 弾ノードを生成して pEnemyShotSet->pEnemyShotHead の末尾へ連結する共通ヘルパー
    sEnemyShot* SpawnBullet(
        sEnemyShotSet* pSet,
        double x,
        double y,
        double muki,
        double speed,
        int kind,
        int p0 = 0,
        int p1 = 0,
        double d0 = 0.0,
        double d1 = 0.0)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->count = 0;
        pShot->kind = kind;
        pShot->param_i[0] = p0;
        pShot->param_i[1] = p1;
        pShot->param_d[0] = d0;
        pShot->param_d[1] = d1;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;

        return pShot;
    }
}

// 弾幕①：左右壁・上部からの緋色圧迫カーテン＋収束鱗弾
// param_i[0]: 発射ウェーブ番号
// param_d[0]: 基準角
static void ShotScarletOppressionWall(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // 画面左右端から内側へ迫る中玉の圧迫列（中央付近に狭い回廊を残す）
        constexpr int rows = 7;
        for (int i = 0; i < rows; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(rows - 1);
            const double yPos = 55.0 + t * 230.0+150;
            // 中央の高さ帯だけ少し速く・角度を絞って圧迫感を強める
            const double speedLeft = 1.65 + 0.55 * std::sin(t * DX_PI);
            const double angleLeft = -0.18 + 0.36 * t; // 右下〜右上方向

            const int colL = PickScarletColor(i);
            SpawnBullet(
                pSet,
                16.0,
                yPos,
                angleLeft,
                speedLeft,
                img_enemyShotMediumBall[colL],
                1, // 挙動タイプ1: 一定時間後にわずかに内向きへ湾曲
                0,
                0.0028,
                0.0);

            const double speedRight = 1.65 + 0.55 * std::sin(t * DX_PI);
            const double angleRight = DX_PI + 0.18 - 0.36 * t; // 左下〜左上方向

            const int colR = PickScarletColor(i + 1);
            SpawnBullet(
                pSet,
                FIELD_W - 16.0,
                yPos,
                angleRight,
                speedRight,
                img_enemyShotMediumBall[colR],
                2, // 挙動タイプ2: 一定時間後にわずかに内向きへ湾曲
                0,
                -0.0028,
                0.0);
        }

        // ボス位置から自機狙い＋両翼の緋色鱗弾で逃げ道を絞り込む
        constexpr int fanCount = 11;
        constexpr double fanSpread = DX_PI * 0.72;
        for (int i = 0; i < fanCount; ++i) {
            const double ratio = (fanCount > 1)
                ? (static_cast<double>(i) / static_cast<double>(fanCount - 1)) - 0.5
                : 0.0;
            const double ang = pSet->muki + ratio * fanSpread;
            // 中央ほど速く、端ほど遅くして「くの字」の圧迫壁を作る
            const double spd = 3.2 - 1.15 * std::fabs(ratio) * 2.0;
            const int col = PickScarletColor(i + pSet->param_i[0]);

            SpawnBullet(
                pSet,
                pSet->x,
                pSet->y,
                ang,
                spd,
                img_enemyShotScale[col],
                0,
                0,
                0.0,
                0.0);
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->count > 25 && pShot->count < 110) {
            if (pShot->param_i[0] == 1) {
                pShot->muki += pShot->param_d[0];
            }
            else if (pShot->param_i[0] == 2) {
                pShot->muki += pShot->param_d[0];
            }
        }

        pShot->x += pShot->speed * std::cos(pShot->muki);
        pShot->y += pShot->speed * std::sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 弾幕②：悪夢の二重螺旋＋減速再加速する菱形・小玉の包囲網
static void ShotNightmareSpiralTrap(sEnemyShotSet* pSet)
{
    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // GetRand(x) は 0..x なので、微細な揺らぎ幅を [-4, +4] 度に抑える
        const double jitterRad = (static_cast<double>(GetRand(8)) - 4.0) / 180.0 * DX_PI;
        constexpr int arms = 4;
        constexpr int rings = 2;

        for (int r = 0; r < rings; ++r) {
            const double baseSpeed = (r == 0) ? 2.85 : 1.95;
            const double armOffset = (r == 0) ? 0.0 : (DX_PI / arms);

            for (int a = 0; a < arms; ++a) {
                const double baseAng = pSet->muki + armOffset + (TWO_PI * a) / arms + jitterRad;
                const int col = PickScarletColor(a + r);

                // 菱形弾：一度減速してから緋色の圧迫速度へ再加速する
                SpawnBullet(
                    pSet,
                    pSet->x,
                    pSet->y,
                    baseAng,
                    baseSpeed,
                    img_enemyShotDiamond[col],
                    10, // 挙動タイプ10: 減速→再加速
                    0,
                    0.965,
                    2.65);

                // 随伴する小玉：わずかに角度をずらして横移動の余地を削る
                SpawnBullet(
                    pSet,
                    pSet->x,
                    pSet->y,
                    baseAng + 0.14,
                    baseSpeed * 0.82,
                    img_enemyShotSmallBall[0],
                    0,
                    0,
                    0.0,
                    0.0);
                SpawnBullet(
                    pSet,
                    pSet->x,
                    pSet->y,
                    baseAng - 0.14,
                    baseSpeed * 0.82,
                    img_enemyShotSmallBall[0],
                    0,
                    0,
                    0.0,
                    0.0);
            }
        }
    }

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 10) {
            if (pShot->count < 35) {
                pShot->speed *= pShot->param_d[0]; // 減速
            }
            else if (pShot->count == 35) {
                // 自機方向へわずかに引き寄せて圧迫感を演出
                const double toPlayer = std::atan2(player.y - pShot->y, player.x - pShot->x);
                double diff = toPlayer - pShot->muki;
                while (diff > DX_PI) diff -= TWO_PI;
                while (diff < -DX_PI) diff += TWO_PI;
                pShot->muki += diff * 0.25;
                pShot->speed = pShot->param_d[1];
            }
        }

        pShot->x += pShot->speed * std::cos(pShot->muki);
        pShot->y += pShot->speed * std::sin(pShot->muki);
        pShot = pShot->next;
    }
}

// 敵本体パターン：夢符「緋色の圧迫悪夢」
void EnemyPat_AppakuAkumu_Gemini()
{
    static int moveDir = 1;
    static int waveIndex = 0;
    static double spiralAngle = DX_PI * 0.5;

    if (count == 1) {
        enemy.x = FIELD_W * 0.5;
        enemy.y = 84.0;
        enemy.maxHp = enemy.hp = 200; // 200固定
        moveDir = 1;
        waveIndex = 0;
        spiralAngle = DX_PI * 0.5;
    }
    else {
        // 画面上部中央付近でゆっくり左右に揺れながら圧迫位置を取る
        enemy.x += 0.85 * static_cast<double>(moveDir);
        enemy.y = 84.0 + 14.0 * std::sin(count * 0.025);

        if (enemy.x < 120.0) {
            enemy.x = 120.0;
            moveDir = 1;
        }
        else if (enemy.x > FIELD_W - 120.0) {
            enemy.x = FIELD_W - 120.0;
            moveDir = -1;
        }
    }

    // 予告音（強弾幕の直前）
    if (count > 1 && (count % 150 == 132)) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // 主軸フェーズ：左右壁＋扇状鱗弾による空間の圧迫（150フレーム周期）
    if (count == 1 || (count % 150 == 1)) {
        const double aimAngle = std::atan2(player.y - (enemy.y + 12.0), player.x - enemy.x);
        sEnemyShotSet* pSet = SpawnShotSet(
            ShotScarletOppressionWall,
            enemy.x,
            enemy.y + 12.0,
            aimAngle,
            waveIndex,
            720);
        pSet->param_i[0] = waveIndex++;
        pSet->param_d[0] = aimAngle;
    }

    // 副軸フェーズ：螺旋＆再加速菱形弾で逃げ場を狭める（24フレーム周期）
    if (count % 24 == 1) {
        spiralAngle += 0.37;
        if (spiralAngle > TWO_PI) spiralAngle -= TWO_PI;

        SpawnShotSet(
            ShotNightmareSpiralTrap,
            enemy.x,
            enemy.y + 8.0,
            spiralAngle,
            0,
            720);
    }
}