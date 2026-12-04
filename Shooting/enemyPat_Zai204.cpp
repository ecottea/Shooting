// enemyPat_Tmp.cpp
// 夢符「緋色の圧迫悪夢」（東方紺珠伝／3面道中BOSS ドレミー・スイート Hard/Lunatic符卡）の再実装
//
// ============================ 原作の仕組み（Web調査に基づく） ============================
// ・弾はボスからではなく「自機の現在位置」をアンカーとして波ごとに発生する（自機追従型）
// ・1波 = N個の「弾の輪」が自機を囲むように同心円状に発生
//    → 予告（無害な小弾として膨らむ）→ 輪ごとに順番に起動して、
//      360°の各方位へ「輪の形を保ったまま」平行移動して散開する
//    ・原作Hard  : 8個の全円、45°間隔の8方位
//    ・原作Lunatic: 12個の全円、30°間隔の12方位（「時計盤のように」並ぶ）
// ・散開方位が360°を覆うため自機の下からも弾が上昇し、上下挟撃になる
//  → 波が重なると自機は画面最下段へ押し付けられる＝符卡名の「圧迫」
// ・攻略は「輪を1つ（多くて2つ）ずつすり抜ける」。輪の起動を順番にずらすことで再現する
// ・波ごとに方位基準を少し回すと、原作Lunaticで報告されている「螺旋状のレーン」が再現できる
//
// ============================ 素材の一覧と選定 ============================
// 【弾の種類一覧】小玉(2.5x2.5) / 中玉(7.0x7.0) / 大玉(20.0x20.0) / 銃弾(5.0x2.0) /
//                 鱗弾(4.0x3.0) / 菱形弾(4.5x2.5) / 中楕円弾(10.5x7.0) /
//                 短レーザー(64.0x4.0) / カード弾(7.0x5.0)
// 【弾の色一覧】  0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙
// 【効果音一覧】  sound_enemyShot_light / _medium / _heavy / _extreme / sound_enemyCharge(予告音)
//
// 【採用】
//  ・銃弾 img_enemyShotBullet[0]（赤・5.0x2.0）
//      → 原作の「緋色の米弾」＝細長い楕円弾に最も近い形状のため、散開弾（本命の弾）に採用
//  ・小玉 img_enemyShotSmallBall[0]（赤・2.5x2.5）
//      → 予告表示用。当たり判定が最小で、予告中の理不尽死を防ぎつつ
//        「自機を囲む赤い輪」として視認できる（原作の予告光演出の代替）
//  ・sound_enemyCharge  : 新しい波が自機周囲に発生した瞬間の予告音
//  ・sound_enemyShot_medium: 予告輪が起動して散開を始める瞬間の発射音
// 【不採用】
//  ・大玉／中楕円弾／短レーザー／カード弾: 原作は全弾が同種の米弾で構成されるため不使用
//  ・鱗弾／菱形弾: 米弾に似ているが、銃弾の方が細長楕円としてより近いため不使用
//  ・sound_enemyShot_light/_heavy/_extreme: 波間隔が短いため鳴りすぎになるので不使用
//
// ============================ メインルーチンに任せる処理（本ファイルでは行わない） ============================
// ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメント
// ・画面外へ出た弾（margin超過）の自動消去
// ※ そのため予告中の弾が画面外にはみ出した場合（自機が画面端付近にいるとき）は
//    メインルーチン側で消される＝原作と同じく「画面端では輪の一部が欠ける」挙動になる
//
// ============================ GetRand の使用上の注意 ============================
// ・GetRand(x) は 0 以上 x 以下の x+1 種類の整数を返す（例: GetRand(2) → 0,1,2 の 3 種）
// ・本実装では起動タイミングのわずかなゆらぎ（0〜2フレーム）にのみ使用する。
//   ゆらぎ幅を STARTUP_DELAY-1 以下に抑えているため、輪の起動順序は崩れない
//   （隣接輪の起動間隔は最低 1 フレーム維持される）。リプレイ用 seed により再現性も保たれる

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================ 調整パラメータ ============================
static const int    N_DIRS = 8;     // 散開方位数: 8=原作Hard相当(45°間隔) / 12=原作Lunatic相当(30°間隔)
static const double ROT_STEP_DEG = 15.0;  // 波ごとの方位ずらし[度]: 0.0=原作Hard準拠 / 15.0=Lunaticの螺旋レーン風
static const int    WAVE_INTERVAL = 30*5/2;    // 波間隔[フレーム]: 小さくすると波が重なり圧迫感が増す
static const int    WARN_FRAMES = 12;    // 予告時間[フレーム]: 無害な小玉の輪として膨らむ時間
static const int    STARTUP_DELAY = 3;     // 輪ごとの起動ずらし[フレーム]: 「輪を1つずつすり抜ける」挙動の元
static const double RING_RADIUS = 64.0*2;  // 発生リング半径[px]: 自機が予告中に触れない距離（自機速度が速い場合は増やす）
static const double BLOOM_SPEED = 0.45;  // 予告輪の膨張速度[px/フレーム]
static const double SHOT_SPEED = 2.7/2;   // 散開後の弾速
static const int    BUL_PER_RING = 16;    // 1輪あたりの弾数（円周2π×64≒402px → 弾間約25px、すり抜け隙間を保証）

