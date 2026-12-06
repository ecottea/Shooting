// enemyPat_MagicSquare.cpp
// 魔方陣（3x3 合計15・7セグメント表現）を既存弾で構成する弾幕パターン

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {
    // 弾の役割（param_i[0] に格納）
    enum ShotRole {
        ROLE_RING = 0, // 外周の結界リング
        ROLE_GRID = 1, // 3x3 格子線
        ROLE_SEG = 2  // 7セグメント数字
    };

    // 色インデックス定義（imgSoundLoad 準拠: 0:赤, 1:黄, 2:緑, 3:シアン, 4:青, 5:マゼンタ, 6:白, 7:黒, 8:橙）
    constexpr int COLOR_RED = 0;
    constexpr int COLOR_YELLOW = 1;
    constexpr int COLOR_GREEN = 2;
    constexpr int COLOR_CYAN = 3;
    constexpr int COLOR_BLUE = 4;
    constexpr int COLOR_MAGENTA = 5;
    constexpr int COLOR_WHITE = 6;
    constexpr int COLOR_ORANGE = 8;

    // 3x3 魔方陣（縦・横・斜めの和がすべて 15）
    constexpr int MAGIC_SQUARE[3][3] = {
        { 8, 1, 6 },
        { 3, 5, 7 },
        { 4, 9, 2 }
    };

    // 7セグメント点灯テーブル [数字 0..9][セグメント 0..6]
    // セグメント番号: 0=上, 1=右上, 2=右下, 3=下, 4=左下, 5=左上, 6=中央
    constexpr int SEG_TABLE[10][7] = {
        { 1, 1, 1, 1, 1, 1, 0 }, // 0
        { 0, 1, 1, 0, 0, 0, 0 }, // 1
        { 1, 1, 0, 1, 1, 0, 1 }, // 2
        { 1, 1, 1, 1, 0, 0, 1 }, // 3
        { 0, 1, 1, 0, 0, 1, 1 }, // 4
        { 1, 0, 1, 1, 0, 1, 1 }, // 5
        { 1, 0, 1, 1, 1, 1, 1 }, // 6
        { 1, 1, 1, 0, 0, 0, 0 }, // 7
        { 1, 1, 1, 1, 1, 1, 1 }, // 8
        { 1, 1, 1, 1, 0, 1, 1 }  // 9
    };

    // 弾ノードを追加するヘルパー
    void AddShot(
        sEnemyShotSet* pSet,
        double x, double y,
        double muki, double speed,
        int kind,
        int role, int subId, int triggerFrame,
        double auxA = 0.0, double auxB = 0.0)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->kind = kind;
        pShot->param_i[0] = role;
        pShot->param_i[1] = subId;
        pShot->param_i[2] = triggerFrame;
        pShot->param_i[3] = 0; // 発動済みフラグ（0:未発動, 1:発動済）
        pShot->param_d[0] = auxA;
        pShot->param_d[1] = auxB;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // 1桁の数字を 7セグメント風の小玉配置で生成
    void SpawnSevenSegDigit(
        sEnemyShotSet* pSet,
        double cx, double cy,
        int digit,
        int triggerFrame)
    {
        if (digit < 0 || digit > 9) return;

        // 1マス内のセグメント寸法（画面 480x480 に合わせたコンパクト設計）
        const double w = 11.0; // 半幅
        const double h = 15.0; // 半高
        const int dotsPerSeg = 2; // 各セグメントの小玉数

        // 各セグメントの始点・終点オフセット (x0, y0, x1, y1)
        const double segCoords[7][4] = {
            { -w * 0.7, -h,        w * 0.7, -h       }, // 0: 上
            {  w,       -h * 0.85,  w,      -h * 0.15 }, // 1: 右上
            {  w,        h * 0.15,  w,       h * 0.85 }, // 2: 右下
            { -w * 0.7,  h,        w * 0.7,  h       }, // 3: 下
            { -w,        h * 0.15, -w,       h * 0.85 }, // 4: 左下
            { -w,       -h * 0.85, -w,      -h * 0.15 }, // 5: 左上
            { -w * 0.7,  0.0,      w * 0.7,  0.0      }  // 6: 中央
        };

        for (int s = 0; s < 7; ++s) {
            if (SEG_TABLE[digit][s] == 0) continue;

            double x0 = cx + segCoords[s][0];
            double y0 = cy + segCoords[s][1];
            double x1 = cx + segCoords[s][2];
            double y1 = cy + segCoords[s][3];

            for (int d = 0; d < dotsPerSeg; ++d) {
                double t = (dotsPerSeg == 1) ? 0.5 : ((double)d + 0.5) / (double)dotsPerSeg;
                double px = x0 + (x1 - x0) * t;
                double py = y0 + (y1 - y0) * t;

                // 初期状態はシアン小玉で静止、点灯タイミング（triggerFrame）で白/青へ変化
                AddShot(
                    pSet,
                    px, py,
                    0.0, 0.0,
                    img_enemyShotSmallBall[COLOR_CYAN],
                    ROLE_SEG,
                    digit,
                    triggerFrame,
                    cx, cy
                );
            }
        }
    }
}

