#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 弾幕：圧縮・爆裂螺旋丸
static void ShotSpiral丸(sEnemyShotSet* pEnemyShotSet)
{
    int c = pEnemyShotSet->count;

    if (c == 0) {
        // ==========================================
        // Phase 0: 初期化・溜め
        // ==========================================
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        //pEnemyShotSet->margin = 64.0; // 画面外消去マージン

        // 1. 中心核：中玉 (白)
        sEnemyShot* core = new sEnemyShot;
        core->kind = img_enemyShotMediumBall[6];
        core->param_d[0] = 0.0;   // 現在の半径
        core->param_d[1] = 0.0;   // 角度
        core->param_d[2] = 0.0;   // 回転速度
        core->param_d[3] = 0.0;   // 直進速度(爆裂時用)
        core->param_d[4] = 0.0;   // 初期半径(圧縮計算用)
        core->prev = pEnemyShotSet->pEnemyShotHead->prev;
        core->next = pEnemyShotSet->pEnemyShotHead;
        core->prev->next = core;
        core->next->prev = core;

        // 2. 十字レーザー (シアン) - コアの輝き・エネルギー奔流
        for (int i = 0; i < 4*2; i++) {
            sEnemyShot* laser = new sEnemyShot;
            laser->kind = img_enemyShotLaser[3];
            laser->param_d[0] = 12.0;
            laser->param_d[1] = (DX_PI / 2.0/2) * i;
            laser->param_d[2] = 0.15; // 回転速度
            laser->param_d[3] = 0.0;
            laser->param_d[4] = 12.0;
            laser->prev = pEnemyShotSet->pEnemyShotHead->prev;
            laser->next = pEnemyShotSet->pEnemyShotHead;
            laser->prev->next = laser;
            laser->next->prev = laser;
        }

        // 3. 内側小玉 (青) - 6個 (時計回り)
        for (int i = 0; i < 6*2; i++) {
            sEnemyShot* shot = new sEnemyShot;
            shot->kind = img_enemyShotSmallBall[4];
            shot->param_d[0] = 24.0;
            shot->param_d[1] = (DX_PI * 2.0 / 6.0/2) * i;
            shot->param_d[2] = 0.12;
            shot->param_d[3] = 0.0;
            shot->param_d[4] = 24.0;
            shot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            shot->next = pEnemyShotSet->pEnemyShotHead;
            shot->prev->next = shot;
            shot->next->prev = shot;
        }

        // 4. 外側中楕円弾 (シアン) - 8個 (反時計回り、リボン的うねり表現)
        for (int i = 0; i < 8*2; i++) {
            sEnemyShot* shot = new sEnemyShot;
            shot->kind = img_enemyShotMediumOval[3];
            shot->param_d[0] = 40.0;
            shot->param_d[1] = (DX_PI * 2.0 / 8.0/2) * i;
            shot->param_d[2] = -0.08; // 逆回転でうねりを表現
            shot->param_d[3] = 0.0;
            shot->param_d[4] = 40.0;
            shot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            shot->next = pEnemyShotSet->pEnemyShotHead;
            shot->prev->next = shot;
            shot->next->prev = shot;
        }
    }

    // ==========================================
    // 毎フレームの更新処理
    // ==========================================
    if (c < 60) {
        // --- Phase 0: 溜め (圧縮) ---
        double compress = 1.0 - (c / 60.0) * 0.5;       // 半径を 1.0 -> 0.5 に圧縮
        double speed_up = 1.0 + (c / 60.0) * 1.5;       // 回転速度を上昇

        sEnemyShot* shot = pEnemyShotSet->pEnemyShotHead->next;
        while (shot != pEnemyShotSet->pEnemyShotHead) {
            shot->param_d[0] = shot->param_d[4] * compress;
            shot->param_d[1] += shot->param_d[2] * speed_up;
            shot->muki = shot->param_d[1]; // レーザー等の向きを回転に追従させる

            shot->x = pEnemyShotSet->x + shot->param_d[0] * cos(shot->param_d[1]);
            shot->y = pEnemyShotSet->y + shot->param_d[0] * sin(shot->param_d[1]);

            // 中心核の点滅演出
            if (shot->param_d[4] == 0.0) {
                if ((c / 4) % 2 == 0) {
                    shot->kind = img_enemyShotMediumBall[6]; // 白
                }
                else {
                    shot->kind = img_enemyShotMediumBall[3]; // シアン
                }
            }
            shot = shot->next;
        }
    }
    else if (c < 120) {
        // --- Phase 1: 飛翔 ---
        if (c == 60) {
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
            // プレイヤーへの発射角度を確定
            pEnemyShotSet->param_d[5] = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        }

        // 弾幕全体をプレイヤー方向へ直進移動
        double speed = 3.5;
        pEnemyShotSet->x += speed * cos(pEnemyShotSet->param_d[5]);
        pEnemyShotSet->y += speed * sin(pEnemyShotSet->param_d[5]);

        // さらに高速回転させる
        double speed_up = 2.5 + ((c - 60) / 60.0) * 2.0;

        sEnemyShot* shot = pEnemyShotSet->pEnemyShotHead->next;
        while (shot != pEnemyShotSet->pEnemyShotHead) {
            shot->param_d[1] += shot->param_d[2] * speed_up;
            shot->muki = shot->param_d[1];

            shot->x = pEnemyShotSet->x + shot->param_d[0] * cos(shot->param_d[1]);
            shot->y = pEnemyShotSet->y + shot->param_d[0] * sin(shot->param_d[1]);

            shot = shot->next;
        }
    }
    else {
        // --- Phase 2: 爆裂 (スパイラルバースト) ---
        if (c == 120) {
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

            sEnemyShot* shot = pEnemyShotSet->pEnemyShotHead->next;
            while (shot != pEnemyShotSet->pEnemyShotHead) {
                if (shot->param_d[4] == 0.0) {
                    // 中心核 -> 爆発の閃光として大玉に変化し拡散
                    shot->kind = img_enemyShotLargeBall[6];
                    shot->param_d[3] = 1.5;
                    shot->param_d[1] = atan2(player.y - shot->y, player.x - shot->x);
                }
                else if (shot->kind == img_enemyShotLaser[3]) {
                    // レーザーも閃光として大玉に変化し、急速に拡散して消滅
                    shot->kind = img_enemyShotLargeBall[6];
                    shot->param_d[3] = 4.0;
                }
                else {
                    // 回転していた弾を、現在の角度のまま直進させる(螺旋を描いて飛び散る)
                    // GetRand(20)/10.0 で 0.0~2.0 のばらつきを与え、自然な爆発を演出
                    shot->param_d[3] = 6.0 + GetRand(20) / 10.0;
                }
                shot = shot->next;
            }

            // 衝撃波リングの追加生成 (白の小玉で円周を埋める)
            for (int i = 0; i < 16*2; i++) {
                sEnemyShot* wave = new sEnemyShot;
                wave->x = pEnemyShotSet->x;
                wave->y = pEnemyShotSet->y;
                wave->kind = img_enemyShotSmallBall[6]; // 白
                wave->param_d[0] = 10.0;
                wave->param_d[1] = (DX_PI * 2.0 / 16.0/2) * i;
                wave->param_d[2] = 0.0;
                wave->param_d[3] = 5.5; // 直進速度
                wave->param_d[4] = 10.0;
                wave->prev = pEnemyShotSet->pEnemyShotHead->prev;
                wave->next = pEnemyShotSet->pEnemyShotHead;
                wave->prev->next = wave;
                wave->next->prev = wave;
            }
        }

        // 爆裂後の直進更新
        sEnemyShot* shot = pEnemyShotSet->pEnemyShotHead->next;
        while (shot != pEnemyShotSet->pEnemyShotHead) {
            if (shot->param_d[3] > 0) {
                // 直進モード
                shot->x += shot->param_d[3] * cos(shot->param_d[1]);
                shot->y += shot->param_d[3] * sin(shot->param_d[1]);
            }
            else {
                // 念のためのフォールバック(中心座標追従)
                shot->x = pEnemyShotSet->x + shot->param_d[0] * cos(shot->param_d[1]);
                shot->y = pEnemyShotSet->y + shot->param_d[0] * sin(shot->param_d[1]);
            }
            shot = shot->next;
        }

        // 一定時間経過で弾幕セット自体を消去フラグへ
        if (c > 180) {
            pEnemyShotSet->alive = 0;
        }
    }
}

// 敵本体のパターン (AI作成用関数名)
void EnemyPat_Rasengan_Qwen()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 120フレーム(約2秒)ごとに螺旋丸を発射
    if (count % 120 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotSpiral丸;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 200; // 生存保証フレーム

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}