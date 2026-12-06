// enemyPat_magicSquare.cpp
// 洛書結界「十五の陣」
//
// 3x3 の魔方陣（洛書）を小弾で描き、「縦・横・斜めのどのラインも合計15」という
// 性質をそのまま攻撃の仕組みにした弾幕。
//
//   4 9 2
//   3 5 7
//   8 1 6
//
// 【見た目】
//   ・外円（マゼンタの小弾）… 結界。ゆっくり展開し、最後に中心へ収縮して消える。
//   ・数字（7セグ風に並べた青の小弾）… 3x3 のマスに配置。1つの数字は 横5x縦9 の点格子
//     （28x48px）の上に、7セグのセグメント単位で小弾を並べて表現する。
//   ・点灯した行は赤くなる。プレイヤーは「どのラインが撃ってくるか」を色で読める。
//
// 【流れ（1ラウンド = MS_ROUND_LEN フレーム ≒ 10秒）】
//   展開 → 点灯(1ライン) → 発射 → 点灯(別のライン) → 発射 → 収縮して消滅 → 休止
//   ・発射: 点灯したライン上の3つの数字が、それぞれ「自分の数値」way の自機狙い弾を撃つ。
//           どのラインでも合計15wayなので弾量は一定。数字ごとに発射をずらしてリズムを作る。
//   ・ラウンドごとに魔方陣を回転・反転（D4 の8通り）させる。
//     1周目: 標準 / 2周目: 90°回転 / 3周目: 左右反転 / 以降: 180°回転, 上下反転, ...
//
// 【HP20%以下（終盤）】
//   ・外円が反時計回りに回転する。
//   ・2本のラインを同時に点灯する。
//   ・ラウンド終端で、中央の5が自機狙いの高速弾（5way x 3波）を撃つ。
//
// 【実装メモ】
//   ・状態は static 変数を使わず、ShotSet の count / param_i / param_d と、
//     各弾の param_i / param_d に持たせている（リプレイ・複数ラウンドの同時存在に安全）。
//   ・乱数は GetRand のみ使用（リプレイでseed値が保存される）。
//   ・1ラウンド = 1つの ShotSet。外円・数字・発射弾のすべてをこの ShotSet が管理する。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  定数
// ============================================================

// 洛書（標準配置）
static const int MS_MAGIC[3][3] = {
    { 4, 9, 2 },
    { 3, 5, 7 },
    { 8, 1, 6 },
};

// 数字が出現するマスの順番（中央 → 左上から時計回り）
static const int MS_APPEAR_ORDER[9] = { 4, 0, 1, 2, 5, 8, 7, 6, 3 };

// --- レイアウト（ゲーム画面は 480x480）---
static const double MS_CENTER_X = 240.0;
static const double MS_CENTER_Y = 220.0;
static const double MS_CELL_PITCH = 80.0;    // マス間隔
static const double MS_RING_R = 150.0;       // 外円の半径
static const int    MS_RING_NUM = 96;        // 外円を構成する弾数

// 数字1文字の点格子: 横5 x 縦9、ピッチ 7px x 6px → 28px x 48px
static const int    MS_DOT_COLS = 5;
static const int    MS_DOT_ROWS = 9;
static const double MS_DOT_PITCH_X = 7.0;
static const double MS_DOT_PITCH_Y = 6.0;

