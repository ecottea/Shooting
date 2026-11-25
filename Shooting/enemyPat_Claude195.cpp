// enemyPat_yamatoTorus.cpp
// 神秘「ヤマトトーラス」(東方風神録 八坂神奈子 Lunatic)
//
// 【コンセプト】
//   画面がドーナツ(トーラス)状につながっているかのように、
//   左へ消えたナイフが右から、上へ消えたナイフが下から再び現れる。
//   ナイフは入射した時の角度・座標のまま反対側から入ってくるので、
//   発射した時点でその後の形がおおよそ決まる(気合避け弾幕)。
//
// 【実装方針】
//   ・ナイフ弾は菱形弾(img_enemyShotDiamond)を使用。
//   ・各弾の param_i[0] に「ラップ(反対側への転送)した回数」を持たせ、
//     WRAP_MAX 回を超えたらラップせず、そのまま画面外へ出てメインルーチンに消してもらう。
//     (ラップし続けると弾が永久に残りプールが枯渇するため)
//   ・ラップは sEnemyShot::margin(既定20.0)より内側(YT_WRAP_R)で行う。
//     これによりメインルーチンの画面外消去と競合しない。
//   ・ラップ周期を「画面サイズ + 2*半径」にして、端での速度と見た目を連続させる。
//   ・muki は全弾で進行方向に設定する(ラップしても進行方向は変わらない)。
//   ・乱数は GetRand のみ使用(リプレイ再現性あり)。

// ---- 定数(他ファイルとの衝突を避けるため YT_ 接頭辞を付けている) ----
static const double YT_FIELD_W = 480.0;   // ゲーム画面の幅
static const double YT_FIELD_H = 480.0;   // ゲーム画面の高さ
static const double YT_WRAP_R = 10.0;    // この距離だけ画面外に出たら反対側へ転送(margin=20より小さくすること)
static const int    YT_WRAP_MAX = 2;      // 1発のナイフがラップできる最大回数

static const double YT_DEG = DX_PI / 180.0;

// 発射間隔・開始タイミング
static const int YT_START_COUNT = 30;     // 最初の発射フレーム
static const int YT_INTERVAL = 45*4;     // 発射間隔(フレーム)

// ショットセットの種類(param_i[0])
enum {
    YT_TYPE_SIDE = 0,    // 左右ファン(左へ赤、右へ青)
    YT_TYPE_UP = 1,    // 上向きファン(上で消えて下から現れる)
    YT_TYPE_DIAG = 2,    // 斜め四方ファン(縦横両方でラップする)
};

// 菱形弾の色番号 (0:赤 1:黄 2:緑 3:シアン 4:青 5:マゼンタ 6:白 7:黒 8:橙)
static const int YT_COL_RED = 0;
static const int YT_COL_YELLOW = 1;
static const int YT_COL_GREEN = 2;
static const int YT_COL_CYAN = 3;
static const int YT_COL_BLUE = 4;
static const int YT_COL_MAGENTA = 5;
static const int YT_COL_WHITE = 6;

// ---- ナイフ1発を生成してショットセットのリストに追加 ----
static void YT_AddKnife(sEnemyShotSet* pEnemyShotSet, double x, double y,
    double muki, double speed, int color)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->muki = muki;          // 進行方向 = 向き
    pEnemyShot->speed = speed;
    pEnemyShot->kind = img_enemyShotDiamond[color];
    pEnemyShot->param_i[0] = 0;       // ラップ回数

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// ---- 扇状にナイフを並べる ----
//   centerMuki を中心に、num 本を step(ラジアン)間隔で並べる。phase は全体のずらし量。
static void YT_AddKnifeFan(sEnemyShotSet* pEnemyShotSet, double x, double y,
    double centerMuki, int num, double step,
    double speed, int color, double phase)
{
    for (int i = 0; i < num; i++) {
        double muki = centerMuki + ((double)i - (num - 1) / 2.0) * step + phase;
        YT_AddKnife(pEnemyShotSet, x, y, muki, speed, color);
    }
}

// ---- 画面端を越えたナイフを反対側へ転送(トーラス化) ----
static void YT_WrapKnife(sEnemyShot* pShot)
{
    if (pShot->param_i[0] >= YT_WRAP_MAX) return; // 上限に達したら以後は普通に画面外へ

    const double w = YT_FIELD_W + YT_WRAP_R * 2.0;
    const double h = YT_FIELD_H + YT_WRAP_R * 2.0;
    bool wrapped = false;

    if (pShot->x < -YT_WRAP_R) {
        pShot->x += w;
        wrapped = true;
    }
    else if (pShot->x > YT_FIELD_W + YT_WRAP_R) {
        pShot->x -= w;
        wrapped = true;
    }

    if (pShot->y < -YT_WRAP_R) {
        pShot->y += h;
        wrapped = true;
    }
    else if (pShot->y > YT_FIELD_H + YT_WRAP_R) {
        pShot->y -= h;
        wrapped = true;
    }

    // 角で縦横同時にラップした場合も1回として数える
    if (wrapped) pShot->param_i[0]++;
}

