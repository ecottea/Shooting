// EnemyPat_PenroseMatrix.cpp
// 非周期結晶「ペンローズ・マトリクス」実装ファイル

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    constexpr double kPhi = 1.6180339887498948482; // 黄金比 φ = (1 + sqrt(5)) / 2
    constexpr double kDeg72 = DX_PI * 2.0 / 5.0;    // 5回対称の基準角 (72度)
    constexpr double kDeg36 = DX_PI / 5.0;          // 半角 (36度)

    // 2次元ベクトルを angle ラジアン回転
    void RotateVec(double lx, double ly, double angle, double& outX, double& outY) {
        const double c = std::cos(angle);
        const double s = std::sin(angle);
        outX = lx * c - ly * s;
        outY = lx * s + ly * c;
    }

    // sEnemyShot を1発生成してリストへ連結
    void SpawnShot(sEnemyShotSet* set, double x, double y, double muki, double speed, int kind,
        int mode = 0, double driftAngle = 0.0, double driftSpeed = 0.0) {
        sEnemyShot* shot = new sEnemyShot;
        shot->x = x;
        shot->y = y;
        shot->muki = muki;
        shot->speed = speed;
        shot->kind = kind;
        shot->param_i[0] = mode;
        shot->param_d[0] = driftAngle;
        shot->param_d[1] = driftSpeed;

        shot->prev = set->pEnemyShotHead->prev;
        shot->next = set->pEnemyShotHead;
        set->pEnemyShotHead->prev->next = shot;
        set->pEnemyShotHead->prev = shot;
    }

    // 1つのひし形（4頂点＋辺上の弾）を生成
    // acute = true なら鋭角ひし形（内角 72° / 108°）、false なら鈍角ひし形（内角 36° / 144°）
    void SpawnRhombUnit(sEnemyShotSet* set, double cx, double cy, double baseAngle,
        double sideLen, bool acute, double outwardSpeed, int phaseMode) {
        // 対角線の半角：鋭角ひし形は 36° と 54°、鈍角ひし形は 18° と 72°
        const double halfA = acute ? (DX_PI / 5.0) : (DX_PI / 10.0);
        const double halfB = (DX_PI * 0.5) - halfA;

        // 4頂点のローカル座標
        const double vx0 = 0.0;
        const double vy0 = 0.0;
        const double vx1 = sideLen * std::cos(halfA);
        const double vy1 = sideLen * std::sin(halfA);
        const double vx2 = vx1 + sideLen * std::cos(halfA + halfB);
        const double vy2 = vy1 + sideLen * std::sin(halfA + halfB);
        const double vx3 = sideLen * std::cos(halfB);
        const double vy3 = sideLen * std::sin(halfB);

        // 重心（ひし形を基準に放射方向へ押し出すため）
        const double gcx = (vx0 + vx1 + vx2 + vx3) * 0.25;
        const double gcy = (vy0 + vy1 + vy2 + vy3) * 0.25;

        const double cornersX[4] = { vx0, vx1, vx2, vx3 };
        const double cornersY[4] = { vy0, vy1, vy2, vy3 };

        const int cornerKind = acute ? img_enemyShotMediumBall[1] : img_enemyShotMediumBall[0]; // 黄 / 赤
        const int edgeKind = acute ? img_enemyShotDiamond[3] : img_enemyShotSmallBall[4]; // シアン / 青

        // 4頂点に中玉を配置（安地レーン確保のため先端頂点はわずかに内側へ寄せる）
        for (int i = 0; i < 4; ++i) {
            const double lx = cornersX[i] - gcx;
            const double ly = cornersY[i] - gcy;
            double wx = 0.0, wy = 0.0;
            RotateVec(lx, ly, baseAngle, wx, wy);

            const double px = cx + wx;
            const double py = cy + wy;
            const double radAngle = std::atan2(py - cy, px - cx);
            const double spd = outwardSpeed * (0.85 + 0.15 * (i % 2));
            SpawnShot(set, px, py, radAngle, spd, cornerKind, 0, 0.0, 0.0);
        }

        // 4辺上に小弾・菱形弾を配置（中央付近に隙間を残して通り抜けやすくする）
        for (int e = 0; e < 4; ++e) {
            const int nextE = (e + 1) % 4;
            const double ax = cornersX[e] - gcx;
            const double ay = cornersY[e] - gcy;
            const double bx = cornersX[nextE] - gcx;
            const double by = cornersY[nextE] - gcy;

            // t = 0.25 と t = 0.75 に配置し、t = 0.50 を空けて通路を作る
            const double ts[2] = { 0.25, 0.75 };
            for (int k = 0; k < 2; ++k) {
                const double t = ts[k];
                const double lx = ax + (bx - ax) * t;
                const double ly = ay + (by - ay) * t;
                double wx = 0.0, wy = 0.0;
                RotateVec(lx, ly, baseAngle, wx, wy);

                const double px = cx + wx;
                const double py = cy + wy;
                const double radAngle = std::atan2(py - cy, px - cx);

                // フェーズ3では一部の辺弾に横方向（接線方向）のドリフトを付与
                int mode = 0;
                double driftAng = 0.0;
                double driftSpd = 0.0;
                if (phaseMode == 2 && ((e + k) % 2 == 0)) {
                    mode = 1;
                    driftAng = radAngle + DX_PI * 0.5;
                    driftSpd = 0.45;
                }

                SpawnShot(set, px, py, radAngle, outwardSpeed, edgeKind, mode, driftAng, driftSpd);
            }
        }
    }
}

