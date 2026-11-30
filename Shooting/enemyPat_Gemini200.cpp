// enemyPat_AmplifyEcho.cpp
// 東方神霊廟：山彦「アンプリファイエコー」風 弾幕パターン実装

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {
    constexpr double SCREEN_W = 480.0;
    constexpr double SCREEN_H = 480.0;

    // 弾の色定数（0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙）
    constexpr int COLOR_RED = 0;
    constexpr int COLOR_GREEN = 2;
    constexpr int COLOR_CYAN = 3;
    constexpr int COLOR_BLUE = 4;
    constexpr int COLOR_MAGENTA = 5;
    constexpr int COLOR_ORANGE = 8;

    // 反響弾のパラメータ管理用インデックス
    // pEnemyShot->param_i[0] : 弾の役割 (0 = 先行鱗弾, 1 = 反響大弾)
    // pEnemyShot->param_i[1] : 反響生成済みフラグ (0 = 未生成, 1 = 生成済み)
    // pEnemyShot->param_i[2] : 反響発生までの遅延フレーム数
    // pEnemyShot->param_i[3] : 間引き用インデックス
    constexpr int ROLE_SCALE = 0;
    constexpr int ROLE_ECHO_LARGE = 1;

    constexpr double TWO_PI = DX_PI * 2.0;

    double NormalizeAngle(double rad) {
        while (rad > DX_PI)  rad -= TWO_PI;
        while (rad < -DX_PI) rad += TWO_PI;
        return rad;
    }

    void LinkEnemyShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->margin = 480;
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    void LinkEnemyShotSet(sEnemyShotSet* pSet) {
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // 反響弾（大弾）を画面周辺・端付近から内側へ送り込む弾幕セット
    void ShotEchoLarge(sEnemyShotSet* pEnemyShotSet) {
        if (pEnemyShotSet->count == 1) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);

            const double originX = pEnemyShotSet->x;
            const double originY = pEnemyShotSet->y;

            // 画面端（左・右・下）に座標を投影し、「山彦」として内側へ返す
            double spawnX = originX;
            double spawnY = originY;

            const double distLeft = originX;
            const double distRight = SCREEN_W - originX;
            const double distBot = SCREEN_H - originY;

            if (distBot <= distLeft && distBot <= distRight) {
                spawnY = SCREEN_H - 12.0;
                spawnX = (originX < 24.0) ? 24.0 : ((originX > SCREEN_W - 24.0) ? SCREEN_W - 24.0 : originX);
            }
            else if (distLeft < distRight) {
                spawnX = 12.0;
                spawnY = (originY < 48.0) ? 48.0 : ((originY > SCREEN_H - 16.0) ? SCREEN_H - 16.0 : originY);
            }
            else {
                spawnX = SCREEN_W - 12.0;
                spawnY = (originY < 48.0) ? 48.0 : ((originY > SCREEN_H - 16.0) ? SCREEN_H - 16.0 : originY);
            }

            // GetRand(x) は 0..x の x+1 通りを返す点に注意
            const double jitterX = static_cast<double>(GetRand(100)) - 50.0; // -50..+50
            const double jitterY = static_cast<double>(GetRand(80)) - 40.0;  // -40..+40
            const double targetX = (SCREEN_W * 0.5) + jitterX*5;
            const double targetY = (SCREEN_H * 0.58) + jitterY*5+100;

            sEnemyShot* pShot = new sEnemyShot;
            pShot->x = spawnX;
            pShot->y = spawnY;
            pShot->muki = std::atan2(targetY - spawnY, targetX - spawnX);
            pShot->speed = 1.45 + static_cast<double>(GetRand(40)) / 100.0; // 1.45..1.85
            pShot->kind = img_enemyShotLargeBall[pEnemyShotSet->kind % 9];
            pShot->param_i[0] = ROLE_ECHO_LARGE;
            pShot->param_i[1] = 1;
            pShot->param_i[2] = 0;
            pShot->param_i[3] = 0;

            LinkEnemyShot(pEnemyShotSet, pShot);
        }

        // 反響大弾は一定の推進力で進み、わずかに中央方向へ補正をかける
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->count > 10 && pShot->count < 90) {
                const double toCenter = std::atan2((SCREEN_H * 0.62) - pShot->y, (SCREEN_W * 0.5) - pShot->x);
                const double diff = NormalizeAngle(toCenter - pShot->muki);
                pShot->muki = NormalizeAngle(pShot->muki + diff * 0.012);
            }

            pShot->x += pShot->speed * std::cos(pShot->muki);
            pShot->y += pShot->speed * std::sin(pShot->muki);
            pShot = pShot->next;
        }
    }

    // 先行弾：広角の鱗弾を撃ち出し、一定時間後に反響弾セットを派生させる
    void ShotAmplifyScaleWave(sEnemyShotSet* pEnemyShotSet) {
        if (pEnemyShotSet->count == 0) {
            StopAndPlaySoundMem(sound_enemyShot_medium);

            constexpr int WAYS = 24;
            // 下向き (DX_PI / 2) を中心に広角へ展開
            const double centerAngle = DX_PI * 0.5;
            const double spreadAngle = DX_PI * 0.82; // 約147度
            const double startAngle = centerAngle - spreadAngle * 0.5;

            const int baseColor = pEnemyShotSet->kind % 9;
            const int echoColor = (pEnemyShotSet->param_i[0] % 2 == 0) ? COLOR_MAGENTA : COLOR_ORANGE;
            const int echoDelay = 38; // 先行弾が出てから反響大弾が生じるまでのフレーム数

            for (int i = 0; i < WAYS; ++i) {
                const double rate = (WAYS > 1) ? static_cast<double>(i) / static_cast<double>(WAYS - 1) : 0.5;
                // わずかな揺らぎを加えて単調な壁になりにくくする
                const double wobble = (static_cast<double>(GetRand(10)) - 5.0) * 0.004;
                const double angle = startAngle + spreadAngle * rate + wobble;

                // 外側ほどやや速く、内側ほどやや遅くして扇の奥行きを作る
                const double edgeFactor = std::fabs(rate - 0.5) * 2.0; // 0.0(中央) .. 1.0(端)
                const double speed = 2.25 + edgeFactor * 0.95 + (i % 2) * 0.15;

                int color = baseColor;
                if (i % 3 == 0) color = COLOR_CYAN;
                else if (i % 3 == 1) color = COLOR_BLUE;
                else color = COLOR_GREEN;

                sEnemyShot* pShot = new sEnemyShot;
                pShot->x = pEnemyShotSet->x;
                pShot->y = pEnemyShotSet->y;
                pShot->muki = angle;
                pShot->speed = speed;
                pShot->kind = img_enemyShotScale[color];
                pShot->param_i[0] = ROLE_SCALE;
                pShot->param_i[1] = 0;
                pShot->param_i[2] = echoDelay;
                pShot->param_i[3] = i;

                // 反響時に使う色を param_d[0] に保持（int変換して利用）
                pShot->param_d[0] = static_cast<double>(echoColor);

                LinkEnemyShot(pEnemyShotSet, pShot);
            }
        }

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * std::cos(pShot->muki);
            pShot->y += pShot->speed * std::sin(pShot->muki);

            // 一定フレーム経過＆画面内にある鱗弾から、間引いて反響大弾を生成
            if (pShot->param_i[0] == ROLE_SCALE &&
                pShot->param_i[1] == 0 &&
                pShot->count >= pShot->param_i[2]) {
                pShot->param_i[1] = 1;

                const bool insideScreen = (pShot->x >= 8.0 && pShot->x <= SCREEN_W - 8.0 &&
                    pShot->y >= 8.0 && pShot->y <= SCREEN_H - 8.0);
                // 5発に1発（端寄りや一定のインデックス）を反響源として採用
                if (insideScreen && (pShot->param_i[3] % 5 == 1)) {
                    sEnemyShotSet* pEchoSet = new sEnemyShotSet;
                    pEchoSet->count = 0;
                    pEchoSet->patternFunc = ShotEchoLarge;
                    pEchoSet->x = pShot->x;
                    pEchoSet->y = pShot->y;
                    pEchoSet->muki = pShot->muki;
                    pEchoSet->kind = static_cast<int>(pShot->param_d[0]);
                    pEchoSet->alive = 120;

                    pEchoSet->pEnemyShotHead = new sEnemyShot;
                    pEchoSet->pEnemyShotHead->prev = pEchoSet->pEnemyShotHead;
                    pEchoSet->pEnemyShotHead->next = pEchoSet->pEnemyShotHead;

                    LinkEnemyShotSet(pEchoSet);
                }
            }

            pShot = pShot->next;
        }
    }
} // namespace