// --- タイミング（フレーム）---
static const int MS_ROUND_LEN = 600;         // ラウンドの周期
static const int MS_ROUND_START = 60;        // 最初のラウンドを始める count
static const int MS_T_RING_EXPAND = 60;      // 外円の展開にかける時間
static const int MS_T_DIGIT_FIRST = 36;      // 最初の数字が出現する時刻
static const int MS_T_DIGIT_STEP = 6;        // 数字が出現する間隔
static const int MS_T_PHASE_START = 100;     // 最初の点灯の時刻
static const int MS_PHASE_NUM = 2;           // 1ラウンドで撃つ回数
static const int MS_PHASE_LEN = 210;         // 1回分の長さ（点灯1秒 + 発射 + 余韻）
static const int MS_PHASE_FIRE_START = 60;   // 点灯から発射開始までの時間
static const int MS_PHASE_UNLIGHT = 200;     // 点灯を解除する時刻（フェーズ内）
static const int MS_DIGIT_DELAY = 18;        // 数字ごとの発射ずらし（0.3秒）
static const int MS_VOLLEYS = 6;             // 数字1つあたりの発射回数
static const int MS_VOLLEY_INTERVAL = 20;    // 発射間隔
static const int MS_T_DISSOLVE = MS_T_PHASE_START + MS_PHASE_LEN * MS_PHASE_NUM; // 数字が消え、外円が収縮し始める
static const int MS_T_END = MS_T_DISSOLVE + 40;                                  // 外円が消える

// --- 弾の役割（shot->param_i[0]）---
enum {
    MS_ROLE_RING = 0,   // 外円
    MS_ROLE_DIGIT = 1,  // 数字を構成する静止弾（param_i[1] = マス番号 0..8）
    MS_ROLE_BULLET = 2, // 発射された弾
};

// --- 弾の色 ---
enum {
    MS_RED = 0, MS_YELLOW = 1, MS_GREEN = 2, MS_CYAN = 3, MS_BLUE = 4,
    MS_MAGENTA = 5, MS_WHITE = 6, MS_BLACK = 7, MS_ORANGE = 8,
};

// ============================================================
//  ユーティリティ
// ============================================================

static int MS_SmallBall(int color) { return img_enemyShotSmallBall[color]; }
static int MS_MediumBall(int color) { return img_enemyShotMediumBall[color]; }
static int MS_Diamond(int color) { return img_enemyShotDiamond[color]; }

// ShotSet に弾を1つ追加する
static sEnemyShot* MS_AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed,
    int kind, int role, int tag = 0)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->param_i[0] = role;
    p->param_i[1] = tag;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// 弾を1つ ShotSet から外して削除し、次の弾を返す
static sEnemyShot* MS_RemoveShot(sEnemyShot* p)
{
    sEnemyShot* pNext = p->next;
    p->prev->next = p->next;
    p->next->prev = p->prev;
    delete p;
    return pNext;
}

// 回転・反転（D4 の8通り）を適用したときの、マス(r, c) の数字
//   0: 標準  1: 90°回転  2: 左右反転  3: 180°回転
//   4: 上下反転  5: 270°回転  6: 転置  7: 反転置
// どの変換でも「全ラインの合計は15」が保たれる。
static int MS_CellValue(int orient, int r, int c)
{
    switch (orient & 7) {
    default:
    case 0: return MS_MAGIC[r][c];
    case 1: return MS_MAGIC[2 - c][r];
    case 2: return MS_MAGIC[r][2 - c];
    case 3: return MS_MAGIC[2 - r][2 - c];
    case 4: return MS_MAGIC[2 - r][c];
    case 5: return MS_MAGIC[c][2 - r];
    case 6: return MS_MAGIC[c][r];
    case 7: return MS_MAGIC[2 - c][2 - r];
    }
}

// ライン番号 line (0..2:横, 3..5:縦, 6:左上→右下, 7:右上→左下) の k 番目(0..2)のマス
static void MS_LineCell(int line, int k, int* pRow, int* pCol)
{
    if (line < 3) { *pRow = line;     *pCol = k; }
    else if (line < 6) { *pRow = k;        *pCol = line - 3; }
    else if (line == 6) { *pRow = k;        *pCol = k; }
    else { *pRow = k;        *pCol = 2 - k; }
}

static bool MS_CellInLine(int line, int r, int c)
{
    for (int k = 0; k < 3; k++) {
        int rr, cc;
        MS_LineCell(line, k, &rr, &cc);
        if (rr == r && cc == c) return true;
    }
    return false;
}

