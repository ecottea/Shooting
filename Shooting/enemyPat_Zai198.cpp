// enemyPat_Tmp.cpp
// ============================================================
//  弾幕「シャッフル・カーテン」 ― カード弾のみで構成する壁弾幕
// ============================================================
//
//  【アイデア】
//    カード弾(中心→短辺 7.0 / 中心→長辺 5.0 = 全長 14.0 x 全幅 10.0)を
//    長軸(14.0)を水平にして短辺同士をぴったり繋ぎ、画面幅をほぼ覆う
//    「継ぎ目ゼロの壁」を作る。矩形は円弾と違って隙間ゼロで密着できるので、
//    「壁は完全に不通、抜け場所はスリットだけ」という構造が作れる。
//    壁はゆっくり下降しながら一定間隔で「シャッフル」し、スリットの位置が
//    1〜3枚分(14〜42px)ジャンプする。さらに時々、壁のカードが1枚赤く
//    予告表示された後、壁から離脱して自機へ突っ込む「差し込み(投げカード)」
//    になる。離脱した分だけ壁に新しい隙間が増え、攻撃が進むほど壁が薄くなる。
//
//  【1枚の壁のタイムライン】(shotset count 基準 / 60fps 想定)
//    count   0 : ボスから33枚のカードを発射(34スロットのうち1つを初期スリットとして空ける)
//    count  45 : 全カードが各スロットへ同時到着 → 壁が完成し、下降を開始
//    count 135 / 225 / 315 : シャッフル(スリットが14〜42pxジャンプ) + 60%で差し込み予告
//                 (予告された赤カードは30f後に壁から離脱し、自機狙いで飛ぶ)
//    count ~476: 壁が画面下端を抜ける(消去はメインルーチンの画面外処理に委ねる)
//    敵本体は WALL_INTERVAL(360f)ごとに次の壁を生成するため、常時いずれかの壁と
//    差し込み弾が画面内に存在し続ける。前の壁が消え去ってから次の壁の最初の
//    シャッフルが来るまで19f以上の猶予があるよう間隔を設計してある。
//
//  【素材の選定】
//    弾  : カード弾 img_enemyShotCard のみ(「カード弾のみ」という要件)
//    色  : 白(6) = 壁のカード / 赤(0) = 差し込み予告と差し込み弾
//          白はトランプらしい見た目、赤は壁の中でも危険カードを即座に識別できる
//    音  : sound_enemyCharge     = 壁の生成予告と差し込み予告(予告音)
//          sound_enemyShot_medium = カードをばらまく瞬間(ディール)
//          sound_enemyShot_heavy  = 壁がスロットへ吸着して完成する瞬間
//          sound_enemyShot_light  = 差し込み弾が壁から離脱する瞬間
//          sound_enemyShot_extreme は単発の壁攻撃には過剰なため不使用
//
//  【難易度の調整箇所】
//    Easy : WALL_INTERVAL を長く(420)/ DESCENT_SPEED を下げる /
//           GetRand(4) < 3 の出現確率を下げる(例: GetRand(4) < 1 で 2/5)
//    Hard : WALL_INTERVAL を短く(300)/ DESCENT_SPEED・DIVE_SPEED を上げる /
//           SHUFFLE_TIMES を { 90, 180, 270 } へ短縮 / DIVE_TELE を短く
//
//  【仕様上の留意点】
//    - count / pEnemyShotSet->count / pEnemyShot->count のインクリメント、
//      画面外に出た弾の消去はメインルーチン側で行われるため、ここでは一切行わない。
//    - GetRand(x) は 0〜x の x+1 種類の整数を返す。全呼び出し箇所に返り値の
//      範囲を注記し、端点を含めて意図した範囲になるよう設計してある。
//    - カード弾の画像は muki 方向に長軸が沿う想定。壁のカードは muki=0(水平)を
//      維持し、移動は座標を直接更新するため「描画向き」と「移動向き」を独立させている。
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
//  調整用定数
// ------------------------------------------------------------
static const double CARD_HALF_LONG = 7.0;  // カード弾: 中心→短辺(=長軸方向の半分)→全長14.0
static const double CARD_HALF_SHORT = 5.0;  // カード弾: 中心→長辺(=短軸方向の半分)→全幅10.0