// ---- 弾幕：ヤマトトーラスのナイフ ----
//   pEnemyShotSet->param_i[0] : 種類(YT_TYPE_*)
//   pEnemyShotSet->param_i[1] : 1なら左右ファンの色を入れ替える
//   pEnemyShotSet->param_d[0] : 全体の回転量(ラジアン)
//   pEnemyShotSet->muki       : 発射時点の自機狙い角度
static void ShotYamatoTorus(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        const double sx = pEnemyShotSet->x;
        const double sy = pEnemyShotSet->y;
        const int    type = pEnemyShotSet->param_i[0];
        const double tilt = pEnemyShotSet->param_d[0];
        // 毎回ほんの少しだけ角度をばらつかせる (-1.5度〜+1.5度)
        const double jitter = (GetRand(30) - 15) / 10.0 * YT_DEG;

        // 層ごとの速さ(速めのナイフ)
        static const double speedLayer[2] = { 3.0/2, 3.8/2 };

        StopAndPlaySoundMem(sound_enemyShot_medium);

        if (type == YT_TYPE_SIDE) {
            // 左右ファン: 左へ赤、右へ青(param_i[1]で入れ替え)
            const int colL = pEnemyShotSet->param_i[1] ? YT_COL_BLUE : YT_COL_RED;
            const int colR = pEnemyShotSet->param_i[1] ? YT_COL_RED : YT_COL_BLUE;
            const int    num = 13;
            const double step = 6.5 * YT_DEG;
            for (int layer = 0; layer < 2; layer++) {
                // 2層目は半ピッチずらして隙間を埋める
                const double phase = jitter + (layer == 1 ? step / 2.0 : 0.0);
                YT_AddKnifeFan(pEnemyShotSet, sx, sy, DX_PI + tilt, num, step,
                    speedLayer[layer], colL, phase);
                YT_AddKnifeFan(pEnemyShotSet, sx, sy, 0.0 + tilt, num, step,
                    speedLayer[layer], colR, phase);
            }
        }
        else if (type == YT_TYPE_UP) {
            // 上向きファン: すぐ画面上へ消え、下から自機側へ向かって現れる
            const int    num = 17;
            const double step = 5.0 * YT_DEG;
            static const int colUp[2] = { YT_COL_CYAN, YT_COL_WHITE };
            for (int layer = 0; layer < 2; layer++) {
                const double phase = jitter + (layer == 1 ? step / 2.0 : 0.0);
                YT_AddKnifeFan(pEnemyShotSet, sx, sy, -DX_PI / 2.0 + tilt, num, step,
                    speedLayer[layer] + 0.2, colUp[layer], phase);
            }
        }
        else { // YT_TYPE_DIAG
            // 斜め四方ファン: 縦横両方向のラップが起きる
            const int    num = 7;
            const double step = 6.0 * YT_DEG;
            static const int colDiag[4] = { YT_COL_RED, YT_COL_GREEN, YT_COL_BLUE, YT_COL_MAGENTA };
            for (int k = 0; k < 4; k++) {
                const double center = DX_PI / 4.0 + DX_PI / 2.0 * k + tilt;
                for (int layer = 0; layer < 2; layer++) {
                    const double phase = jitter + (layer == 1 ? step / 2.0 : 0.0);
                    YT_AddKnifeFan(pEnemyShotSet, sx, sy, center, num, step,
                        speedLayer[layer], colDiag[k], phase);
                }
            }
        }

        // 自機狙いの5way(動かされる要素)
        YT_AddKnifeFan(pEnemyShotSet, sx, sy, pEnemyShotSet->muki, 5, 9.0 * YT_DEG,
            3.4, YT_COL_YELLOW, 0.0);
    }

    // 全ナイフを移動し、画面端を越えたら反対側へ転送
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        pShot->x += pShot->speed * cos(pShot->muki);
        pShot->y += pShot->speed * sin(pShot->muki);
        YT_WrapKnife(pShot);

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_YamatoTorras_Claude()
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        StopAndPlaySoundMem(sound_enemyCharge); // 予告音
    }

    // 一定間隔でナイフのショットセットを発射
    if (count >= YT_START_COUNT && (count - YT_START_COUNT) % YT_INTERVAL == 0) {
        const int n = (count - YT_START_COUNT) / YT_INTERVAL; // 何回目の発射か

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotYamatoTorus;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 10.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = n;

        // 4回ごとに繰り返す: 左右 → 上向き → 左右(傾き+色入替) → 斜め四方
        switch (n % 4) {
        case 0:
            pEnemyShotSet->param_i[0] = YT_TYPE_SIDE;
            pEnemyShotSet->param_i[1] = 0;
            pEnemyShotSet->param_d[0] = 0.0;
            break;
        case 1:
            pEnemyShotSet->param_i[0] = YT_TYPE_UP;
            pEnemyShotSet->param_i[1] = 0;
            pEnemyShotSet->param_d[0] = 0.0;
            break;
        case 2:
            pEnemyShotSet->param_i[0] = YT_TYPE_SIDE;
            pEnemyShotSet->param_i[1] = 1;
            pEnemyShotSet->param_d[0] = 15.0 * YT_DEG;
            break;
        case 3:
            pEnemyShotSet->param_i[0] = YT_TYPE_DIAG;
            pEnemyShotSet->param_i[1] = 0;
            pEnemyShotSet->param_d[0] = (n / 4 % 6) * 7.0 * YT_DEG; // 周回ごとに回転
            break;
        }

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
