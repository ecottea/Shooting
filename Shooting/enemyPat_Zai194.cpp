//=============================================================================
//  弾幕パターン: 「ループルの涙 ―折れた尾から全壊する―」
//  (オランダの涙 / Prince Rupert's Drop モチーフ)
//
//  <モチーフの再現>
//   ・頭部……ハンマーでも砕けない「無敵の頭」→ 大玉を敷き詰めたガラスの塊。
//             触れれば危険(通常の敵弾扱い)だが、壊す入口は尾だけ。
//   ・尾部……指で弾くだけで全体が爆散する「脆い尾」→ 中玉を連ねた細い珠。
//             プレイヤー弾を当てるとヒビ(白フラッシュ)が入り、
//             ストレスが溜まると尾が折れて全壊が始まる。
//   ・全壊……折れた位置から亀裂が伝播し、構造弾が順に「硝片」へ変わって爆散。
//             頭部中心が砕ける瞬間、24方向の炸裂で締める。
//   ・涙………全壊後、敵は重力に従って落ちる「涙」(中楕円弾)を流し、
//             画面下端で飛沫(小玉)を上げる。しばらくすると滴を再構築する。
//
//  <全壊のトリガー(いずれか先に満たした方)>
//   1. 敵HPが閾値(150 → 100 → 50)を下回る
//   2. 尾部に自機弾を合計14フレーム分ほど当てる(尾を折る)
//   3. 滴の完成から600フレーム経過(経年劣化で自壊)
//
//  <使用素材(enemyPat_sampleForAI.cpp の一覧から抜粋)>
//   弾種: 大玉(頭部) / 中玉(尾部・頭部炸裂) / 菱形弾+銃弾(硝片) /
//         中楕円弾(涙) / 小玉(飛沫)   ※鱗弾・短レーザーは不使用
//   色  : 3:シアン(ガラス本体) 6:白(縁取り・破片・飛沫) 4:青(涙・針状破片)
//   効音: sound_enemyCharge(形成予告) / light(尾にヒビ) / extreme(全壊開始) /
//         heavy(頭部炸裂) / medium(涙の雨)
//
//  <実装上の注意>
//   ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメント、
//     画面外に出た弾の消去はメインルーチン側で行われる前提。
//     (本ファイル内で delete するのは「硝片への変換」と「涙の着地」の2箇所のみ)
//   ・弾/セットはプール再利用のため param に前の弾の値が残る可能性がある。
//     そこで生成時に必ず全 param を初期化している(margin/alive も規定値に戻す)。
//   ・GetRand(x) は 0～x の x+1 種を返す。範囲・確率の計算は常にこの仕様で考慮。
//   ・GetRand は seed 保存によりリプレイ再現可能(サンプルの注記に準拠)。
//=============================================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

//-----------------------------------------------------------------------------
// ファイル内共有状態 (EnemyPat_PrinceRupertsDrop_Zai と各ショットパターン間の連絡用)
//-----------------------------------------------------------------------------
static int g_nextHpThreshold = 150;   // 次に全壊するHP閾値(全壊ごとに-50)
static int g_collapseCount = -1;    // 全壊開始フレーム(count値)。未崩壊は -1
static int g_structSetId = 0;     // 現在の滴セット識別子(消失検出用)

//-----------------------------------------------------------------------------
// 汎用: 敵弾をセットへ追加して返す (param 全初期化: プール再利用対策)
//-----------------------------------------------------------------------------
static sEnemyShot* AddShot(sEnemyShotSet* pSet, double x, double y,
    double muki, double speed, int kind)
{
    sEnemyShot* p = new sEnemyShot;

    p->x = x;
    p->y = y;
    p->muki = muki;
    p->speed = speed;
    p->kind = kind;
    p->margin = 20.0;   // 規定値に戻すのみ(値は変更しないこと)

    for (int i = 0; i < 16; i++) {
        p->param_i[i] = 0;
        p->param_d[i] = 0.0;
    }

    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;

    return p;
}

//-----------------------------------------------------------------------------
// 汎用: 弾をリンクリストから外して消滅させる
//-----------------------------------------------------------------------------
static void RemoveShot(sEnemyShot* p)
{
    p->prev->next = p->next;
    p->next->prev = p->prev;
    delete p;
}

