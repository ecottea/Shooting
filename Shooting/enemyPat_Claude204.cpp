// enemyPat_scarletOppressionNightmare.cpp
// 夢符「緋色の圧迫悪夢」（東方紺珠伝 Stage3 ボス ドレミー・スイート）風の弾幕
//
// 【仕組み】
//  ・自機の「まわり」に赤米弾（鱗弾・赤）のリングが出現し、自機の位置へ向かって狭まってくる。
//  ・リングの向きの基準は「ドレミーから見た自機狙いの方向」。
//  ・リングは自機位置を中心に毎ウェーブ複数枚（RINGS）重ねて作り、自機を追うように連続で生成する。
//  ・リング内の弾は、ドレミー側の角度から順に外側（下側）へ向かって時間差で出現する
//    （＝違う角度の弾が同時に来ない）。
//  ・E/N は展開が半周（ドレミー側のみ）、H/L は全周（下からも弾が来る）。
//  ・画面端では出現位置を画面内へクランプするため、弾の位置がずれる。
//    画面下端にいると、画面外（下側）に出現するはずの弾は出現せず消える。
//
// 【ファイル構成】
//  ShotRing()      : リング1枚ぶんの弾の出現と移動（patternFunc）
//  CreateRing()    : リング用のsEnemyShotSetを生成
//  EnemyPat_AppakuAkumu_Claude()  : 敵本体（ドレミー）の動きとウェーブ管理

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  調整パラメータ
// ============================================================
// 難易度 0:Easy 1:Normal 2:Hard 3:Lunatic（スペル名は H/L が「圧迫悪夢」）
static const int    SPELL_DIFFICULTY = 3;

// 難易度ごとのway数（1リングあたりの弾数）  E4, N8, H10, L12
static const int    SPELL_WAY_TABLE[4] = { 4, 8, 10, 12 };
// 難易度ごとの1ウェーブあたりのリング枚数
static const int    SPELL_RINGS_TABLE[4] = { 8, 10, 12, 14 };

static const int    SPELL_START_DELAY = 60;     // 開始してから最初のウェーブまでの待ち（フレーム）
static const int    SPELL_WAVE_PERIOD = 120+60;    // ウェーブの周期（フレーム）。リング生成総時間より長くすること
static const int    SPELL_RING_INTERVAL = 5;    // 1ウェーブ内でリングを生成する間隔（フレーム）
static const int    SPELL_SWEEP_FRAMES = 36;    // リング内で「ドレミー側→反対側」まで出現が遅れる最大フレーム数

static const double SPELL_RADIUS_BASE = 100.0*1.5;  // リングの半径
static const double SPELL_RADIUS_ADD = 10.0*1.5;    // 奇数枚目のリングに足す半径（内外交互にして格子状にする）

static const double SPELL_SPEED_MIN = 0.5;      // 出現直後の弾速（ゆっくり出てきて……）
static const double SPELL_SPEED_MAX = 1.9;      // 最終弾速（……加速して迫ってくる）
static const double SPELL_SPEED_ACCEL = 0.03;   // 1フレームあたりの加速量

static const double SPELL_SCREEN_W = 480.0;
static const double SPELL_SCREEN_H = 480.0;
static const double SPELL_EDGE_MARGIN = 6.0;    // 出現位置クランプ時に画面端から空ける距離
static const bool   SPELL_DROP_BELOW_SCREEN = true; // 画面下の外に出るはずの弾を出現させないか

