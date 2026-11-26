// enemyPat_Tmp.cpp
// 水分子(H2O)をモチーフにした弾幕パターン

static void ShotWaterMolecule(sEnemyShotSet* pSet)
{
    // param_i[0]: 0=分子状態, 1=解離状態
    // param_d[0]: 全体回転角度

    if (pSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_light);

        // リスト追加用ラムダ式
        auto addShot = [&](sEnemyShot* shot) {
            shot->prev = pSet->pEnemyShotHead->prev;
            shot->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = shot;
            pSet->pEnemyShotHead->prev = shot;
        };

        pSet->param_d[0] = 0.0; // 回転角度初期化
        double angle = pSet->muki + pSet->param_d[0];

        // 酸素原子 (中心核)
        sEnemyShot* pO = new sEnemyShot;
        pO->x = pSet->x;
        pO->y = pSet->y;
        pO->kind = img_enemyShotLargeBall[4]; // 大玉, 青
        pO->param_i[0] = 1; // 1=酸素
        pO->muki = 0.0;
        pO->speed = 0.0;
        addShot(pO);

        // 水素原子 1
        sEnemyShot* pH1 = new sEnemyShot;
        double hAngle1 = angle - (104.5 / 2.0) * DX_PI / 180.0;
        pH1->x = pSet->x + cos(hAngle1) * 35.0;
        pH1->y = pSet->y + sin(hAngle1) * 35.0;
        pH1->kind = img_enemyShotSmallBall[6]; // 小玉, 白
        pH1->param_i[0] = 2; // 2=水素1
        pH1->muki = 0.0;
        pH1->speed = 0.0;
        addShot(pH1);

        // 水素原子 2
        sEnemyShot* pH2 = new sEnemyShot;
        double hAngle2 = angle + (104.5 / 2.0) * DX_PI / 180.0;
        pH2->x = pSet->x + cos(hAngle2) * 35.0;
        pH2->y = pSet->y + sin(hAngle2) * 35.0;
        pH2->kind = img_enemyShotSmallBall[6]; // 小玉, 白
        pH2->param_i[0] = 3; // 3=水素2
        pH2->muki = 0.0;
        pH2->speed = 0.0;
        addShot(pH2);

        // 結合線 1 (酸素 - 水素1)
        sEnemyShot* pB1 = new sEnemyShot;
        pB1->x = (pO->x + pH1->x) / 2.0;
        pB1->y = (pO->y + pH1->y) / 2.0;
        pB1->muki = atan2(pH1->y - pO->y, pH1->x - pO->x);
        pB1->kind = img_enemyShotLaser[3]; // 短レーザー, シアン
        pB1->param_i[0] = 9; // 9=結合線1
        pB1->speed = 0.0;
        addShot(pB1);

        // 結合線 2 (酸素 - 水素2)
        sEnemyShot* pB2 = new sEnemyShot;
        pB2->x = (pO->x + pH2->x) / 2.0;
        pB2->y = (pO->y + pH2->y) / 2.0;
        pB2->muki = atan2(pH2->y - pO->y, pH2->x - pO->x);
        pB2->kind = img_enemyShotLaser[3]; // 短レーザー, シアン
        pB2->param_i[0] = 10; // 10=結合線2
        pB2->speed = 0.0;
        addShot(pB2);
    }

    // 状態遷移: 一定時間(360フレーム)経過で解離 (HP条件は削除)
    if (pSet->param_i[0] == 0 && pSet->count > 360) {
        pSet->param_i[0] = 1; // 解離状態へ
        StopAndPlaySoundMem(sound_enemyShot_medium);

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 1) { // 酸素
                pShot->param_i[1] = 1; // 追尾開始フラグ
                pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                pShot->speed = 1.5; // 低速
            }
            else if (pShot->param_i[0] == 2 || pShot->param_i[0] == 3) { // 水素
                pShot->speed = 5.0; // 高速拡散
            }
            else if (pShot->param_i[0] == 9 || pShot->param_i[0] == 10) { // 結合線
                // 結合が切れた演出として黒い小玉に変えて視界から事実上消す
                pShot->kind = img_enemyShotSmallBall[7]; // 小玉, 黒
                pShot->speed = 0.0;
            }
            pShot = pShot->next;
        }
    }

    // 弾の更新処理
    sEnemyShot* pShot = pSet->pEnemyShotHead->next;
    while (pShot != pSet->pEnemyShotHead) {
        if (pSet->param_i[0] == 0) {
            // --- 分子状態 ---
            pSet->param_d[0] += 0.015; // ゆっくり回転
            double angle = pSet->muki + pSet->param_d[0];

            sEnemyShot* pO = nullptr;
            sEnemyShot* pH1 = nullptr;
            sEnemyShot* pH2 = nullptr;

            if (pShot->param_i[0] == 1) {
                pO = pShot;
                pO->x = pSet->x;
                pO->y = pSet->y;

                // 酸素から定期的に全方位弾 (重弾)
                if (pSet->count % 45 == 0) {
                    for (int i = 0; i < 8; i++) {
                        sEnemyShot* pNew = new sEnemyShot;
                        pNew->x = pO->x;
                        pNew->y = pO->y;
                        pNew->muki = (i * 45.0) * DX_PI / 180.0 + pSet->param_d[0];
                        pNew->speed = 2.0;
                        pNew->kind = img_enemyShotMediumBall[0]; // 中玉, 赤
                        pNew->param_i[0] = 0; // 一般弾

                        pNew->prev = pSet->pEnemyShotHead->prev;
                        pNew->next = pSet->pEnemyShotHead;
                        pSet->pEnemyShotHead->prev->next = pNew;
                        pSet->pEnemyShotHead->prev = pNew;
                    }
                }
            }
            else if (pShot->param_i[0] == 2) {
                pH1 = pShot;
                // 結合角 104.5度の半分を引く
                double hAngle = angle - (104.5 / 2.0) * DX_PI / 180.0;
                pH1->x = pSet->x + cos(hAngle) * 35.0;
                pH1->y = pSet->y + sin(hAngle) * 35.0;

                // 水素1からプレイヤー狙い撃ち (速弾)
                if (pSet->count % 40 == 10) {
                    sEnemyShot* pNew = new sEnemyShot;
                    pNew->x = pH1->x;
                    pNew->y = pH1->y;
                    pNew->muki = atan2(player.y - pNew->y, player.x - pNew->x);
                    pNew->speed = 4.0;
                    pNew->kind = img_enemyShotSmallBall[1]; // 小玉, 黄
                    pNew->param_i[0] = 0;

                    pNew->prev = pSet->pEnemyShotHead->prev;
                    pNew->next = pSet->pEnemyShotHead;
                    pSet->pEnemyShotHead->prev->next = pNew;
                    pSet->pEnemyShotHead->prev = pNew;
                }
            }
            else if (pShot->param_i[0] == 3) {
                pH2 = pShot;
                // 結合角 104.5度の半分を足す
                double hAngle = angle + (104.5 / 2.0) * DX_PI / 180.0;
                pH2->x = pSet->x + cos(hAngle) * 35.0;
                pH2->y = pSet->y + sin(hAngle) * 35.0;

                // 水素2からプレイヤー狙い撃ち (速弾)
                if (pSet->count % 40 == 30) {
                    sEnemyShot* pNew = new sEnemyShot;
                    pNew->x = pH2->x;
                    pNew->y = pH2->y;
                    pNew->muki = atan2(player.y - pNew->y, player.x - pNew->x);
                    pNew->speed = 4.0;
                    pNew->kind = img_enemyShotSmallBall[1]; // 小玉, 黄
                    pNew->param_i[0] = 0;

                    pNew->prev = pSet->pEnemyShotHead->prev;
                    pNew->next = pSet->pEnemyShotHead;
                    pSet->pEnemyShotHead->prev->next = pNew;
                    pSet->pEnemyShotHead->prev = pNew;
                }
            }
            else if (pShot->param_i[0] == 9 && pO && pH1) {
                // 結合線1の位置と向きを毎フレーム更新
                pShot->x = (pO->x + pH1->x) / 2.0;
                pShot->y = (pO->y + pH1->y) / 2.0;
                pShot->muki = atan2(pH1->y - pO->y, pH1->x - pO->x);
            }
            else if (pShot->param_i[0] == 10 && pO && pH2) {
                // 結合線2の位置と向きを毎フレーム更新
                pShot->x = (pO->x + pH2->x) / 2.0;
                pShot->y = (pO->y + pH2->y) / 2.0;
                pShot->muki = atan2(pH2->y - pO->y, pH2->x - pO->x);
            }
            else {
                // 一般弾の移動
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }
        else {
            // --- 解離状態 ---
            if (pShot->param_i[0] == 1) { // 酸素 (低速追尾)
                double targetMuki = atan2(player.y - pShot->y, player.x - pShot->x);
                double diff = targetMuki - pShot->muki;
                // 角度の正規化 (最短回転)
                while (diff > DX_PI) diff -= 2.0 * DX_PI;
                while (diff < -DX_PI) diff += 2.0 * DX_PI;
                pShot->muki += diff * 0.04; // 徐々にプレイヤーへ向きを変える

                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else if (pShot->param_i[0] == 2 || pShot->param_i[0] == 3) { // 水素 (高速直進拡散)
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else {
                // 結合線などのその他弾はそのまま移動 (黒くしてspeed=0なのでその場に留まる)
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
        }
        pShot = pShot->next;
    }
}

// 敵本体のパターン (AI作成用関数名)
void EnemyPat_WaterMolecule_Qwen()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        shot_count = 0;
    }
    else {
        // 左右の往復移動
        enemy.x += 1.2 * (double)muki;
        if (enemy.x > 400.0 || enemy.x < 80.0) {
            muki *= -1;
        }
    }

    // 一定間隔(180フレーム)で水分子弾幕セットを生成
    if (count % 180 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotWaterMolecule;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 20.0;
        pEnemyShotSet->muki = DX_PI / 2.0; // 下向きを基準に回転開始
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->param_i[0] = 0; // 初期状態は分子状態

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}