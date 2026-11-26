// enemyPat_waterMolecule.cpp
// 弾幕：水分子「H2O・分子結合」
// 酸素原子：シアンの中玉、 水素原子：白色の小玉

static const int WATER_MOLECULE_COUNT = 6*2;
static const int WATER_SPAWN_INTERVAL = 210;
static const int WATER_BREAK_FRAME = 128;
static const int WATER_PLAYER_AIM_FRAMES = 28;
static const double WATER_BOND_LENGTH = 13.0;
static const double WATER_HALF_ANGLE = 52.25 * DX_PI / 180.0;
static const double WATER_ROTATION_SPEED = 0.014;
static const double WATER_HYDROGEN_SPEED = 4.1;
static const double WATER_RETURN_TURN = 0.12;

static const int WATER_ATOM_OXYGEN = 0;
static const int WATER_ATOM_HYDROGEN = 1;

// 酸素原子を検索する。分子IDと分子内番号で同じ分子群の酸素を特定する。
static sEnemyShot* WaterFindOxygen(sEnemyShotSet* pEnemyShotSet, int moleculeId, int atomIndex)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == WATER_ATOM_OXYGEN &&
            pShot->param_i[1] == moleculeId &&
            pShot->param_i[2] == atomIndex) {
            return pShot;
        }
        pShot = pShot->next;
    }
    return nullptr;
}

// 水素原子を弾セットの末尾へ追加する。
static sEnemyShot* WaterAddShot(sEnemyShotSet* pEnemyShotSet, double x, double y, int kind)
{
    sEnemyShot* pShot = new sEnemyShot;
    pShot->x = x;
    pShot->y = y;
    pShot->kind = kind;
    pShot->speed = 0.0;
    pShot->muki = 0.0;
    pShot->count = 0;

    pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
    pEnemyShotSet->pEnemyShotHead->prev = pShot;
    return pShot;
}

// 酸素原子の向きと水素原子の結合位置を求める。
static double WaterBondAngle(sEnemyShot* pOxygen, int slot)
{
    const double centerAngle = pOxygen->param_d[0] + pOxygen->count * WATER_ROTATION_SPEED;
    return centerAngle + (slot == 0 ? -WATER_HALF_ANGLE : WATER_HALF_ANGLE);
}

static void WaterPlaceHydrogen(sEnemyShot* pHydrogen, sEnemyShot* pOxygen)
{
    const double angle = WaterBondAngle(pOxygen, pHydrogen->param_i[3]);
    pHydrogen->x = pOxygen->x + cos(angle) * WATER_BOND_LENGTH;
    pHydrogen->y = pOxygen->y + sin(angle) * WATER_BOND_LENGTH;
    pHydrogen->muki = angle;
    pHydrogen->speed = 0.0;
}

// 一群の水分子を生成する。各水素原子は、再結合時に隣の酸素へ移る。
static void WaterSpawnMolecules(sEnemyShotSet* pEnemyShotSet)
{
    const int moleculeId = pEnemyShotSet->param_i[0]++;

    StopAndPlaySoundMem(sound_enemyShot_medium);

    for (int i = 0; i < WATER_MOLECULE_COUNT; i++) {
        const double offsetX = (i - (WATER_MOLECULE_COUNT - 1) / 2.0) * 34.0;
        const double x = enemy.x + offsetX;
        const double y = enemy.y + 35.0 + (i % 2) * 14.0;
        const double direction = (i % 2 == 0 ? -0.12 : 0.12);

        // 酸素原子：シアンの中玉
        sEnemyShot* pOxygen = WaterAddShot(
            pEnemyShotSet, x, y, img_enemyShotMediumBall[3]);
        pOxygen->param_i[0] = WATER_ATOM_OXYGEN;
        pOxygen->param_i[1] = moleculeId;
        pOxygen->param_i[2] = i;
        pOxygen->param_d[0] = DX_PI / 2.0 + direction;
        pOxygen->muki = DX_PI / 2.0 + direction * 0.35;
        pOxygen->speed = 0.72 + (i % 3) * 0.08;

        // 水素原子：白色の小玉。酸素を中心に約104.5度で結合する。
        for (int slot = 0; slot < 2; slot++) {
            sEnemyShot* pHydrogen = WaterAddShot(
                pEnemyShotSet, x, y, img_enemyShotSmallBall[6]);
            pHydrogen->param_i[0] = WATER_ATOM_HYDROGEN;
            pHydrogen->param_i[1] = moleculeId;
            pHydrogen->param_i[2] = i;
            pHydrogen->param_i[3] = slot;
            pHydrogen->param_i[4] = 0; // 0:結合中、1:プレイヤー狙い、2:別の酸素へ帰還中
            pHydrogen->param_i[5] = -1;
            WaterPlaceHydrogen(pHydrogen, pOxygen);
        }
    }
}

