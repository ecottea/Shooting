// EnemyPat_YamatoTorus.cpp
// 神秘「ヤマトトーラス」再現パターン
// 東方風神録 八坂神奈子 Lunatic スペルカード
// 画面をトーラス（円環）空間として扱い、ナイフ弾が端でラップする

#include "gv.h"  // 必要な宣言（実際のプロジェクトでは適宜調整）

// 使える効果音: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge
// 弾の種類: 銃弾(img_enemyShotBullet) がナイフに最適（5.0x2.0 細長い）
// 色: 0赤, 1黄, 2緑, 3シアン, 4青, 5マゼンタ, 6白, 7黒, 8橙

// ヤマトトーラス用ショットパターン
// 左右からナイフを入射させ、水平方向にトーラスラップさせる
static void ShotYamatoTorus(sEnemyShotSet* pEnemyShotSet)
{
    // 一定間隔で波を追加発射（Lunatic風の高密度）
    if (pEnemyShotSet->count % 12 == 0 && pEnemyShotSet->count <= 12) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        const int numPerSide = 7;           // 片側あたりの本数
        const double screenW = 480.0;
        const double screenH = 480.0;

        // --- 左側から右向きに入射するナイフ ---
        for (int i = 0; i < numPerSide; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // 左側画面外寄りから出現
            pEnemyShot->x = -5.0;
            // Yを画面全体にばら撒き + 軽いランダム
            pEnemyShot->y = 30.0 + (screenH - 60.0) * i / (numPerSide - 1.0)
                + (GetRand(30) - 15);

            // 基本は右向き（0ラジアン）。自機依存の微調整を加える
            double baseAngle = 0.0;
            // 自機への角度を少し混ぜる（完全狙いにはしない）
            double toPlayer = atan2(player.y - pEnemyShot->y, player.x - pEnemyShot->x);
            // 水平寄りにクランプしつつ自機成分を混ぜる
            pEnemyShot->muki = baseAngle * 0.65 + toPlayer * 0.35
                + (GetRand(24) - 12) / 180.0 * DX_PI;

            pEnemyShot->speed = 3.2 + GetRand(80) / 100.0;  // 3.2〜4.0

            // 赤〜マゼンタ系の銃弾（ナイフ）
            int col = (i % 2 == 0) ? 0 : 5;  // 赤 or マゼンタ
            pEnemyShot->kind = img_enemyShotBullet[col];

            // 寿命管理用（ラップを数回許したあと画面外に出す）
            pEnemyShot->param_i[0] = 0;  // ラップ回数カウンタ代わりに使用可

            // リスト連結
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // --- 右側から左向きに入射するナイフ ---
        for (int i = 0; i < numPerSide; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            pEnemyShot->x = screenW + 5.0;
            pEnemyShot->y = 30.0 + (screenH - 60.0) * i / (numPerSide - 1.0)
                + (GetRand(30) - 15);

            double baseAngle = DX_PI;  // 左向き
            double toPlayer = atan2(player.y - pEnemyShot->y, player.x - pEnemyShot->x);
            pEnemyShot->muki = baseAngle * 0.65 + toPlayer * 0.35
                + (GetRand(24) - 12) / 180.0 * DX_PI;

            pEnemyShot->speed = 3.2 + GetRand(80) / 100.0;

            int col = (i % 2 == 0) ? 5 : 0;  // マゼンタ or 赤
            pEnemyShot->kind = img_enemyShotBullet[col];

            pEnemyShot->param_i[0] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 全弾の移動 + トーラスラップ（水平優先）+ 寿命処理
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 移動
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // 水平トーラスラップ（入射角・Y座標を維持したまま反対側へ）
        // これが「ヤマトトーラス」の核心
        if (pShot->x < 0.0) {
            pShot->x += 480.0;
            pShot->param_i[0]++;  // ラップ回数
        }
        if (pShot->x > 480.0) {
            pShot->x -= 480.0;
            pShot->param_i[0]++;
        }

        // 垂直は軽くラップ（完全なトーラス感を出す場合）
        // あまり強くすると密度が上がりすぎるので控えめに
        if (pShot->y < -20.0) {
            pShot->y += 520.0;
        }
        if (pShot->y > 500.0) {
            pShot->y -= 520.0;
        }

        // 寿命：ある程度ラップしたら画面外へ出してメインルーチンに消してもらう
        // （プール枯渇防止）
        if (pShot->param_i[0] >= 3 || pShot->count > 240) {
            pShot->x = -1000.0;  // 大きく画面外へ
            pShot->y = -1000.0;
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
// AI作成時の指定通り void EnemyPat_YamatoTorras_Grok() とする
void EnemyPat_YamatoTorras_Grok()
{
    static int moveDir;
    static int shotPhase;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200;  // 200から変更しないこと
        moveDir = 1;
        shotPhase = 0;
    }
    else {
        // 緩やかな左右移動（ボスらしい動き）
        enemy.x += 0.7 * (double)moveDir;
        if (enemy.x < 120.0) {
            enemy.x = 120.0;
            moveDir = 1;
        }
        if (enemy.x > 360.0) {
            enemy.x = 360.0;
            moveDir = -1;
        }
        // たまに上下も少し動かす
        if (count % 180 < 90) {
            enemy.y = 80.0 + 15.0 * sin(count * 0.03);
        }
    }

    // 一定間隔でショットセットを生成（連続した弾幕を維持）
    // 最初の数フレームは予告っぽく
    if (count == 30) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    if (count >= 60 && count % 55 == 0) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotYamatoTorus;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = shotPhase++;
        pEnemyShotSet->alive = 300;  // 長めに生存させて連続波を出す
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // リスト連結
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
