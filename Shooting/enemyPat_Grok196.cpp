// enemyPat_Tmp_WaterMolecule.cpp
// 水分子モチーフ弾幕：「水分子の結合と飛散」
// 酸素原子 = 中玉（シアン）、水素原子 = 小玉（白）で表現

// 弾幕パターン本体
static void ShotWaterMolecule(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    const int BIND_FRAMES = 90;          // 分子構造を維持するフレーム数
    const double BOND_ANGLE = 1.82;      // 約104.5度（ラジアン）
    const double BOND_DIST = 16.0;      // 酸素中心から水素までの距離

    // -------------------------------------------------------
    // 初期化：水分子を生成
    // -------------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 進行方向（プレイヤー方向）を基準にする
        double baseMuki = pEnemyShotSet->muki;

        // ---- 酸素原子（中心・中玉・シアン） ----
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = baseMuki;
        pEnemyShot->speed = 1.15;
        pEnemyShot->kind = img_enemyShotMediumBall[3]; // シアン中玉
        pEnemyShot->param_i[0] = 0;                     // 役割：酸素
        pEnemyShot->param_d[0] = 0.0;                   // 相対角度（酸素は0）
        pEnemyShot->param_d[1] = 0.0;                   // 距離（酸素は0）
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // ---- 水素原子1（小玉・白） ----
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x + BOND_DIST * cos(baseMuki + BOND_ANGLE * 0.5);
        pEnemyShot->y = pEnemyShotSet->y + BOND_DIST * sin(baseMuki + BOND_ANGLE * 0.5);
        pEnemyShot->muki = baseMuki;
        pEnemyShot->speed = 1.15;
        pEnemyShot->kind = img_enemyShotSmallBall[6];  // 白小玉
        pEnemyShot->param_i[0] = 1;                     // 役割：水素1
        pEnemyShot->param_d[0] = BOND_ANGLE * 0.5;      // 相対角度
        pEnemyShot->param_d[1] = BOND_DIST;             // 距離
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // ---- 水素原子2（小玉・白） ----
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x + BOND_DIST * cos(baseMuki - BOND_ANGLE * 0.5);
        pEnemyShot->y = pEnemyShotSet->y + BOND_DIST * sin(baseMuki - BOND_ANGLE * 0.5);
        pEnemyShot->muki = baseMuki;
        pEnemyShot->speed = 1.15;
        pEnemyShot->kind = img_enemyShotSmallBall[6];  // 白小玉
        pEnemyShot->param_i[0] = 2;                     // 役割：水素2
        pEnemyShot->param_d[0] = -BOND_ANGLE * 0.5;     // 相対角度
        pEnemyShot->param_d[1] = BOND_DIST;             // 距離
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // セット自体の寿命を長めに確保（分解後も弾が飛ぶため）
        pEnemyShotSet->alive = 240;
    }

    // -------------------------------------------------------
    // 結合維持フェーズ
    // -------------------------------------------------------
    if (pEnemyShotSet->count < BIND_FRAMES) {
        sEnemyShot* pO = nullptr;
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;

        // 酸素を探す
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                pO = pShot;
                break;
            }
            pShot = pShot->next;
        }

        if (pO) {
            // 酸素をプレイヤー方向へ緩やかに誘導
            double toPlayer = atan2(player.y - pO->y, player.x - pO->x);
            // 向きを少しずつプレイヤーへ寄せる
            double diff = toPlayer - pO->muki;
            while (diff > DX_PI) diff -= 2.0 * DX_PI;
            while (diff < -DX_PI) diff += 2.0 * DX_PI;
            pO->muki += diff * 0.04;

            // 酸素を移動
            pO->x += pO->speed * cos(pO->muki);
            pO->y += pO->speed * sin(pO->muki);

            // 分子全体をゆっくり回転させる
            double rot = pEnemyShotSet->count * 0.028;

            // 水素の位置を酸素基準で再配置（結合維持）
            pShot = pEnemyShotSet->pEnemyShotHead->next;
            while (pShot != pEnemyShotSet->pEnemyShotHead) {
                if (pShot->param_i[0] == 1 || pShot->param_i[0] == 2) {
                    double rel = pShot->param_d[0] + rot;
                    double dist = pShot->param_d[1];
                    pShot->x = pO->x + dist * cos(pO->muki + rel);
                    pShot->y = pO->y + dist * sin(pO->muki + rel);
                    // 後で飛び出す方向の参考に現在の相対角を保存
                    pShot->muki = pO->muki + rel;
                }
                pShot = pShot->next;
            }
        }
    }
    // -------------------------------------------------------
    // 分解フレーム：水素飛散 + 酸素から追加弾
    // -------------------------------------------------------
    else if (pEnemyShotSet->count == BIND_FRAMES) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                // 酸素：速度を少し上げ、周囲に小さな弾を放射
                pShot->speed = 1.6;

                for (int i = 0; i < 10; i++) {
                    sEnemyShot* pNew = new sEnemyShot;
                    pNew->x = pShot->x;
                    pNew->y = pShot->y;
                    // 放射状 + 少しランダム
                    pNew->muki = pShot->muki + (i * 2.0 * DX_PI / 10.0) + (GetRand(30) - 15) / 180.0 * DX_PI;
                    pNew->speed = 2.2 + GetRand(120) / 100.0;
                    pNew->kind = img_enemyShotSmallBall[3]; // シアン小玉
                    pNew->param_i[0] = 3; // 追加弾識別（特に使わない）
                    pNew->prev = pEnemyShotSet->pEnemyShotHead->prev;
                    pNew->next = pEnemyShotSet->pEnemyShotHead;
                    pEnemyShotSet->pEnemyShotHead->prev->next = pNew;
                    pEnemyShotSet->pEnemyShotHead->prev = pNew;
                }
            }
            else if (pShot->param_i[0] == 1 || pShot->param_i[0] == 2) {
                // 水素：外側へ勢いよく飛び出す
                // 現在の相対方向を基準に、外側へ少し広げた角度にする
                double outward = pShot->muki;
                pShot->muki = outward + (GetRand(50) - 25) / 180.0 * DX_PI;
                pShot->speed = 3.4 + GetRand(160) / 100.0;
            }
            pShot = pShot->next;
        }
    }
    // -------------------------------------------------------
    // 自由飛行フェーズ
    // -------------------------------------------------------
    else {
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);
            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_WaterMolecule_Grok()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 50.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 左右にゆっくり往復
        enemy.x += 0.75 * (double)muki;
        if (count % 150 == 75) muki *= -1;
    }

    // 一定間隔で水分子を生成
    if (count % 55 == 1) for(int i=-5;i<=5;i++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotWaterMolecule;
        pEnemyShotSet->x = enemy.x+i*75;
        pEnemyShotSet->y = enemy.y + 12.0;
        // 生成時の向きはプレイヤー方向
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
