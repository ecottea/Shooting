// enemyPat_YamatoTorus.cpp
// 神秘「ヤマトトーラス」
// 仕組み: 画面 480x480 をトーラス(ドーナツ面)として扱う。
// 弾は直進するだけで、画面端を超えたら反対側にワープして戻ってくる。
// そのためプレイヤーから見ると、常に同じ方向から弾が繰り返し流れてくるように見える。
// 画面外判定で消されないよう margin を大きく取る。消去はメインルーチンに任せ、
// ここでは count のインクリメントや消去は行わない。

static void ShotYamatoTorus(sEnemyShotSet * pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    if (pEnemyShotSet->count == 0) {
        // 使える効果音一覧: sound_enemyShot_light, sound_enemyShot_medium, sound_enemyShot_heavy, sound_enemyShot_extreme, sound_enemyCharge(予告音)
        StopAndPlaySoundMem(sound_enemyShot_medium);

        // 弾の種類と半径一覧: 小玉(2.5x2.5)、中玉(7.0x7.0)、大玉(20.0x20.0)、銃弾(5.0x2.0)、鱗弾(4.0x3.0)、菱形弾(4.5x2.5)、中楕円弾(10.5x7.0)、短レーザー(64.0x4.0)
        // 弾の色一覧:   0:赤、1:黄、2:緑、3:シアン、4:青、5:マゼンタ、6:白、7:黒、8:橙
        // 実際には全て使うのではなく必要なものを抜粋して使用すること。
        // GetRand(x) は 0 から x までの x+1 種類の整数をランダムに返す関数なので注意！

        switch (pEnemyShotSet->kind % 3) {
        case 0: {
            // パターンA: 上からのトーラス雨
            // 上端に横一列で小玉を並べ、真下方向へ流す。
            // 下端を超えた弾は上端にワープして再び下へ流れるため、
            // 常に上から下への雨が続いているように見える。
            for (int i = 0; i < 12; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = 20.0 + i * 40.0 + (GetRand(10) - 5);
                pEnemyShot->y = (double)GetRand(20);
                pEnemyShot->muki = DX_PI / 2.0 + (GetRand(20) - 10) / 180.0 * DX_PI;
                pEnemyShot->speed = 1.9 + GetRand(40) / 100.0;
                // 小玉・シアン: 密度の高い雨を細かい弾で表すため。雨・水の印象に合わせた色。
                pEnemyShot->kind = img_enemyShotSmallBall[3];
                pEnemyShot->margin = 480.0;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
            break;
        }
        case 1: {
            // パターンB: 左からのトーラス横流し
            // 左端に縦一列で鱗弾を並べ、真右方向へ流す。
            // 右端を超えた弾は左端にワープして再び右へ流れるため、
            // 常に左から右への流れが続いているように見える。
            // Aと直交させることで、2方向からのループを感じさせる。
            for (int i = 0; i < 8; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = (double)GetRand(20);
                pEnemyShot->y = 50.0 + i * 50.0 + (GetRand(10) - 5);
                pEnemyShot->muki = 0.0 + (GetRand(20) - 10) / 180.0 * DX_PI;
                pEnemyShot->speed = 2.1 + GetRand(40) / 100.0;
                // 鱗弾・青: 小玉の雨と形で区別し、横方向の流れだと一目で分かるようにするため。
                pEnemyShot->kind = img_enemyShotScale[4];
                pEnemyShot->margin = 480.0;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
            break;
        }
        case 2: {
            // パターンC: 自機狙いのトーラス中玉
            // 敵位置から自機方向へ中玉を扇状に撃つ。
            // 直進のまま画面端でワープするので、狙われた方向の弾が
            // 反対側から回り込んで再び迫ってくる。
            for (int i = 0; i < 5; i++) {
                pEnemyShot = new sEnemyShot;
                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y;
                pEnemyShot->muki = pEnemyShotSet->muki + (i - 2) * 0.12;
                pEnemyShot->speed = 1.6 + GetRand(30) / 100.0;
                // 中玉・白: 雨・横流しの中で最も危険な自機狙い弾を目立たせるため。
                pEnemyShot->kind = img_enemyShotMediumBall[6];
                pEnemyShot->margin = 480.0;

                pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
                pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
            }
            break;
        }
        default:
            break;
        }
    }

    // 移動 + トーラスワープ
    // 画面 480x480 の端同士をつなげる。速度・角度は変えない。
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        if (pShot->x < 0.0) {
            pShot->x += 480.0;
        }
        else if (pShot->x >= 480.0) {
            pShot->x -= 480.0;
        }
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
void EnemyPat_YamatoTorras_MetaAI()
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

    if (count % 45 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotYamatoTorus;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = shot_count++;
        // トーラス弾は端で消えずに何周もするため、存在保証を長めに取る。
        pEnemyShotSet->alive = 1200;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}