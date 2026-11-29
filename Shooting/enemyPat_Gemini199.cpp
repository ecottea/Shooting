// EnemyPat_Arabesque.cpp
// 唐草模様モチーフ弾幕：蔦蔓螺旋「エンドレス・アラベスク」

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    // 弾の色定数（仕様準拠: 0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙）
    constexpr int COLOR_YELLOW = 1;
    constexpr int COLOR_GREEN = 2;
    constexpr int COLOR_CYAN = 3;
    constexpr int COLOR_ORANGE = 8;

    // 画面サイズ（480x480）
    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;

    // param_i / param_d の用途定義
    // [sEnemyShot]
    //   param_i[0] : 0 = 蔓の幹弾, 1 = 唐草の巻き込み子弾
    //   param_i[1] : 渦の回転方向 (+1: 時計回り系, -1: 反時計回り系)
    //   param_d[0] : 基準進行角度 (rad)
    //   param_d[1] : 蛇行位相 / 渦の累積角度 (rad)
    //   param_d[2] : 蛇行振幅 / 角速度 (rad)
    //   param_d[3] : 蛇行周波数 / 渦の広がり係数
    enum ShotRole {
        ROLE_VINE_STEM = 0,
        ROLE_SCROLL_LEAF = 1
    };

    // 双方向循環リストの末尾へ sEnemyShot を追加
    void AppendEnemyShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // 唐草の巻き込み（くるんとした渦・葉の装飾）子弾群を生成
    void SpawnScrollLeafCluster(sEnemyShotSet* pSet, double originX, double originY, double baseAngle, int dirSign, int waveIndex) {
        constexpr int LEAF_COUNT = 5;
        const int leafColor = (waveIndex % 2 == 0) ? COLOR_CYAN : COLOR_ORANGE;

        for (int i = 0; i < LEAF_COUNT; ++i) {
            sEnemyShot* pLeaf = new sEnemyShot;
            const double t = static_cast<double>(i) / static_cast<double>(LEAF_COUNT); // 0.0 ～ 0.8

            pLeaf->x = originX;
            pLeaf->y = originY;
            pLeaf->param_i[0] = ROLE_SCROLL_LEAF;
            pLeaf->param_i[1] = dirSign;

            // 蔓の進行方向から少し外側へ開きつつ、くるっと丸まる軌道を与える
            const double startAngle = baseAngle + dirSign * (0.45 + 0.25 * t);
            pLeaf->muki = startAngle;
            pLeaf->speed = 1.45 - 0.12 * i;
            pLeaf->kind = img_enemyShotSmallBall[leafColor];

            pLeaf->param_d[0] = startAngle;
            pLeaf->param_d[1] = 0.0; // 渦の進行角
            // 1弾ごとにわずかに旋回角速度を変え、弧を描いて巻き込む形を作る
            pLeaf->param_d[2] = dirSign * (0.048 + 0.006 * i);
            pLeaf->param_d[3] = 0.35 + 0.08 * t;

            AppendEnemyShot(pSet, pLeaf);
        }
    }

    // 1セット分の蔓と唐草の更新・展開
    void ShotArabesqueVine(sEnemyShotSet* pEnemyShotSet) {
        // 蔓の幹弾を一定間隔で追加射出（画面を横切るうねる波線を形成）
        // pEnemyShotSet->count はメインルーチン側で毎フレーム +1 される
        constexpr int MAX_STEM_FRAMES = 46*3;
        constexpr int STEM_INTERVAL = 2/2;

        if (pEnemyShotSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_medium);
        }

        if (pEnemyShotSet->count <= MAX_STEM_FRAMES && (pEnemyShotSet->count % STEM_INTERVAL) == 0) {
            const int stepIdx = pEnemyShotSet->count / STEM_INTERVAL;
            const double phase = stepIdx * 0.42;
            const double waveOffset = std::sin(phase) * 0.52; // 蔓のうねり角

            sEnemyShot* pStem = new sEnemyShot;
            pStem->x = pEnemyShotSet->x;
            pStem->y = pEnemyShotSet->y;
            pStem->param_i[0] = ROLE_VINE_STEM;
            pStem->param_i[1] = (std::cos(phase) >= 0.0) ? 1 : -1;

            pStem->param_d[0] = pEnemyShotSet->muki;
            pStem->param_d[1] = phase;
            pStem->param_d[2] = waveOffset;
            pStem->param_d[3] = 0.0;

            pStem->muki = pStem->param_d[0] + waveOffset;
            pStem->speed = 2.35*3;

            // 蔓の幹は緑の中玉を基本とし、波の節（8ステップごと）に黄色の菱形弾をアクセント配置
            if (stepIdx % 8 == 0) {
                pStem->kind = img_enemyShotDiamond[COLOR_YELLOW];
            }
            else {
                pStem->kind = img_enemyShotMediumBall[COLOR_GREEN];
            }

            AppendEnemyShot(pEnemyShotSet, pStem);

            // 波の峰・谷付近（位相が約 pi/2 + k*pi のタイミング）で唐草の渦を展開
            const int halfWaveIdx = static_cast<int>((phase + DX_PI * 0.25) / (DX_PI * 0.5));
            if (halfWaveIdx > pEnemyShotSet->param_i[0] && halfWaveIdx >= 1) {
                pEnemyShotSet->param_i[0] = halfWaveIdx;
                const int dirSign = (halfWaveIdx % 2 == 1) ? 1 : -1;
                SpawnScrollLeafCluster(
                    pEnemyShotSet,
                    pStem->x,
                    pStem->y,
                    pStem->muki+DX_PI,
                    dirSign,
                    halfWaveIdx
                );
                if (halfWaveIdx % 2 == 1) {
                    //StopAndPlaySoundMem(sound_enemyShot_light);
                }
            }
        }

        // 全弾の移動更新（画面外消去はメインルーチン側で実施）
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == ROLE_VINE_STEM) {
                // 蔓の幹弾：滑らかな正弦波で蛇行しながら進み、中盤以降にわずかに加速して空間を整理
                pShot->param_d[1] += 0.14;
                const double meander = std::sin(pShot->param_d[1]) * 0.42;
                pShot->muki = pShot->param_d[0] + meander;

                if (pShot->count > 35 && pShot->speed < 3.4) {
                    pShot->speed += 0.025;
                }
            }
            else {
                // 唐草の巻き込み子弾：一定時間旋回して渦・葉の曲線を描いた後、滑らかに直線へ移行
                if (pShot->count <= 26) {
                    pShot->param_d[1] += pShot->param_d[2];
                    pShot->muki = pShot->param_d[0] + pShot->param_d[1];
                }
                else if (pShot->count == 27) {
                    // 巻き終わり方向の角度を固定し、抜け道を分かりやすく維持
                    pShot->param_d[0] = pShot->muki;
                }
            }

            pShot->x += pShot->speed * std::cos(pShot->muki);
            pShot->y += pShot->speed * std::sin(pShot->muki);

            pShot = pShot->next;
        }
    }
} // namespace

