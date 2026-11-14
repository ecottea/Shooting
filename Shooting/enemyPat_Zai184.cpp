// ============================================================
//  enemyPat_tetris.cpp   /   void EnemyPat_Tetris_Zai()
//
//  弾幕シューティングのゲームエンジン上で「テトリス」を実装した敵ボス。
//  専用素材は無いので、枠・ブロック・ネクスト表示・落下予測のすべてを
//  敵弾で表現する。
//
//  【操作方法】key[] は直接見ず、自機の「移動方向」から入力を取得する。
//      自機を左へ移動            ... ピースを左へ 1 セル移動(長押しでリピート)
//      自機を右へ移動            ... ピースを右へ 1 セル移動(長押しでリピート)
//      自機を上へ移動(した瞬間)   ... ピースを回転
//      自機を下へ移動            ... ソフトドロップ(押している間だけ高速落下)
//      ※ 自機の移動は弾幕の回避も兼ねるため、「テトリス操作」と「回避」が
//        干渉する。ここがこのボスの妙味。
//
//  【ダメージ仕様】n ライン同時消しで 100 * n * (n + 1) / 2 ダメージ。
//      1ライン=100 / 2ライン=300 / 3ライン=600 / 4ライン(テトリス)=1000
//      ※ maxHp = hp = 1000 から変更しないこと、のため 4 ライン消しで撃破。
//      ※ ダメージはライン消しのみ。メインルーチンが自機ショットの命中で
//        HP を減らしても毎フレーム補正して無効化する。
//
//  【使用素材の選定】(enemyPat_sampleForAI.cpp の素材一覧より抜粋)
//      中玉(7x7)      ... ブロックのセルとネクスト表示。10px ピッチのマスに
//                         収まり、色違いで 7 種のピースを識別できる
//      大玉(20x20)    ... フィールドの枠。20px ピッチで並べた太い堤の壁。
//                         役目を終えた弾はこの壁の中へ紛れ込ませて駐車する
//      菱形弾(4.5x2.5) ... 落下予測(ゴースト)。小さいので実ブロックと区別できる
//      小玉(2.5x2.5)  ... 攻撃弾幕(拡散/環状/報復/天罰)。数を出す攻撃は全部小玉
//      鱗弾(4x3)      ... 「鱗の雨」攻撃
//      ※ 銃弾 / 中楕円弾 / 短レーザー は不使用(盤面表現と攻撃に不要なため)。
//        黒(7)も不使用(背景に溶けて視認できないため)。
//
//  【弾の色の割り当て】0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
//      I=シアン(3) O=黄(1) S=緑(2) Z=赤(0) J=青(4) L=橙(8) T=マゼンタ(5)
//      枠/ゴースト/環状弾幕=白(6)  拡散・報復の狙い弾=橙(8)/赤(0)  鱗の雨=緑(2)
//
//  【効果音】
//      sound_enemyCharge       ... ゲーム開始と天罰の予告音
//      sound_enemyShot_light   ... ピースの固定 / 鱗の雨
//      sound_enemyShot_medium  ... 拡散弾 / 1 ライン消し
//      sound_enemyShot_heavy   ... 環状弾 / 2〜3 ライン消し / 報復弾
//      sound_enemyShot_extreme ... 4 ライン消し / 天罰弾幕
//
//  【実装上の注意】
//   ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと、
//     画面外の弾の消去はメインルーチンの仕様に任せ、本ファイルでは行わない。
//   ・盤面描画用の弾は起動時に 241 発まとめて生成し、以後は削除せず毎フレーム
//     位置・種類を差し替える。未使用弾は下部の壁(大玉・白)の中に紛れ込ませる
//     ので、常に画面内にありメインルーチンに消されることもない。
//   ・GetRand(x) は 0 以上 x 以下の x+1 種を返す。バッグシャッフルや
//     弾幕の乱数はすべてその仕様に合わせて書いている。
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  定数
// ============================================================
static const int    FIELD_W = 10;        // フィールドの列数
static const int    FIELD_H = 20;        // フィールドの行数
static const double CELL = 10.0*2;      // 1 マスのピッチ(px)
static const double FX = 190.0-50;     // フィールド左上 X(幅 100px)
static const double FY = 75.0-20;      // フィールド左上 Y(高さ 200px)
static const double NEXT_X = 330.0+50;     // ネクスト表示の基準位置
static const double NEXT_Y = 88.0;

