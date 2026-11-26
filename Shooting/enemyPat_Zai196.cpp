// enemyPat_waterMolecule.cpp
//
// 弾幕：水符「解離する絆（ディソシエーション）」
// 水分子(H2O)を既存の弾の組み合わせだけで表現したパターン。
//
// 【素材の割り当て】
//   酸素原子   = 大玉・青 (img_enemyShotLargeBall[4])
//   水素原子   = 小玉・白 (img_enemyShotSmallBall[6]) ×2
//                酸素の進行方向に対して ±52.25°（結合角104.5°）の位置に配置し、
//                「先端に突起が2つ付いた水滴」＝分子モデルの形で一緒に移動する
//   解離後の水素 = 同じ小玉をマゼンタ (img_enemyShotSmallBall[5]) に色変化させ、
//                危険な自機狙い弾になったことを明示する
//
// 【流れ】
//   ① 生成   : ボスが SPAWN_INTERVAL ごとに分子ユニット（酸素1+水素2）を自機方向へ放出
//   ② 推進   : 分子は弱ホーミングで自機へゆっくり接近する（水素側が先頭）
//   ③ 予告   : 自機との距離が WARN_DIST より近づくと予告音を1回だけ鳴らす
//   ④ 解離   : 自機との距離が DISSOC_DIST 以下、または寿命に達すると解離。
//               水素2個は自機を狙って H_DISSOC_SPEED で飛び出し、
//               酸素は向きを変えず等速直進（低速度の壁として残る）
//   ⑤ 再生成 : ①へ戻る。常に複数の分子が画面を漂い続ける
//
//   自機が分子に近づくほど早く解離するため、
//   「手前で避け続けるか、近づいて早めに解離を誘発するか」の読み合いが生まれる。
//
// 【仕様上の注意】
//   - count / pEnemyShotSet->count / pEnemyShot->count のインクリメントと
//     画面外の弾の消去はメインルーチンが行うため、ここでは一切行わない。
//   - GetRand(x) は 0～x の x+1 種類の整数を返す。
//   - 敵本体の関数名は void EnemyPat_WaterMolecule_Zai() で固定。
//   - enemyPat_sampleForAI.cpp と同じ環境でコンパイルされる想定
//     （別環境に置く場合は冒頭で #include "gv.h" などを追加すること）。
//   - 弾へのポインタはフレームをまたいで保持しない（画面外消去済みの弾を
//     参照しないよう、酸素は毎フレームリストから探索し直す）。

// ============ 調整用パラメータ（難易度はここを触る） ============
static const double MOLECULE_SPEED = 1.4;                    // 未解離分子の移動速度
static const double HOMING_TURN = 0.010;                  // 1フレームあたりのホーミング旋回量(rad)
static const double BOND_LEN = 13.0;                   // 酸素中心～水素中心の距離（結合長）
static const double BOND_HALF_ANGLE = 104.5 * DX_PI / 360.0;  // 結合角104.5°の半分(52.25°)
static const double H_DISSOC_SPEED = 4.2;                    // 解離後の水素の速度
static const double WARN_DIST = 210.0;                  // 予告音を鳴らす距離
static const double DISSOC_DIST = 150.0;                  // 自機との距離がこれ以下で解離
static const int    MOLECULE_LIFETIME = 240;                    // 解離できずに経過した分子の寿命(フレーム)
static const int    SPAWN_INTERVAL = 40+10;                     // 分子の生成間隔(フレーム)

// 弾の役割タグ（sEnemyShot::param_i[0] に格納）
static const int TAG_OXYGEN = 0;  // 酸素
static const int TAG_HYDROGEN = 1;  // 水素

