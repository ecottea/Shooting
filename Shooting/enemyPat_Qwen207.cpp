// enemyPat_sampleForAI.cpp

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <vector>
#include <algorithm>

// 弾幕：繭（Cocoon）- 閉包弾幕（全描画を敵弾で実施）
static void ShotCocoon(sEnemyShotSet* pEnemyShotSet)
{
    // 素材定義
    // ノード: 小玉・白 (6)
    // 線(安全): 小玉・シアン (3)
    // 線(危険): 小玉・赤 (0)
    // ゲージ: 小玉・黄 (1) / 赤 (0)
    const int IMG_NODE = img_enemyShotSmallBall[6];
    const int IMG_THREAD_SAFE = img_enemyShotSmallBall[3];
    const int IMG_THREAD_WARN = img_enemyShotSmallBall[0];
    const int IMG_GAUGE = img_enemyShotSmallBall[1];

    // パラメータ定義
    // param_i[0] = 1 : 無害フラグ (接触判定スキップ用)
    // param_i[1]     : 寿命カウンタ (0以下で削除)
    // param_i[2] = 1 : 線弾フラグ
    // param_i[3] = 1 : ゲージ弾フラグ
    // param_d[2]     : 繭ゲージ (0.0 ~ 60.0)

    // 1. 初期化 (count == 0)
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyCharge);

        const int NODE_COUNT = 12;
        const double RADIUS = 140.0;

        // ノード生成
        for (int i = 0; i < NODE_COUNT; i++) {
            sEnemyShot* pShot = new sEnemyShot;
            double angle = (DX_PI * 2.0 / NODE_COUNT) * i;

            // 目標位置
            pShot->param_d[0] = player.x + cos(angle) * RADIUS;
            pShot->param_d[1] = player.y + sin(angle) * RADIUS;

            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->kind = IMG_NODE;
            pShot->speed = 2.0; // 目標への移動速度

            pShot->param_i[0] = 1; // 無害
            pShot->param_i[1] = -1; // ノードは寿命なし
            pShot->margin = 240;

            // リスト登録
            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    // 2. ノードの移動と座標収集
    struct Point { double x, y; };
    std::vector<Point> nodes;

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // ノード（寿命なし）の移動処理
        if (pShot->param_i[1] == -1) {
            double dx = pShot->param_d[0] - pShot->x;
            double dy = pShot->param_d[1] - pShot->y;
            double dist = sqrt(dx * dx + dy * dy);

            if (dist > 2.0) {
                pShot->x += pShot->speed * (dx / dist);
                pShot->y += pShot->speed * (dy / dist);
            }
            else {
                // 到達後は微振動
                pShot->x = pShot->param_d[0] + sin(pEnemyShotSet->count * 0.1 + pShot->kind) * 1.0;
                pShot->y = pShot->param_d[1] + cos(pEnemyShotSet->count * 0.1 + pShot->kind) * 1.0;
            }
            nodes.push_back({ pShot->x, pShot->y });
        }
        pShot = pShot->next;
    }

    // 3. 線（エッジ）の描画と管理
    // 既存の線弾の寿命管理と削除
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[2] == 1) { // 線弾フラグ
            pShot->param_i[1]--; // 寿命減算
            if (pShot->param_i[1] <= 0) {
                sEnemyShot* next = pShot->next;
                pShot->prev->next = pShot->next;
                pShot->next->prev = pShot->prev;
                delete pShot;
                pShot = next;
                continue;
            }
        }
        pShot = pShot->next;
    }

    // 新しい線の生成
    int n = (int)nodes.size();
    for (int i = 0; i < n; i++) {
        int next_i = (i + 1) % n;
        double dx = nodes[next_i].x - nodes[i].x;
        double dy = nodes[next_i].y - nodes[i].y;
        double dist = sqrt(dx * dx + dy * dy);

        int img_thread = 0;
        bool draw_line = false;

        if (dist < 80.0) {
            img_thread = IMG_THREAD_SAFE; // シアン
            draw_line = true;
        }
        else if (dist < 120.0) {
            img_thread = IMG_THREAD_WARN; // 赤（予告）
            draw_line = true;
        }

        if (draw_line) {
            int segments = (int)(dist / 12.0); // 12px間隔で弾を並べる
            for (int k = 1; k < segments; k++) {
                sEnemyShot* pThread = new sEnemyShot;
                pThread->x = nodes[i].x + dx * (k / (double)segments);
                pThread->y = nodes[i].y + dy * (k / (double)segments);
                pThread->kind = img_thread;
                pThread->speed = 0;
                pThread->param_i[0] = 1; // 無害
                pThread->param_i[1] = 4; // 寿命4フレーム
                pThread->param_i[2] = 1; // 線弾フラグ

                pThread->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pThread->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pThread;
                pEnemyShotSet->pEnemyShotHead->prev = pThread;
            }
        }
    }

    // 4. 繭ゲージの視覚化（自機周囲のリング弾）
    // 既存ゲージ弾の削除
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[3] == 1) {
            sEnemyShot* next = pShot->next;
            pShot->prev->next = pShot->next;
            pShot->next->prev = pShot->prev;
            delete pShot;
            pShot = next;
            continue;
        }
        pShot = pShot->next;
    }

    // 新規ゲージ弾生成
    double gauge = pEnemyShotSet->param_d[2];
    if (gauge > 0) {
        int ring_count = 36;
        int fill_count = (int)(ring_count * (gauge / 60.0)); // ゲージに応じて埋める数
        int img_gauge = (gauge > 30) ? IMG_THREAD_WARN : IMG_GAUGE; // 危険域で赤化

        for (int i = 0; i < fill_count; i++) {
            sEnemyShot* pGauge = new sEnemyShot;
            double angle = (DX_PI * 2.0 / ring_count) * i;
            pGauge->x = player.x + cos(angle) * 24.0;
            pGauge->y = player.y + sin(angle) * 24.0;
            pGauge->kind = img_gauge;
            pGauge->speed = 0;
            pGauge->param_i[0] = 1; // 無害
            pGauge->param_i[3] = 1; // ゲージ弾フラグ

            pGauge->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pGauge->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pGauge;
            pEnemyShotSet->pEnemyShotHead->prev = pGauge;
        }
    }

    // 5. 包含判定と死亡処理
    if (nodes.size() >= 3) {
        // 重心計算
        double cx = 0, cy = 0;
        for (const auto& p : nodes) { cx += p.x; cy += p.y; }
        cx /= nodes.size(); cy /= nodes.size();

        // 角度ソート
        std::sort(nodes.begin(), nodes.end(), [cx, cy](const Point& a, const Point& b) {
            return atan2(a.y - cy, a.x - cx) < atan2(b.y - cy, b.x - cx);
        });

        // 包含判定 (Ray casting)
        bool inside = false;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            if (((nodes[i].y > player.y) != (nodes[j].y > player.y)) &&
                (player.x < (nodes[j].x - nodes[i].x) * (player.y - nodes[i].y) / (nodes[j].y - nodes[i].y) + nodes[i].x)) {
                inside = !inside;
            }
        }

        // ゲージ更新
        if (inside) {
            pEnemyShotSet->param_d[2] += 1.0;
            if (pEnemyShotSet->param_d[2] >= 30.0 && pEnemyShotSet->param_d[2] < 31.0) {
                StopAndPlaySoundMem(sound_enemyShot_heavy); // 警告音
            }
        }
        else {
            pEnemyShotSet->param_d[2] -= 2.0;
            if (pEnemyShotSet->param_d[2] < 0) pEnemyShotSet->param_d[2] = 0;
        }

        // 死亡判定
        if (pEnemyShotSet->param_d[2] >= 60.0) {
            player.x = -9999.0; // 画面外へ飛ばして死亡扱い
            player.y = -9999.0;
        }
    }
}

// 敵本体のパターン
void EnemyPat_WorldsFirst_Qwen()
{
    static int shot_count = 0;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        shot_count = 0;
    }
    else {
        enemy.x = 240.0 + sin(count * 0.015) * 160.0;
    }

    if (count % 180 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotCocoon;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->param_d[2] = 0.0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}