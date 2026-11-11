#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 弾幕：インペリッシャブルシューティング風（東方永夜抄 Ex）
//
// 基本パターン（1つの sEnemyShotSet が 1つの弾の輪を担当）：
//   1. 高速な菱形弾の160way全方位弾を撃ち、等加速度で減速して半径Rで停止させる
//      （このとき margin = 240.0 にして、画面外にはみ出す弾が自動消去されないようにする）
//   2. 1秒（60フレーム）待機
//   3. f(i) := 25 * abs(i % 16 - 8)
//   4. 2秒（120フレーム）かけて i 番目の弾の半径を R + f(i) にする
//      （弾速は0から始めて徐々に加速し、R + f(i) で停止する）
//   5. 2秒（120フレーム）かけて全ての弾の半径を R に戻す
//      （弾速は0から始めて徐々に加速し、R で停止する）
//   6. 0.5秒（30フレーム）待機
//   7. 全ての弾の弾速を高速にして全方位へ放出
//
// 基本パターンは、全方位弾の中心(X,Y)・半径R・基準角度・直前の基本パターンとの
// 時間間隔を変えながら繰り返し撃つ。
//
// 【ランダム性について】
//   本パターンは GetRand 等の乱数を一切使用しない。中心・半径・間隔・基準角度は
//   すべて下記の固定ルーチン表で決まり、プレイヤー位置にも依存しないため、
//   弾幕は常に完全に同じ手順で展開する（リプレイのseed値にも依存しない）。
//   そのうえで「詰み（回避不可能な局面）」が起きないよう、
//   ・輪の中心は画面上半分を中心とした8か所の固定座標を巡回させ、画面の下側に
//     常時逃げ込める領域を残す
//   ・「直前の輪の近くに短い間隔で撃つ」局面と「遠くへ長い間隔で撃つ」局面を
//     交互に織り交ぜ、避け方が単調にならないようにする
//   ・放出波（高速弾の環）が画面内に存在する時間は約40フレームに対し、放出と
//     放出の間は最低でも約114フレーム空けてあるため、高速弾の波が2つ同時に
//     画面内で交差することはない
//   ・基準角度は1輪ごとに黄金角（約137.5°）ずつずれ、輪・花弁の並びが揃わない
//     ようにしてある
//
// pEnemyShotSet->param_d[0] : 停止半径 R
// pEnemyShotSet->param_i[0] : 撃ち出し～停止までのフレーム数 t1（Rと初速から決まる）
// pEnemyShot->param_i[0]    : 全方位弾の番号 i（0～159）
// pEnemyShot->param_d[2]    : f(i)
//
// 注意：count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
// 画面外の弾の消去はメインルーチンが行うため、ここでは行わない。
// ============================================================

