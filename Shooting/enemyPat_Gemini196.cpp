// EnemyPat_H2O.cpp
// 弾幕名：水分子の水素結合と沸騰気化（H2O Phase Transition）

#include "gv.h"
#include <cmath>

namespace {
    // 分子のロール識別（sEnemyShot::param_i[0]）
    constexpr int ROLE_OXYGEN = 0; // 赤・大玉（親・中心座標）
    constexpr int ROLE_HYDROGEN = 1; // 白・小玉（子・酸素から相対配置）
    constexpr int ROLE_BOND = 2; // シアン・短レーザー（水素結合・結合表示）

    // 水分子の結合角：約104.5度の半分（±52.25度）
    constexpr double HALF_BOND_ANGLE = (104.5 * 0.5) * DX_PI / 180.0;
    constexpr double BOND_RADIUS = 18.0; // O-H 間距離（px）

    // フェーズ境界フレーム（pEnemyShotSet->count 基準、約17ms/frame換算）
    constexpr int PHASE1_END = 240; // 第1段階：氷（水素結合の結晶格子）
    constexpr int PHASE2_END = 480; // 第2段階：液体（熱運動・回転・反射）
    constexpr int PHASE3_END = 720; // 第3段階：気体（沸騰分解・高速拡散）

    // 双方向リストから弾ノードを安全に切り離して解放
    void UnlinkAndDeleteShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        if (!pSet || !pShot || pShot == pSet->pEnemyShotHead) return;
        pShot->prev->next = pShot->next;
        pShot->next->prev = pShot->prev;
        delete pShot;
    }

    // 1つの水分子ユニット（O×1, H×2）を生成
    // molId: 分子ごとの識別番号, baseAngle: 分子の向き（ラジアン）, speed: 進行速度
    void SpawnWaterMolecule(sEnemyShotSet* pSet, double ox, double oy, double baseAngle, double speed, int molId) {
        // 1. 酸素原子（赤・大玉）
        sEnemyShot* pO = new sEnemyShot;
        pO->x = ox;
        pO->y = oy;
        pO->muki = baseAngle;
        pO->speed = speed;
        pO->kind = img_enemyShotLargeBall[0]; // 0:赤・大玉
        pO->param_i[0] = ROLE_OXYGEN;
        pO->param_i[1] = molId;
        pO->param_i[2] = 0; // 0:結合中, 1:気化分解済み
        pO->param_d[0] = baseAngle; // 現在の分子姿勢角（自転角）

        pO->prev = pSet->pEnemyShotHead->prev;
        pO->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pO;
        pSet->pEnemyShotHead->prev = pO;

        // 2. 水素原子×2（白・小玉、±52.25度）
        const double hOffsets[2] = { -HALF_BOND_ANGLE, HALF_BOND_ANGLE };
        for (int h = 0; h < 2; ++h) {
            const double hAngle = baseAngle + hOffsets[h];
            sEnemyShot* pH = new sEnemyShot;
            pH->x = ox + BOND_RADIUS * cos(hAngle);
            pH->y = oy + BOND_RADIUS * sin(hAngle);
            pH->muki = hAngle;
            pH->speed = 0.0; // 結合中は酸素の座標から毎フレーム算出
            pH->kind = img_enemyShotSmallBall[6]; // 6:白・小玉
            pH->param_i[0] = ROLE_HYDROGEN;
            pH->param_i[1] = molId;
            pH->param_i[2] = h; // 0 or 1
            pH->param_d[0] = hOffsets[h];

            pH->prev = pSet->pEnemyShotHead->prev;
            pH->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = pH;
            pSet->pEnemyShotHead->prev = pH;
        }
    }

    // 2点間に水素結合を表す短レーザー弾を配置
    void SpawnHydrogenBondLine(sEnemyShotSet* pSet, double x1, double y1, double x2, double y2) {
        const double dx = x2 - x1;
        const double dy = y2 - y1;
        const double dist = sqrt(dx * dx + dy * dy);
        if (dist < 12.0 || dist > 95.0) return;

        sEnemyShot* pBond = new sEnemyShot;
        pBond->x = (x1 + x2) * 0.5;
        pBond->y = (y1 + y2) * 0.5;
        pBond->muki = atan2(dy, dx);
        pBond->speed = 0.0;
        pBond->kind = img_enemyShotLaser[3]; // 3:シアン・短レーザー
        pBond->param_i[0] = ROLE_BOND;
        pBond->param_i[1] = 0; // 寿命カウンタ
        pBond->param_i[2] = 6; // 表示フレーム数（短時間で消える点線/瞬間結合表現）

        pBond->prev = pSet->pEnemyShotHead->prev;
        pBond->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pBond;
        pSet->pEnemyShotHead->prev = pBond;
    }
}