static const int    NSLOT = 34;    // 壁のスロット数(34 x 14px = 476px で画面幅480をほぼ覆う)
static const double SLOT_PITCH = 14.0;  // スロット間隔 = カード全長(長軸)
static const double WALL_LEFT = 2.0;   // 壁の左端(0番スロットの左辺)。壁は x=2〜478 をカバー
static const double WALL_Y0 = 70.0;  // 壁の完成y(ボスy=40の少し下)
static const int    ASSEMBLE_F = 45;    // ディール(集合)にかかるフレーム数

static const double DESCENT_SPEED = 1.0;   // 壁の下降速度 px/frame (Hard: 1.4程度へ)
static const int    WALL_INTERVAL = 360/4;   // 次の壁を生成する間隔 frame (Easy: 420 / Hard: 300)
static const int    WALL_SPAWN_PHASE = 60;  // count % WALL_INTERVAL がこの値のとき壁を生成
static const int    WALL_NOTIFY_BEFORE = 30;  // 壁生成のこのフレーム数前に予告音(WALL_SPAWN_PHASE以下であること)

static const int    SHUFFLE_TIMES[3] = { 135, 225, 315 };  // シャッフル時刻(壁完成から90f刻み)
static const double SHUFFLE_FREEZE_MARGIN = 80.0;  // 壁が自機からこのpx以内に近づいたらシャッフル停止(自機直前の急変防止)

static const double SLIDE_SPEED = 2.0;     // シャッフル時にカードがスライドする速度 px/frame
static const double DIVE_SPEED = 2.8;     // 差し込み弾の速度 px/frame (Hard: 3.5程度へ)
static const int    DIVE_TELE = 30;     // 差し込みの予告時間 frame
static const double DIVE_AIM_RANGE = 60.0; // 自機のxからこの範囲内のカードを差し込み候補として優先

static const int    COLOR_WALL = 6;  // 壁のカード色: 6=白
static const int    COLOR_DIVE = 0;  // 差し込み予告・差し込み弾の色: 0=赤

// カードの状態(param_i[1])
static const int ST_ASSEMBLE = 0;  // ボスからスロットへ集合中
static const int ST_WALL = 1;  // 壁の一部(下降+スライド)
static const int ST_MARK = 2;  // 差し込み予告中(赤カード)
static const int ST_DIVE = 3;  // 差し込み中(自由飛行)

// ------------------------------------------------------------
//  補助関数
// ------------------------------------------------------------
// スロットkの中心x
static double SlotX(int k)
{
    return WALL_LEFT + SLOT_PITCH * k + CARD_HALF_LONG;
}

// 指定スロットを担当しているカードを探す(差し込み済みの空きスロットなら nullptr)
static sEnemyShot* FindCardBySlot(sEnemyShotSet* pSet, int slot)
{
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[1] != ST_DIVE && pShot->param_i[0] == slot) return pShot;
        pShot = pShot->next;
    }
    return nullptr;
}