// 水素原子がプレイヤー方向へ飛び出した後、別の酸素原子へ再結合する。
static void WaterUpdateHydrogen(sEnemyShotSet* pEnemyShotSet, sEnemyShot* pHydrogen)
{
    const int moleculeId = pHydrogen->param_i[1];
    const int atomIndex = pHydrogen->param_i[2];
    const int slot = pHydrogen->param_i[3];
    int& state = pHydrogen->param_i[4];

    if (state == 0) {
        sEnemyShot* pOxygen = WaterFindOxygen(pEnemyShotSet, moleculeId, atomIndex);
        if (pOxygen == nullptr) return;

        if (pHydrogen->count < WATER_BREAK_FRAME) {
            WaterPlaceHydrogen(pHydrogen, pOxygen);
            return;
        }

        // 分離時に結合位置を確定し、隣の酸素原子を再結合先として予約する。
        WaterPlaceHydrogen(pHydrogen, pOxygen);
        pHydrogen->param_i[5] = (slot == 0)
            ? (atomIndex + 1) % WATER_MOLECULE_COUNT
            : (atomIndex + WATER_MOLECULE_COUNT - 1) % WATER_MOLECULE_COUNT;
        pHydrogen->muki = atan2(player.y - pHydrogen->y, player.x - pHydrogen->x);
        pHydrogen->speed = WATER_HYDROGEN_SPEED;
        state = 1;
        return;
    }

    if (state == 1) {
        // しばらくプレイヤーを狙って直進する。
        if (pHydrogen->count >= WATER_BREAK_FRAME + WATER_PLAYER_AIM_FRAMES) {
            sEnemyShot* pTarget = WaterFindOxygen(
                pEnemyShotSet, moleculeId, pHydrogen->param_i[5]);
            if (pTarget != nullptr) {
                pHydrogen->muki = atan2(
                    pTarget->y - pHydrogen->y,
                    pTarget->x - pHydrogen->x);
            }
            state = 2;
            return;
        }

        pHydrogen->x += cos(pHydrogen->muki) * pHydrogen->speed;
        pHydrogen->y += sin(pHydrogen->muki) * pHydrogen->speed;
        return;
    }

    if (state == 2) {
        sEnemyShot* pTarget = WaterFindOxygen(
            pEnemyShotSet, moleculeId, pHydrogen->param_i[5]);
        if (pTarget == nullptr) {
            pHydrogen->x += cos(pHydrogen->muki) * pHydrogen->speed;
            pHydrogen->y += sin(pHydrogen->muki) * pHydrogen->speed;
            return;
        }

        // 急なワープを避け、少しずつ進行方向を酸素原子へ向ける。
        const double targetAngle = atan2(
            pTarget->y - pHydrogen->y,
            pTarget->x - pHydrogen->x);
        double angleDiff = atan2(
            sin(targetAngle - pHydrogen->muki),
            cos(targetAngle - pHydrogen->muki));
        if (angleDiff > WATER_RETURN_TURN) angleDiff = WATER_RETURN_TURN;
        if (angleDiff < -WATER_RETURN_TURN) angleDiff = -WATER_RETURN_TURN;
        pHydrogen->muki += angleDiff;

        pHydrogen->x += cos(pHydrogen->muki) * pHydrogen->speed;
        pHydrogen->y += sin(pHydrogen->muki) * pHydrogen->speed;

        const double dx = pTarget->x - pHydrogen->x;
        const double dy = pTarget->y - pHydrogen->y;
        if (dx * dx + dy * dy <= 13.0 * 13.0) {
            // 隣の酸素へ結合し、新しい水分子の一部になる。
            pHydrogen->param_i[2] = pHydrogen->param_i[5];
            state = 0;
            WaterPlaceHydrogen(pHydrogen, pTarget);
        }
    }
}

// 弾セット全体の更新。弾数カウントや画面外弾の削除はメインルーチンに任せる。
static void ShotWaterMolecule(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count % WATER_SPAWN_INTERVAL == 0) {
        WaterSpawnMolecules(pEnemyShotSet);
    }

    if (pEnemyShotSet->count % WATER_SPAWN_INTERVAL == WATER_BREAK_FRAME) {
        StopAndPlaySoundMem(sound_enemyShot_light);
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == WATER_ATOM_OXYGEN) {
            // 酸素原子はゆっくり下降し、結合した水素原子とともに回転する。
            pShot->x += cos(pShot->muki) * pShot->speed;
            pShot->y += sin(pShot->muki) * pShot->speed;
        }
        else if (pShot->param_i[0] == WATER_ATOM_HYDROGEN) {
            WaterUpdateHydrogen(pEnemyShotSet, pShot);
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_WaterMolecule_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotWaterMolecule;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = DX_PI / 2.0;
        pEnemyShotSet->kind = 0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        enemy.x = 240.0 + 75.0 * sin(count * 0.006);
        enemy.y = 48.0 + 9.0 * sin(count * 0.011);
    }
}