// ============================================================
//  水分子ユニット（酸素1 + 水素2）を1セットで管理する弾幕
// ============================================================
static void ShotMolecule(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;
    sEnemyShot* pOxy = nullptr;                    // このセットの酸素（毎フレーム探索し直す）
    int dissociated = pEnemyShotSet->param_i[0];   // 0:分子として飛行中 / 1:解離済み
    int orphan = 0;                                // 未解離のまま酸素だけ先に消えた場合のフラグ

    // ----- 生成フレーム：分子ユニット（酸素1 + 水素2）を作る -----
    if (pEnemyShotSet->count == 0) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        double baseMuki = pEnemyShotSet->muki;

        // 酸素原子：大玉・青
        pEnemyShot = new sEnemyShot;
        pEnemyShot->x = pEnemyShotSet->x;
        pEnemyShot->y = pEnemyShotSet->y;
        pEnemyShot->muki = baseMuki;
        pEnemyShot->speed = MOLECULE_SPEED;
        pEnemyShot->kind = img_enemyShotLargeBall[4];   // 4:青 = 酸素
        pEnemyShot->param_i[0] = TAG_OXYGEN;
        pEnemyShot->margin = 120;
        pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
        pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

        // 水素原子：小玉・白 ×2（進行方向に対して ±52.25°、結合角104.5°）
        for (int i = 0; i < 2; i++) {
            int sign = (i == 0) ? -1 : 1;
            double a = baseMuki + sign * BOND_HALF_ANGLE;
            pEnemyShot = new sEnemyShot;
            pEnemyShot->x = pEnemyShotSet->x + BOND_LEN * cos(a);
            pEnemyShot->y = pEnemyShotSet->y + BOND_LEN * sin(a);
            pEnemyShot->muki = baseMuki;
            pEnemyShot->speed = MOLECULE_SPEED;
            pEnemyShot->kind = img_enemyShotSmallBall[6];   // 6:白 = 水素
            pEnemyShot->param_i[0] = TAG_HYDROGEN;
            pEnemyShot->param_i[1] = sign;                  // どちら側の結合か
            pEnemyShot->margin = 120;
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }
    }

    // ----- 状態更新（未解離の間のみ） -----
    if (dissociated == 0) {
        // 酸素を探す（画面外消去で先に消えている可能性があるため毎フレーム探索）
        for (pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
            pEnemyShot != pEnemyShotSet->pEnemyShotHead;
            pEnemyShot = pEnemyShot->next) {
            if (pEnemyShot->param_i[0] == TAG_OXYGEN) {
                pOxy = pEnemyShot;
                break;
            }
        }

        if (pOxy == nullptr) {
            orphan = 1;   // 酸素が先に画面外へ出た：残った水素はそのまま直進させる
        }
        else {
            double dx = player.x - pOxy->x;
            double dy = player.y - pOxy->y;
            double dist = sqrt(dx * dx + dy * dy);

            // 酸素の向きを自機へ弱ホーミング（水素は追従するので分子ごと向きが変わる）
            double target = atan2(dy, dx);
            double diff = target - pOxy->muki;
            while (diff > DX_PI) diff -= DX_PI * 2.0;
            while (diff < -DX_PI) diff += DX_PI * 2.0;
            if (diff > HOMING_TURN) pOxy->muki += HOMING_TURN;
            else if (diff < -HOMING_TURN) pOxy->muki -= HOMING_TURN;
            else                          pOxy->muki = target;

            // 解離間近の予告音（1回だけ）
            if (pEnemyShotSet->param_i[1] == 0 && dist < WARN_DIST) {
                //StopAndPlaySoundMem(sound_enemyCharge);                
                pEnemyShotSet->param_i[1] = 1;
            }

            // 解離判定：自機が近い、または寿命に達した
            if (dist < DISSOC_DIST || pEnemyShotSet->count >= MOLECULE_LIFETIME) {
                pEnemyShotSet->param_i[0] = 1;
                dissociated = 1;
                for (pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
                    pEnemyShot != pEnemyShotSet->pEnemyShotHead;
                    pEnemyShot = pEnemyShot->next) {
                    if (pEnemyShot->param_i[0] == TAG_HYDROGEN) {
                        // (+)の水素が(-)の自機に引き寄せられるイメージで自機狙いに変化
                        pEnemyShot->muki = atan2(player.y - pEnemyShot->y, player.x - pEnemyShot->x);
                        pEnemyShot->speed = H_DISSOC_SPEED;
                        pEnemyShot->kind = img_enemyShotSmallBall[5];  // 白→マゼンタで危険を明示
                        StopAndPlaySoundMem(sound_enemyShot_light);
                    }
                }
            }
        }
    }

    // ----- 移動 -----
    for (pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
        pEnemyShot != pEnemyShotSet->pEnemyShotHead;
        pEnemyShot = pEnemyShot->next) {

        if (dissociated == 0 && orphan == 0 && pEnemyShot->param_i[0] == TAG_HYDROGEN) {
            // 水素：酸素の周囲に固定し、分子の形（結合角104.5°）を保ったまま一緒に移動
            double a = pOxy->muki + pEnemyShot->param_i[1] * BOND_HALF_ANGLE;
            pEnemyShot->x = pOxy->x + BOND_LEN * cos(a);
            pEnemyShot->y = pOxy->y + BOND_LEN * sin(a);
            pEnemyShot->muki = pOxy->muki;
            pEnemyShot->speed = pOxy->speed;
        }
        else {
            // 酸素・解離後の全弾・酸素喪失後の水素：各自の向き・速度で直進
            pEnemyShot->x += pEnemyShot->speed * cos(pEnemyShot->muki);
            pEnemyShot->y += pEnemyShot->speed * sin(pEnemyShot->muki);
        }
    }
}

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_WaterMolecule_Zai()
{
    static int muki;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        muki = 1;
    }
    else {
        enemy.x += 0.98 * (double)muki;
        if (count % 120 == 60) muki *= -1;
    }

    // 定期的に新しい水分子を放出する
    if (count % SPAWN_INTERVAL == 1) for(int i=-1;i<=1;i++){
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotMolecule;

        // GetRand(40) は 0～40 の 41 種 → -20～+20 の揺らぎを出生位置に与える
        pEnemyShotSet->x = enemy.x + GetRand(40) - 20 + i*250;
        pEnemyShotSet->y = enemy.y + 16.0+abs(i)*200;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y, player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->param_i[0] = 0;   // 未解離
        pEnemyShotSet->param_i[1] = 0;   // 予告音：未鳴動

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}