// 壁のシャッフル: スリット(空きスロット)が左右いずれかへ1〜3枚分ジャンプする
// 15パズル方式で、スリットに隣接するカードを1枚ずつスリット側へずらしていく
static void ShuffleWall(sEnemyShotSet* pSet)
{
    int hole = pSet->param_i[0];   // 現在のスリット(空きスロット)番号

    // 移動方向: 端に近いときは必ず内側、それ以外は左右50%
    // GetRand(1) → 0 or 1 の2通り
    int dir;
    if (hole < 3)            dir = 1;
    else if (hole > NSLOT - 4) dir = -1;
    else                     dir = (GetRand(1) == 0) ? -1 : 1;

    // ジャンプ量: GetRand(2) → 0..2 の3通り → +1 で 1〜3枚分(14〜42px)
    int steps = 1 + GetRand(2);

    for (int i = 0; i < steps; i++) {
        int next = hole + dir;
        if (next < 0 || next >= NSLOT) break;
        sEnemyShot* pMover = FindCardBySlot(pSet, next);
        if (pMover == nullptr) break;   // 差し込みで開いた空きスロットに当たったら終了(スリットが合体)
        pMover->param_i[0] = hole;      // カードをスリット側へ1スロット分ずらす
        pMover->param_d[0] = SlotX(hole);
        hole = next;                    // スリットが1枚分移動
    }
    pSet->param_i[0] = hole;
}

// 差し込み(投げカード)の予告: 自機の真上付近にある壁カードを1枚選んで赤くする
static void MarkDiveCard(sEnemyShotSet* pSet)
{
    sEnemyShot* nearCards[NSLOT];   // 自機のx付近のカード(優先候補)
    sEnemyShot* farCards[NSLOT];    // それ以外
    int nNear = 0, nFar = 0;

    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pShot->param_i[1] == ST_WALL) {    // 壁に組み込まれたカードが対象(予告済み・飛行中は除く)
            if (fabs(pShot->x - player.x) < DIVE_AIM_RANGE) nearCards[nNear++] = pShot;
            else                                            farCards[nFar++] = pShot;
        }
        pShot = pShot->next;
    }

    // 優先度: 自機付近 > その他。配列の要素を等確率で1つ選ぶ
    // GetRand(n-1) → 0..n-1 の n 通り(配列の添字と一致)
    sEnemyShot* pVictim = nullptr;
    if (nNear > 0) pVictim = nearCards[GetRand(nNear - 1)];
    else if (nFar > 0) pVictim = farCards[GetRand(nFar - 1)];
    if (pVictim == nullptr) return;

    pVictim->param_i[1] = ST_MARK;
    pVictim->param_i[2] = DIVE_TELE;                    // 予告カウンタ(このフレーム数後に離脱)
    pVictim->kind = img_enemyShotCard[COLOR_DIVE];      // 白→赤に変えて予告
    StopAndPlaySoundMem(sound_enemyCharge);
}

