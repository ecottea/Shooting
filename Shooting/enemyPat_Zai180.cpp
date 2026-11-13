//============================================================================
//  弾幕パターン「雪だるま落とし ～雪解けカスケード～」
//  ファイル: enemyPat_tmp.cpp        敵本体関数: void EnemyPat_Snowman_Zai()
//----------------------------------------------------------------------------
//  【コンセプト】
//    大中小3段のリング弾で「雪だるま」を形成し、下の段から順に撃ち崩していく
//    だるま落とし式弾幕。背景では常時粉雪が舞い、雪だるま崩壊の後は
//    なだれ(雪だま投下→はね散り)が襲う。1ループ = 1080フレーム(約18秒 @60fps)。
//
//  【ループ構成】 t = (count - 1) % 1080
//      t=  10 ～  55 : フェーズ0  雪だるま生成(予告音→リングが半径0から展開)
//      t=  55 ～ 450 : フェーズ1  3段リング回転 + にんじん鼻(自機狙い3連射×2回)
//      t= 450/510/570: フェーズ2  だるま落とし(下段→中段→頭部の順に崩壊、上段は落下)
//      t= 600 ～ 900 : フェーズ3  なだれ(大玉の雪だま投下→画面下端で小弾にはね散る)
//      t= 900 ～1080 : 小休止(降雪のみ)
//
//  【使用素材】enemyPat_sampleForAI.cpp の一覧から抜粋
//    弾: img_enemyShotLargeBall[6]   大玉・白  … 下段の雪玉 / なだれの雪だま
//        img_enemyShotMediumBall[6]  中玉・白  … 中段の雪玉
//        img_enemyShotSmallBall[6]   小玉・白  … 頭部 / 粉雪 / 飛散・はね散り雪
//        img_enemyShotBullet[8]      銃弾・橙  … にんじん鼻(自機狙い直線弾)
//        ※鱗弾・菱形弾・レーザー等は雪の雰囲気に合わないため不使用。
//          暖色は橙(にんじん)以外使わず、雪は白一色で統一。
//    音: sound_enemyCharge     … 雪だるま生成の予告音
//        sound_enemyShot_heavy … 段崩し・なだれ発生(重い雪の音)
//        sound_enemyShot_light … にんじん鼻の発射音
//
//  【仕様メモ】
//    - count / pEnemyShotSet->count / pEnemyShot->count のインクリメント、
//      画面外に出た弾の消去はメインルーチンが行うため、ここでは一切行わない。
//      リング弾など画面内に留まる弾は、崩壊時に「自由飛行弾」へ変換して
//      画面外へ逃がし、メインルーチンの自動消去に委ねる(手動deleteはしない)。
//    - GetRand(x) は 0 以上 x 以下の x+1 種類を返すため、
//      「0～479」が欲しい場合は GetRand(479) のように指定する。
//    - param_i[] / param_d[] の意味は各パターン関数ごとに独自に使用。
//    - gv.h やリソース(img_*/sound_*)宣言はプロジェクト側で include
//      済みの想定(enemyPat_sampleForAI.cpp と同様)。
//============================================================================

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

//----------------------------------------------------------------------------
//  定数(チューニング用)
//----------------------------------------------------------------------------
// 雪だるま3段の定義 (下段=0 / 中段=1 / 頭部=2)
static const int    SNOWMAN_TIER_NUM[3] = { 12, 10,  8 };            // 各段の弾数
static const double SNOWMAN_TIER_RADIUS[3] = { 30.0, 16.0, 8.0 };       // 各段のリング半径
static const double SNOWMAN_TIER_SPIN[3] = { 0.005, -0.008, 0.013 };  // 自転速度(rad/フレーム)
static const double SNOWMAN_TIER_OFFSET[3] = { 42.0,  0.0, -30.0 };     // 段中心のYオフセット(中段基準)
static const int    SNOWMAN_BUILD_FRAME = 45;                        // リング展開にかかるフレーム数
static const double SNOWMAN_DROP_SPEED = 1.4;                        // 段落ちアニメの落下速度
static const int    SNOWMAN_SHOT_FREE = 9;                         // 弾モード: 自由飛行弾