// ============================================================
//  補助関数
// ============================================================
static double SpellClamp(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// E/N は半周、H/L は全周
static bool SpellIsFullCircle()
{
    return SPELL_DIFFICULTY >= 2;
}

// ============================================================
//  弾幕：圧迫リング1枚ぶん
//    pEnemyShotSet->x, y     : リングの中心（生成時の自機位置）
//    pEnemyShotSet->muki     : 生成時の「ドレミー→自機」の角度
//    pEnemyShotSet->kind     : リングの何枚目か（0始まり）
//    pEnemyShotSet->param_d[0] : リングの半径
// ============================================================
static void ShotRing(sEnemyShotSet* pEnemyShotSet)
{
    const int    way = SPELL_WAY_TABLE[SPELL_DIFFICULTY];
    const bool   full = SpellIsFullCircle();
    const double span = full ? 2.0 * DX_PI : DX_PI;  // リングが展開する角度の範囲
    const double step = span / way;
    const int    layer = pEnemyShotSet->kind;
    const double radius = pEnemyShotSet->param_d[0];
    const double dirToBoss = pEnemyShotSet->muki + DX_PI; // 自機→ドレミーの角度

    // ---- 弾の出現（角度ごとに時間差） ----
    for (int m = 0; m < way; m++) {
        // ドレミー側の方向からの角度のずれ。全周のときは奇数枚目を半ステップずらす
        double off = -span / 2.0 + (m + 0.5 + ((full && (layer & 1)) ? 0.5 : 0.0)) * step;
        off = atan2(sin(off), cos(off)); // -π〜π に正規化

        // ドレミー側ほど早く、反対側（下側）ほど遅く出現する
        int delay = (int)(fabs(off) / DX_PI * SPELL_SWEEP_FRAMES);
        if (pEnemyShotSet->count != delay) continue;

        double phi = dirToBoss + off; // 自機から見た出現方向
        double sx = pEnemyShotSet->x + radius * cos(phi);
        double sy = pEnemyShotSet->y + radius * sin(phi);

        // 画面下の外に出るはずの弾は出現しない（画面最下段にいると下からの弾が消える）
        if (SPELL_DROP_BELOW_SCREEN && sy > SPELL_SCREEN_H) continue;

        // 画面端では出現位置を画面内にずらす
        sx = SpellClamp(sx, SPELL_EDGE_MARGIN, SPELL_SCREEN_W - SPELL_EDGE_MARGIN);
        sy = SpellClamp(sy, SPELL_EDGE_MARGIN, SPELL_SCREEN_H - SPELL_EDGE_MARGIN);

        // 中心（生成時の自機位置）へ向かう
        double dx = pEnemyShotSet->x - sx;
        double dy = pEnemyShotSet->y - sy;
        double ang = (dx * dx + dy * dy < 1.0) ? (phi + DX_PI) : atan2(dy, dx);

        // 使える弾の種類: 小玉/中玉/大玉/銃弾/鱗弾/菱形弾/中楕円弾/短レーザー/カード弾
        // 米粒弾に相当する鱗弾の赤（色0）を使用する
        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = sx;
        pEnemyShot->y = sy;
        pEnemyShot->muki = ang;           // 米粒弾の向き＝進行方向
        pEnemyShot->speed = SPELL_SPEED_MIN;
        pEnemyShot->kind = img_enemyShotScale[0];

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    // 弾の出現と同時に軽い効果音（リング生成の最初のフレームだけ）
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);
    }

    // ---- 弾の移動（ゆっくり出現して加速しながら中心へ。通過後はそのまま画面外へ） ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        double spd = SPELL_SPEED_MIN + SPELL_SPEED_ACCEL * pShot->count; // pShot->count は自動で+1される
        if (spd > SPELL_SPEED_MAX) spd = SPELL_SPEED_MAX;
        pShot->speed = spd;

        pShot->x += spd * cos(pShot->muki);
        pShot->y += spd * sin(pShot->muki);

        pShot = pShot->next;
    }
}

// リング1枚を生成する（生成時の自機位置とドレミー→自機の角度を記録する）
static void CreateRing(int layer)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = ShotRing;
    pEnemyShotSet->x = player.x;
    pEnemyShotSet->y = player.y;
    pEnemyShotSet->muki = atan2(player.y - enemy.y, player.x - enemy.x);
    pEnemyShotSet->kind = layer;
    pEnemyShotSet->param_d[0] = SPELL_RADIUS_BASE + ((layer & 1) ? SPELL_RADIUS_ADD : 0.0);
    // 最後の弾が出現するまで ShotSet が消えないようにする
    pEnemyShotSet->alive = SPELL_SWEEP_FRAMES + 2;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_AppakuAkumu_Claude()
{
    static double targetX; // ウェーブの合間に移動する先のx座標

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 70.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        targetX = 240.0;
    }

    // 最初のウェーブの少し前に予告音
    if (count == SPELL_START_DELAY - 20) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }
    if (count < SPELL_START_DELAY) return;

    const int rings = SPELL_RINGS_TABLE[SPELL_DIFFICULTY];
    const int ringPhaseEnd = rings * SPELL_RING_INTERVAL;
    const int phase = (count - SPELL_START_DELAY) % SPELL_WAVE_PERIOD;

    if (phase < ringPhaseEnd) {
        // ウェーブ中：一定間隔でリングを自機の現在位置に重ねる
        if (phase % SPELL_RING_INTERVAL == 0) {
            CreateRing(phase / SPELL_RING_INTERVAL);
        }
    }
    else {
        // ウェーブの合間：次の位置へゆっくり移動
        if (phase == ringPhaseEnd) {
            targetX = 120.0 + GetRand(240); // 120〜360（リプレイ再現性あり）
        }
        enemy.x += (targetX - enemy.x) * 0.04;
    }

    // 次のウェーブの予告音
    if (SPELL_WAVE_PERIOD - phase == 20) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }
}