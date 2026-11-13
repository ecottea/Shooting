//=====================================================================
//  鵺符「鵺的スネークショー」再現パターン v2 (弾の重なり問題を修正)
//  東方星蓮船 Extra / 封獣鵺 3番目の符卡 (Spell Card No.106)
//---------------------------------------------------------------------
//  【原作の仕組み(調査結果の要約)】
//   ・「蛇」の正体は、正弦波状にうねりながら降下する緑系の湾曲レーザー
//   ・2波(2層)構成で降りてくる。先に降りる波は暗い色、後の波は明るい色
//     で、色の濃淡が降下順序のテレグラフになっている
//   ・レーザーは画面幅いっぱいに並び、プレイヤーは隣接する2本の間に
//     収まって微調整で避ける(原作攻略界では「おまけ符卡」扱いの余裕設計)
//   ・攻撃性より「見世物(ショー)」性を重視した、ゆったりした符卡
//
//  【v1 → v2 の修正点(弾が全て重なる問題)】
//   [原因] v1 は「湧きカーソル frontY を湧くたびに +3px 進める」方式だった。
//     湧きカーソルの進む速さ(3px/湧き間隔)と弾の落ちる速さ(1px/frame)が
//     同じだったため、
//       y(弾) = -10 + 3*(t_s/3) + (t - t_s) = t - 10   (t_s = 湧きフレーム)
//     となり、湧いた時刻に関係なく全弾が常に同じ y に乗る1列に収束。
//     x も y から再計算しているため同じ y なら同じ x →
//     「全弾が1点に束なった珠が7個、1列で降りてくるだけ」の見た目になっていた。
//     (実際、100発が完全同座標になることを数値シミュレーションで確認済み)
//   [修正] 湧き位置は常に画面上端固定(SPAWN_Y)とし、列同士の縦間隔は
//     「時間差(SPAWN_TICK)×降下速度」で自然に作らせる。
//     → 新しい列は常に最上部に湧き、既存の列は落ちていくので、
//       湧き位置が既存の弾と一致することは構造的にあり得ない。
//   [その他]
//     ・new を new T() に変更(メンバのゼロ初期化。未初期化メンバによる
//      潜在的な不具合を排除)
//     ・波固有のパラメータ(位相シード/色)は count==0 の特殊フレームではなく
//      セット生成時に確定させる(メイン側の count の進め方に依存しない)
//     ・メイン側が弾を (muki,speed) で動かす仕様の場合でも動くよう
//      PATTERN_FALLS 切り替えを用意
//     ・DEBUG_LOG で動作確認用の printfDx を出せる
//
//  【実装方針(v2)】
//   ・へにょりレーザー専用素材が無いため、中玉を縦に連ねて
//     1本の「蛇(へにょりレーザー)」を再現する
//       x(y,t) = xc + A * sin( 2π/λ * y + ω*t + φ )
//     弾は毎フレーム y を等速降下させ、x は上式から再計算する。
//     → 全弾が常に1本のサイン曲線上に乗り、ω*t の位相進行によって
//       曲線そのものがうねる(蛇が這って見える)
//   ・湧きは SPAWN_TICK 間隔で「1列=各蛇1珠ずつ」。列ピッチ(縦の珠間隔)は
//       列ピッチ = FALL_SPEED * SPAWN_TICK  [px]
//     SPAWN_TICK=10 なら 10px ピッチ。中玉(16px程度)なら珠がわずかに
//     刺さって「蛇の節」として読める。2〜3にすると連続レーザー風になる。
//   ・隣接する蛇は位相をπずらす → 隙間が「呼吸するように」動く
//   ・波(カーテン)を WAVE_INTERVAL 間隔で交互に生成し、
//     偶数波=緑(暗:先行) / 奇数波=黄(明:後続)で2波テレグラフ
//   ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメント、
//     画面外弾の消去はメインルーチン側で行われる仕様を遵守
//     (本ファイル内では count を一切進めず、弾を消去しない)
//   ・状態はすべて sEnemyShotSet の param に持たせるため static 変数なし
//     (リトライ時も count==1 の初期化だけで正しくやり直せる)
//
//  【それでも重なる/動かない場合のチェックリスト】
//   1) ShotSnakeShow が毎フレーム呼ばれているか
//      (DEBUG_LOG=true で [snake] count が毎フレーム +1 されるか確認)
//   2) メイン側で pEnemyShotSet->count を毎フレーム +1 しているか
//      (+1されていないと波のうねり(ω*t)が止まり、湧き間隔も崩れます)
//   3) メイン側で弾を (muki, speed) で動かしている仕様の場合は
//      PATTERN_FALLS を false に(両方で動かすと2倍の速さで落ちます)
//   4) 貼り付け先のコードで「全ての弾を1フレームに同時に湧かしていないか」
//      要確認。1列 = 1フレームが原則で、珠の間隔は SPAWN_TICK で作ります。
//   5) 上端で弾が即消える場合は、メイン側の画面外消去マージンを確認
//      (SPAWN_Y=-10 はマージン20px 想定。小さい場合は SPAWN_Y を上げる)
//=====================================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>