// 描画用弾の内訳(合計 241 発を一度だけ生成して使い回す)
static const int N_BOARD = FIELD_W * FIELD_H;   // 200: 盤面のセル
static const int N_PIECE = 4;                   // 落下中ピース
static const int N_GHOST = 4;                   // ゴースト(落下予測)
static const int N_NEXT = 4;                   // ネクスト表示
static const int N_SPARE = 4;                   // 予備(常時駐車)
static const int N_WALL = 25+20;                  // 枠(左右 10+10、下 5)
static const int N_RENDER = N_BOARD + N_PIECE + N_GHOST + N_NEXT + N_SPARE + N_WALL;

// 描画用弾の役割 ID(param_i[0] に保存)
enum {
    R_BOARD = 0,   // 盤面セル(param_i[1] = セル番号 r*10+c)
    R_PIECE,       // 落下中ピース(param_i[1] = セル 0..3)
    R_GHOST,       // ゴースト
    R_NEXT,        // ネクスト
    R_SPARE,       // 予備(常に駐車)
    R_WALL         // 枠(param_i[1] = 0..24)
};

// チューニング
static const int DAS = 14;  // 横移動リピート開始までのフレーム数
static const int ARR = 4;   // 横移動リピート間隔
static const int SOFT_INTERVAL = 3;   // ソフトドロップ間隔
static const int LOCK_DELAY = 24;  // 接地してから固定されるまでのフレーム数
static const int LOCK_RESET_MAX = 10;  // ロック猶予の延長上限(無限稼働防止)
static const int GRAVITY_BASE = 40;  // 自然落下間隔(消したライン数で加速)
static const int GRAVITY_MIN = 16;

// 自機の移動判定しきい値(1 フレームあたりの移動量 px)
static const double MOVE_TH = 0.4;
static const double WARP_TH = 60.0;    // リスポーン等のワープを除外するしきい値

// ============================================================
//  テトロミノ定義  [7種][4回転][4セル][x,y](ボックス内オフセット)
//  種類: 0:I 1:O 2:S 3:Z 4:J 5:L 6:T
// ============================================================
static const int PIECE[7][4][4][2] = {
    // 0: I
    { { { 0,1 },{ 1,1 },{ 2,1 },{ 3,1 } },
      { { 2,0 },{ 2,1 },{ 2,2 },{ 2,3 } },
      { { 0,2 },{ 1,2 },{ 2,2 },{ 3,2 } },
      { { 1,0 },{ 1,1 },{ 1,2 },{ 1,3 } } },
      // 1: O
      { { { 1,0 },{ 2,0 },{ 1,1 },{ 2,1 } },
        { { 1,0 },{ 2,0 },{ 1,1 },{ 2,1 } },
        { { 1,0 },{ 2,0 },{ 1,1 },{ 2,1 } },
        { { 1,0 },{ 2,0 },{ 1,1 },{ 2,1 } } },
        // 2: S
        { { { 1,0 },{ 2,0 },{ 0,1 },{ 1,1 } },
          { { 1,0 },{ 1,1 },{ 2,1 },{ 2,2 } },
          { { 1,1 },{ 2,1 },{ 0,2 },{ 1,2 } },
          { { 0,0 },{ 0,1 },{ 1,1 },{ 1,2 } } },
          // 3: Z
          { { { 0,0 },{ 1,0 },{ 1,1 },{ 2,1 } },
            { { 2,0 },{ 1,1 },{ 2,1 },{ 1,2 } },
            { { 0,1 },{ 1,1 },{ 1,2 },{ 2,2 } },
            { { 1,0 },{ 0,1 },{ 1,1 },{ 0,2 } } },
            // 4: J
            { { { 0,0 },{ 0,1 },{ 1,1 },{ 2,1 } },
              { { 1,0 },{ 2,0 },{ 1,1 },{ 1,2 } },
              { { 0,1 },{ 1,1 },{ 2,1 },{ 2,2 } },
              { { 1,0 },{ 1,1 },{ 0,2 },{ 1,2 } } },
              // 5: L
              { { { 2,0 },{ 0,1 },{ 1,1 },{ 2,1 } },
                { { 1,0 },{ 1,1 },{ 1,2 },{ 2,2 } },
                { { 0,1 },{ 1,1 },{ 2,1 },{ 0,2 } },
                { { 0,0 },{ 1,0 },{ 1,1 },{ 1,2 } } },
                // 6: T
                { { { 1,0 },{ 0,1 },{ 1,1 },{ 2,1 } },
                  { { 1,0 },{ 1,1 },{ 2,1 },{ 1,2 } },
                  { { 0,1 },{ 1,1 },{ 2,1 },{ 1,2 } },
                  { { 1,0 },{ 0,1 },{ 1,1 },{ 1,2 } } }
};

