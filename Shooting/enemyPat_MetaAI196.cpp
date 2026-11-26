// 水分子弾幕：H2O解離スプレッド

// 弾の役割: param_i[0]  0=酸素(大玉・青)  1=水素・左(小玉・白)  2=水素・右(小玉・白)  3=破片(小玉・青)
// 酸素の状態: param_i[1]  0=移動中  1=停止中
static void ShotWaterMolecule(sEnemyShotSet* pEnemyShotSet)
{
    // 生成時: 水分子1個分 = 大玉1 + 小玉2 をV字に配置
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        double base = pEnemyShotSet->muki;
        double ox = pEnemyShotSet->x;
        double oy = pEnemyShotSet->y;

        // 酸素原子: 大玉・青
        {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = ox;
            pEnemyShot->y = oy;
            pEnemyShot->muki = base;
            pEnemyShot->speed = 1.1;
            pEnemyShot->kind = img_enemyShotLargeBall[4]; // 4:青
            pEnemyShot->param_i[0] = 0;
            pEnemyShot->param_i[1] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 水素原子2個: 小玉・白、酸素の後方に結合角 約104.5度でV字配置
        // 後方 = base + PI、そこから左右に約52度ずらす
        for (int i = 0; i < 2; i++) {
            double offsetAngle = base + DX_PI + (i == 0 ? -0.91 : 0.91);
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = ox + cos(offsetAngle) * 24.0;
            pEnemyShot->y = oy + sin(offsetAngle) * 24.0;
            pEnemyShot->muki = base;
            pEnemyShot->speed = 1.1;
            pEnemyShot->kind = img_enemyShotSmallBall[6]; // 6:白
            pEnemyShot->param_i[0] = (i == 0 ? 1 : 2);
            pEnemyShot->param_i[1] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // 解離予告: 酸素が停止する
    if (pEnemyShotSet->count == 72) {
        StopAndPlaySoundMem(sound_enemyShot_light);
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                pShot->speed = 0.0;
                pShot->param_i[1] = 1;
            }
            pShot = pShot->next;
        }
    }

    // 解離: 酸素が破裂して全方位に破片、水素2個が自機狙いに加速
    if (pEnemyShotSet->count == 102) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // 酸素の位置を先に確保する
        double burstX = 0.0;
        double burstY = 0.0;
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                burstX = pShot->x;
                burstY = pShot->y;
            }
            pShot = pShot->next;
        }

        // 破片8発を全方位に
        for (int i = 0; i < 8; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;
            pEnemyShot->x = burstX;
            pEnemyShot->y = burstY;
            pEnemyShot->muki = i * DX_PI / 4.0;
            pEnemyShot->speed = 0.8 + GetRand(40) / 100.0; // 0.8〜1.2
            pEnemyShot->kind = img_enemyShotSmallBall[4]; // 4:青
            pEnemyShot->param_i[0] = 3;
            pEnemyShot->param_i[1] = 0;

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // 酸素本体は画面外へ送り、メインルーチンの画面外消去に任せる
        // 水素は自機狙いに切り替えて加速する
        pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == 0) {
                pShot->x = -1000.0;
                pShot->y = -1000.0;
                pShot->speed = 0.0;
            }
            else if (pShot->param_i[0] == 1 || pShot->param_i[0] == 2) {
                double aim = atan2(player.y - pShot->y, player.x - pShot->x);
                double spread = (pShot->param_i[0] == 1 ? -0.10 : 0.10);
                pShot->muki = aim + spread + (GetRand(200)-100)/1000.;
                pShot->speed = 3.5*2;
            }
            pShot = pShot->next;
        }
    }

    // 移動: 停止中の酸素は speed=0 なのでその場に留まる
    sEnemyShot* pMove = pEnemyShotSet->pEnemyShotHead->next;
    while (pMove != pEnemyShotSet->pEnemyShotHead) {
        pMove->x += pMove->speed * cos(pMove->muki);
        pMove->y += pMove->speed * sin(pMove->muki);
        pMove = pMove->next;
    }
}

// 敵本体のパターン
void EnemyPat_WaterMolecule_MetaAI()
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

    if (count % 70 == 1) for(int i=-3;i<=3;i++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotWaterMolecule;
        pEnemyShotSet->x = enemy.x+100*i;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        pEnemyShotSet->alive = 600;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}