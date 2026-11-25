// ============================================================
//  enemyPat_yamatoTorus.cpp
//
//  東方風神録 六面BOSS:八坂神奈子
//  神秘「ヤマトトーラス」(Lunatic) 風 弾幕パターン
//
//  ── 原作の仕組み (Web調査に基づく) ─────────────────────────────
//  ・この符卡は 6面ボス八坂神奈子の3番目のスペルカードの Lunatic 版
//    (Hard 版は神秘「葛井の清水」)。
//  ・決定的な特徴: 弾は画面の端で消えず、反対側の端から「再出現」する。
//    つまりプレイ空間がトーラス(環面)化している。
//      出典: THBWiki「葛井之清水/分析与考据」
//        「弹幕的轨迹是从版边消失，从另一边重新出现，就像穿过了版边一样。」
//        (弾の軌跡は画面端で消え、別の端から再出現する)
//  ・The Grimoire of Marisa (魔理沙の魔法書) より
//        「常に同じ方向から弾幕を受け続けるスペルカード。」
//        「世界はループしているという事らしいが…」
//    → 空間がループするため、同じ弾の流れが何度も同じ方向から
//      流れ込んでくる。(「霊夢は真っ直ぐ進んでいるだけで周りを取り囲む」
//      のと同じ性質、と評されている)
//  ・符卡名の由来: 大和(Yamato) + torus(環面) = 「茅の輪」
//    (年越の大祓で穢れを祓う輪)。原典は「葛井の池に沈めた道具が
//    佐奈岐池に浮かぶ」という空間のループ(諏訪七不思議)。
//
//  ── 実装方針 ──────────────────────────────────────────────
//  ・count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//    画面外に出た弾の消去はメインルーチンが行う仕様なので、ここでは触らない。
//  ・トーラス化は「弾が margin(既定20px) を超えて画面外に出る"前に"
//    座標を反対側へ移す」ことで実現。ワープ中の弾は常に画面内に留まるため、
//    メインルーチンの画面外消去処理には一切引っかからない。
//  ・循環する弾が無限に溜まり続けないよう、pEnemyShot->param_i[0] を
//    「ワープ寿命カウンタ」として使用。寿命が尽きた弾は折り返しをやめて
//    そのまま画面外へ出ていき、メインルーチンが自動で消去する。
//  ・弾セットは「弾が1発でも残っている限り patternFunc が毎フレーム
//    呼ばれ続ける」前提で設計している (alive=60 は存在の「保証」フレーム
//    であって上限ではない。メインルーチンのセット消去条件が
//    「空になったら消す」方式であることを確認してください)。
//
//  ── 素材の選定 (enemyPat_sampleForAI.cpp で使える素材より) ────────
//  ・弾種: 中玉(7.0x7.0) のみ使用。原作の環も流れも丸弾で構成されるため。
//    大玉・銃弾・鱗弾・菱形弾・中楕円弾・短レーザーは不使用
//    (「必要なものを抜粋して使用」)。
//  ・色:   6:白 (環 = 茅の輪) / 0:赤 (環の交互色 = 神徳) / 4:青 (流れ = 清水)
//  ・音:   sound_enemyShot_heavy   … 環の展開
//          sound_enemyShot_medium  … 流れの発生
//          sound_enemyCharge       … 次の環の予告音
// ============================================================

// ---------------- 調整用定数 ----------------
static const double TORUS_W = 480.0;    // ゲーム画面の幅
static const double TORUS_H = 480.0;    // ゲーム画面の高さ

// 環(リング): ボス位置を中心に全方位へ一斉展開する弾の束
static const int    RING_INTERVAL = 110;  // 環を展開する間隔(フレーム)
static const int    RING_NUM = 28;   // 1つの環の弾数
static const int    RING_LIFE = 400;  // 環の弾がワープし続けるフレーム数
static const double RING_SPEED_BASE = 2.0/2;  // 環の基本弾速

// 流れ(リバー): 固定方向へ弾を供給し続けて作る「川」
static const int    RIVER_INTERVAL = 140;   // 流れを作る間隔(フレーム)
static const int    RIVER_FIRST = 71;    // 最初の流れの開始位相
static const int    RIVER_STEP = 8;     // 弾の供給間隔(フレーム)
static const int    RIVER_NUM = 12;    // 1本の流れの弾数
static const int    RIVER_LIFE = 420;   // 流れの弾がワープし続けるフレーム数
static const double RIVER_SPEED = 2.6/2;   // 流れの弾速

// ---------------- 共通処理 ----------------

// 弾セット(弾の束)を生成して敵弾セットリストの末尾に繋ぐ
static void CreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki, int kind)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = func;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->muki = muki;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;
}