// ピースの色(弾の色インデックス)
static const int PIECE_COLOR[7] = { 3, 1, 2, 0, 4, 8, 5 };  // I,O,S,Z,J,L,T
static const int COL_WALL = 6;   // 枠・駐車弾: 白
static const int COL_GHOST = 6;   // ゴースト: 白(菱形弾)

// ============================================================
//  状態
// ============================================================
static int  board[FIELD_H][FIELD_W];   // -1:空 / 0..8:色
static int  curKind = 0, curRot = 0, curX = 3, curY = -1;
static int  nextKind = 0;
static int  bag[7], bagPos = 7;        // 7 種 1 set のバッグシャッフル
static int  gravTimer = 0, lockTimer = 0, lockResets = 0;
static int  linesCleared = 0;
static bool tetrisRunning = false;
static int  expectedHp = 1000;         // ライン消し以外の HP 変動を打ち消す基準

// 自機の移動方向から取得した入力
static double prevPx = 240.0, prevPy = 440.0;
static int    inL = 0, inR = 0, inU = 0, inD = 0;   // 前フレームの移動状態
static int    dasL = 0, dasR = 0, softCnt = 0;      // リピート用カウンタ

// 描画用弾セット(常設)
static sEnemyShotSet* pRenderSet = nullptr;

// ============================================================
//  汎用ヘルパ
// ============================================================

// 効果音再生(鳴りっぱなし対策はサンプルと同じ手順)
static void PlaySnd(int snd)
{
    if (CheckSoundMem(snd)) StopSoundMem(snd);
    PlaySoundMem(snd, DX_PLAYTYPE_BACK);
}