// 水分子相変化弾幕パターン
static void ShotH2OPhaseTransition(sEnemyShotSet* pEnemyShotSet) {
    const int t = pEnemyShotSet->count;

    // 既存の結合エフェクト弾は毎フレーム更新・寿命管理
    {
        sEnemyShot* pCur = pEnemyShotSet->pEnemyShotHead->next;
        while (pCur != pEnemyShotSet->pEnemyShotHead) {
            sEnemyShot* pNext = pCur->next;
            if (pCur->param_i[0] == ROLE_BOND) {
                pCur->param_i[1]++;
                if (pCur->param_i[1] >= pCur->param_i[2]) {
                    UnlinkAndDeleteShot(pEnemyShotSet, pCur);
                }
            }
            pCur = pNext;
        }
    }

    // --------------------------------------------------------
    // 第1段階：水素結合の結晶格子（氷フェーズ：t = 0 .. 239）
    // --------------------------------------------------------
    if (t < PHASE1_END) {
        if (t % 48 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_light);
            // 画面上部に格子状の隙間を作りながら水分子を降下生成（480x480画面）
            const int cols = 5;
            for (int c = 0; c < cols; ++c) {
                const double x = 56.0 + c * 92.0 + (GetRand(16) - 8);
                const double y = 24.0 + ((t / 48) % 2) * 14.0;
                const double angle = DX_PI * 0.5 + (GetRand(20) - 10) * DX_PI / 180.0;
                const double speed = 0.85*1.1;
                const int molId = pEnemyShotSet->param_i[0]++;
                SpawnWaterMolecule(pEnemyShotSet, x, y, angle, speed, molId);
            }
        }

        // 酸素と水素の移動・相対座標維持
        sEnemyShot* pO = pEnemyShotSet->pEnemyShotHead->next;
        while (pO != pEnemyShotSet->pEnemyShotHead) {
            sEnemyShot* pNext = pO->next;
            if (pO->param_i[0] == ROLE_OXYGEN && pO->param_i[2] == 0) {
                // ゆっくりとした結晶の揺らぎと降下
                pO->param_d[0] += 0.008;
                pO->x += pO->speed * cos(pO->muki) + 0.18 * sin(t * 0.05 + pO->param_i[1]);
                pO->y += pO->speed * sin(pO->muki);

                // 対応する水素2個を同期
                for (sEnemyShot* pH = pEnemyShotSet->pEnemyShotHead->next;
                    pH != pEnemyShotSet->pEnemyShotHead; pH = pH->next) {
                    if (pH->param_i[0] == ROLE_HYDROGEN && pH->param_i[1] == pO->param_i[1]) {
                        const double hAng = pO->param_d[0] + pH->param_d[0];
                        pH->x = pO->x + BOND_RADIUS * cos(hAng);
                        pH->y = pO->y + BOND_RADIUS * sin(hAng);
                        pH->muki = hAng;
                    }
                }
            }
            pO = pNext;
        }

        // 近接する酸素同士（水素結合ネットワークの近似）に短レーザーを瞬間生成
        if (t % 12 == 0) {
            for (sEnemyShot* a = pEnemyShotSet->pEnemyShotHead->next;
                a != pEnemyShotSet->pEnemyShotHead; a = a->next) {
                if (a->param_i[0] != ROLE_OXYGEN || a->param_i[2] != 0) continue;
                for (sEnemyShot* b = a->next; b != pEnemyShotSet->pEnemyShotHead; b = b->next) {
                    if (b->param_i[0] != ROLE_OXYGEN || b->param_i[2] != 0) continue;
                    const double dx = b->x - a->x;
                    const double dy = b->y - a->y;
                    const double d2 = dx * dx + dy * dy;
                    if (d2 > 40.0 * 40.0 && d2 < 105.0 * 105.0) {
                        SpawnHydrogenBondLine(pEnemyShotSet, a->x, a->y, b->x, b->y);
                    }
                }
            }
        }
    }
    // --------------------------------------------------------
    // 第2段階：熱運動の活性化（液体フェーズ：t = 240 .. 479）
    // --------------------------------------------------------
    else if (t < PHASE2_END) {
        if (t == PHASE1_END) {
            StopAndPlaySoundMem(sound_enemyCharge);
        }
        if (t % 20 == 0) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
            const double sx = 60.0 + GetRand(360);
            const double sy = 35.0 + GetRand(90);
            const double ang = atan2(player.y - sy, player.x - sx) + (GetRand(60) - 30) * DX_PI / 180.0;
            const double spd = 1.6 + GetRand(80) / 100.0; // 1.6 ～ 2.4
            SpawnWaterMolecule(pEnemyShotSet, sx, sy, ang, spd, pEnemyShotSet->param_i[0]++);
        }

        // 残存結合エフェクトを削除し、各分子を回転＋ブラウン運動＋壁反射させる
        sEnemyShot* pCur = pEnemyShotSet->pEnemyShotHead->next;
        while (pCur != pEnemyShotSet->pEnemyShotHead) {
            sEnemyShot* pNext = pCur->next;
            if (pCur->param_i[0] == ROLE_BOND) {
                UnlinkAndDeleteShot(pEnemyShotSet, pCur);
            }
            pCur = pNext;
        }

        for (sEnemyShot* pO = pEnemyShotSet->pEnemyShotHead->next;
            pO != pEnemyShotSet->pEnemyShotHead; pO = pO->next) {
            if (pO->param_i[0] != ROLE_OXYGEN || pO->param_i[2] != 0) continue;

            // 分子ごとの自転方向（偶数/奇数で逆回転）
            const double spinDir = (pO->param_i[1] % 2 == 0) ? 1.0 : -1.0;
            pO->param_d[0] += 0.085 * spinDir;

            // ブラウン運動的な微小ジッタ＋進行方向移動
            const double jitterX = (GetRand(20) - 10) * 0.04;
            const double jitterY = (GetRand(20) - 10) * 0.04;
            pO->x += pO->speed * cos(pO->muki) + jitterX;
            pO->y += pO->speed * sin(pO->muki) + jitterY;

            // 画面左右・上部での反射（480x480）
            if (pO->x < 24.0) {
                pO->x = 24.0;
                pO->muki = DX_PI - pO->muki;
            }
            else if (pO->x > 456.0) {
                pO->x = 456.0;
                pO->muki = DX_PI - pO->muki;
            }
            if (pO->y < 24.0) {
                pO->y = 24.0;
                pO->muki = -pO->muki;
            }

            // 水素2個を回転後の姿勢角に同期
            for (sEnemyShot* pH = pEnemyShotSet->pEnemyShotHead->next;
                pH != pEnemyShotSet->pEnemyShotHead; pH = pH->next) {
                if (pH->param_i[0] == ROLE_HYDROGEN && pH->param_i[1] == pO->param_i[1]) {
                    const double hAng = pO->param_d[0] + pH->param_d[0];
                    pH->x = pO->x + BOND_RADIUS * cos(hAng);
                    pH->y = pO->y + BOND_RADIUS * sin(hAng);
                    pH->muki = hAng;
                }
            }
        }
    }
    // --------------------------------------------------------
    // 第3段階：気化と拡散（水蒸気フェーズ：t = 480 .. 719）
    // --------------------------------------------------------
    else if (t < PHASE3_END) {
        if (t == PHASE2_END) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);
        }

        // 未分解の酸素分子を拘束解除し、酸素（やや遅め）と水素（高速・接線/拡散方向）へ分離射出
        for (sEnemyShot* pO = pEnemyShotSet->pEnemyShotHead->next;
            pO != pEnemyShotSet->pEnemyShotHead; pO = pO->next) {
            if (pO->param_i[0] == ROLE_OXYGEN && pO->param_i[2] == 0) {
                pO->param_i[2] = 1; // 分解済みフラグ

                const double curPose = pO->param_d[0];
                const double spinDir = (pO->param_i[1] % 2 == 0) ? 1.0 : -1.0;
                // 酸素は重いため低～中速で直進
                pO->muki = curPose + (GetRand(40) - 20) * DX_PI / 180.0;
                pO->speed = 1.35 + GetRand(50) / 100.0; // 1.35 ～ 1.85

                // 対応する水素2個を接線方向へ高速射出
                for (sEnemyShot* pH = pEnemyShotSet->pEnemyShotHead->next;
                    pH != pEnemyShotSet->pEnemyShotHead; pH = pH->next) {
                    if (pH->param_i[0] == ROLE_HYDROGEN && pH->param_i[1] == pO->param_i[1]) {
                        const double hAng = curPose + pH->param_d[0];
                        // 回転の接線方向（+90度方向）へ飛ばす
                        const double tangentAngle = hAng + spinDir * (DX_PI * 0.5);
                        pH->muki = tangentAngle + (GetRand(24) - 12) * DX_PI / 180.0;
                        pH->speed = 3.4 + GetRand(110) / 100.0; // 3.4 ～ 4.5（高速）
                    }
                }
            }
        }

        // 気化後の全弾（OとH）を各自の速度・向きで移動
        for (sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
            pShot != pEnemyShotSet->pEnemyShotHead; pShot = pShot->next) {
            if (pShot->param_i[0] == ROLE_BOND) continue;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
    }
    // 終了後は残存弾を各自の速度で流し切る
    else {
        for (sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
            pShot != pEnemyShotSet->pEnemyShotHead; pShot = pShot->next) {
            if (pShot->param_i[0] == ROLE_BOND) continue;
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
    }
}

// 敵本体のパターン
void EnemyPat_WaterMolecule_Gemini() {
    static int muki;
   
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 56.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += 0.98 * static_cast<double>(muki);
        if (count % 120 == 60) {
            muki *= -1;
        }
    }

    // 開始直後に相変化弾幕セットを1つ起動（ループさせたい場合は周期を調整）
    if (count % 600 == 10) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotH2OPhaseTransition;
        pSet->x = enemy.x;
        pSet->y = enemy.y;
        pSet->muki = DX_PI * 0.5;
        pSet->kind = 0;
        pSet->alive = 1200; // 全フェーズ完了まで弾幕セットを維持
        pSet->param_i[0] = 1; // 分子IDカウンタ

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}