// セット内の弾を1フレーム分動かす (等速直進 + トーラス折り返し)
static void MoveTorusShots(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);

        if (pShot->param_i[0] > 0) {
            // ワープ有効期間: 画面端を通り抜けたら反対側から再出現する。
            // margin(20px)を超えて出る"前"に折り返すので、
            // メインルーチンの画面外消去には引っかからない。
            pShot->param_i[0]--;
            if (pShot->x < 0.0)           pShot->x += TORUS_W;
            else if (pShot->x >= TORUS_W) pShot->x -= TORUS_W;
            if (pShot->y < 0.0)           pShot->y += TORUS_H;
            else if (pShot->y >= TORUS_H) pShot->y -= TORUS_H;
        }
        // 寿命が尽きた弾(param_i[0]==0)は折り返さずそのまま直進して
        // 画面外へ出るので、メインルーチンが自動で消去してくれる。

        pShot = pShot->next;
    }
}

// ---------------- 弾幕パターン ----------------

// 環(茅の輪): ボス位置を中心に全方位へ一斉展開する。
// 画面端でワープするため、展開された環はやがて画面全体に
// 「環面の格子」を刻んでいく (不思議空間の正体)。
static void ShotTorusRing(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_heavy);

        // GetRand(x) は 0 以上 x 以下の x+1 種類の整数を返すので注意!
        // → GetRand(10) は 0〜10 の 11 種。/10.0 で 0.0〜1.0 の 11 段階。
        double speed = RING_SPEED_BASE + GetRand(10) / 10.0;
        int    color = (pEnemyShotSet->kind % 2 == 0) ? 6 : 0;  // 白 / 赤 を交互に

        for (int i = 0; i < RING_NUM; i++) {
            sEnemyShot* pEnemyShot = new sEnemyShot;

            // 位置を少しだけ散らす (完璧な正多角形を避ける)
            // GetRand(8) は 0〜8 の 9 種 → -4〜+4
            pEnemyShot->x = pEnemyShotSet->x + GetRand(8) - 4;
            pEnemyShot->y = pEnemyShotSet->y + GetRand(8) - 4;
            pEnemyShot->muki = DX_PI * 2.0 * i / RING_NUM + pEnemyShotSet->muki;
            pEnemyShot->speed = speed;
            pEnemyShot->kind = img_enemyShotMediumBall[color];
            pEnemyShot->param_i[0] = RING_LIFE;   // ワープ寿命

            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    MoveTorusShots(pEnemyShotSet);
}

// 流れ(川): 作成時に決めた固定方向へ弾を等間隔に供給し、一本の川を作る。
// すべての弾が同じ方向を流れ続けるため、ワープした川は
// 何度も「同じ方向から」流れ込んでくる (原作の評の通り)。
static void ShotTorusRiver(sEnemyShotSet* pEnemyShotSet)
{
    // RIVER_STEP フレームごとに1発、計 RIVER_NUM 発で一本の流れを作る
    if (pEnemyShotSet->count % RIVER_STEP == 0 && pEnemyShotSet->count < RIVER_NUM * RIVER_STEP) {
        if (pEnemyShotSet->count == 0) StopAndPlaySoundMem(sound_enemyShot_medium);

        sEnemyShot* pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = pEnemyShotSet->muki;            // 作成時に決めた固定方向
        pEnemyShot->speed = RIVER_SPEED;
        pEnemyShot->kind = img_enemyShotMediumBall[4];     // 青
        pEnemyShot->param_i[0] = RIVER_LIFE;

        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    }

    MoveTorusShots(pEnemyShotSet);
}

// ---------------- 敵本体のパターン ----------------

// 神秘「ヤマトトーラス」風パターン
void EnemyPat_YamatoTorras_Zai()
{
    static int muki;         // 横移動の向き
    static int ring_count;   // 環の出現回数 (色/回転位相のバリエーション)
    static int river_count;  // 流れの出現回数 (方向のバリエーション)

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
        ring_count = 0;
        river_count = 0;
    }
    else {
        enemy.x += 0.4 * (double)muki;
        if (count % 150 == 0) muki *= -1;
    }

    // 環の展開 (110フレームごと)。
    // 回転位相を環1つぶん (2π/28 = π/14) ずつずらし、環同士を噛み合わせる
    if (count % RING_INTERVAL == 1) {
        int k = ring_count++;
        CreateShotSet(ShotTorusRing, enemy.x, enemy.y + 10.0, k * (DX_PI / 14.0), k);
    }

    // 次の環の予告音 (30フレーム前に鳴らす)
    if (count % RING_INTERVAL == RING_INTERVAL - 30) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // 流れの生成 (140フレームごと)。下 / 右下 / 左下 の3方向を順番に使う
    if (count % RIVER_INTERVAL == RIVER_FIRST) {
        static const double river_dir[3] = { DX_PI * 0.5, DX_PI * 0.1, DX_PI * 0.9 };
        int k = river_count++;
        CreateShotSet(ShotTorusRiver, enemy.x, enemy.y + 10.0, river_dir[k % 3], k);
    }
}