// 弾を 1 発生成してショットセットの末尾に連結する(生成のみ。消去はメインルーチン)
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y, double muki, double speed, int kind)
{
    sEnemyShot* p = new sEnemyShot;
    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// 保持している弾をすべて直進させる(サンプルの移動処理と同じ)
static void MoveShotsStraight(sEnemyShotSet* pSet)
{
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
//  攻撃弾幕パターン(生成フラグは count ではなく param_i[15] で管理。
//  count のインクリメントはメインルーチン仕様のため、初回判定を
//  count の値に依存させないようにする)
// ============================================================

// 自機めがけた拡散弾(param_i[0]=弾数, param_d[0]=基本速度)
static void ShotAimedSpread(sEnemyShotSet* pSet)
{
    if (pSet->param_i[15] == 0) {
        pSet->param_i[15] = 1;
        PlaySnd(sound_enemyShot_medium);
        int    n = (pSet->param_i[0] > 0) ? pSet->param_i[0] : 5;
        double sp = (pSet->param_d[0] > 0.0) ? pSet->param_d[0] : 3.0;
        for (int i = 0; i < n; i++) {
            double a = pSet->muki + (i - (n - 1) * 0.5) * (12.0 * DX_PI / 180.0);
            AddShot(pSet, pSet->x, pSet->y, a, sp + GetRand(60) / 100.0, img_enemyShotSmallBall[8]);
        }
    }
    MoveShotsStraight(pSet);
}

// 環状弾(param_i[0]=弾数, param_d[0]=速度, param_i[1]=色)
static void ShotRing(sEnemyShotSet* pSet)
{
    if (pSet->param_i[15] == 0) {
        pSet->param_i[15] = 1;
        PlaySnd(sound_enemyShot_heavy);
        int    n = (pSet->param_i[0] > 0) ? pSet->param_i[0] : 20;
        double sp = (pSet->param_d[0] > 0.0) ? pSet->param_d[0] : 2.3;
        int    col = (pSet->param_i[1] >= 0 && pSet->param_i[1] <= 8) ? pSet->param_i[1] : 6;
        double off = GetRand(359) * (2.0 * DX_PI) / 360.0;   // GetRand(359): 0..359
        for (int i = 0; i < n; i++) {
            double a = off + i * (2.0 * DX_PI) / n;
            AddShot(pSet, pSet->x, pSet->y, a, sp, img_enemyShotSmallBall[col]);
        }
    }
    MoveShotsStraight(pSet);
}

// 画面上部からの鱗の雨(param_i[0]=弾数)
static void ShotRain(sEnemyShotSet* pSet)
{
    if (pSet->param_i[15] == 0) {
        pSet->param_i[15] = 1;
        PlaySnd(sound_enemyShot_light);
        int n = (pSet->param_i[0] > 0) ? pSet->param_i[0] : 12;
        for (int i = 0; i < n; i++) {
            // マージン(20px)で消されないよう、出現位置は画面のすぐ外側まで
            double x = 15.0 + GetRand(449);                    // 15..464
            double y = -8.0 - GetRand(7);                      // -8..-15
            double a = DX_PI / 2.0 + (GetRand(40) - 20) * (DX_PI / 180.0);
            double sp = 2.0 + GetRand(150) / 100.0;
            AddShot(pSet, x, y, a, sp, img_enemyShotScale[(i % 2) ? 2 : 3]);
        }
    }
    MoveShotsStraight(pSet);
}

// ライン消しへの報復弾(param_i[0]=消したライン数)。フィールド中央から噴き出す
static void ShotRevenge(sEnemyShotSet* pSet)
{
    if (pSet->param_i[15] == 0) {
        pSet->param_i[15] = 1;
        PlaySnd(pSet->param_i[0] >= 3 ? sound_enemyShot_extreme : sound_enemyShot_heavy);
        int    n = (pSet->param_i[0] > 0) ? pSet->param_i[0] : 1;
        int    ring = 10 + 5 * n;
        double sp = 2.0 + 0.25 * n;
        double off = GetRand(359) * (2.0 * DX_PI) / 360.0;
        for (int i = 0; i < ring; i++) {
            double a = off + i * (2.0 * DX_PI) / ring;
            AddShot(pSet, pSet->x, pSet->y, a, sp, img_enemyShotSmallBall[6]);
        }
        // 狙い弾も追加
        double aim = atan2(player.y - pSet->y, player.x - pSet->x);
        for (int i = 0; i < 2 * n; i++) {
            double a = aim + (i - (2 * n - 1) * 0.5) * (8.0 * DX_PI / 180.0);
            AddShot(pSet, pSet->x, pSet->y, a, 3.6, img_enemyShotSmallBall[0]);
        }
    }
    MoveShotsStraight(pSet);
}

// テトリス積み切り(ゲームオーバー)の天罰弾幕: 二重環
static void ShotPunish(sEnemyShotSet* pSet)
{
    if (pSet->param_i[15] == 0) {
        pSet->param_i[15] = 1;
        PlaySnd(sound_enemyShot_extreme);
        double off = GetRand(359) * (2.0 * DX_PI) / 360.0;
        for (int i = 0; i < 30; i++) {
            double a = off + i * (2.0 * DX_PI) / 30.0;
            AddShot(pSet, pSet->x, pSet->y, a, 2.0, img_enemyShotSmallBall[6]);
        }
        for (int i = 0; i < 30; i++) {
            double a = off + (i + 0.5) * (2.0 * DX_PI) / 30.0;
            AddShot(pSet, pSet->x, pSet->y, a, 3.2, img_enemyShotSmallBall[0]);
        }
    }
    MoveShotsStraight(pSet);
}

// ショットセットを 1 個生成して連結する(サンプルと同じ手順)
static sEnemyShotSet* SpawnShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = 0;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// ============================================================
//  テトリスコア
// ============================================================

// セルが空いているか(盤外は壁。ただし上部は自由)
static bool CellFree(int c, int r)
{
    if (c < 0 || c >= FIELD_W || r >= FIELD_H) return false;
    if (r < 0) return true;
    return board[r][c] < 0;
}

// ピースがその位置に置けるか
static bool PieceFits(int kind, int rot, int px, int py)
{
    for (int k = 0; k < 4; k++) {
        int c = px + PIECE[kind][rot][k][0];
        int r = py + PIECE[kind][rot][k][1];
        if (!CellFree(c, r)) return false;
    }
    return true;
}

// 落下予測 Y
static int DropY()
{
    int gy = curY;
    while (PieceFits(curKind, curRot, curX, gy + 1)) gy++;
    return gy;
}

// 7 種バッグシャッフル(Fisher-Yates。GetRand(i) は 0..i の i+1 種なので
// i をそのまま渡してよい)
static void RefillBag()
{
    for (int i = 0; i < 7; i++) bag[i] = i;
    for (int i = 6; i >= 1; i--) {
        int j = GetRand(i);
        int t = bag[i]; bag[i] = bag[j]; bag[j] = t;
    }
    bagPos = 0;
}

static int PullBag()
{
    if (bagPos >= 7) RefillBag();
    return bag[bagPos++];
}

// 積み切り(盤面リセット + 天罰弾幕)
static void TetrisGameOver()
{
    for (int r = 0; r < FIELD_H; r++)
        for (int c = 0; c < FIELD_W; c++) board[r][c] = -1;
    PlaySnd(sound_enemyCharge);          // 予告音
    PlaySnd(sound_enemyShot_extreme);
    SpawnShotSet(ShotPunish, enemy.x, enemy.y + 16.0, 0.0);
}

// 新しいピースを出す(出現位置が塞がっていたら積み切り)
static void SpawnPiece()
{
    curKind = nextKind;
    nextKind = PullBag();
    curRot = 0;
    curX = 3;
    curY = -1;
    gravTimer = 0;
    lockTimer = 0;
    lockResets = 0;
    if (!PieceFits(curKind, curRot, curX, curY)) TetrisGameOver();
}

// 揃った行を消して詰める。戻り値は消したライン数
static int ClearLines()
{
    int n = 0;
    int w = FIELD_H - 1;
    for (int r = FIELD_H - 1; r >= 0; r--) {
        bool full = true;
        for (int c = 0; c < FIELD_W; c++) {
            if (board[r][c] < 0) { full = false; break; }
        }
        if (!full) {
            if (w != r) {
                for (int c = 0; c < FIELD_W; c++) board[w][c] = board[r][c];
            }
            w--;
        }
        else {
            n++;
        }
    }
    for (int r = w; r >= 0; r--)
        for (int c = 0; c < FIELD_W; c++) board[r][c] = -1;
    return n;
}

// ボスへダメージ: 100 * n * (n + 1) / 2
static void DamageBoss(int n)
{
    int dmg = 100 * n * (n + 1) / 2;   // 1:100 / 2:300 / 3:600 / 4:1000
    enemy.hp -= dmg;
    if (enemy.hp < 0) enemy.hp = 0;
    expectedHp = enemy.hp;
    linesCleared += n;

    if (n >= 4)     PlaySnd(sound_enemyShot_extreme);
    else if (n >= 2) PlaySnd(sound_enemyShot_heavy);
    else            PlaySnd(sound_enemyShot_medium);

    // 報復弾幕(フィールド中央から)
    sEnemyShotSet* p = SpawnShotSet(ShotRevenge, FX + FIELD_W * CELL * 0.5, FY + FIELD_H * CELL * 0.5, 0.0);
    if (p) p->param_i[0] = n;

    if (enemy.hp <= 0) tetrisRunning = false;   // 撃破: フィールドを解散させる
}

// ピースを盤面に固定し、ライン消し判定へ
static void LockPiece()
{
    bool above = false;
    for (int k = 0; k < 4; k++) {
        int c = curX + PIECE[curKind][curRot][k][0];
        int r = curY + PIECE[curKind][curRot][k][1];
        if (r < 0) { above = true; continue; }   // 盤面上部にはみ出したまま固定
        board[r][c] = PIECE_COLOR[curKind];
    }
    PlaySnd(sound_enemyShot_light);

    if (above) {
        TetrisGameOver();
        SpawnPiece();
        return;
    }

    int n = ClearLines();
    if (n > 0) DamageBoss(n);
    SpawnPiece();
}

// 左右移動(接地中の移動はロック猶予をリセット、ただし上限あり)
static void MoveH(int dir)
{
    if (PieceFits(curKind, curRot, curX + dir, curY)) {
        curX += dir;
        if (!PieceFits(curKind, curRot, curX, curY + 1) && lockResets < LOCK_RESET_MAX) {
            lockTimer = 0;
            lockResets++;
        }
    }
}

// 回転(壁キック: その場/左右/上/左右 2 マスを順に試す)
static void Rotate()
{
    static const int KICK[6][2] = { { 0,0 },{ -1,0 },{ 1,0 },{ 0,-1 },{ -2,0 },{ 2,0 } };
    int nr = (curRot + 1) % 4;
    for (int i = 0; i < 6; i++) {
        int kx = curX + KICK[i][0];
        int ky = curY + KICK[i][1];
        if (PieceFits(curKind, nr, kx, ky)) {
            curRot = nr;
            curX = kx;
            curY = ky;
            if (!PieceFits(curKind, curRot, curX, curY + 1) && lockResets < LOCK_RESET_MAX) {
                lockTimer = 0;
                lockResets++;
            }
            return;
        }
    }
}

// ソフトドロップ
static void SoftDrop()
{
    if (PieceFits(curKind, curRot, curX, curY + 1)) {
        curY++;
        gravTimer = 0;
        lockResets = 0;
    }
}

// 自然落下とロック
static void StepGravity()
{
    if (PieceFits(curKind, curRot, curX, curY + 1)) {
        lockTimer = 0;
        int g = GRAVITY_BASE - linesCleared;
        if (g < GRAVITY_MIN) g = GRAVITY_MIN;
        gravTimer++;
        if (gravTimer >= g) {
            gravTimer = 0;
            curY++;
            lockResets = 0;
        }
    }
    else {
        gravTimer = 0;
        lockTimer++;
        if (lockTimer >= LOCK_DELAY) LockPiece();
    }
}

// ============================================================
//  描画(すべて敵弾で表現)
// ============================================================

// 未使用弾を下部の壁(白の大玉)の中へ紛れ込ませる。
// 大玉は 20px ピッチで並べているので、同種同色の弾を重ねても見分けがつかない。
static void ParkShot(sEnemyShot* p)
{
    p->x = FX + (p->param_i[2] % FIELD_W) * CELL + CELL * 0.5;
    p->y = FY + FIELD_H * CELL + 10.0;
    p->kind = img_enemyShotSmallBall[COL_WALL];
}

// 盤面描画用の常設ショットセット。弾は最初の呼び出しで 241 発まとめて生成し、
// 以後は削除せず毎フレーム役割ごとに位置・種類を差し替える。
static void EnemyPat_TetrisRender(sEnemyShotSet* pSet)
{
    if (pSet->pEnemyShotHead->next == pSet->pEnemyShotHead) {
        // 弾が 1 発も無い = 初回呼び出し。241 発生成して今フレームは終了
        for (int i = 0; i < N_RENDER; i++) {
            int role, idx;
            if (i < N_BOARD) { role = R_BOARD; idx = i; }
            else if (i < N_BOARD + N_PIECE) { role = R_PIECE; idx = i - N_BOARD; }
            else if (i < N_BOARD + N_PIECE + N_GHOST) { role = R_GHOST; idx = i - N_BOARD - N_PIECE; }
            else if (i < N_BOARD + N_PIECE + N_GHOST + N_NEXT) { role = R_NEXT; idx = i - N_BOARD - N_PIECE - N_GHOST; }
            else if (i < N_BOARD + N_PIECE + N_GHOST + N_NEXT + N_SPARE) { role = R_SPARE; idx = i - N_BOARD - N_PIECE - N_GHOST - N_NEXT; }
            else { role = R_WALL; idx = i - N_BOARD - N_PIECE - N_GHOST - N_NEXT - N_SPARE; }

            sEnemyShot* p = AddShot(pSet,
                FX + (i % FIELD_W) * CELL + CELL * 0.5,
                FY + FIELD_H * CELL + 10.0,
                0.0, 0.0, img_enemyShotSmallBall[COL_WALL]);
            p->param_i[0] = role;   // 役割
            p->param_i[1] = idx;    // 役割内の番号
            p->param_i[2] = i;      // 生成通し番号(駐車位置の分散に使用)
        }
        return;
    }

    // 撃破後はすべて駐車してフィールドを解散させる
    if (!tetrisRunning) {
        sEnemyShot* p = pSet->pEnemyShotHead->next;
        while (p != pSet->pEnemyShotHead) { ParkShot(p); p = p->next; }
        return;
    }

    // ゴースト位置とネクスト表示の正規化オフセットを先に計算
    int gy = DropY();
    int nMinX = 8, nMinY = 8;
    for (int k = 0; k < 4; k++) {
        if (PIECE[nextKind][0][k][0] < nMinX) nMinX = PIECE[nextKind][0][k][0];
        if (PIECE[nextKind][0][k][1] < nMinY) nMinY = PIECE[nextKind][0][k][1];
    }

    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        switch (p->param_i[0]) {
        case R_BOARD:   // 盤面: 空きマスは壁へ駐車
        {
            int idx = p->param_i[1];
            int r = idx / FIELD_W;
            int c = idx % FIELD_W;
            if (board[r][c] >= 0) {
                p->x = FX + c * CELL + CELL * 0.5;
                p->y = FY + r * CELL + CELL * 0.5;
                p->kind = img_enemyShotMediumBall[board[r][c]];
            }
            else {
                ParkShot(p);
            }
            break;
        }
        case R_PIECE:   // 落下中ピース(盤面上部のはみ出しもそのまま表示)
        {
            int k = p->param_i[1];
            int c = curX + PIECE[curKind][curRot][k][0];
            int r = curY + PIECE[curKind][curRot][k][1];
            p->x = FX + c * CELL + CELL * 0.5;
            p->y = FY + r * CELL + CELL * 0.5;
            p->kind = img_enemyShotMediumBall[PIECE_COLOR[curKind]];
            break;
        }
        case R_GHOST:   // ゴースト: 白い菱形弾。予測位置が現在位置なら駐車
        {
            int k = p->param_i[1];
            if (gy <= curY) { ParkShot(p); break; }
            int c = curX + PIECE[curKind][curRot][k][0];
            int r = gy + PIECE[curKind][curRot][k][1];
            if (r < 0) { ParkShot(p); break; }
            p->x = FX + c * CELL + CELL * 0.5;
            p->y = FY + r * CELL + CELL * 0.5;
            p->kind = img_enemyShotDiamond[COL_GHOST];
            break;
        }
        case R_NEXT:    // ネクスト表示
        {
            int k = p->param_i[1];
            p->x = NEXT_X + (PIECE[nextKind][0][k][0] - nMinX) * CELL + CELL * 0.5;
            p->y = NEXT_Y + (PIECE[nextKind][0][k][1] - nMinY) * CELL + CELL * 0.5;
            p->kind = img_enemyShotMediumBall[PIECE_COLOR[nextKind]];
            break;
        }
        case R_SPARE:   // 予備: 常に駐車
            ParkShot(p);
            break;
        case R_WALL:    // 枠: 大玉(白)を 20px ピッチで並べる
        {
            int idx = p->param_i[1];
            if (idx < 10+10) {            // 左壁
                p->x = FX - 10.0;
                p->y = FY + idx * 20.0 + 10.0;
            }
            else if (idx < 20+20) {       // 右壁
                p->x = FX + FIELD_W * CELL + 10.0;
                p->y = FY + (idx - 10-10) * 20.0 + 10.0;
            }
            else {                     // 底
                p->x = FX + (idx - 20-20) * 20.0 + 10.0;
                p->y = FY + FIELD_H * CELL + 10.0;
            }
            p->kind = img_enemyShotSmallBall[COL_WALL];
            break;
        }
        default:
            ParkShot(p);
            break;
        }
        p = p->next;
    }
}

// 描画用ショットセットの生成(alive を大きくして常設にする)
static sEnemyShotSet* MakeRenderSet()
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = EnemyPat_TetrisRender;
    pEnemyShotSet->x = 0.0;
    pEnemyShotSet->y = 0.0;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = 0;
    pEnemyShotSet->alive = 99999999;   // 常設: メインルーチンに消させない

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
    return pEnemyShotSet;
}