// 除外指定（-1 なら無効）に当たらないラインをランダムに選ぶ
// GetRand(7) は 0〜7 の8通りを返す
static int MS_PickLine(int ex1, int ex2, int ex3)
{
    int line;
    do {
        line = GetRand(7);
    } while (line == ex1 || line == ex2 || line == ex3);
    return line;
}

// マスの中心座標
static double MS_CellX(const sEnemyShotSet* pSet, int c) { return pSet->x + (c - 1) * MS_CELL_PITCH; }
static double MS_CellY(const sEnemyShotSet* pSet, int r) { return pSet->y + (r - 1) * MS_CELL_PITCH; }

// 自機狙い n-way を撃つ
static void MS_FireNWay(sEnemyShotSet* pSet, double x, double y, int n, double speed, int kind, double stepDeg)
{
    const double aim = atan2(player.y - y, player.x - x);
    const double step = stepDeg * DX_PI / 180.0;
    for (int i = 0; i < n; i++) {
        double ang = aim + (i - (n - 1) / 2.0) * step;
        MS_AddShot(pSet, x, y, ang, speed, kind, MS_ROLE_BULLET);
    }
}

// ============================================================
//  7セグ数字の描画（小弾を並べる）
// ============================================================

// 1つのマスに 7セグ風の数字を小弾で出現させる
static void MS_SpawnDigit(sEnemyShotSet* pSet, int cell, int digit, int color)
{
    // ビット: a=上, b=右上, c=右下, d=下, e=左下, f=左上, g=中央
    static const int SEG_MASK[10] = {
        0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F,
    };
    // 各セグメントが通る点格子の範囲 {row0, col0, row1, col1}（行0=上端、列0=左端）
    static const int SEG[7][4] = {
        { 0, 0, 0, 4 }, // a
        { 0, 4, 4, 4 }, // b
        { 4, 4, 8, 4 }, // c
        { 8, 0, 8, 4 }, // d
        { 4, 0, 8, 0 }, // e
        { 0, 0, 4, 0 }, // f
        { 4, 0, 4, 4 }, // g
    };

    // セグメント同士の接合点は1個だけ置きたいので、一度点格子に書き出してから弾を出す
    bool dot[MS_DOT_ROWS][MS_DOT_COLS] = {};
    const int mask = SEG_MASK[digit];
    for (int s = 0; s < 7; s++) {
        if (!(mask & (1 << s))) continue;
        for (int row = SEG[s][0]; row <= SEG[s][2]; row++) {
            for (int col = SEG[s][1]; col <= SEG[s][3]; col++) {
                dot[row][col] = true;
            }
        }
    }

    const double bx = MS_CellX(pSet, cell % 3);
    const double by = MS_CellY(pSet, cell / 3);
    for (int row = 0; row < MS_DOT_ROWS; row++) {
        for (int col = 0; col < MS_DOT_COLS; col++) {
            if (!dot[row][col]) continue;
            // 数字の中心からの相対位置
            const double dx = (col - MS_DOT_COLS / 2) * MS_DOT_PITCH_X;
            const double dy = (row - MS_DOT_ROWS / 2) * MS_DOT_PITCH_Y;
            // muki は数字の中心から外側へ向かう向きにしておく
            MS_AddShot(pSet, bx + dx, by + dy, atan2(dy, dx), 0.0, MS_SmallBall(color), MS_ROLE_DIGIT, cell);
        }
    }
}

// マス cell の数字の色を変える
static void MS_SetCellColor(sEnemyShotSet* pSet, int cell, int color)
{
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        if (p->param_i[0] == MS_ROLE_DIGIT && p->param_i[1] == cell) {
            p->kind = MS_SmallBall(color);
        }
        p = p->next;
    }
}