// 弾幕：三元数陣・十五の輪
static void ShotMagicSquare(sEnemyShotSet* pEnemyShotSet)
{
    const double cx = pEnemyShotSet->param_d[0];
    const double cy = pEnemyShotSet->param_d[1];
    const double ringRadius = 96.0;
    const double cellPitchX = 46.0;
    const double cellPitchY = 42.0;

    // タイムライン定数（フレーム数）
    const int lightStartFrame = 24;
    const int lightStepFrame = 4;                                    // 1 -> 9 まで 4F ごとに点灯（24F〜56F）
    const int burstStartFrame = lightStartFrame + 9 * lightStepFrame + 12; // 72F から魔方陣発動

    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->alive = 420;
        StopAndPlaySoundMem(sound_enemyCharge);

        // 1. 外周の結界リング（28発の小玉）
        const int ringCount = 28;
        for (int i = 0; i < ringCount; ++i) {
            double ang = (DX_TWO_PI * i) / ringCount;
            double sx = cx + cos(ang) * ringRadius;
            double sy = cy + sin(ang) * ringRadius;
            AddShot(
                pEnemyShotSet,
                sx, sy,
                ang, 0.0,
                img_enemyShotSmallBall[COLOR_BLUE],
                ROLE_RING,
                i,
                burstStartFrame,
                cx, cy
            );
        }

        // 2. 3x3 格子線（縦2本・横2本、各5発の菱形弾）
        const int gridDots = 5;
        for (int g = 0; g < 2; ++g) {
            double offset = (g == 0) ? -cellPitchX * 0.5 : cellPitchX * 0.5;
            for (int k = 0; k < gridDots; ++k) {
                double ratio = (double)(k + 1) / (double)(gridDots + 1);
                double gy = (cy - cellPitchY * 1.35) + (cellPitchY * 2.7) * ratio;
                // 縦線の発動フレーム：左列は 76F、右列は 88F
                int fireF = burstStartFrame + 4 + g * 12;
                AddShot(
                    pEnemyShotSet,
                    cx + offset, gy,
                    DX_PI / 2.0, 0.0,
                    img_enemyShotDiamond[COLOR_GREEN],
                    ROLE_GRID,
                    g,
                    fireF,
                    cx, cy
                );
            }
        }
        for (int g = 0; g < 2; ++g) {
            double offset = (g == 0) ? -cellPitchY * 0.5 : cellPitchY * 0.5;
            for (int k = 0; k < gridDots; ++k) {
                double ratio = (double)(k + 1) / (double)(gridDots + 1);
                double gx = (cx - cellPitchX * 1.35) + (cellPitchX * 2.7) * ratio;
                // 横線の発動フレーム：上段は 82F、下段は 94F
                int fireF = burstStartFrame + 10 + g * 12;
                AddShot(
                    pEnemyShotSet,
                    gx, cy + offset,
                    DX_PI / 2.0, 0.0,
                    img_enemyShotDiamond[COLOR_YELLOW],
                    ROLE_GRID,
                    2 + g,
                    fireF,
                    cx, cy
                );
            }
        }

        // 3. 3x3 マス内の 7セグ数字（8,1,6 / 3,5,7 / 4,9,2）
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                int num = MAGIC_SQUARE[r][c];
                double cellX = cx + (c - 1) * cellPitchX;
                double cellY = cy + (r - 1) * cellPitchY;
                // 数字 1〜9 の昇順で点灯（1 が最速、9 が最後）
                int lightFrame = lightStartFrame + (num - 1) * lightStepFrame;
                SpawnSevenSegDigit(pEnemyShotSet, cellX, cellY, num, lightFrame);
            }
        }
    }

    // 昇順点灯のSE演出
    if (pEnemyShotSet->count >= lightStartFrame &&
        pEnemyShotSet->count <= lightStartFrame + 8 * lightStepFrame &&
        (pEnemyShotSet->count - lightStartFrame) % lightStepFrame == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
    }

    // 魔方陣全体発動のSE演出
    if (pEnemyShotSet->count == burstStartFrame) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
    }

    // 各弾の挙動更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int role = pShot->param_i[0];
        int subId = pShot->param_i[1];
        int trig = pShot->param_i[2];
        int& fired = pShot->param_i[3];

        if (role == ROLE_RING) {
            if (pEnemyShotSet->count < trig) {
                // 展開中：中心を軸にゆっくり公転
                double curAng = atan2(pShot->y - cy, pShot->x - cx) + 0.012;
                pShot->x = cx + cos(curAng) * ringRadius;
                pShot->y = cy + sin(curAng) * ringRadius;
            }
            else if (fired == 0) {
                // 発動：外周方向へ加速拡散
                fired = 1;
                pShot->muki = atan2(pShot->y - cy, pShot->x - cx);
                pShot->speed = 2.1;
                pShot->kind = img_enemyShotSmallBall[COLOR_WHITE];
            }
        }
        else if (role == ROLE_GRID) {
            if (pEnemyShotSet->count >= trig && fired == 0) {
                // 発動：格子ラインごとに下方向＋わずかな自機誘導を加えて発射
                fired = 1;
                double toPlayer = atan2(player.y - pShot->y, player.x - pShot->x);
                double downAng = DX_PI / 2.0;
                // ランダムなわずかな揺らぎ（GetRand(10) -> -5..+5 度）
                double jitter = (GetRand(10) - 5) * DX_PI / 180.0;
                pShot->muki = downAng * 0.75 + toPlayer * 0.25 + jitter;
                pShot->speed = 2.5;
                pShot->kind = img_enemyShotBullet[COLOR_MAGENTA];
            }
        }
        else if (role == ROLE_SEG) {
            int digit = subId;
            // 点灯フレーム到達で白小玉にハイライト
            if (pEnemyShotSet->count == trig && fired == 0) {
                pShot->kind = img_enemyShotSmallBall[COLOR_WHITE];
            }

            // 数字ごとの発動タイミング（小さい数字ほど早く、大きい数字ほど遅く、最大+24F差）
            int launchFrame = burstStartFrame + 8 + (digit - 1) * 3;
            if (pEnemyShotSet->count >= launchFrame && fired == 0) {
                fired = 1;
                double centerX = pShot->param_d[0];
                double centerY = pShot->param_d[1];
                // 数字の中心から外側へ広がる向きに、数字の大きさに応じた速度差をつける
                double outAng = atan2(pShot->y - centerY, pShot->x - centerX);
                if (fabs(pShot->x - centerX) < 0.01 && fabs(pShot->y - centerY) < 0.01) {
                    outAng = DX_PI / 2.0;
                }
                pShot->muki = outAng;
                pShot->speed = 1.6 + digit * 0.14;
                pShot->kind = (digit >= 7)
                    ? img_enemyShotMediumBall[COLOR_RED]
                    : img_enemyShotMediumBall[COLOR_ORANGE];
            }
        }

        // 移動更新（count や画面外消去はメインルーチン側で処理）
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_MagicSquare_Gemini()
{
    static int moveDir;
    static int squareIndex;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 56.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        squareIndex = 0;
    }
    else {
        // 画面中央付近で穏やかに左右移動
        enemy.x += 0.65 * (double)moveDir;
        if (enemy.x < 160.0) {
            enemy.x = 160.0;
            moveDir = 1;
        }
        else if (enemy.x > 320.0) {
            enemy.x = 320.0;
            moveDir = -1;
        }
    }

    // 220フレームごとに魔方陣を1回展開（発動〜弾抜けまでの余白を確保）
    if (count % 220 == 20) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMagicSquare;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = squareIndex++;

        // 魔方陣の中心座標（画面上部〜中央に収まる位置へクランプ）
        double targetX = enemy.x;
        if (targetX < 130.0) targetX = 130.0;
        if (targetX > 350.0) targetX = 350.0;
        double targetY = 175.0+50;

        pEnemyShotSet->param_d[0] = targetX;
        pEnemyShotSet->param_d[1] = targetY;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}