#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>


// 弾幕：万華鏡の瞳（Kaleidoscope Eye）
// 6回対称の放射弾を回転・反射させて万華鏡模様を作る
// 使用素材：中玉・小玉・菱形弾・鱗弾を中心に、シアン〜マゼンタ系の色を周期的に使用

static void ShotKaleidoscope(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    const double PI = DX_PI;
    const double TWO_PI = PI * 2.0;
    const int SYMMETRY = 6;               // 6回対称
    const double ANGLE_STEP = TWO_PI / SYMMETRY;

    // 中心座標（ショットセットの位置を万華鏡の中心とする）
    double cx = pEnemyShotSet->x;
    double cy = pEnemyShotSet->y;

    // 初期化＆最初の波
    if (pEnemyShotSet->count == 0) {
        // 予告音＋発射音
        //if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
       // PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // パラメータ初期化
        pEnemyShotSet->param_d[0] = 0.0;          // 全体の回転角
        pEnemyShotSet->param_d[1] = 0.015;        // 回転速度（徐々に加速させる）
        pEnemyShotSet->param_i[0] = 0;            // 波の番号
        pEnemyShotSet->param_i[1] = 0;            // 色シフト用
        pEnemyShotSet->alive = 360;               // 長めに生存させる

        // 最初の放射波：6方向 × 4本の扇
        for (int s = 0; s < SYMMETRY; s++) {
            double baseAng = s * ANGLE_STEP;
            for (int k = 0; k < 4; k++) {
                pEnemyShot = new sEnemyShot;
                double offset = (k - 1.5) * 0.09;   // 扇の広がり
                pEnemyShot->x = cx + cos(baseAng + offset) * 8.0;
                pEnemyShot->y = cy + sin(baseAng + offset) * 8.0;
                pEnemyShot->muki = baseAng + offset;
                pEnemyShot->speed = 1.6 + k * 0.25;

                // 色と種類（シアン・青・マゼンタ中心）
                int col = (s + k + pEnemyShotSet->param_i[1]) % 5;
                int colorIdx;
                switch (col) {
                case 0: colorIdx = 3; break; // シアン
                case 1: colorIdx = 4; break; // 青
                case 2: colorIdx = 5; break; // マゼンタ
                case 3: colorIdx = 2; break; // 緑
                default: colorIdx = 1; break; // 黄
                }

                // 種類を混ぜる（中玉メイン、菱形・小玉・鱗でアクセント）
                int type = (s + k) % 4;
                if (type == 0) {
                    pEnemyShot->kind = img_enemyShotMediumBall[colorIdx];
                }
                else if (type == 1) {
                    pEnemyShot->kind = img_enemyShotDiamond[colorIdx];
                }
                else if (type == 2) {
                    pEnemyShot->kind = img_enemyShotSmallBall[colorIdx];
                }
                else {
                    pEnemyShot->kind = img_enemyShotScale[colorIdx];
                }
                pEnemyShot->margin = 240;

                // 個別パラメータ
                pEnemyShot->param_i[0] = 0;           // バウンス済みフラグ
                pEnemyShot->param_d[0] = baseAng;     // 基準対称角
                pEnemyShot->param_d[1] = offset;      // 扇内オフセット
                pEnemyShot->param_d[2] = 90.0 + GetRand(40); // バウンス開始距離

                // リスト接続
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 回転速度の緩やかな加速（万華鏡を回す感じ）
    if (pEnemyShotSet->count > 0 && pEnemyShotSet->count % 90 == 0) {
        pEnemyShotSet->param_d[1] += 0.003;
        if (pEnemyShotSet->param_d[1] > 0.04) pEnemyShotSet->param_d[1] = 0.04;
    }
    pEnemyShotSet->param_d[0] += pEnemyShotSet->param_d[1];

    // 定期的に新しい波を追加（色をシフトさせて模様変化）
    if (pEnemyShotSet->count > 0 && pEnemyShotSet->count % 55 == 0 && pEnemyShotSet->param_i[0] < 5) {
        pEnemyShotSet->param_i[0]++;
        pEnemyShotSet->param_i[1] = (pEnemyShotSet->param_i[1] + 1) % 5;

        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        double rot = pEnemyShotSet->param_d[0];
        for (int s = 0; s < SYMMETRY; s++) {
            double baseAng = s * ANGLE_STEP + rot * 0.5; // 既存回転を少し取り込む
            for (int k = 0; k < 3; k++) {
                pEnemyShot = new sEnemyShot;
                double offset = (k - 1.0) * 0.12;
                pEnemyShot->x = cx + cos(baseAng + offset) * 6.0;
                pEnemyShot->y = cy + sin(baseAng + offset) * 6.0;
                pEnemyShot->muki = baseAng + offset;
                pEnemyShot->speed = 1.4 + k * 0.3 + (pEnemyShotSet->param_i[0] * 0.08);

                int col = (s + k + pEnemyShotSet->param_i[1]) % 5;
                int colorIdx;
                switch (col) {
                case 0: colorIdx = 3; break;
                case 1: colorIdx = 4; break;
                case 2: colorIdx = 5; break;
                case 3: colorIdx = 2; break;
                default: colorIdx = 1; break;
                }

                int type = (s * 2 + k + pEnemyShotSet->param_i[0]) % 4;
                if (type == 0) pEnemyShot->kind = img_enemyShotMediumBall[colorIdx];
                else if (type == 1) pEnemyShot->kind = img_enemyShotDiamond[colorIdx];
                else if (type == 2) pEnemyShot->kind = img_enemyShotSmallBall[colorIdx];
                else pEnemyShot->kind = img_enemyShotScale[colorIdx];
                pEnemyShot->margin = 240;

                pEnemyShot->param_i[0] = 0;
                pEnemyShot->param_d[0] = baseAng;
                pEnemyShot->param_d[1] = offset;
                pEnemyShot->param_d[2] = 80.0 + GetRand(50);

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // 中盤で一度大きく収束→再拡散の「瞳」演出
    bool forceInward = (pEnemyShotSet->count >= 180 && pEnemyShotSet->count < 210);

    // 弾の更新
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 中心からの距離
        double dx = pShot->x - cx;
        double dy = pShot->y - cy;
        double dist = sqrt(dx * dx + dy * dy);

        // バウンス（反射）処理：一定距離で速度を反転させ、鏡で跳ね返ったように見せる
        if (pShot->param_i[0] == 0 && dist > pShot->param_d[2]) {
            pShot->speed = -pShot->speed * 0.85;  // 少し減衰して反転
            pShot->param_i[0] = 1;                // バウンス済み

            // わずかに角度をずらして非対称性を出しすぎないようにする
            pShot->muki += (GetRand(20) - 10) / 180.0 * PI * 0.15;
        }

        // 強制収束フェーズ
        if (forceInward && dist > 30.0) {
            // 中心方向へ向ける
            double toCenter = atan2(cy - pShot->y, cx - pShot->x);
            pShot->muki = toCenter;
            if (pShot->speed > 0.0) pShot->speed = -fabs(pShot->speed);
            else pShot->speed = -2.2;
        }

        // 通常移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // 全体回転の影響を少し加える（万華鏡を回している感じ）
        // 速度が正のときだけ軽く角速度を乗せる
        if (pShot->speed > 0.3) {
            pShot->muki += pEnemyShotSet->param_d[1] * 0.6;
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_Kaleidoscope_Grok()
{
    static int moveDir;
    static int waveCount;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 170.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDir = 1;
        waveCount = 0;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x += 0.7 * (double)moveDir;
        if (enemy.x > 320.0) moveDir = -1;
        if (enemy.x < 160.0) moveDir = 1;

        // わずかに上下にも揺らす
        enemy.y = 170.0 + sin(count * 0.03) * 12.0;
    }

    // 一定間隔で万華鏡ショットセットを生成
    // 最初は早めに、その後は間隔を空けて重なりを作る
    int interval = (waveCount < 2) ? 40 : 70;
    if (count % interval == 1 && waveCount < 8+99999) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKaleidoscope;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 5.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = waveCount;
        pEnemyShotSet->alive = 400;   // 十分長く生存

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;

        waveCount++;
    }
}