//-----------------------------------------------------------------------------
// 汎用: 効音を鳴らす (鳴りっぱなし防止のため停止してから再生)
//-----------------------------------------------------------------------------
static void PlayShotSound(int soundHandle)
{
    if (CheckSoundMem(soundHandle)) StopSoundMem(soundHandle);
    PlaySoundMem(soundHandle, DX_PLAYTYPE_BACK);
}

//-----------------------------------------------------------------------------
// 構造用弾 1 個を「硝片」に変えて爆散させる
//   各所から: 自機狙いの菱形弾1 + ランダム方向の菱形弾2 + 高速の銃弾2
//   頭部中心だった弾からは追加で 24 方向の中玉炸裂
//-----------------------------------------------------------------------------
static void BurstShot(sEnemyShotSet* pSet, sEnemyShot* p)
{
    double x = p->x, y = p->y;
    int isCore = p->param_i[5];

    RemoveShot(p);

    double aim = atan2(player.y - y, player.x - x);

    // 自機を狙う破片(菱形弾・中速)
    AddShot(pSet, x, y, aim, 4.2,
        img_enemyShotDiamond[GetRand(1) ? 6 : 3])->param_i[0] = 3;

    // ランダム方向の破片(菱形弾) 2発
    for (int i = 0; i < 2*2; i++) {
        AddShot(pSet, x, y, GetRand(628) / 100.0, 3.0 + GetRand(160) / 100.0,
            img_enemyShotDiamond[GetRand(1) ? 6 : 3])->param_i[0] = 3;
    }

    // 高速の針状破片(銃弾) 2発  ※「ガラスが割れる」鋭さの表現
    for (int i = 0; i < 2*2; i++) {
        AddShot(pSet, x, y, GetRand(628) / 100.0, 5.8 + GetRand(140) / 100.0,
            img_enemyShotBullet[GetRand(1) ? 4 : 3])->param_i[0] = 3;
    }

    // 頭部の中心だった弾: 24方向の炸裂で全壊の締め
    if (isCore) {
        for (int i = 0; i < 24*2; i++) {
            AddShot(pSet, x, y, i * DX_PI * 2.0 / 24.0/2, 3.4,
                img_enemyShotMediumBall[(i % 2) ? 6 : 3])->param_i[0] = 3;
        }
        PlayShotSound(sound_enemyShot_heavy);
    }
}