// ------------------------------------------------------------
//  壁1枚分を管理するshotsetのパターン関数
//  (生成→ディール→壁完成→下降+シャッフル+差し込み をここで行う)
// ------------------------------------------------------------
static void ShotCardCurtain(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    int c = pEnemyShotSet->count;

    // ===== ディール: ボスから全カードを発射し、各スロットへの「同時到着」を仕込む =====
    if (c == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 初期スリット(空きスロット)をランダムに決定: GetRand(33) → 0..33 の34通り
        pEnemyShotSet->param_i[0] = GetRand(NSLOT - 1);

        for (int k = 0; k < NSLOT; k++) {
            if (k == pEnemyShotSet->param_i[0]) continue;  // スリットのスロットには弾を置かない

            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x;
            pEnemyShot->y = pEnemyShotSet->y;

            double tx = SlotX(k);   // 担当スロットの中心x
            double dx = tx - pEnemyShot->x;
            double dy = WALL_Y0 - pEnemyShot->y;
            // 速さ = 距離 / ASSEMBLE_F なので、全カードが count == ASSEMBLE_F で同時に到着する
            pEnemyShot->speed = sqrt(dx * dx + dy * dy) / (double)ASSEMBLE_F;
            pEnemyShot->muki = atan2(dy, dx);  // 飛行方向に長軸を沿わせる(投げカードの演出)

            pEnemyShot->kind = img_enemyShotCard[COLOR_WALL];  // 白のカード弾
            pEnemyShot->param_i[0] = k;            // 担当スロット番号
            pEnemyShot->param_i[1] = ST_ASSEMBLE;  // 状態
            pEnemyShot->param_i[2] = 0;            // 予告カウンタ(ST_MARKになってから使用)
            pEnemyShot->param_d[0] = tx;           // 目標x(スロット中心)

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ===== 壁の完成: 全カードをスロットへスナップ(座標誤差のリセット)して下降開始 =====
    if (c == ASSEMBLE_F) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[1] == ST_ASSEMBLE) {
                pShot->x = pShot->param_d[0];  // スロット中心へ正確に合わせる
                pShot->y = WALL_Y0;
                pShot->muki = 0.0;                // 長軸を水平に → 14pxピッチで継ぎ目ゼロの壁
                pShot->speed = DESCENT_SPEED;
                pShot->param_i[1] = ST_WALL;
            }
            pShot = pShot->next;
        }
    }

    // ===== シャッフル(スリットのジャンプ) + 差し込み予告 =====
    for (int i = 0; i < 3; i++) {
        if (c == SHUFFLE_TIMES[i]) {
            // 現在の壁のyを計算し、自機に近づきすぎていたらシャッフルは中止する
            double wallY = WALL_Y0 + DESCENT_SPEED * (c - ASSEMBLE_F)-99999;
            if (wallY < player.y - SHUFFLE_FREEZE_MARGIN) {
                ShuffleWall(pEnemyShotSet);
                // GetRand(4) → 0..4 の5通り → 3/5 の確率で差し込みの予告を出す
                if (GetRand(4) < 3) MarkDiveCard(pEnemyShotSet);
            }
        }
    }

    // ===== 毎フレーム: 全カードの移動 =====
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int state = pShot->param_i[1];

        if (state == ST_ASSEMBLE) {
            // ディール飛行: muki方向へ直進(count == ASSEMBLE_F で上のブロックがスナップする)
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        else if (state == ST_WALL || state == ST_MARK) {
            // 壁の一部: 下降しつつ、担当スロット(param_d[0])へはSLIDE_SPEED以内で追従
            pShot->y += pShot->speed;   // speed = DESCENT_SPEED
            double dx = pShot->param_d[0] - pShot->x;
            if (dx > SLIDE_SPEED) dx = SLIDE_SPEED;
            if (dx < -SLIDE_SPEED) dx = -SLIDE_SPEED;
            pShot->x += dx;

            if (state == ST_MARK) {
                pShot->param_i[2]--;    // 予告カウンタ(countの管理はメインルーチン側なので自前で持つ)
                if (pShot->param_i[2] <= 0) {
                    // 差し込み開始: 壁から離脱し、自機へ向かって飛んでいく
                    pShot->param_i[1] = ST_DIVE;
                    pShot->param_i[0] = -1;    // スロットを解放 → 壁に新しい隙間ができる
                    pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->speed = DIVE_SPEED;
                    StopAndPlaySoundMem(sound_enemyShot_light);
                }
            }
        }
        else {  // ST_DIVE: 通常弾と同じ直線飛行(画面外に出たらメインルーチンが消去する)
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
//  敵本体のパターン: シャッフル・カーテン
//  移動・HPはサンプル(enemyPat_sampleForAI.cpp)に準拠し、
//  壁(shotset)の生成タイミングだけここで管理する。
// ------------------------------------------------------------
void EnemyPat_CardOnly_Zai()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 壁の生成予告音: WALL_SPAWN_PHASE の WALL_NOTIFY_BEFORE フレーム前
    // (60 - 30 = 30 → count % 360 == 30, 390, 750, ... のとき鳴る)
    if (count % WALL_INTERVAL == WALL_SPAWN_PHASE - WALL_NOTIFY_BEFORE) {
       // StopAndPlaySoundMem(sound_enemyCharge);
    }

    // 壁(shotset)の生成: count = 60, 420, 780, ...
    if (count % WALL_INTERVAL == WALL_SPAWN_PHASE) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotCardCurtain;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = 0.0;   // 未使用(壁は各カードが個別のmukiを持つ)
        pEnemyShotSet->kind = 0;     // 未使用(常にカード弾)

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}