// 弾セットのパターン: 自機を囲む「緋色の輪」の予告 → 輪ごとに順次起動 → N方位へ散開
static void ShotOppressiveRing(sEnemyShotSet* pEnemyShotSet)
{
    // 起動音（最初の輪が起動するタイミングで1回だけ）
    if (pEnemyShotSet->count == WARN_FRAMES) {
        StopAndPlaySoundMem(sound_enemyShot_medium);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->count < pShot->param_i[0]) {
            // ---- 予告フェーズ: 無害な赤小玉の輪がゆっくり膨らむ ----
            // メインルーチンが移動・消去を管理するため、ここでは位置の再計算のみ行う
            double bloom = RING_RADIUS + (double)pShot->count * BLOOM_SPEED;
            double a = pShot->param_d[1];
            pShot->x = pEnemyShotSet->x + bloom * cos(a);
            pShot->y = pEnemyShotSet->y + bloom * sin(a);
            pShot->speed = 0.0;
        }
        else {
            // ---- 起動フレーム: 種類を緋色の米弾（赤銃弾）へ差し替えて散開開始 ----
            if (pShot->param_i[1] == 0) {
                pShot->kind = img_enemyShotBullet[0];
                pShot->muki = pShot->param_d[0];
                pShot->speed = SHOT_SPEED;
                pShot->param_i[1] = 1; // 起動済みフラグ（毎フレーム冪等に処理できるように）
            }
            // ---- 散開フェーズ: 輪の形を保ったまま担当方位へ等速直進 ----
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_AppakuAkumu_Zai()
{
    static int muki;
    static int waveIndex;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        waveIndex = 0;
    }
    else {
        // 画面上部をゆっくり左右移動（道中BOSSらしいゆったりした動き）
        enemy.x += 0.65 * (double)muki;
        if (enemy.x > 410.0) muki = -1;
        if (enemy.x < 70.0)  muki = 1;
        if (count % 180 == 90) muki *= -1;
    }

    if (count > 1 && count % WAVE_INTERVAL == 0) {
        // ★新しい波のアンカー = 自機の「現在位置」をスナップショットする
        // （ボス位置ではなく自機位置に発生するのがこの符卡の核心。以後アンカーは固定）
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotOppressiveRing;
        pEnemyShotSet->x = player.x;
        pEnemyShotSet->y = player.y;
        // muki = この波の方位基準角（波ごとに ROT_STEP_DEG ずつ回転 → Lunatic風の螺旋レーン）
        pEnemyShotSet->muki = ROT_STEP_DEG * (double)waveIndex / 180.0 * DX_PI;
        pEnemyShotSet->kind = waveIndex++;

        //StopAndPlaySoundMem(sound_enemyCharge); // 予告音

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // N_DIRS 個の「輪」× BUL_PER_RING 個の弾を一括生成
        // 輪はすべて同じ半径の同心円上に重なって発生し（＝自機を囲む1つの赤い輪に見える）、
        // 起動のたびに担当方位へほどくように分離して飛んでいく
        sEnemyShot* pEnemyShot;
        for (int k = 0; k < N_DIRS; k++) {
            double dirAng = pEnemyShotSet->muki + 2.0 * DX_PI * (double)k / (double)N_DIRS;

            // 起動フレーム = 予告時間 + 輪ごとのずらし（輪が順番に起動していく）
            // GetRand(2) は 0〜2 の 3 種類（x+1 種）を返すことに注意。
            // ゆらぎを STARTUP_DELAY-1 以下に抑えることで起動順序は崩れない
            int launch = WARN_FRAMES + k * STARTUP_DELAY + GetRand(2);

            for (int j = 0; j < BUL_PER_RING; j++) {
                pEnemyShot = new sEnemyShot;

                // param_d[0]: この輪の散開方位 / param_d[1]: 予告輪上の配置角度
                pEnemyShot->param_d[0] = dirAng;
                pEnemyShot->param_d[1] = 2.0 * DX_PI * (double)j / (double)BUL_PER_RING;
                // param_i[0]: 起動フレーム / param_i[1]: 起動済みフラグ
                pEnemyShot->param_i[0] = launch;
                pEnemyShot->param_i[1] = 0;

                pEnemyShot->kind = img_enemyShotSmallBall[0]; // 予告: 赤の小玉（無害・小判定）
                pEnemyShot->speed = 0.0;
                pEnemyShot->muki = dirAng;
                // 初期位置は予告輪上（生成フレームの描画用。以後はパターン関数が再計算）
                pEnemyShot->x = pEnemyShotSet->x + RING_RADIUS * cos(pEnemyShot->param_d[1]);
                pEnemyShot->y = pEnemyShotSet->y + RING_RADIUS * sin(pEnemyShot->param_d[1]);

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}