//-----------------------------------------------------------------------------
// 滴(ガラスの構造)セットのショットパターン
//
//  セット param_i[0]: 状態  0:形成中 1:安定 2:崩壊中 3:崩壊後(破片のみ)
//         param_i[1]: 形成済みの尾の珠数
//         param_i[2]: 尾が受けたストレス合計(自機弾の接近フレーム数)
//         param_i[3]: 未崩壊の構造弾の残り数
//         param_i[4]: ヒビ音の間引きタイマ
//         param_d[4,5]: 最後に攻撃された尾の珠の位置(崩壊起点)
//         param_i[15]: セット識別子(EnemyPat_PrinceRupertsDrop_Zai 側の消失検出用)
//
//  弾   param_i[0]: 役割  1:頭部 2:尾部 3:硝片・炸裂弾
//       param_i[3]: 崩壊予定フレーム(セットcount絶対値)
//       param_i[4]: ヒビの白フラッシュタイマ
//       param_i[5]: 頭部中心フラグ
//       param_d[0,1]: 敵本体からのオフセット(形成・安定時に追従)
//-----------------------------------------------------------------------------
static void ShotPattern_Drop(sEnemyShotSet* pEnemyShotSet)
{
    //----- 状態遷移・生成 -----
    if (pEnemyShotSet->param_i[0] == 0) {                       // 形成中
        if (pEnemyShotSet->count == 0) {
            PlayShotSound(sound_enemyCharge);                   // 予告音

            // 頭部の中心(大玉・シアン)
            sEnemyShot* p = AddShot(pEnemyShotSet, enemy.x, enemy.y,
                0.0, 0.0, img_enemyShotLargeBall[3]);
            p->param_i[0] = 1;          // 役割: 頭部
            p->param_i[5] = 1;          // 頭部中心
            p->param_d[0] = 0.0;
            p->param_d[1] = 62.0;       // 本体の下にぶら下がる
        }
        if (pEnemyShotSet->count == 16) {                       // 内環: 大玉6個
            for (int i = 0; i < 6; i++) {
                double a = i * DX_PI * 2.0 / 6.0;
                sEnemyShot* p = AddShot(pEnemyShotSet, enemy.x, enemy.y,
                    0.0, 0.0, img_enemyShotLargeBall[3]);
                p->param_i[0] = 1;
                p->param_d[0] = cos(a) * 42.0;
                p->param_d[1] = 62.0 + sin(a) * 42.0;
            }
        }
        if (pEnemyShotSet->count == 32) {                       // 外環: 大玉10個(白の縁)
            for (int i = 0; i < 10; i++) {
                double a = i * DX_PI * 2.0 / 10.0;
                sEnemyShot* p = AddShot(pEnemyShotSet, enemy.x, enemy.y,
                    0.0, 0.0, img_enemyShotLargeBall[6]);
                p->param_i[0] = 1;
                p->param_d[0] = cos(a) * 82.0;
                p->param_d[1] = 62.0 + sin(a) * 82.0;
            }
        }
        // 尾: 中玉12個を1珠ずつ下へ伸ばしていく
        if (pEnemyShotSet->count >= 60 && pEnemyShotSet->param_i[1] < 12 &&
            (pEnemyShotSet->count - 60) % 6 == 0) {
            int k = pEnemyShotSet->param_i[1]++;
            sEnemyShot* p = AddShot(pEnemyShotSet, enemy.x, enemy.y + 36.0,
                0.0, 0.0, img_enemyShotMediumBall[3]);
            p->param_i[0] = 2;          // 役割: 尾部
            p->param_d[0] = 0.0;
            p->param_d[1] = 128.0 + k * 13.0;
        }
        if (pEnemyShotSet->count >= 150) {
            pEnemyShotSet->param_i[0] = 1;                      // 形成完了 → 安定
        }
    }
    else if (pEnemyShotSet->param_i[0] == 1) {                  // 安定: 崩壊監視
        int trigger = 0;

        if (pEnemyShotSet->param_i[4] > 0) pEnemyShotSet->param_i[4]--;

        // トリガー1: 敵HPが閾値を下回った
        if (g_nextHpThreshold >= 50 && enemy.hp <= g_nextHpThreshold) trigger = 1;

        // トリガー3: 完成から600フレーム経過(経年劣化で自壊)
        if (pEnemyShotSet->count >= 150 + 600) trigger = 1;

        // トリガー2: 尾部へ自機弾を当ててストレスを溜める
        if (!trigger) {
            for (sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;
                p != pEnemyShotSet->pEnemyShotHead; p = p->next) {
                if (p->param_i[0] != 2) continue;

                // 自機弾との距離を自前で判定(プレイヤー弾は読み取りのみ)
                // ※未初期化リスト(null終端/循環どちらでも)安全なようにガード
                for (sPlayerShot* ps = playerShotHead.next;
                    ps != nullptr && ps != &playerShotHead; ps = ps->next) {
                    double dx = ps->x - p->x;
                    double dy = ps->y - p->y;
                    if (dx * dx + dy * dy < 22.0 * 22.0) {
                        pEnemyShotSet->param_i[2]++;            // ストレス加算
                        p->param_i[4] = 14;                     // 白くフラッシュ
                        pEnemyShotSet->param_d[4] = p->x;       // 崩壊起点候補
                        pEnemyShotSet->param_d[5] = p->y;
                        if (pEnemyShotSet->param_i[4] <= 0) {   // ヒビ音(間引き)
                            PlayShotSound(sound_enemyShot_light);
                            pEnemyShotSet->param_i[4] = 10;
                        }
                        break;
                    }
                }
            }
            if (pEnemyShotSet->param_i[2] >= 14) trigger = 1;
        }

        if (trigger) {
            // 崩壊開始。亀裂の起点 = ストレスで折られた位置(無攻撃なら尾の先端)
            double sx = 0.0, sy = 0.0;

            if (pEnemyShotSet->param_i[2] >= 14) {
                sx = pEnemyShotSet->param_d[4];
                sy = pEnemyShotSet->param_d[5];
            }
            else {
                sEnemyShot* pTip = nullptr;
                for (sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;
                    p != pEnemyShotSet->pEnemyShotHead; p = p->next) {
                    if (p->param_i[0] == 2 &&
                        (!pTip || p->param_d[1] > pTip->param_d[1])) pTip = p;
                }
                if (pTip) { sx = pTip->x; sy = pTip->y; }
            }

            // 各構造弾へ「亀裂の到達時刻」= 起点からの距離に比例して設定
            // ★調整: 0.55 = 伝播速度(フレーム/ピクセル)。小さいほど瞬間的に割れる
            int remain = 0;
            for (sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;
                p != pEnemyShotSet->pEnemyShotHead; p = p->next) {
                if (p->param_i[0] != 1 && p->param_i[0] != 2) continue;
                double dx = p->x - sx;
                double dy = p->y - sy;
                p->param_i[3] = pEnemyShotSet->count + 2 +
                    (int)(sqrt(dx * dx + dy * dy) * 0.55);
                remain++;
            }
            pEnemyShotSet->param_i[3] = remain;
            pEnemyShotSet->param_i[0] = 2;                      // 崩壊中へ

            g_nextHpThreshold -= 50;                            // 次の閾値を下げる
            if (g_nextHpThreshold < 0) g_nextHpThreshold = 0;
            g_collapseCount = count;                            // 本体側へ全壊開始を通知

            PlayShotSound(sound_enemyShot_extreme);
        }
    }

    //----- 各弾の更新 -----
    sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;
    while (p != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = p->next;

        if (p->param_i[0] == 1 || p->param_i[0] == 2) {         // 構造弾
            if (pEnemyShotSet->param_i[0] < 2) {
                // 形成・安定: 敵本体へゆるやかに追従(滴がぶら下がっている)
                double tx = enemy.x + p->param_d[0];
                double ty = enemy.y + p->param_d[1];
                if (p->param_i[0] == 2) {                       // 尾は振り子のように揺れる
                    tx += sin(pEnemyShotSet->count * 0.055) *
                        (p->param_d[1] - 110.0) * 0.20;
                    p->kind = img_enemyShotMediumBall[(p->param_i[4] > 0) ? 6 : 3];
                    if (p->param_i[4] > 0) p->param_i[4]--;
                }
                p->x += (tx - p->x) * 0.12;
                p->y += (ty - p->y) * 0.12;
            }
            else if (pEnemyShotSet->count >= p->param_i[3]) {   // 亀裂が到達 → 爆散
                BurstShot(pEnemyShotSet, p);
                pEnemyShotSet->param_i[3]--;
            }
            // 崩壊中の未崩壊部分はその場に凍りつく(ガラスが硬直する)
        }
        else {                                                  // 硝片・炸裂弾: 直進
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            if (p->speed > 1.2) p->speed *= 0.995;              // 破片は徐々に減速する
        }

        p = pNext;
    }

    if (pEnemyShotSet->param_i[0] == 2 && pEnemyShotSet->param_i[3] <= 0) {
        pEnemyShotSet->param_i[0] = 3;                          // 崩壊完了
    }
}