// テトリス状態の初期化(リプレイやリトライで count が 1 に戻ったときも通る)
static void InitTetris()
{
    for (int r = 0; r < FIELD_H; r++)
        for (int c = 0; c < FIELD_W; c++) board[r][c] = -1;

    bagPos = 7;               // 最初の PullBag でシャッフルさせる
    nextKind = PullBag();
    curKind = 0; curRot = 0; curX = 3; curY = -1;
    gravTimer = 0; lockTimer = 0; lockResets = 0;
    linesCleared = 0;

    inL = 0; inR = 0; inU = 0; inD = 0;
    dasL = 0; dasR = 0; softCnt = 0;
    prevPx = player.x;        // 初フレームの入力誤爆防止
    prevPy = player.y;

    expectedHp = 1000;
    tetrisRunning = true;

    SpawnPiece();
    pRenderSet = MakeRenderSet();
}

// ============================================================
//  敵本体
// ============================================================
void EnemyPat_Tetris_Zai() // AI が作成する場合、名前は void EnemyPat_Tetris_Zai() にすること。
{
    static int atkTimer;
    static int atkSeq;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 1000; // 1000から変更しないこと
        atkTimer = 180;                // 最初の弾幕までの猶予
        atkSeq = 0;
        InitTetris();
        PlaySnd(sound_enemyCharge);    // 開始の予告音
        return;
    }

    // --- ダメージはライン消しのみに限定する -----------------
    // メインルーチンが自機ショットの命中で HP を減らした場合、
    // 基準値(expectedHp)へ毎フレーム巻き戻して無効化する。
    // (こちらのダメージは DamageBoss 内で expectedHp を更新済み)
    if (enemy.hp > expectedHp) {
        expectedHp = enemy.hp;
    }
    else if (enemy.hp < expectedHp) {
        enemy.hp = expectedHp;
    }
    if (enemy.hp <= 0) {
        tetrisRunning = false;   // 撃破された: 描画弾を解散させるだけ
        return;
    }

    // --- ボスの動き(フィールドの上をゆっくり揺れる) ---------
    enemy.x = 240.0 + sin(count * 0.02) * 60.0;
    enemy.y = 40.0;

    // --- 自機の移動方向からテトリス入力を取得 ----------------
    // key[] は直接見ない。フレーム間の自機位置の差分から
    // 「どの方向へ移動しているか」だけを読む。
    double dx = player.x - prevPx;
    double dy = player.y - prevPy;
    prevPx = player.x;
    prevPy = player.y;

    int tL = 0, tR = 0, tU = 0, tD = 0;
    if (fabs(dx) < WARP_TH && fabs(dy) < WARP_TH) {   // ワープは無視
        if (fabs(dx) >= MOVE_TH) {                    // 横移動を優先
            if (dx < 0) tL = 1; else tR = 1;
        }
        else if (fabs(dy) >= MOVE_TH) {
            if (dy > 0) tD = 1; else tU = 1;          // 下方向が +Y
        }
    }

    if (tetrisRunning && pRenderSet != nullptr) {
        // 左右: 押し始めに 1 マス、長押しで DAS リピート
        if (tL && !inL) { MoveH(-1); dasL = 0; }
        if (tR && !inR) { MoveH(+1); dasR = 0; }
        if (tL) { dasL++; if (dasL > DAS && (dasL - DAS) % ARR == 0) MoveH(-1); }
        if (tR) { dasR++; if (dasR > DAS && (dasR - DAS) % ARR == 0) MoveH(+1); }
        inL = tL;
        inR = tR;

        // 上: 上へ移動した瞬間に回転
        if (tU && !inU) Rotate();
        inU = tU;

        // 下: 押している間ソフトドロップ
        if (tD && !inD) { SoftDrop(); softCnt = 0; }
        else if (tD) {
            softCnt++;
            if (softCnt >= SOFT_INTERVAL) { SoftDrop(); softCnt = 0; }
        }
        inD = tD;

        // 自然落下とロック
        StepGravity();
    }

    // --- 弾幕攻撃(消したラインが増えると間隔が短くなる) ----
    if (tetrisRunning && --atkTimer <= 0) {
        int interval = 100 - linesCleared * 2;
        if (interval < 50) interval = 50;
        atkTimer = interval + GetRand(30);            // GetRand(30): 0..30
        double sx = enemy.x;
        double sy = enemy.y + 16.0;
        double aim = atan2(player.y - sy, player.x - sx);
        switch (atkSeq % 3) {
        case 0: {
            sEnemyShotSet* p = SpawnShotSet(ShotAimedSpread, sx, sy, aim);
            if (p) { p->param_i[0] = 5; p->param_d[0] = 3.0; }
            break;
        }
        case 1: {
            sEnemyShotSet* p = SpawnShotSet(ShotRing, sx, sy, 0.0);
            if (p) { p->param_i[0] = 24; p->param_d[0] = 2.3; p->param_i[1] = 6; }
            break;
        }
        case 2: {
            sEnemyShotSet* p = SpawnShotSet(ShotRain, 0.0, 0.0, 0.0);
            if (p) p->param_i[0] = 14;
            break;
        }
        }
        atkSeq++;
    }
}