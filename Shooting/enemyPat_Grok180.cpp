#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>


// 弾幕：雪だるまの解凍
// 使用素材：
//   弾   : 小玉(白/シアン), 中玉(白), 大玉(白)
//   効果音: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyCharge

static void ShotSnowman(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // 初期化（最初の1フレームのみ）
    if (pEnemyShotSet->count == 0) {
        pEnemyShotSet->alive = 300;          // パターン全体が終わるまで十分長く
        pEnemyShotSet->param_i[0] = 0;       // フェーズ管理用
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
    }

    //--------------------------------------------------
    // フェーズ0：降雪（count 0〜89）
    //--------------------------------------------------
    if (pEnemyShotSet->count < 90) {
        if (pEnemyShotSet->count % 4 == 0) {
            // 小玉を3発ほど降らせる（白とシアンを混在）
            for (int i = 0; i < 3; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = 30.0 + GetRand(420);
                pEnemyShot->y = -15.0 - GetRand(20);
                pEnemyShot->muki = DX_PI * 0.5 + (GetRand(30) - 15) / 180.0 * DX_PI; // ほぼ真下
                pEnemyShot->speed = 1.1 + GetRand(90) / 100.0;
                pEnemyShot->kind = (GetRand(1) == 0) ? img_enemyShotSmallBall[6] : img_enemyShotSmallBall[3]; // 白 or シアン
                pEnemyShot->param_i[0] = 0;  // 通常弾

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
            if (pEnemyShotSet->count % 12 == 0) {
                if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
                PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
            }
        }
    }

    //--------------------------------------------------
    // フェーズ1：雪だるま形成（count == 90）
    //--------------------------------------------------
    if (pEnemyShotSet->count == 90) {
        const double cx = 240.0;
        const double cy = 170.0;

        // 土台（大玉）
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = cx;
        pEnemyShot->y = cy + 38.0;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotLargeBall[6]; // 白
        pEnemyShot->param_i[0] = 1; // 胴体識別
        pEnemyShot->param_d[0] = 0.0; // 後で速度を入れる用
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 胴（大玉）
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = cx;
        pEnemyShot->y = cy;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotLargeBall[6];
        pEnemyShot->param_i[0] = 1;
        pEnemyShot->param_d[0] = 0.0;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 頭（中玉〜大玉寄り）
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = cx;
        pEnemyShot->y = cy - 36.0;
        pEnemyShot->muki = 0.0;
        pEnemyShot->speed = 0.0;
        pEnemyShot->kind = img_enemyShotMediumBall[6]; // 少し小さめの白
        pEnemyShot->param_i[0] = 1;
        pEnemyShot->param_d[0] = 0.0;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    //--------------------------------------------------
    // フェーズ2：解凍・崩壊開始（count == 120）
    //--------------------------------------------------
    if (pEnemyShotSet->count == 120) {
        // 胴体弾に放射方向と速度を与える
        sEnemyShot* p = pEnemyShotSet->pEnemyShotHead->next;
        int bodyIdx = 0;
        while (p != pEnemyShotSet->pEnemyShotHead) {
            if (p->param_i[0] == 1) {
                // 下方向寄りに放射
                double baseAng = DX_PI * 0.5 + (bodyIdx - 1) * 0.45;
                p->muki = baseAng + (GetRand(40) - 20) / 180.0 * DX_PI;
                p->speed = 0.7 + GetRand(40) / 100.0;
                p->param_d[0] = p->speed; // 保存
                bodyIdx++;
            }
            p = p->next;
        }

        // 左腕（中玉を斜め下に直線配置して飛ばす）
        for (int i = 0; i < 5; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 240.0 - 20.0 - i * 12.0;
            pEnemyShot->y = 170.0 + i * 6.0;
            pEnemyShot->muki = DX_PI * 0.75 + (GetRand(20) - 10) / 180.0 * DX_PI; // 左下
            pEnemyShot->speed = 1.6 + GetRand(50) / 100.0;
            pEnemyShot->kind = img_enemyShotMediumBall[6];
            pEnemyShot->param_i[0] = 2; // 腕識別
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 右腕
        for (int i = 0; i < 5; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 240.0 + 20.0 + i * 12.0;
            pEnemyShot->y = 170.0 + i * 6.0;
            pEnemyShot->muki = DX_PI * 0.25 + (GetRand(20) - 10) / 180.0 * DX_PI; // 右下
            pEnemyShot->speed = 1.6 + GetRand(50) / 100.0;
            pEnemyShot->kind = img_enemyShotMediumBall[6];
            pEnemyShot->param_i[0] = 2;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 頭上からの噴き出し（上方向に中玉→小玉化イメージで小玉を多めに）
        for (int i = 0; i < 12; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 240.0 + (GetRand(30) - 15);
            pEnemyShot->y = 134.0;
            pEnemyShot->muki = -DX_PI * 0.5 + (GetRand(80) - 40) / 180.0 * DX_PI; // 上方向扇状
            pEnemyShot->speed = 2.0 + GetRand(100) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[6];
            pEnemyShot->param_i[0] = 0;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 中心からの放射小弾
        for (int i = 0; i < 16; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 240.0;
            pEnemyShot->y = 170.0;
            pEnemyShot->muki = i * (DX_PI * 2.0 / 16.0) + (GetRand(10) - 5) / 180.0 * DX_PI;
            pEnemyShot->speed = 1.4 + GetRand(60) / 100.0;
            pEnemyShot->kind = img_enemyShotSmallBall[3]; // シアン
            pEnemyShot->param_i[0] = 0;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    //--------------------------------------------------
    // フェーズ3：崩壊後の追加降雪と最終ばら撒き（count 150〜）
    //--------------------------------------------------
    if (pEnemyShotSet->count >= 150 && pEnemyShotSet->count < 210) {
        if (pEnemyShotSet->count % 6 == 0) {
            for (int i = 0; i < 2; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = 40.0 + GetRand(400);
                pEnemyShot->y = -10.0;
                pEnemyShot->muki = DX_PI * 0.5 + (GetRand(40) - 20) / 180.0 * DX_PI;
                pEnemyShot->speed = 1.3 + GetRand(80) / 100.0;
                pEnemyShot->kind = img_enemyShotSmallBall[6];
                pEnemyShot->param_i[0] = 0;
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 最終崩壊追加（count == 180）
    if (pEnemyShotSet->count == 180) {
        for (int i = 0; i < 20; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = 240.0 + (GetRand(60) - 30);
            pEnemyShot->y = 200.0 + (GetRand(40) - 20);
            pEnemyShot->muki = DX_PI * 0.5 + (GetRand(120) - 60) / 180.0 * DX_PI;
            pEnemyShot->speed = 1.8 + GetRand(120) / 100.0;
            pEnemyShot->kind = (i % 3 == 0) ? img_enemyShotMediumBall[6] : img_enemyShotSmallBall[6];
            pEnemyShot->param_i[0] = 0;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
    }

    //--------------------------------------------------
    // 毎フレーム：弾の移動
    //--------------------------------------------------
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 胴体弾は崩壊後に加速しつつ下方向へも落とす（溶ける感じ）
        if (pShot->param_i[0] == 1 && pEnemyShotSet->count >= 120) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki) + 0.15; // わずかに落下成分を追加
            // 速度を徐々に上げる
            pShot->speed += 0.012;
        }
        else {
            // 通常弾・腕弾
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Snowman_Grok()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x += 0.45 * (double)muki;
        if (enemy.x < 180.0) muki = 1;
        if (enemy.x > 300.0) muki = -1;
    }

    if (count % 200 == 1) {
        // 雪だるまパターンを1セットだけ生成（長寿命）
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSnowman;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 300;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