//-----------------------------------------------------------------------------
// 涙の雨セットのショットパターン
//  弾 param_i[0]: 5:涙(画面下端で跳ねる) 6:飛沫(跳ね上げられた小玉)
//     param_d[0,1]: 速度(重力 0.11/フレームを下方向へ加算)
//-----------------------------------------------------------------------------
static void ShotPattern_Rain(sEnemyShotSet* pEnemyShotSet)
{
    // 敵の左右から涙を吐き出す (12フレーム毎に2滴)
    if (pEnemyShotSet->count <= 288 && pEnemyShotSet->count % 6 == 0) {
        if (pEnemyShotSet->count == 0) PlayShotSound(sound_enemyShot_medium);
        for (int side = 0; side < 2; side++) {
            double sign = (side == 0) ? -1.0 : 1.0;
            sEnemyShot* p = AddShot(pEnemyShotSet,
                enemy.x + sign * (14.0 + GetRand(30)),
                enemy.y + 12.0, 0.0, 0.0,
                img_enemyShotMediumOval[4]);
            p->param_i[0] = 5;                                  // 涙
            p->param_d[0] = sign * (0.4 + GetRand(90) / 100.0);
            p->param_d[1] = -(2.2 + GetRand(140) / 100.0);      // 上へ跳ね出してから落ちる
        }
    }

    sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;
    while (p != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = p->next;

        p->param_d[1] += 0.11;                                  // 重力
        p->x += p->param_d[0];
        p->y += p->param_d[1];
        // 描写が向きで回転する場合に備えて、進行方向へ楕円弾の軸を揃える
        p->muki = atan2(p->param_d[1], p->param_d[0]);
        p->speed = sqrt(p->param_d[0] * p->param_d[0] +
            p->param_d[1] * p->param_d[1]);

        // 涙は画面下端付近で跳ねて飛沫(小玉・白)を上げて消える
        if (p->param_i[0] == 5 && p->param_d[1] > 0 && p->y > 448.0+20) {
            double sx = p->x;
            RemoveShot(p);
            for (int i = 0; i < 2*5; i++) {
                double sign = (i == 0) ? -1.0 : 1.0;
                sEnemyShot* q = AddShot(pEnemyShotSet, sx, 444.0, 0.0, 0.0,
                    img_enemyShotSmallBall[6]);
                q->param_i[0] = 6;                              // 飛沫
                q->param_d[0] = sign * (0.7 + GetRand(90) / 100.0);
                q->param_d[1] = -(1.6 + GetRand(110) / 100.0)*3;
            }
        }

        p = pNext;
    }
}