static const double AVALANCHE_FLOOR_Y = 462.0;                      // なだれがはね散る床ライン

//----------------------------------------------------------------------------
//  補助: 弾をセットの連結リスト末尾へ追加(各値は呼び出し側で設定する)
//----------------------------------------------------------------------------
static sEnemyShot* SnowAddShot(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;

    return pEnemyShot;
}

//----------------------------------------------------------------------------
//  補助: 弾セットを生成して敵弾セットリストへ登録
//----------------------------------------------------------------------------
static sEnemyShotSet* SnowSpawnSet(sEnemyShotSet::PatternFunc patternFunc,
    double x, double y, int kind)
{
    sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;

    pEnemyShotSet->count = 0;
    pEnemyShotSet->patternFunc = patternFunc;
    pEnemyShotSet->x = x;
    pEnemyShotSet->y = y;
    pEnemyShotSet->kind = kind;

    pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

    pEnemyShotSet->prev = enemyShotSetHead.prev;
    pEnemyShotSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pEnemyShotSet;
    enemyShotSetHead.prev = pEnemyShotSet;

    return pEnemyShotSet;
}

//----------------------------------------------------------------------------
//  常時演出: 降雪レイヤー
//    上端から粉雪(小玉・白)がゆっくり舞い落ちる。自機は狙わない。
//    弾を絶やさない限りセットは消えないため、敵出現中は常に降り続く。
//    弾param_i[0]=0: 降雪モード / param_d[0]: 揺らぎ位相 / param_d[1]: 揺らぎ幅
//----------------------------------------------------------------------------
static void ShotSnowfall(sEnemyShotSet* pEnemyShotSet)
{
    // 7フレームに1粒、画面上端のランダムな位置から発生
    if (pEnemyShotSet->count % 7 == 0) {
        sEnemyShot* pEnemyShot = SnowAddShot(pEnemyShotSet);

        pEnemyShot->x = (double)GetRand(479);                // 0～479 の480種(画面幅ぴったり)
        pEnemyShot->y = -8.0;
        pEnemyShot->muki = DX_PI / 2.0;                      // 真下向き
        pEnemyShot->speed = 0.7 + GetRand(60) / 100.0;       // 0.70～1.30
        pEnemyShot->kind = img_enemyShotSmallBall[6];        // 小玉・白(粉雪)

        pEnemyShot->param_i[0] = 0;                          // モード0: 降雪
        pEnemyShot->param_d[0] = GetRand(628) / 100.0;       // 揺らぎの位相 0.00～6.28
        pEnemyShot->param_d[1] = 0.25 + GetRand(20) / 100.0; // 揺らぎの幅 0.25～0.45
    }

    sEnemyShot* pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pEnemyShot->next;

        // 真下へ落ちながら左右にゆらゆら揺れる(粉雪の舞い)
        pEnemyShot->y += pEnemyShot->speed;
        pEnemyShot->x += sin(pEnemyShot->count * 0.045 + pEnemyShot->param_d[0])
            * pEnemyShot->param_d[1];

        pEnemyShot = pNext;
    }
}