// 弾幕パターン：非周期結晶「ペンローズ・マトリクス」
// param_i[0]: 0=5回対称シード, 1=準結晶ひし形群, 2=拡大＆辺弾ドリフト位相
static void ShotPenroseMatrix(sEnemyShotSet* pEnemyShotSet) {
    const int phase = pEnemyShotSet->param_i[0];

    if (pEnemyShotSet->count == 0) {
        if (phase == 2) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);
        }
        else {
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }

        const double cx = pEnemyShotSet->x;
        const double cy = pEnemyShotSet->y;
        const double rotOffset = pEnemyShotSet->muki;

        if (phase == 0) {
            // 第1フェーズ：5回対称（72度刻み）の骨格となる鋭角ひし形リング
            const double sideLen = 26.0;
            const double ringRadius = 24.0;
            for (int i = 0; i < 5; ++i) {
                const double ang = rotOffset + i * kDeg72;
                const double ux = cx + ringRadius * std::cos(ang);
                const double uy = cy + ringRadius * std::sin(ang);
                SpawnRhombUnit(pEnemyShotSet, ux, uy, ang, sideLen, true, 1.35, 0);
            }
        }
        else if (phase == 1) {
            // 第2フェーズ：黄金比スケールで鋭角ひし形と鈍角ひし形を非周期的に敷き詰め
            const double innerSide = 22.0;
            const double outerSide = innerSide / kPhi; // 黄金比で縮小した準結晶ユニット
            const double r1 = 30.0;
            const double r2 = r1 * kPhi;

            // GetRand(4) は 0..4 の整数を返す（リプレイseedで再現可能）
            const int shift = GetRand(4);

            for (int i = 0; i < 5; ++i) {
                const double angA = rotOffset + (i + shift * 0.2) * kDeg72;
                const double uxA = cx + r1 * std::cos(angA);
                const double uyA = cy + r1 * std::sin(angA);
                SpawnRhombUnit(pEnemyShotSet, uxA, uyA, angA, innerSide, true, 1.55, 1);

                // 36度ずらした位置に鈍角ひし形を配置し、周期格子を崩す
                const double angB = rotOffset + i * kDeg72 + kDeg36;
                const double uxB = cx + r2 * std::cos(angB);
                const double uyB = cy + r2 * std::sin(angB);
                SpawnRhombUnit(pEnemyShotSet, uxB, uyB, angB + kDeg36, outerSide, false, 1.75, 1);
            }
        }
        else {
            // 第3フェーズ：拡大・位相ずらし＋一部辺弾のドリフト交差
            const double sideLen = 24.0;
            const double ringRadius = 36.0;
            for (int i = 0; i < 5; ++i) {
                const double ang = rotOffset + i * kDeg72;
                const double ux = cx + ringRadius * std::cos(ang);
                const double uy = cy + ringRadius * std::sin(ang);
                const bool isAcute = ((i + (pEnemyShotSet->kind % 2)) % 2 == 0);
                SpawnRhombUnit(pEnemyShotSet, ux, uy, ang + kDeg36 * 0.5, sideLen, isAcute, 1.60, 2);
            }
        }
    }

    // 毎フレームの弾移動処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double vx = pShot->speed * std::cos(pShot->muki);
        double vy = pShot->speed * std::sin(pShot->muki);

        // mode == 1 の弾は一定フレーム経過後に接線方向へドリフトし、模様と流れを交差させる
        if (pShot->param_i[0] == 1 && pShot->count > 25) {
            const double blend = (pShot->count - 25) / 60.0;
            const double w = (blend < 1.0) ? blend : 1.0;
            vx += pShot->param_d[1] * w * std::cos(pShot->param_d[0]);
            vy += pShot->param_d[1] * w * std::sin(pShot->param_d[0]);
        }

        pShot->x += vx;
        pShot->y += vy;

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_PenroseTile_Gemini() {
    static int moveDir = 1;
    static int waveIndex = 0;
    static double baseAngle = 0.0;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 72.0+100;
        enemy.maxHp = enemy.hp = 200; // 固定値
        moveDir = 1;
        waveIndex = 0;
        baseAngle = -DX_PI * 0.5;
    }
    else {
        // 画面中央上部付近で緩やかに左右へ移動
        enemy.x += 0.85 * static_cast<double>(moveDir);
        if (enemy.x < 140.0) {
            enemy.x = 140.0;
            moveDir = 1;
        }
        else if (enemy.x > 340.0) {
            enemy.x = 340.0;
            moveDir = -1;
        }
    }

    // 約70フレーム間隔でフェーズを循環させながら非周期模様を展開
    if (count % 40 == 1) {
        const int phase = waveIndex % 3;
        baseAngle += (phase == 2) ? (kDeg36 * 0.5) : (kDeg72 * 0.25);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotPenroseMatrix;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 16.0;
        pEnemyShotSet->muki = baseAngle;
        pEnemyShotSet->kind = waveIndex++;
        pEnemyShotSet->param_i[0] = phase;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}