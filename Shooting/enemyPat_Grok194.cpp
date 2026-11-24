#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// オランダの涙（プリンス・ルパートの滴）モチーフ弾幕
// 頭（中玉）＋尻尾（小玉の連なり）で滴形状を作り、
// 尻尾が破壊されると全体が粉々に砕け散る。
// ============================================================

// 1滴分の弾幕パターン
static void ShotDutchTear(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // ---- 生成フェーズ ----
    if (pEnemyShotSet->count == 0) {
        // 発射音
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // 色はシアン（ガラスっぽい）
        const int col = 3; // シアン

        // 進行方向の単位ベクトル
        double dirX = cos(pEnemyShotSet->muki);
        double dirY = sin(pEnemyShotSet->muki);

        // 尻尾の長さ（弾数）
        const int tailNum = 7;
        // 弾間隔
        const double spacing = 9.0;

        // 頭の位置を基準に、尻尾は進行方向の逆側に配置
        // 頭
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = pEnemyShotSet->muki;
        pEnemyShot->speed = 1.8 + GetRand(40) / 100.0; // 1.8〜2.2
        pEnemyShot->kind = img_enemyShotMediumBall[col];
        // 頭フラグ
        pEnemyShot->param_i[0] = 1;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 尻尾（頭の後ろに一直線）
        for (int i = 1; i <= tailNum; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x - dirX * spacing * i;
            pEnemyShot->y = pEnemyShotSet->y - dirY * spacing * i;
            pEnemyShot->muki = pEnemyShotSet->muki;
            pEnemyShot->speed = 1.8 + GetRand(40) / 100.0; // 頭と同じ速度帯
            // 少し速度を揃えるために頭の速度をコピーしたいが、後で統一する
            pEnemyShot->kind = img_enemyShotSmallBall[col];
            pEnemyShot->param_i[0] = 0; // 尻尾
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 初期弾数を記録（頭+尻尾）
        pEnemyShotSet->param_i[0] = 1 + tailNum;
        // 状態：0=生存中, 1=すでに砕けた
        pEnemyShotSet->param_i[1] = 0;
        // 共通速度をparam_dに保存（全弾で揃えるため）
        pEnemyShotSet->param_d[0] = 1.9; // 基準速度
    }

    // ---- 更新フェーズ ----
    // 現在の弾数を数える
    int currentNum = 0;
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        currentNum++;
        pShot = pShot->next;
    }

    // 弾が減っていたら（プレイヤー弾で尻尾などが破壊された）→ 砕け散る
    if (pEnemyShotSet->param_i[1] == 0 && currentNum < pEnemyShotSet->param_i[0] && currentNum > 0) {
        // 爆散音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 中心位置を概算（残っている弾の平均）
        double cx = 0.0, cy = 0.0;
        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            cx += pShot->x;
            cy += pShot->y;
            pShot = pShot->next;
        }
        if (currentNum > 0) {
            cx /= currentNum;
            cy /= currentNum;
        }

        // 残っていた滴本体の弾をすべて削除（砕けて消えた扱い）
        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            sEnemyShot* pNext = pShot->next;
            // リストから外す
            pShot->prev->next = pShot->next;
            pShot->next->prev = pShot->prev;
            delete pShot;
            pShot = pNext;
        }

        // 破片を大量発生（小玉中心、少し菱形も混ぜる）
        const int fragmentNum = 28/4 + GetRand(12/4); // 28〜40
        for (int i = 0; i < fragmentNum; i++) {
            pEnemyShot = new sEnemyShot;
            // 少しばらけた位置から
            pEnemyShot->x = cx + (GetRand(30) - 15);
            pEnemyShot->y = cy + (GetRand(30) - 15);
            // 全方向ランダム
            pEnemyShot->muki = GetRand(360) / 180.0 * DX_PI;
            pEnemyShot->speed = 1.6 + GetRand(280) / 100.0; // 1.6〜4.4
            // 色はシアン多め、白も少し
            int fcol = (GetRand(4) == 0) ? 6 : 3; // たまに白
            if (GetRand(5) == 0) {
                pEnemyShot->kind = img_enemyShotDiamond[fcol];
            }
            else {
                pEnemyShot->kind = img_enemyShotSmallBall[fcol];
            }
            pEnemyShot->margin = 40;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 状態を砕け済みに
        pEnemyShotSet->param_i[1] = 1;
        // 初期弾数を更新（破片は別扱いだが、以降の減少数検知を止める）
        pEnemyShotSet->param_i[0] = 0;
    }

    // ---- 移動 ----
    // 砕けた後は破片だけが残るので普通に動かす
    // 砕け前は滴全体を剛体的に同じ速度で動かす
    double commonSpeed = pEnemyShotSet->param_d[0];
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 砕け前は速度を統一
        if (pEnemyShotSet->param_i[1] == 0) {
            pShot->speed = commonSpeed;
            // mukiも共通のまま
        }
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体パターン
// ============================================================
void EnemyPat_PrinceRupertsDrop_Grok()
{
    static int muki;
    static int shotPhase;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shotPhase = 0;
    }
    else {
        // ゆっくり左右移動
        enemy.x += 0.85 * (double)muki;
        if (enemy.x < 80.0)  muki = 1;
        if (enemy.x > 400.0) muki = -1;
    }

    // 一定間隔でオランダの涙を複数本発射
    if (count % 55 == 1 && count > 30) {
        // プレイヤー方向を基準に扇状に3〜5本
        double baseMuki = atan2(player.y - enemy.y, player.x - enemy.x);
        int num = 3 + GetRand(2); // 3〜5

        for (int i = 0; i < num; i++) {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotDutchTear;
            pEnemyShotSet->x = enemy.x;
            pEnemyShotSet->y = enemy.y + 12.0;
            // 扇状に広げる
            double spread = (i - (num - 1) / 2.0) * 0.28*2;
            pEnemyShotSet->muki = baseMuki + spread;
            pEnemyShotSet->kind = shotPhase;
            pEnemyShotSet->alive = 180; // 少し長めに生存保証
            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
        shotPhase++;
    }
}