//---------------------------------------------------------------------
// 調整用定数(ここをいじれば難易度・見た目を調整できる)
//---------------------------------------------------------------------
namespace SnakeShow {

    // 蛇(へにょりレーザー)の形状
    const int    SNAKE_NUM = 7;      // 1波あたりの蛇の本数
    const double AMP = 16.0;   // うねりの振幅(px)
    const double WAVELENGTH = 200.0/2;  // 蛇の波長(px)
    const double OMEGA = 0.035;  // うねりの速さ(rad/frame) ※ゆっくり這う
    const double FALL_SPEED = 1.0;    // 降下速度(px/frame) ※ゆっくり降りる

    // 生成
    // ★重要: 湧き位置は常に上端固定。列ピッチは時間差で作る。
    //   列ピッチ = FALL_SPEED * SPAWN_TICK [px]
    //   SPAWN_TICK=10 → 珠がわずかに刺さる「蛇の節」 / 2〜3 → 連続レーザー風
    const int    SPAWN_TICK = 10;     // 弾を置く間隔(frame) → 列ピッチ = 10px
    const double SPAWN_Y = -10.0;  // 湧きy(画面上端の外、消去マージン20px内に収める)
    const int    SPAWN_FRAMES = 480/4;  // 湧きを続けるフレーム数(480px分の幕を敷く)

    // 波(カーテン)のスケジュール
    const int    FIRST_WAVE_COUNT = 30;  // 最初の波を起こすフレーム
    const int    WAVE_INTERVAL = 260/2; // 次の波を起こす間隔(frame) → 常に2波が画面上で重なる

    // 弾の色
    const int    COL_DARK = 2;  // 緑 : 先行波(原作: 先に降りてくる波は暗い色)
    const int    COL_BRIGHT = 1;  // 黄 : 後続波(明るい色で降下順序をテレグラフ)

    // 動作切替
    const bool   PATTERN_FALLS = true;  // true : パターン側で弾を落下させる(speed=0で使用)
    // false: メイン側が(muki,speed)で動かす仕様用(speed=FALL_SPEEDを代入)
    const bool   DEBUG_LOG = false; // true : 60フレームごとに printfDx で状態表示

    const double TWO_PI = DX_PI * 2.0;

} // namespace SnakeShow