// ライン上の3マスの数字の色を変える
static void MS_SetLineColor(sEnemyShotSet* pSet, int line, int color)
{
    for (int k = 0; k < 3; k++) {
        int r, c;
        MS_LineCell(line, k, &r, &c);
        MS_SetCellColor(pSet, r * 3 + c, color);
    }
}

// 外円の半径（展開 → 維持 → 収縮）
static double MS_RingRadius(int t)
{
    if (t < MS_T_RING_EXPAND) {
        const double u = 1.0 - (double)t / MS_T_RING_EXPAND;
        return MS_RING_R * (1.0 - u * u);       // ease-out
    }
    if (t < MS_T_DISSOLVE) return MS_RING_R;
    const double u = (double)(t - MS_T_DISSOLVE) / (MS_T_END - MS_T_DISSOLVE);
    return MS_RING_R * (1.0 - u);
}

// ============================================================
//  弾幕：洛書結界（1ラウンド分）
//   pSet->param_i[0] : 魔方陣の向き（0..7）
//   pSet->param_i[1] : 今点灯しているライン A（-1 で無し）
//   pSet->param_i[2] : 今点灯しているライン B（終盤の同時点灯用。-1 で無し）
//   pSet->param_d[0] : 外円の回転角
// ============================================================
static void ShotMagicSquare(sEnemyShotSet* pSet)
{
    const int t = pSet->count;
    const int orient = pSet->param_i[0];
    const bool late = (enemy.hp * 5 <= enemy.maxHp);    // HP20%以下

    // ---------- 外円の展開 ----------
    if (t == 0) {
        pSet->param_i[1] = -1;
        pSet->param_i[2] = -1;
        pSet->param_d[0] = 0.0;
        StopAndPlaySoundMem(sound_enemyCharge);         // 予告音
        for (int i = 0; i < MS_RING_NUM; i++) {
            const double ang = 2.0 * DX_PI * i / MS_RING_NUM;
            sEnemyShot* p = MS_AddShot(pSet, pSet->x, pSet->y, ang, 0.0, MS_SmallBall(MS_MAGENTA), MS_ROLE_RING);
            p->param_d[0] = ang;
        }
    }

    // 終盤は外円が反時計回りに回る（画面はy下向きなので角度は減らす）
    if (late && t < MS_T_DISSOLVE) pSet->param_d[0] -= 0.006;

    // ---------- 数字の出現（中央から順に）----------
    {
        const int s = t - MS_T_DIGIT_FIRST;
        if (s >= 0 && s % MS_T_DIGIT_STEP == 0 && s / MS_T_DIGIT_STEP < 9) {
            const int cell = MS_APPEAR_ORDER[s / MS_T_DIGIT_STEP];
            MS_SpawnDigit(pSet, cell, MS_CellValue(orient, cell / 3, cell % 3), MS_BLUE);
        }
    }

    // ---------- 点灯 → 発射 → 消灯 ----------
    for (int p = 0; p < MS_PHASE_NUM; p++) {
        const int rel = t - (MS_T_PHASE_START + MS_PHASE_LEN * p);
        if (rel < 0 || rel >= MS_PHASE_LEN) continue;

        // 点灯するラインを決める（直前のラインは避ける）
        if (rel == 0) {
            const int prevA = pSet->param_i[1];
            const int prevB = pSet->param_i[2];
            const int lineA = MS_PickLine(prevA, prevB, -1);
            const int lineB = late ? MS_PickLine(prevA, prevB, lineA) : -1;
            pSet->param_i[1] = lineA;
            pSet->param_i[2] = lineB;
            MS_SetLineColor(pSet, lineA, MS_RED);
            if (lineB >= 0) MS_SetLineColor(pSet, lineB, MS_RED);
            StopAndPlaySoundMem(sound_enemyCharge);
        }

        // 発射: ライン上の数字が左(上)から順に、自分の数値の way 数で撃つ
        const int fireRel = rel - MS_PHASE_FIRE_START;
        if (fireRel >= 0) {
            for (int li = 0; li < 2; li++) {
                const int line = pSet->param_i[1 + li];
                if (line < 0) continue;
                for (int j = 0; j < 3; j++) {
                    const int ft = fireRel - MS_DIGIT_DELAY * j;
                    if (ft < 0 || ft % MS_VOLLEY_INTERVAL != 0) continue;
                    const int v = ft / MS_VOLLEY_INTERVAL;
                    if (v >= MS_VOLLEYS) continue;

                    // 2回目のフェーズは右(下)から順に撃って、リズムを変える
                    const int k = (p & 1) ? 2 - j : j;
                    int r, c;
                    MS_LineCell(line, k, &r, &c);
                    // 2本同時点灯で重なるマスは、B側では撃たない
                    if (li == 1 && MS_CellInLine(pSet->param_i[1], r, c)) continue;

                    const int n = MS_CellValue(orient, r, c);
                    const double speed = 1.5 + 0.2 * v;
                    const double x = MS_CellX(pSet, c);
                    const double y = MS_CellY(pSet, r);
                    StopAndPlaySoundMem(sound_enemyShot_light);
                    MS_FireNWay(pSet, x, y, n, speed, MS_MediumBall(MS_YELLOW), 7.0);        // 速い層
                    MS_FireNWay(pSet, x, y, n, speed * 0.7, MS_MediumBall(MS_ORANGE), 7.0);  // 遅い層
                }
            }
        }

        // 消灯（数字は青に戻して残す）
        if (rel == MS_PHASE_UNLIGHT) {
            if (pSet->param_i[1] >= 0) MS_SetLineColor(pSet, pSet->param_i[1], MS_BLUE);
            if (pSet->param_i[2] >= 0) MS_SetLineColor(pSet, pSet->param_i[2], MS_BLUE);
        }
    }

    // ---------- 終盤: ラウンド終端で中央の5が自機狙いの高速弾 ----------
    if (late) {
        const int fw = t - MS_T_DISSOLVE;
        if (fw >= 0 && fw % 8 == 0 && fw / 8 < 3) {
            StopAndPlaySoundMem(sound_enemyShot_heavy);
            MS_FireNWay(pSet, pSet->x, pSet->y, 5, 3.4, MS_Diamond(MS_ORANGE), 12.0);
        }
    }

    // ---------- 弾の更新 ----------
    const double ringR = MS_RingRadius(t);
    const double ringRot = pSet->param_d[0];
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        switch (pShot->param_i[0]) {
        case MS_ROLE_RING:
            if (t >= MS_T_END) {
                pShot = MS_RemoveShot(pShot);
                continue;
            }
            else {
                const double ang = pShot->param_d[0] + ringRot;
                pShot->x = pSet->x + ringR * cos(ang);
                pShot->y = pSet->y + ringR * sin(ang);
                // 展開中・維持中は外向き、収縮中は内向き
                pShot->muki = (t >= MS_T_DISSOLVE) ? ang + DX_PI : ang;
            }
            break;

        case MS_ROLE_DIGIT:
            // 数字はラウンド終端でまとめて消える
            if (t >= MS_T_DISSOLVE) {
                pShot = MS_RemoveShot(pShot);
                continue;
            }
            break;

        case MS_ROLE_BULLET:
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            break;
        }
        pShot = pShot->next;
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_MagicSquare_Claude()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
    }

    // 一定周期で新しいラウンドを開始（魔方陣の向きはラウンドごとに変える）
    if (count % MS_ROUND_LEN == MS_ROUND_START) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMagicSquare;
        pEnemyShotSet->x = MS_CENTER_X;
        pEnemyShotSet->y = MS_CENTER_Y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = MS_ROUND_LEN;    // ラウンド中に誤って削除されないようにする
        pEnemyShotSet->param_i[0] = (count / MS_ROUND_LEN) % 8;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}