// 敵本体のパターン（山彦「アンプリファイエコー」）
void EnemyPat_AmplifyEcho_Gemini() {
    static int moveDir = 1;
    static int waveIndex = 0;

    if (count == 1) {
        enemy.x = SCREEN_W * 0.5; // 240.0
        enemy.y = 56.0;
        enemy.maxHp = enemy.hp = 200; // 仕様通り200固定
        moveDir = 1;
        waveIndex = 0;
    }
    else {
        // 画面中央付近をゆったり左右往復し、反響の飛来位置に変化をつける
        enemy.x += 0.85 * static_cast<double>(moveDir);
        if (enemy.x < 120.0) {
            enemy.x = 120.0;
            moveDir = 1;
        }
        else if (enemy.x > SCREEN_W - 120.0) {
            enemy.x = SCREEN_W - 120.0;
            moveDir = -1;
        }

        if (count % 150 == 75) {
            moveDir *= -1;
        }
    }

    // 45フレームごとに先行鱗弾ウェーブを発射
    if (count % 45 == 1) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotAmplifyScaleWave;
        pSet->x = enemy.x;
        pSet->y = enemy.y + 12.0;
        pSet->muki = DX_PI * 0.5;
        pSet->kind = waveIndex;
        pSet->alive = 180;
        pSet->param_i[0] = waveIndex;

        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        ++waveIndex;
        LinkEnemyShotSet(pSet);
    }
}