// 基本パターン：菱形弾160wayの輪
static void ShotImperishableRing(sEnemyShotSet* pEnemyShotSet)
{
    static const int    N_WAY = 160;   // 全方位弾のway数
    static const double V_FIRE = 14.0;  // 撃ち出し時の弾速（1.）
    static const double V_SHOT = 12.0;  // 放出時の弾速（7.）

    sEnemyShot* pShot;
    int    c = pEnemyShotSet->count;
    double R = pEnemyShotSet->param_d[0];

    if (c == 0) {
        // ---- 1. 高速な菱形の160way全方位弾 ----
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 等加速度減速でちょうど半径Rで止まるよう、フレーム数t1と初速v0を確定させる
        // （停止までの距離 = v0 * t1 / 2 = R となるようにする）
        int t1 = (int)(2.0 * R / V_FIRE + 0.5);
        if (t1 < 8) t1 = 8;
        pEnemyShotSet->param_i[0] = t1;

        for (int i = 0; i < N_WAY; i++) {
            pShot = new sEnemyShot;

            pShot->margin = 240.0;  // 指定：画面外判定で消えないようにする
            pShot->muki = pEnemyShotSet->muki + (double)i * (2.0 * DX_PI / N_WAY);
            pShot->speed = 2.0 * R / t1;
            pShot->x = pEnemyShotSet->x;
            pShot->y = pEnemyShotSet->y;
            pShot->kind = img_enemyShotDiamond[5];  // マゼンタの菱形弾
            pShot->param_i[0] = i;
            pShot->param_d[2] = 25.0 * abs(i % 16 - 8);  // f(i)

            pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
            pEnemyShotSet->pEnemyShotHead->prev = pShot;
        }
    }

    int t1 = pEnemyShotSet->param_i[0];

    if (c == t1 + 60) {
        // ---- 4. 花弁の展開開始：予告音（放出が近いことを知らせる） ----
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }
    if (c == t1 + 330) {
        // ---- 7. 全ての弾の弾速を高速にする ----
        if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->speed = V_SHOT;
            pShot = pShot->next;
        }
    }

    // ---- 弾の移動 ----
    // 半径は set->count から毎フレーム解析的に求めるので誤差が蓄積しない。
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (c >= t1 + 330) {
            // 7. 放出後は等速直線運動（画面外消去はメインルーチンに任せる）
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else {
            double f = pShot->param_d[2];
            double r, v;
            if (c < t1) {
                // 1. 撃ち出し → 等加速度減速 → 半径Rで停止
                double t = (double)c;
                double v0 = 2.0 * R / t1;
                double a = v0 / t1;
                r = v0 * t - 0.5 * a * t * t;
                v = v0 - a * t;
            }
            else if (c < t1 + 60) {
                // 2. 1秒待機
                r = R;
                v = 0.0;
            }
            else if (c < t1 + 180) {
                // 4. 2秒かけて R → R + f(i)（弾速0から加速し、R+f(i)で停止）
                double t = (double)(c - (t1 + 60));
                double a = f / 3600.0;  // 0.5 * a * 60^2 = f/2 となる加速度
                if (t <= 60.0) {
                    r = R + 0.5 * a * t * t;
                    v = a * t;
                }
                else {
                    double u = t - 60.0;
                    r = R + f * 0.5 + (f / 60.0) * u - 0.5 * a * u * u;
                    v = f / 60.0 - a * u;
                }
            }
            else if (c < t1 + 300) {
                // 5. 2秒かけて R + f(i) → R（弾速0から加速し、Rで停止）
                double t = (double)(c - (t1 + 180));
                double a = f / 3600.0;
                if (t <= 60.0) {
                    r = R + f - 0.5 * a * t * t;
                    v = -a * t;
                }
                else {
                    double u = t - 60.0;
                    r = R + f * 0.5 - (f / 60.0) * u + 0.5 * a * u * u;
                    v = -f / 60.0 + a * u;
                }
            }
            else {
                // 6. 0.5秒待機
                r = R;
                v = 0.0;
            }
            pShot->speed = v;
            pShot->x = pEnemyShotSet->x + r * cos(pShot->muki);
            pShot->y = pEnemyShotSet->y + r * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体のパターン
// 固定ルーチン表に従って基本パターンを繰り返し撃つ。
// ============================================================
void EnemyPat_ImperishableShooting_Zai()
{
    // 固定ルーチン表：輪の中心(X,Y)・停止半径R・次の基本パターンまでの間隔(フレーム)
    // 中心は「花弁の先端（半径 R + 200）が画面外マージン240pxの内側に収まる」
    // 範囲（X,Y ∈ [R-36, 516-R]）から選んである。8か所で1ルーチン（1440フレーム）。
    static const struct {
        double x, y;   // 輪の中心
        double R;      // 停止半径
        int interval;  // 次の基本パターンまでの間隔
    } ringTable[] = {
        { 240.0, 140.0, 140.0, 190 },  // 上中央
        { 245.0, 195.0, 115.0, 110 },  // 直前の輪の近く・短めの間隔
        { 130.0, 240.0, 140.0, 250 },  // 左へ遠く・長めの間隔
        { 350.0, 240.0, 140.0, 250 },  // 右へ遠く・長めの間隔
        { 345.0, 180.0, 115.0, 110 },  // 直前の輪の近く・短めの間隔
        { 240.0, 250.0, 150.0, 260 },  // 中央・大きい輪・長めの間隔
        { 140.0, 150.0, 120.0, 130 },  // 左上
        { 340.0, 150.0, 120.0, 140+150 },  // 右上
    };
    static const int N_RING = (int)(sizeof(ringTable) / sizeof(ringTable[0]));

    static int nextFire;      // 次に基本パターンを撃つフレーム
    static int ringIndex;     // 次に撃つ輪のルーチン表番号
    static double baseAngle;  // 基準角度

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        nextFire = count + 40;
        ringIndex = 0;
        baseAngle = 0.0;
    }
    else {
        // ボスは固定軌道（サイン波）をゆっくり漂う。ランダム要素なし。
        enemy.x = 240.0 + 100.0 * sin(2.0 * DX_PI * (count - 1) / 480.0);
        enemy.y = 60.0 - 20.0 * cos(2.0 * DX_PI * (count - 1) / 240.0);
    }

    if (count < nextFire) return;

    // 固定ルーチンに従って基本パターンを撃つ
    double R = ringTable[ringIndex].R;
    double cx = ringTable[ringIndex].x;
    double cy = ringTable[ringIndex].y;
    int    interval = ringTable[ringIndex].interval;
    int    kind = ringIndex;
    ringIndex = (ringIndex + 1) % N_RING;

    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = ShotImperishableRing;
    pEnemyShotSet->x = cx;
    pEnemyShotSet->y = cy+100;
    pEnemyShotSet->muki = baseAngle;  // 基準角度
    pEnemyShotSet->kind = kind;
    pEnemyShotSet->alive = 480;       // 放出後の弾の掃除まで存在を保証する
    pEnemyShotSet->param_d[0] = R;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    // 基準角度を黄金角（約137.5°）ずつずらし、輪・花弁の並びが揃わないようにする
    baseAngle += DX_PI * 2.0 * (1.0 - 1.0 / 1.618034);
    if (baseAngle > DX_PI * 2.0) baseAngle -= DX_PI * 2.0;

    nextFire = count + interval;
}