//----------------------------------------------------------------------------
//  補助: 指定段のリング弾を「自由飛行弾」へ変換して崩壊させる
//    段0(下段): 左右に割れて底面を転がるように画面外へ
//    段1(中段): 上へ扇状に散開(-150°～-30°)
//    段2(頭部): 全周にランダム飛散(降雪に紛れて消える)
//----------------------------------------------------------------------------
static void SnowCollapseTier(sEnemyShotSet* pEnemyShotSet, int tier)
{
    if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
    PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

    sEnemyShot* pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pEnemyShot->next;

        if (pEnemyShot->param_i[0] == tier) {
            pEnemyShot->param_i[0] = SNOWMAN_SHOT_FREE;      // リング弾 → 自由飛行弾

            switch (tier) {
            case 0:    // 下段: 左右に別れて転がり落ちる
                if (pEnemyShot->x >= pEnemyShotSet->x) {
                    pEnemyShot->muki = 0.15;                 // 右へ(わずかに下向き)
                }
                else {
                    pEnemyShot->muki = DX_PI - 0.15;         // 左へ(わずかに下向き)
                }
                pEnemyShot->speed = 2.4;
                break;

            case 1:    // 中段: 上へ扇状に散開
            {
                double t = (double)pEnemyShot->param_i[1] / (SNOWMAN_TIER_NUM[1] - 1);
                pEnemyShot->muki = -5.0 * DX_PI / 6.0 + t * (4.0 * DX_PI / 6.0);
                pEnemyShot->speed = 2.6;
                break;
            }

            case 2:    // 頭部: 全周ランダムに飛散
                pEnemyShot->muki = GetRand(359) / 180.0 * DX_PI;  // 0°～359° の360種
                pEnemyShot->speed = 1.2 + GetRand(120) / 100.0;   // 1.20～2.40
                break;
            }
        }

        pEnemyShot = pNext;
    }
}