//-----------------------------------------------------------------------------
// 汎用: ショットセットを生成してリストに繋ぐ (param 全初期化)
//-----------------------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(void (*patternFunc)(sEnemyShotSet*))
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;

    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = enemy.x;
    pEnemyShotSet->y = enemy.y + 10.0;
    pEnemyShotSet->muki = 0.0;
    pEnemyShotSet->kind = 0;
    pEnemyShotSet->alive = 60;      // 規定値に戻すのみ(プール再利用対策)

    for (int i = 0; i < 16; i++) {
        pEnemyShotSet->param_i[i] = 0;
        pEnemyShotSet->param_d[i] = 0.0;
    }

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    return pEnemyShotSet;
}

// 敵本体のパターン
void EnemyPat_PrinceRupertsDrop_Zai()
{
    static int structSpawnCount;    // 現在の滴セットを生成したフレーム
    static int rainSpawned;         // 今サイクルで涙の雨を生成済みか
    static int nextCycleCount;      // 滴を再構築するフレーム

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200;               // 200から変更しないこと

        g_nextHpThreshold = 150;
        g_collapseCount = -1;
        g_structSetId++;
        structSpawnCount = count;
        rainSpawned = 0;
        nextCycleCount = 0;

        CreateShotSet(ShotPattern_Drop)->param_i[15] = g_structSetId;
    }
    else {
        // ゆっくり左右に揺れる。泣いている間は少し落ち着かなくなる
        int weeping = (g_collapseCount >= 0);
        enemy.x = 240.0 + sin(count * 0.018) * 34.0;
        enemy.y = 48.0 + sin(count * (weeping ? 0.12 : 0.05)) *
            (weeping ? 5.0 : 3.0);
    }

    // 全壊が始まったら少し遅れて「涙の雨」セットを生成
    if (!rainSpawned && g_collapseCount >= 0 && count >= g_collapseCount + 100) {
        rainSpawned = 1;
        CreateShotSet(ShotPattern_Rain);
        nextCycleCount = count + 520;               // ★調整: 再構築までの間隔
    }

    // 涙の雨が済んだら滴を再構築(次のサイクルへ)
    if (rainSpawned && count >= nextCycleCount) {
        rainSpawned = 0;
        g_collapseCount = -1;
        g_structSetId++;
        structSpawnCount = count;
        CreateShotSet(ShotPattern_Drop)->param_i[15] = g_structSetId;
    }

    // 保険: 滴セットが崩壊前に消失していた場合は作り直す
    // (セットの削除仕様はメインルーチン側に依存するためのフェイルセーフ)
    if (!rainSpawned && g_collapseCount < 0 && count >= structSpawnCount + 60) {
        int exists = 0;
        for (sEnemyShotSet* s = enemyShotSetHead.next;
            s != &enemyShotSetHead; s = s->next) {
            if (s->patternFunc == ShotPattern_Drop &&
                s->param_i[15] == g_structSetId) exists = 1;
        }
        if (!exists) {
            g_structSetId++;
            structSpawnCount = count;
            CreateShotSet(ShotPattern_Drop)->param_i[15] = g_structSetId;
        }
    }
}