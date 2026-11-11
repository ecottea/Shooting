#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
// 棒人間のポーズチェンジ弾幕
// 既存弾（小玉・中玉・鱗弾など）を組み合わせて棒人間を形成し、
// ポーズ変化に合わせて弾を飛ばす
// ============================================================
static void ShotStickmanPose(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // -----------------------------------------------
    // 初期化：棒人間を構成する弾を生成（count == 0）
    // -----------------------------------------------
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // 棒人間の中心位置（画面中央寄り）
        const double cx = pEnemyShotSet->x;
        const double cy = pEnemyShotSet->y;

        // 色はシアン寄り（4）を基本に、頭は白（6）
        const int colBody = 4;   // シアン
        const int colHead = 6;   // 白
        const int colLimb = 3;   // シアン系

        // ---------- 頭（中玉1つ） ----------
        {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = cx;
            pEnemyShot->y = cy - 58.0;
            pEnemyShot->muki = 0.0;
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotMediumBall[colHead];
            pEnemyShot->param_i[0] = 0;          // 役割：頭
            pEnemyShot->param_d[0] = 0.0;
            pEnemyShot->param_d[1] = -58.0;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---------- 胴体（小玉を縦に7つ） ----------
        for (int i = 0; i < 7; i++) {
            pEnemyShot = new sEnemyShot;
            double oy = -32.0 + i * 13.0;
            pEnemyShot->x = cx;
            pEnemyShot->y = cy + oy;
            pEnemyShot->muki = DX_PI * 0.5;      // 縦向き
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotSmallBall[colBody];
            pEnemyShot->param_i[0] = 1;          // 役割：胴体
            pEnemyShot->param_d[0] = 0.0;
            pEnemyShot->param_d[1] = oy;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---------- 左腕（鱗弾を横に6つ） ----------
        for (int i = 0; i < 6; i++) {
            pEnemyShot = new sEnemyShot;
            double ox = -16.0 - i * 15.0;
            pEnemyShot->x = cx + ox;
            pEnemyShot->y = cy - 16.0;
            pEnemyShot->muki = DX_PI;            // 左向き
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotScale[colLimb];
            pEnemyShot->param_i[0] = 2;          // 役割：左腕
            pEnemyShot->param_i[1] = i;
            pEnemyShot->param_d[0] = ox;
            pEnemyShot->param_d[1] = -16.0;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---------- 右腕（鱗弾を横に6つ） ----------
        for (int i = 0; i < 6; i++) {
            pEnemyShot = new sEnemyShot;
            double ox = 16.0 + i * 15.0;
            pEnemyShot->x = cx + ox;
            pEnemyShot->y = cy - 16.0;
            pEnemyShot->muki = 0.0;              // 右向き
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotScale[colLimb];
            pEnemyShot->param_i[0] = 3;          // 役割：右腕
            pEnemyShot->param_i[1] = i;
            pEnemyShot->param_d[0] = ox;
            pEnemyShot->param_d[1] = -16.0;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---------- 左脚（菱形弾を斜めに7つ） ----------
        for (int i = 0; i < 7; i++) {
            pEnemyShot = new sEnemyShot;
            double t = (double)i / 6.0;
            double ox = -8.0 - t * 32.0;
            double oy = 38.0 + t * 38.0;
            pEnemyShot->x = cx + ox;
            pEnemyShot->y = cy + oy;
            pEnemyShot->muki = atan2(oy - 38.0, ox + 8.0); // 脚の伸びる方向
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotDiamond[colLimb];
            pEnemyShot->param_i[0] = 4;          // 役割：左脚
            pEnemyShot->param_i[1] = i;
            pEnemyShot->param_d[0] = ox;
            pEnemyShot->param_d[1] = oy;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ---------- 右脚（菱形弾を斜めに7つ） ----------
        for (int i = 0; i < 7; i++) {
            pEnemyShot = new sEnemyShot;
            double t = (double)i / 6.0;
            double ox = 8.0 + t * 32.0;
            double oy = 38.0 + t * 38.0;
            pEnemyShot->x = cx + ox;
            pEnemyShot->y = cy + oy;
            pEnemyShot->muki = atan2(oy - 38.0, ox - 8.0); // 脚の伸びる方向
            pEnemyShot->speed = 0.0;
            pEnemyShot->kind = img_enemyShotDiamond[colLimb];
            pEnemyShot->param_i[0] = 5;          // 役割：右脚
            pEnemyShot->param_i[1] = i;
            pEnemyShot->param_d[0] = ox;
            pEnemyShot->param_d[1] = oy;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // -----------------------------------------------
    // 毎フレームの更新
    // -----------------------------------------------
    const double cx = pEnemyShotSet->x;
    const double cy = pEnemyShotSet->y;
    const int c = pEnemyShotSet->count;

    // フェーズ管理
    // 0〜39  : 形成・待機（Tポーズ）
    // 40〜89 : ポーズ1（両手を広げる + 扇状弾）
    // 90〜119: キック姿勢への変形
    // 120〜169: キック弾発射
    // 170〜  : 崩壊・拡散

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int role = pShot->param_i[0];
        int idx = pShot->param_i[1];

        // ---- ポーズ1：腕をさらに広げる（40〜89） ----
        if (c >= 40 && c < 90) {
            if (role == 2) { // 左腕
                double ox = -16.0 - idx * 16.0 - (c - 40) * 0.45;
                pShot->x = cx + ox;
                pShot->y = cy - 16.0;
                pShot->muki = DX_PI; // 左向き維持
            }
            else if (role == 3) { // 右腕
                double ox = 16.0 + idx * 16.0 + (c - 40) * 0.45;
                pShot->x = cx + ox;
                pShot->y = cy - 16.0;
                pShot->muki = 0.0; // 右向き維持
            }
        }

        // ---- キック姿勢への変形（90〜119） ----
        if (c >= 90 && c < 120) {
            double t = (double)(c - 90) / 30.0; // 0→1
            if (role == 4) { // 左脚を大きく前に出す
                double ox = -8.0 - idx * 10.0 - t * 48.0;
                double oy = 38.0 + idx * 9.0 + t * 28.0;
                pShot->x = cx + ox;
                pShot->y = cy + oy;
                pShot->muki = atan2(oy - 38.0, ox + 8.0);
            }
            else if (role == 5) { // 右脚は後ろに少し引く
                double ox = 8.0 + idx * 7.0 + t * 14.0;
                double oy = 38.0 + idx * 9.0 - t * 12.0;
                pShot->x = cx + ox;
                pShot->y = cy + oy;
                pShot->muki = atan2(oy - 38.0, ox - 8.0);
            }
            else if (role == 2) { // 左腕を少し上げる
                double ox = -16.0 - idx * 16.0 - 24.0;
                double oy = -16.0 - t * 32.0 - idx * 4.0;
                pShot->x = cx + ox;
                pShot->y = cy + oy;
                pShot->muki = atan2(oy + 16.0, ox + 16.0);
            }
            else if (role == 3) { // 右腕を頭上へ
                double ox = 16.0 + idx * 12.0;
                double oy = -16.0 - t * 52.0 - idx * 5.0;
                pShot->x = cx + ox;
                pShot->y = cy + oy;
                pShot->muki = atan2(oy + 16.0, ox - 16.0);
            }
        }

        // ---- 崩壊：外向きに加速（170〜） ----
        if (c >= 170) {
            if (pShot->speed < 0.1) {
                // 初速を与える（中心から外向き）
                double dx = pShot->x - cx;
                double dy = pShot->y - cy;
                double len = sqrt(dx * dx + dy * dy);
                if (len < 1.0) len = 1.0;
                pShot->muki = atan2(dy, dx);
                pShot->speed = 2.2 + (double)GetRand(150) / 100.0;
            }
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }

        pShot = pShot->next;
    }

    // -----------------------------------------------
    // 追加弾の発射（攻撃強化）
    // -----------------------------------------------

    // ポーズ1：腕の先端から扇状弾（より頻繁・多め）
    if (c == 48 || c == 60 || c == 72 || c == 84) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);

        // 左腕先端付近
        double leftTipX = cx - 16.0 - 5 * 16.0 - (c - 40) * 0.45;
        double leftTipY = cy - 16.0;
        // 右腕先端付近
        double rightTipX = cx + 16.0 + 5 * 16.0 + (c - 40) * 0.45;
        double rightTipY = cy - 16.0;

        for (int side = 0; side < 2; side++) {
            double baseX = (side == 0) ? leftTipX : rightTipX;
            double baseY = (side == 0) ? leftTipY : rightTipY;
            double baseAngle = (side == 0) ? DX_PI : 0.0; // 左は左向き、右は右向き

            for (int i = 0; i < 9; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = baseX;
                pEnemyShot->y = baseY;
                pEnemyShot->muki = baseAngle + (i - 4.0) * 0.16;
                pEnemyShot->speed = 2.6 + GetRand(50) / 100.0;
                pEnemyShot->kind = img_enemyShotSmallBall[2]; // 緑
                pEnemyShot->param_i[0] = 10; // 追加弾フラグ
                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
        }
    }

    // キック弾（左脚先端から直線弾を連続・多めに発射）
    if (c >= 122 && c <= 152 && (c - 122) % 4 == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);

        // キックした左脚の先端位置を概算
        double kickX = cx - 8.0 - 6 * 10.0 - 48.0;
        double kickY = cy + 38.0 + 6 * 9.0 + 28.0;

        // 自機方向
        double ang = atan2(player.y - kickY, player.x - kickX);

        for (int i = 0; i < 5; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = kickX + (GetRand(14) - 7);
            pEnemyShot->y = kickY + (GetRand(14) - 7);
            pEnemyShot->muki = ang + (GetRand(24) - 12) / 180.0 * DX_PI;
            pEnemyShot->speed = 3.8 + GetRand(80) / 100.0;
            pEnemyShot->kind = img_enemyShotBullet[0]; // 赤の銃弾
            pEnemyShot->param_i[0] = 10;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 頭上の腕から弧を描く弾（キック中・回数増）
    if (c == 128 || c == 136 || c == 144) {
        double armX = cx + 16.0 + 3 * 12.0;
        double armY = cy - 16.0 - 52.0 - 3 * 5.0;

        for (int i = 0; i < 7; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = armX;
            pEnemyShot->y = armY;
            pEnemyShot->muki = DX_PI * 0.5 + (i - 3.0) * 0.20; // 下方向扇状
            pEnemyShot->speed = 2.2 + i * 0.18;
            pEnemyShot->kind = img_enemyShotScale[1]; // 黄
            pEnemyShot->param_i[0] = 10;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 崩壊時に追加の狙い弾と拡散を強化
    if (c == 170) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 自機狙いの大玉
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = cx;
        pEnemyShot->y = cy - 58.0;
        pEnemyShot->muki = atan2(player.y - pEnemyShot->y, player.x - pEnemyShot->x);
        pEnemyShot->speed = 3.0;
        pEnemyShot->kind = img_enemyShotLargeBall[6]; // 白の大玉
        pEnemyShot->param_i[0] = 10;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 追加で周囲に中玉を放射
        for (int i = 0; i < 12; i++) {
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = cx;
            pEnemyShot->y = cy;
            pEnemyShot->muki = (DX_PI * 2.0 * i) / 12.0 + GetRand(10) / 180.0 * DX_PI;
            pEnemyShot->speed = 2.0 + GetRand(80) / 100.0;
            pEnemyShot->kind = img_enemyShotMediumBall[4]; // シアン中玉
            pEnemyShot->param_i[0] = 10;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 追加弾（param_i[0]==10）は通常の速度移動を行う
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == 10) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
        }
        pShot = pShot->next;
    }
}

// ============================================================
// 敵本体パターン
// ============================================================
void EnemyPat_Stickman_Grok()
{
    static int stickmanNum; // 出現する棒人間の人数（打つ度に+1）

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        stickmanNum = 0;
    }
    else {
        // 敵はゆっくり左右に揺れる
        enemy.x = 240.0 + sin(count * 0.025) * 80.0;
        enemy.y = 60.0 + sin(count * 0.015) * 12.0;
    }

    // 一定間隔で棒人間パターンを発生させる（人数は打つ度に1ずつ増える）
    if (count % 280 == 30) {
        stickmanNum++;
        if (stickmanNum > 5) stickmanNum = 5; // 上限を設けて画面を埋め尽くしすぎないようにする

        // 人数分を横に並べて出現
        double startX = 240.0 - (stickmanNum - 1) * 55.0;
        for (int n = 0; n < stickmanNum; n++) {
            sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
            pEnemyShotSet->count = 0;
            pEnemyShotSet->patternFunc = ShotStickmanPose;
            pEnemyShotSet->x = startX + n * 110.0;
            pEnemyShotSet->y = 155.0;
            pEnemyShotSet->muki = 0.0;
            pEnemyShotSet->kind = 0;
            pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->prev = enemyShotSetHead.prev;
            pEnemyShotSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pEnemyShotSet;
            enemyShotSetHead.prev = pEnemyShotSet;
        }
    }
}