//----------------------------------------------------------------------------
//  フェーズ0～2: 雪だるま本体(3段リング + にんじん鼻 + だるま落とし)
//    セットのx,y = 雪だるま中心(中段の中心座標)
//    セットparam_i[1]: 段落ちアニメ中フラグ / param_d[5]: 段落ち目標Y
//    弾param_i[0]: 0～2=所属段(リング弾) / 9=自由飛行弾
//    弾param_i[1]: 段内インデックス
//    弾param_d[0]: リング半径 / [1]: 位相 / [2]: 自転速度 / [3]: 段中心Yオフセット
//----------------------------------------------------------------------------
static void ShotSnowmanRings(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 雪だるま生成の予告音
        if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
        PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);

        // 3段ぶんのリング弾を生成(半径はパラメータで保持し、毎フレーム展開表示する)
        for (int tier = 0; tier < 3; tier++) {
            for (int i = 0; i < SNOWMAN_TIER_NUM[tier]; i++) {
                sEnemyShot* pEnemyShot = SnowAddShot(pEnemyShotSet);

                pEnemyShot->x = pEnemyShotSet->x;
                pEnemyShot->y = pEnemyShotSet->y + SNOWMAN_TIER_OFFSET[tier];
                pEnemyShot->speed = 0.0;

                pEnemyShot->param_i[0] = tier;                     // 所属段(0～2)
                pEnemyShot->param_i[1] = i;                        // 段内インデックス
                pEnemyShot->param_d[0] = SNOWMAN_TIER_RADIUS[tier];
                pEnemyShot->param_d[1] = (double)i / SNOWMAN_TIER_NUM[tier] * 2.0 * DX_PI;
                pEnemyShot->param_d[2] = SNOWMAN_TIER_SPIN[tier];
                pEnemyShot->param_d[3] = SNOWMAN_TIER_OFFSET[tier];

                switch (tier) {
                case 0: pEnemyShot->kind = img_enemyShotLargeBall[6];  break; // 大玉・白(体)
                case 1: pEnemyShot->kind = img_enemyShotMediumBall[6]; break; // 中玉・白(胴)
                case 2: pEnemyShot->kind = img_enemyShotSmallBall[6];  break; // 小玉・白(頭)
                }
            }
        }
    }

    // にんじん鼻: 頭部の中心から自機へ向かって橙の直線弾を3連射×2回
    if (pEnemyShotSet->count >= 40 && pEnemyShotSet->count <= 440 && pEnemyShotSet->count % 25 <= 10 && pEnemyShotSet->count % 5 == 0) {
        if (pEnemyShotSet->count % 25 == 0) {
            if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
            PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        }

        double noseX = pEnemyShotSet->x;
        double noseY = pEnemyShotSet->y + SNOWMAN_TIER_OFFSET[2];

        sEnemyShot* pEnemyShot = SnowAddShot(pEnemyShotSet);
        pEnemyShot->x = noseX;
        pEnemyShot->y = noseY;
        pEnemyShot->muki = atan2(player.y - noseY, player.x - noseX);  // 自機狙い
        pEnemyShot->speed = 3.2;
        pEnemyShot->kind = img_enemyShotBullet[8];                     // 銃弾・橙(にんじん)
        pEnemyShot->param_i[0] = SNOWMAN_SHOT_FREE;                    // 最初から自由飛行
    }

    // だるま落とし: 下の段から順に崩壊。崩れた直後、上の段がスッと落下してくる
    if (pEnemyShotSet->count == 440) {
        SnowCollapseTier(pEnemyShotSet, 0);                            // 下段崩壊
        pEnemyShotSet->param_i[1] = 1;                                 // 段落ちアニメ開始
        pEnemyShotSet->param_d[5] = pEnemyShotSet->y + SNOWMAN_TIER_OFFSET[0]; // 目標Y
    }
    if (pEnemyShotSet->count == 500) {
        SnowCollapseTier(pEnemyShotSet, 1);                            // 中段崩壊
        pEnemyShotSet->param_d[5] = pEnemyShotSet->y + 30.0;           // 頭部が中段の位置へ
    }
    if (pEnemyShotSet->count == 560) {
        SnowCollapseTier(pEnemyShotSet, 2);                            // 頭部崩壊(全周飛散)
    }

    // 段落ちアニメ(残った段が目標Yまで落下する)
    if (pEnemyShotSet->param_i[1] == 1 && pEnemyShotSet->y < pEnemyShotSet->param_d[5]) {
        pEnemyShotSet->y += SNOWMAN_DROP_SPEED;
        if (pEnemyShotSet->y > pEnemyShotSet->param_d[5]) {
            pEnemyShotSet->y = pEnemyShotSet->param_d[5];
        }
    }

    // 生成直後の展開倍率(45フレームで半径0→1倍)と、雪特有のふわふわ揺れ
    double build = (pEnemyShotSet->count < SNOWMAN_BUILD_FRAME)
        ? pEnemyShotSet->count / 45.0 : 1.0;
    double wobble = 1.0 + 0.05 * sin(pEnemyShotSet->count * 0.05);

    sEnemyShot* pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pEnemyShot->next;

        if (pEnemyShot->param_i[0] <= 2) {
            // リング弾: 各段の中心まわりを自転する(回転方向・速さは段ごとに異なる)
            pEnemyShot->param_d[1] += pEnemyShot->param_d[2];
            double r = pEnemyShot->param_d[0] * build * wobble;
            pEnemyShot->x = pEnemyShotSet->x + r * cos(pEnemyShot->param_d[1]);
            pEnemyShot->y = pEnemyShotSet->y + pEnemyShot->param_d[3]
                + r * sin(pEnemyShot->param_d[1]);
        }
        else {
            // 自由飛行弾(崩壊後の弾・にんじん鼻)
            pEnemyShot->x += pEnemyShot->speed * cos(pEnemyShot->muki);
            pEnemyShot->y += pEnemyShot->speed * sin(pEnemyShot->muki);
        }

        pEnemyShot = pNext;
    }
}

