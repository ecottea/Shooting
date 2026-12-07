// ============================================================
//  enemyPat_Tmp.cpp  —  弾幕パターン「界面喰らい（Cannibal HUD）」
//  ------------------------------------------------------------
//  コンセプト: ボスは「自前の弾」を一発も撃たない。
//  撃ってくるのは、プレイヤーの状態と行動の「表示そのもの」である。
//
//    (1) 転化弾: プレイヤーが撃った自機弾を敵の付近で喰らい、
//        赤い銃弾に「裏切らせて」撃ち返す。
//        → 撃てば撃つほど弾幕が濃くなる。
//          「撃たないと敵を削れない、撃ると撃ち返される」という
//          弾幕経済の反転が生まれる。
//    (2) 残像弾: 2秒前（120フレーム前）のプレイヤー位置を再生し続ける
//        「過去の自分」が常時 8-way 弾を撒く。
//        → 自分の避け方の癖が、そのまま敵弾の軌跡になる。
//          動き続けることで過去の自分を危険地帯へ引きずり回す戦略が生まれる。
//    (3) 時限弾: プレイヤー領域に浮遊するカウントダウン弾。
//        青→黄→赤と色が変わり、時間切れで 8-way 分裂する。
//    (4) HP帯  : 敵のHPバーが「削れた量」に比例して幅が伸びる
//        レーザー帯が降ってくる。HPバーの減った形そのものが実体化する。
//
//  240フレーム（4秒）を1サイクルとする:
//    phase  0〜79  : 時限弾を10フレームごとに1発、計8発を浮遊設置
//    phase 80〜159 : 喰らい期間（開始時に予告音）。自機弾の吸収と転化
//    phase 160     : HP帯発射
//    残像弾(2)のみ、サイクル全体を通じて常時稼働する
//
//  実装上の仕様遵守:
//    - count / pEnemyShotSet->count / pEnemyShot->count は一切インクリメント
//      しない（メインルーチンが毎フレーム+1する。本実装では読み取り専用）。
//    - 画面外の弾の消去はメインルーチンの仕様に任せる
//      （margin はデフォルト 20.0 のまま、削除・リスト切断も一切行わない）。
//    - GetRand(x) は「0〜x の x+1 種類」を返すため、範囲指定はすべて
//      「基準値 + GetRand(幅)」の形で書き、オフセットの取り違えを防ぐ。
//    - リスト接続は enemyPat_sampleForAI.cpp と同一の方法を関数化したもの。
// ============================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ------------------------------------------------------------
// 素材選定（sampleForAI に列挙された素材から抜粋して使用）
// ------------------------------------------------------------
//  弾画像（配列の添字 = 色: 0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙）
//    img_enemyShotBullet[0]              銃弾 5.0x2.0・赤
//        転化弾。自機弾と同じ細長い形なので「撃った弾が敵弾に変わった」
//        ことが見た目で伝わる。赤で「裏切り」を示す。
//    img_enemyShotMediumBall[6]          中玉 7.0x7.0・白
//        残像弾。残像・霊体の見た目に白が合う。
//    img_enemyShotMediumBall[4]/[1]/[0]  中玉・青/黄/赤
//        時限弾。画像差し替えだけで3段階のカウントダウンを可視化する。
//    img_enemyShotLaser[6]               短レーザー 64.0x4.0・白
//        HP帯。横に連結して「帯」を表現できる唯一の横長素材。
//  不使用: 大玉（重い当たり判定は「情報が撃ってくる」という主題と合わない）、
//          鱗弾・菱形弾・カード弾・中楕円弾（装飾性が高く意味が弾に乗らない）
//
//  効果音
//    sound_enemyCharge      喰らい開始の予告音
//    sound_enemyShot_medium 時限弾の設置音
//    sound_enemyShot_light  転化・分裂の発生音
//    sound_enemyShot_heavy  HP帯の発射音
//  不使用: sound_enemyShot_extreme（静→動の落差で攻撃を示すため保留）
// ------------------------------------------------------------

// 残像バッファ: 毎フレームのプレイヤー位置を130フレーム分記録し、
// 最大120フレーム（2秒）前の位置を「過去の自分」として再生する
static double ghostX[130];
static double ghostY[130];
static int    ghostIdx = 0;   // 次に書き込むインデックス（= 記録済みフレーム数）

// 喰らい済み自機弾の記録: 1発の自機弾を二重に喰わないためのリングバッファ。
// （吸収圏内に自機弾が数フレーム滞在しても転化は1回だけ。
//   プール再利用で同一アドレスの弾が復活しても記録は16発分で自然に
//   上書きされるため、実害は転化1発分の見逃しに留まる）
static sPlayerShot* pAbsorbed[16] = {};
static int          absorbedIdx = 0;

// ------------------------------------------------------------
// 共通ヘルパー（リスト接続は enemyPat_sampleForAI.cpp と同一の方法）
// ------------------------------------------------------------
// 弾を1発生成してセットのリスト末尾へ追加する
static sEnemyShot* AddEnemyShot(sEnemyShotSet* pEnemyShotSet,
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

    return pEnemyShot;
}