//---------------------------------------------------------------------
// 蛇の群れ(1波分)の更新
// sEnemyShotSet 1つ = 1波(カーテン) = 蛇 SNAKE_NUM 本
//   param_d[0] : (未使用・予備)  ※v1の湧きカーソルfrontYは廃止
//   param_d[1] : この波固有の位相シード(生成時にGetRandで確定)
//   param_i[0] : この波の弾の色(生成時に確定)
//   param_i[1] : 湧いた列数(デバッグ表示用)
//   kind       : 波番号(偶数=暗い緑 / 奇数=明るい黄)
//---------------------------------------------------------------------
static void ShotSnakeShow(sEnemyShotSet* pEnemyShotSet)
{
    const double t = (double)pEnemyShotSet->count;

    if (t == 0) {
        for (int k = 0; k < SnakeShow::SNAKE_NUM; k++) {
            pEnemyShotSet->param_d[k] = (GetRand(100) - 50) * 0.9;
        }
    }

    // ---- 既存の弾(蛇の体)を更新 ------------------------------------
    // yは等速降下、xは「その瞬間の蛇の曲線」から再計算する。
    // こうすると、すでに生まれている体全体が位相 ω*t に合わせて
    // うねり続ける(=蛇が這っているように見える)。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (SnakeShow::PATTERN_FALLS) {
            pShot->y += SnakeShow::FALL_SPEED;
        }
        pShot->x = pShot->param_d[0]
            + SnakeShow::AMP * sin(SnakeShow::TWO_PI / SnakeShow::WAVELENGTH * pShot->y
                + SnakeShow::OMEGA * t
                + pShot->param_d[1]) + pShot->param_d[2];
        pShot = pShot->next;
    }

    // ---- 新しい列(各蛇の頭に1珠ずつ)を生成 --------------------------
    // ★v2の核心: 湧き位置は常に画面上端の SPAWN_Y に固定。
    //   前の列は湧きから SPAWN_TICK フレーム経過しているので
    //   FALL_SPEED*SPAWN_TICK だけ下がっており、絶対に重ならない。
    if (t <= SnakeShow::SPAWN_FRAMES
        && pEnemyShotSet->count % SnakeShow::SPAWN_TICK == 0) {

        const double phase = pEnemyShotSet->param_d[1];
        const int    colorIdx = pEnemyShotSet->param_i[0];

        for (int k = 0; k < SnakeShow::SNAKE_NUM; k++) {
            // k本目の蛇の基準x(画面幅480を等分)と位相
            // 位相を隣接蛇でπ反転させると、蛇同士が互い違いに揺れて
            // 隙間が呼吸するように動く(原作の見せ場)
            const double xc = (k + 0.5) * 480.0 / SnakeShow::SNAKE_NUM;
            const double ph = phase + k * DX_PI;

            sEnemyShot* pNewShot = new sEnemyShot();  // ()でゼロ初期化
            pNewShot->x = xc + SnakeShow::AMP * sin(SnakeShow::TWO_PI / SnakeShow::WAVELENGTH * SnakeShow::SPAWN_Y
                + SnakeShow::OMEGA * t + ph);
            pNewShot->y = SnakeShow::SPAWN_Y;
            pNewShot->muki = DX_PI / 2.0;  // 名目上は下向き
            pNewShot->speed = SnakeShow::PATTERN_FALLS ? 0.0 : SnakeShow::FALL_SPEED;
            pNewShot->kind = img_enemyShotMediumBall[colorIdx];
            
            // 弾ごとに「自分が属する蛇の基準xと位相」を記憶
            pNewShot->param_d[0] = xc;
            pNewShot->param_d[1] = ph;
            pNewShot->param_d[2] = pEnemyShotSet->param_d[k];

            // リンクリストへ追加(sample と同じ手順)
            pNewShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pNewShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pNewShot;
            pEnemyShotSet->pEnemyShotHead->prev = pNewShot;
        }
        pEnemyShotSet->param_i[1]++;
    }

    // ---- 動作確認用デバッグ表示 --------------------------------------
    if (SnakeShow::DEBUG_LOG && pEnemyShotSet->count % 60 == 0) {
        sEnemyShot* f = pEnemyShotSet->pEnemyShotHead->next;
        if (f != pEnemyShotSet->pEnemyShotHead) {
            printfDx("[snake] wave=%d count=%d rows=%d firstBullet=(%.1f, %.1f)\n",
                pEnemyShotSet->kind, pEnemyShotSet->count,
                pEnemyShotSet->param_i[1], f->x, f->y);
        }
        else {
            printfDx("[snake] wave=%d count=%d rows=%d (弾なし)\n",
                pEnemyShotSet->kind, pEnemyShotSet->count,
                pEnemyShotSet->param_i[1]);
        }
    }
}

//---------------------------------------------------------------------
// 敵本体のパターン: 鵺符「鵺的スネークショー」
//---------------------------------------------------------------------
void EnemyPat_NueSnakeShow_Zai()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
    }
    else {
        // 蛇使い(ショーの指揮者)のようにゆったり揺れる。
        // 弾幕は画面全体を覆う独立カーテンなので、本体位置は弾幕に影響しない
        enemy.x = 240.0 + 80.0 * sin(count * 0.006*3);
        enemy.y = 40.0 + 6.0 * sin(count * 0.020);
    }

    // 波(カーテン)を WAVE_INTERVAL 間隔で起こし続ける。
    // kind = 波番号。偶数波=緑(暗:先行) / 奇数波=黄(明:後続)。
    if (count >= SnakeShow::FIRST_WAVE_COUNT
        && (count - SnakeShow::FIRST_WAVE_COUNT) % SnakeShow::WAVE_INTERVAL == 0) {

        const int waveNo = (count - SnakeShow::FIRST_WAVE_COUNT) / SnakeShow::WAVE_INTERVAL;

        // 波の開始を告知する効果音(チェック→停止→再生は sample 準拠)
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet();  // ()でゼロ初期化
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnakeShow;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;   // 下向き
        pEnemyShotSet->kind = waveNo;        // 波番号

        // 波固有のパラメータは生成時に確定させる
        // (v1のように count==0 の特殊フレームに依存しない → メイン側の
        //  count の進め方に左右されず、未初期化メンバの時間窗も無い)
        //
        // GetRand(x) は 0〜x の x+1 種類を返すので注意。
        // GetRand(628) は 0〜628 → /100.0 で 0.00〜6.28 rad の位相シード。
        // リプレイファイルにseedが保存されるため再現性は保たれる。
        pEnemyShotSet->param_d[0] = 0.0;                    // (未使用・予備)
        pEnemyShotSet->param_d[1] = GetRand(628) / 100.0;   // 位相シード
        pEnemyShotSet->param_i[0] = (waveNo % 2 == 0) ? SnakeShow::COL_DARK
            : SnakeShow::COL_BRIGHT;
        pEnemyShotSet->param_i[1] = 0;                      // 湧いた列数

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot();    // ()でゼロ初期化
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