// 敵本体のパターン
void EnemyPat_Karakusa_Gemini() {
    static int moveDir = 1;
    static int patternStep = 0;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = SCREEN_W * 0.5;
        enemy.y = 68.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        patternStep = 0;
    }
    else {
        // 画面上部でゆったり左右移動し、蔓の位相を少しずつずらす
        enemy.x += 0.85 * static_cast<double>(moveDir);
        if (enemy.x < 110.0) {
            enemy.x = 110.0;
            moveDir = 1;
        }
        else if (enemy.x > SCREEN_W - 110.0) {
            enemy.x = SCREEN_W - 110.0;
            moveDir = -1;
        }

        if (count % 180 == 90) {
            moveDir *= -1;
        }
    }

    // 54フレームごとに新しい蔓セットを生成（蔓の生成期間46フレーム＋余白8フレーム）
    if (count % 54 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotArabesqueVine;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 12.0;

        // 左右交互に斜め下方向へ蔓を伸ばし、交差する唐草模様を作る
        // GetRand(1) は 0 または 1 を返す
        const int sideSign = (patternStep % 2 == 0) ? 1 : -1;
        const double jitter = (static_cast<double>(GetRand(10)) - 5.0) * (DX_PI / 180.0);
        pSet->muki = DX_PI * 0.5 + sideSign * 0.58 + jitter;
        pSet->kind = patternStep++;
        pSet->param_i[0] = 0; // 展開済み渦セグメント数の記録用

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}