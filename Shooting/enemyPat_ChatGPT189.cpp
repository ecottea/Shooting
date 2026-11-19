#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 共通処理
// ============================================================
static void AddPatternShot(sEnemyShotSet* pEnemyShotSet,
    double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = kind;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

static void CreatePatternSet(double x, double y, double muki,
    sEnemyShotSet::PatternFunc patternFunc, int kind)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// ============================================================
// ボス1：ブーバ
// 丸い弾が二重の輪になって広がり、緩やかに旋回しながら
// 速度を脈動させる。全体として、ふくらむ泡のような弾幕になる。
// ============================================================
static void ShotBooba(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        const double twoPi = DX_PI * 2.0;
        const double base = pEnemyShotSet->muki;

        // 外側：中玉の大きな輪。色はマゼンタ。
        for (int i = 0; i < 24; i++) {
            const double angle = base + twoPi * i / 24.0;
            AddPatternShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                angle, 1.55, img_enemyShotMediumBall[5]);

            sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->param_d[0] = (i % 2 == 0) ? 0.009/2 : -0.009/2;
            pShot->param_d[1] = twoPi * i / 24.0;
        }

        // 内側：小玉の輪を半ピッチずらし、二重の泡にする。
        for (int i = 0; i < 16; i++) {
            const double angle = base + twoPi * (i + 0.5) / 16.0;
            AddPatternShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                angle, 2.05, img_enemyShotSmallBall[8]);

            sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->param_d[0] = (i % 2 == 0) ? -0.012/2 : 0.012/2;
            pShot->param_d[1] = twoPi * (i + 0.5) / 16.0;
        }

        // 大玉を少数混ぜ、丸みの強弱をつける。
        for (int i = 0; i < 4*2; i++) {
            const double angle = base + twoPi * (i + 0.5) / 4.0/2;
            AddPatternShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                angle, 1.15, img_enemyShotLargeBall[1]);

            sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->param_d[0] = (i % 2 == 0) ? 0.006/2 : -0.006/2;
            pShot->param_d[1] = twoPi * i / 4.0;
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        const double pulse = sin(pShot->count * 0.075 + pShot->param_d[1]);
        const double speed = pShot->speed + 0.38 * pulse;
        pShot->muki += pShot->param_d[0] * (1.0 + 0.25 * pulse);
        pShot->x += speed * cos(pShot->muki);
        pShot->y += speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// ボス2：キキ
// 菱形弾・鱗弾・銃弾を扇状に発射。飛行中に短い旋回を二度入れ、
// 直線が折れ曲がるような鋭いジグザグ軌道を作る。
// ============================================================
static void SetKikiTurn(sEnemyShot* pShot, int index, int turnOffset)
{
    pShot->param_i[0] = 27 + (index % 3) * 2 + turnOffset; // 1回目の旋回開始
    pShot->param_i[1] = pShot->param_i[0] + 25 + (index % 2) * 2; // 2回目
    pShot->param_i[2] = (index % 2 == 0) ? 1 : -1; // 旋回方向
}

static void MoveKikiShot(sEnemyShot* pShot)
{
    const int c = pShot->count;
    const int turn1 = pShot->param_i[0];
    const int turn2 = pShot->param_i[1];
    const int sign = pShot->param_i[2];

    // 数フレームに分けて旋回させ、瞬間移動のような角度変更を避ける。
    if (c >= turn1 && c < turn1 + 4) pShot->muki += sign * 0.30;
    if (c >= turn2 && c < turn2 + 5) pShot->muki -= sign * 0.27;

    pShot->x += pShot->speed * cos(pShot->muki);
    pShot->y += pShot->speed * sin(pShot->muki);
}

static void ShotKiki(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        const double base = pEnemyShotSet->muki;

        // 主列：シアンの菱形弾。広めの扇から鋭く折れ曲がる。
        for (int i = 0; i < 13; i++) {
            const double offset = (i - 6) * 0.11;
            AddPatternShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                base + offset, 3.05, img_enemyShotDiamond[3]);
            SetKikiTurn(pEnemyShotSet->pEnemyShotHead->prev, i, 0);
        }

        // 副列：青い鱗弾。主列の隙間を埋める細い扇。
        for (int i = 0; i < 9; i++) {
            const double offset = (i - 4) * 0.14;
            AddPatternShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                base + offset, 2.55, img_enemyShotScale[4]);
            SetKikiTurn(pEnemyShotSet->pEnemyShotHead->prev, i + 1, 3);
        }

        // 中央列：白い銃弾を速く飛ばし、鋭い芯を作る。
        for (int i = 0; i < 5; i++) {
            const double offset = (i - 2) * 0.09;
            AddPatternShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                base + offset, 3.65, img_enemyShotBullet[6]);
            SetKikiTurn(pEnemyShotSet->pEnemyShotHead->prev, i + 2, 6);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        MoveKikiShot(pShot);
        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン
// enemy.x/y がボス1、enemy.x2/y2 がボス2。
// count、各種 shot count の加算と画面外弾の消去はメインルーチン側に任せる。
// ============================================================
void EnemyPat_BoubaKikiEffect_ChatGPT()
{
    if (count == 1) {
        enemy.maxHp = enemy.hp = 200;
        enemy.x = 145.0;
        enemy.y = 75.0;
        enemy.x2 = 335.0;
        enemy.y2 = 75.0;
    }
    else {
        const double phase = count * 0.012;
        enemy.x = 145.0 + 30.0 * cos(phase);
        enemy.y = 75.0 + 15.0 * sin(phase * 1.35);
        enemy.x2 = 335.0 - 30.0 * cos(phase);
        enemy.y2 = 75.0 - 15.0 * sin(phase * 1.35);
    }

    // ボス1：丸い弾幕。ボス2の鋭い弾幕と交互に発射する。
    if (count % 64 == 1) {
        const double x = enemy.x;
        const double y = enemy.y + 10.0;
        const double aim = atan2(player.y - y, player.x - x);

        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        CreatePatternSet(x, y, aim, ShotBooba, 0);
    }

    // ボス2：鋭い弾幕。プレイヤー方向を狙った扇状発射。
    if (count % 64 == 33) {
        const double x = enemy.x2;
        const double y = enemy.y2 + 10.0;
        const double aim = atan2(player.y - y, player.x - x);

        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        CreatePatternSet(x, y, aim, ShotKiki, 1);
    }
}