// 弾セットを1つ生成してセットリストへ追加する
static void AddShotSet(sEnemyShotSet::PatternFunc patternFunc, double x, double y, double muki)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// セット内の全弾を等速直線移動
// （画面外消去はメインルーチンの仕様。ここでは位置更新のみ行う）
static void MoveShots(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// この自機弾はすでに喰らい済みか
static bool IsAbsorbed(sPlayerShot* pPlayerShot)
{
    for (int i = 0; i < 16; i++) {
        if (pAbsorbed[i] == pPlayerShot) return true;
    }
    return false;
}

// ------------------------------------------------------------
// (1) 転化弾: 喰らい
// 敵付近（吸収半径44px）に届いた自機弾を喰らい、その場から
// 「プレイヤーの現在位置を狙う赤い銃弾」に変えて撃ち返す。
// セット生成後80フレーム（=喰らい期間）だけ吸収し、
// 以降は撃ち返した弾の移動のみを担当する。
// 自機弾自体の削除は行わない（当たり判定・消去はメインルーチンの仕様）。
// ------------------------------------------------------------
static void ShotCannibal(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count < 80) {
        sPlayerShot* pPlayerShot = playerShotHead.next;
        while (pPlayerShot != &playerShotHead) {
            double dx = pPlayerShot->x - enemy.x;
            double dy = pPlayerShot->y - enemy.y;
            if (dx * dx + dy * dy < 100.0 * 100.0 && !IsAbsorbed(pPlayerShot)) {
                // 喰らい済みとして記録し、その場で「裏切り」を生む
                pAbsorbed[absorbedIdx] = pPlayerShot;
                absorbedIdx = (absorbedIdx + 1) % 16;

                AddEnemyShot(pEnemyShotSet,
                    pPlayerShot->x, pPlayerShot->y,
                    atan2(player.y - pPlayerShot->y, player.x - pPlayerShot->x),
                    2.5, img_enemyShotBullet[0]);
                StopAndPlaySoundMem(sound_enemyShot_light);
            }
            pPlayerShot = pPlayerShot->next;
        }
    }

    MoveShots(pEnemyShotSet);
}

// ------------------------------------------------------------
// (2) 残像弾: 過去の自分
// 120フレーム（2秒）前のプレイヤー位置に居座り続ける「過去の自分」。
// そこを中心に 8-way 弾をゆっくり回転させながら撒き続ける。
// プレイヤーは「2秒前の自分の軌跡」を避け続けることになる。
// パターン開始直後は記録が浅いため、開幕位置を起点に発射が始まり
// （弾ゼロの期間をなくしてセットの存在保証 alive にも配慮）、
// 2秒後には本来の「2秒前の自分」へ自然に遷移する。
// ------------------------------------------------------------
static void ShotGhost(sEnemyShotSet* pEnemyShotSet)
{
    // 記録済みフレーム数の範囲で「できるだけ古い位置」を参照する
    int depth = (ghostIdx < 120) ? ghostIdx : 120;
    if (depth < 1) {
        // まだ1フレームも記録がない（パターン開始直後の1フレームのみ）:
        // 発射はせず敵の位置に留まる
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        return;
    }
    int readIdx = (ghostIdx + 130 - depth+120) % 130;
    pEnemyShotSet->x = ghostX[readIdx];
    pEnemyShotSet->y = ghostY[readIdx];

    // 放射の基準方向をゆっくり回転させる（発射のたびに花弁が回る）
    pEnemyShotSet->muki += 0.02;

    if (pEnemyShotSet->count % 24 == 0) {
        for (int k = 0; k < 8; k++) {
            AddEnemyShot(pEnemyShotSet,
                pEnemyShotSet->x, pEnemyShotSet->y,
                pEnemyShotSet->muki + k * DX_PI / 4.0,
                1.4, img_enemyShotMediumBall[6]);
        }
    }

    MoveShots(pEnemyShotSet);
}