//----------------------------------------------------------------------------
//  フェーズ3: なだれ
//    大玉・白の「雪だま」が上空から次々に落下し、画面下端で小弾5個にはね散る。
//    はね散り小弾は床で1回だけ減衰バウンドしてから画面外へ抜ける。
//    弾param_i[0]: 1=落下中の雪だま / 2=はね散り小弾
//    弾param_i[2]: バウンド回数(小弾のみ)
//----------------------------------------------------------------------------
static void ShotAvalanche(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);
    }

    // 20フレームに1個、雪だま(大玉)を投下(count 0～180 で計10個)
    if (pEnemyShotSet->count <= 180 && pEnemyShotSet->count % 20 == 0) {
        sEnemyShot* pEnemyShot = SnowAddShot(pEnemyShotSet);

        pEnemyShot->x = 40.0 + GetRand(399);                 // 40～439
        pEnemyShot->y = -15.0;
        pEnemyShot->muki = DX_PI / 2.0;                      // 真下向き
        pEnemyShot->speed = 2.2;
        pEnemyShot->kind = img_enemyShotLargeBall[6];        // 大玉・白(雪だま)
        pEnemyShot->param_i[0] = 1;                          // モード1: 落下中
    }

    sEnemyShot* pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pEnemyShot->next;

        if (pEnemyShot->param_i[0] == 1) {
            // 落下中の雪だま: 床ラインで小弾にはね散り、自身も小弾へ変形
            pEnemyShot->x += pEnemyShot->speed * cos(pEnemyShot->muki);
            pEnemyShot->y += pEnemyShot->speed * sin(pEnemyShot->muki);

            if (pEnemyShot->y >= AVALANCHE_FLOOR_Y) {
                pEnemyShot->param_i[0] = 2;                  // 小弾へ変形
                pEnemyShot->kind = img_enemyShotSmallBall[6];
                pEnemyShot->muki = -DX_PI / 2.0 + (GetRand(120) - 60) / 180.0 * DX_PI; // 上方±60°
                pEnemyShot->speed = 1.6 + GetRand(80) / 100.0;
                pEnemyShot->param_i[2] = 0;                  // バウンド回数

                for (int i = 0; i < 4; i++) {                // 追加4個を散らす(計5個)
                    sEnemyShot* pNew = SnowAddShot(pEnemyShotSet);
                    pNew->x = pEnemyShot->x;
                    pNew->y = 460.0;
                    pNew->muki = -DX_PI / 2.0 + (GetRand(120) - 60) / 180.0 * DX_PI;
                    pNew->speed = 1.6 + GetRand(80) / 100.0;
                    pNew->kind = img_enemyShotSmallBall[6];
                    pNew->param_i[0] = 2;
                    pNew->param_i[2] = 0;
                }
            }
        }
        else if (pEnemyShot->param_i[0] == 2) {
            // はね散り小弾: 床で1回だけ減衰バウンド
            pEnemyShot->x += pEnemyShot->speed * cos(pEnemyShot->muki);
            pEnemyShot->y += pEnemyShot->speed * sin(pEnemyShot->muki);

            if (pEnemyShot->y >= AVALANCHE_FLOOR_Y && sin(pEnemyShot->muki) > 0.0
                && pEnemyShot->param_i[2] < 1) {
                double vx = pEnemyShot->speed * cos(pEnemyShot->muki);
                double vy = pEnemyShot->speed * sin(pEnemyShot->muki) * -0.75;
                pEnemyShot->muki = atan2(vy, vx);
                pEnemyShot->speed = sqrt(vx * vx + vy * vy);
                pEnemyShot->param_i[2]++;
            }
        }

        pEnemyShot = pNext;
    }
}

//============================================================================
//  敵本体パターン: 雪だるま落とし ～雪解けカスケード～
//    敵は画面上段をゆっくり左右に揺れる。
//    t = (count - 1) % 1080 をループ内経過フレームとして各セットを spawn する。
//============================================================================
void EnemyPat_Snowman_Zai()
{
    static int muki;
    static int shot_count;

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;   // 200から変更しないこと
        muki = 1;
        shot_count = 0;

        // 常時降雪(粉雪を絶やさず落とし続ける常駐セット)
        SnowSpawnSet(ShotSnowfall, 240.0, 0.0, shot_count++);
    }
    else {
        enemy.x += 0.7 * (double)muki;
        if (count % 150 == 75) muki *= -1;
    }

    int t = (count - 1) % 1080;   // ループ内経過フレーム

    if (t == 10) {
        // 雪だるま本体を生成(中段の中心 = 画面中央よりやや下の 240,260)
        SnowSpawnSet(ShotSnowmanRings, 240.0, 260.0, shot_count++);
    }
    if (t == 600) {
        // なだれ開始(投下座標はセット内部で決める)
        SnowSpawnSet(ShotAvalanche, 240.0, 0.0, shot_count++);
    }
}
