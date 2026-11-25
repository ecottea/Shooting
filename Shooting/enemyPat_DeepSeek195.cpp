// enemyPat_YamatoTorus.cpp

// 神秘「ヤマトトーラス」：トーラス状ループ弾幕
static void ShotYamatoTorus(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // ---- 弾の生成（セットのカウントが0のときだけ） ----
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 1ウェーブあたりの弾数
        const int BULLET_NUM = 12/2;

        for (int i = 0; i < BULLET_NUM; i++) {
            pEnemyShot = new sEnemyShot;

            // 発射位置を神奈子の位置を基準に少し散らす
            pEnemyShot->x = pEnemyShotSet->x + GetRand(40) - 20;
            pEnemyShot->y = pEnemyShotSet->y + GetRand(20) - 10;

            // 向きと速度を設定
            // pEnemyShotSet->kind が 0:緑ナイフ（左方向）、1:水ナイフ（右方向）
            if (pEnemyShotSet->kind == 0) {
                // 緑ナイフ：左下から左上へ（左方向へ流れる）
                pEnemyShot->muki = DX_PI + (GetRand(60) - 30) / 180.0 * DX_PI; // 左向き±30度
                pEnemyShot->speed = 3.0 + GetRand(100) / 100.0;
                pEnemyShot->kind = img_enemyShotLaser[2]; // 緑
            }
            else {
                // 水ナイフ：右下から右上へ（右方向へ流れる）
                pEnemyShot->muki = 0.0 + (GetRand(60) - 30) / 180.0 * DX_PI; // 右向き±30度
                pEnemyShot->speed = 3.0 + GetRand(100) / 100.0;
                pEnemyShot->kind = img_enemyShotLaser[3]; // シアン
            }

            // 弾をリストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ---- 弾の更新（トーラス・ループ処理） ----
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 座標を更新
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        // --- X軸のループ（画面幅 480） ---
        if (pShot->x < 0.0) {
            pShot->x += 480.0;
        }
        else if (pShot->x >= 480.0) {
            pShot->x -= 480.0;
        }

        // --- Y軸のループ（画面高さ 480） ---
        if (pShot->y < 0.0) {
            pShot->y += 480.0;
        }
        else if (pShot->y >= 480.0) {
            pShot->y -= 480.0;
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_YamatoTorras_DeepSeek()
{
    static int move_dir;      // 移動方向（1:右, -1:左）
    static int wave_count;    // ウェーブ番号（偶数:緑, 奇数:水）

    if (count == 1) {
        // 初期化
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        move_dir = 1;
        wave_count = 0;
    }
    else {
        // 神奈子の左右移動
        enemy.x += 0.98 * (double)move_dir;
        if (count % 120 == 60) {
            move_dir *= -1;
        }
    }

    // 60フレームごとに弾幕ウェーブを発射
    if (count % 120 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotYamatoTorus;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;

        // ウェーブ番号で弾の種類を切り替え（0:緑ナイフ, 1:水ナイフ）
        pEnemyShotSet->kind = wave_count % 2;
        wave_count++;

        // 弾リストのヘッドを初期化
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        // セットをグローバルリストに追加
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}