// ------------------------------------------------------------
// (3) 時限弾: カウントダウン
// プレイヤー領域（y 160〜400）に浮遊設置され、ゆっくりドリフトする。
// 色が 青→黄→赤 と変わり、param_i[0] で指定したフレームに到達したら
// 8-way に分裂する。pShot->count はメインルーチンが毎フレーム+1する
// 仕様を、そのまま「カウントダウン」として読み取り専用で利用する。
// ------------------------------------------------------------
static void ShotTimeBomb(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 設置位置: 画面中央〜下のプレイヤー領域からランダム
        // （GetRand(x) は 0〜x の x+1 種類。「基準 + GetRand(幅)」で範囲を表現）
        double x = 20.0 + GetRand(440);      // 20〜460
        double y = 160.0 + GetRand(240);     // 160〜400
        double muki = atan2(player.y - y, player.x - x); // 設置時にプレイヤー方向へ向けておく

        // 浮遊弾: 速度 0.5 のドリフト、爆発まで150フレーム
        sEnemyShot* pShot = AddEnemyShot(pEnemyShotSet, x, y, muki, 0.5, img_enemyShotMediumBall[4]);
        pShot->param_i[0] = 150;
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // カウントダウンの可視化（色変化）: 青 → 黄 → 赤
        if (pShot->param_i[0] > 0) {
            if (pShot->count < pShot->param_i[0] - 50)      pShot->kind = img_enemyShotMediumBall[4];
            else if (pShot->count < pShot->param_i[0] - 20) pShot->kind = img_enemyShotMediumBall[1];
            else                                            pShot->kind = img_enemyShotMediumBall[0];
        }

        // 時間切れ → 8-way 分裂（元弾を1発分としてそのまま飛ばし、周囲に7発追加）
        if (pShot->param_i[0] > 0 && pShot->count == pShot->param_i[0]) {
            pShot->param_i[0] = -1; // 二重爆発の防止（以降はカウントダウンを持たない通常弾）
            pShot->speed = 2.0;
            pShot->kind = img_enemyShotMediumBall[0];
            for (int k = 1; k < 8; k++) {
                sEnemyShot* pNew = AddEnemyShot(pEnemyShotSet,
                    pShot->x, pShot->y,
                    pShot->muki + k * DX_PI / 4.0,
                    2.0, img_enemyShotMediumBall[0]);
                pNew->param_i[0] = -1; // 分裂弾はカウントダウンを持たない
            }
            StopAndPlaySoundMem(sound_enemyShot_light);
        }

        pShot = pShot->next;
    }
}

// ------------------------------------------------------------
// (4) HP帯: 敵HPバーの実体化
// 「削ったHPの量」に比例して本数（=帯の幅）が伸びる短レーザーの帯が
// 画面中央から降ってくる。削り量 0 なら単発、200 なら7本連結（約448px）。
// 1本分の穴（64px）がランダム位置に開き、そこが退避地点になる。
// ------------------------------------------------------------
static void ShotHpBarRain(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        int n = 1 + (enemy.maxHp - enemy.hp) / 33; // 削り量に比例（1〜7本）
        if (n > 7) n = 7;

        int gapIndex = -1;
        if (n >= 2) gapIndex = GetRand(n - 1); // 穴の位置（GetRand(n-1) は 0〜n-1 の n 種類）

        for (int j = 0; j < n; j++) {
            if (j == gapIndex) continue; // 穴は開けておく（退避地点）

            AddEnemyShot(pEnemyShotSet,
                240.0 + (j - (n - 1) / 2.0) * 64.0, // 画面中央を基準に横連結
                enemy.y + 30.0,
                DX_PI / 2.0, // 真下へ
                2.0,
                img_enemyShotLaser[6]);
        }
    }

    MoveShots(pEnemyShotSet);
}

// ------------------------------------------------------------
// 敵本体のパターン: 界面喰らい（Cannibal HUD）
// ------------------------------------------------------------
void EnemyPat_WorldsFirst_Zai()
{
    static int moveDir;
    int phase = count % 240; // 4秒サイクルの位相

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        ghostIdx = 0;
        for (int i = 0; i < 130; i++)ghostX[i] = ghostY[i] = 0.0;
        absorbedIdx = 0;
    }
    else {
        // 残像バッファへプレイヤー位置を記録（残像弾「過去の自分」の材料）
        ghostX[ghostIdx] = player.x;
        ghostY[ghostIdx] = player.y;
        ghostIdx = (ghostIdx + 1) % 130;

        if (phase >= 80 && phase < 160) {
            // 喰らい期間: 画面中央へ寄って喰らい態勢を取る（視覚的な予告も兼ねる）
            double d = 240.0 - enemy.x;
            if (d > 0.5)       enemy.x += 0.5;
            else if (d < -0.5) enemy.x -= 0.5;
        }
        else {
            // 通常期間: 左右往復
            enemy.x += 0.98 * (double)moveDir/3;
            if (count % 120 == 60) moveDir *= -1;
        }
    }

    // (2) 残像弾: 「過去の自分」はパターン中ずっと1個だけ常駐する
    if (count == 2+5) {
        AddShotSet(ShotGhost, enemy.x, enemy.y, 0.0);
    }

    // (3) 時限弾: サイクル前半に10フレームごとに1発、計8発を浮遊設置
    if (phase < 80 && phase % 10 == 0) {
        AddShotSet(ShotTimeBomb, enemy.x, enemy.y + 10.0, 0.0);
    }

    // (1) 喰らい: サイクル中盤の開始で予告音→転化弾セット生成。
    //     以降80フレーム、敵付近へ届いた自機弾が喰られて撃ち返される
    if (phase == 80) {
        StopAndPlaySoundMem(sound_enemyCharge);
        AddShotSet(ShotCannibal, enemy.x, enemy.y, 0.0);
    }

    // (4) HP帯: サイクル後半の開始で発射（削ったHP量に比例して幅が伸びる）
    if (phase == 160) {
        AddShotSet(ShotHpBarRain, enemy.x, enemy.y + 30.0, DX_PI / 2.0);
    }
}