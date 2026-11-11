// ============================================================
//  弾幕：ダンシング・スティックマン
//
//  棒人間が空中にポーズを描き、その残像を弾として撃ち出す。
//    フェーズ1: 登場     … 最初のポーズが頭から順に組み上がる
//    フェーズ2: ポーズ連打 … ポーズが切り替わるたび、前のポーズが
//                           人の形のまま自機方向へ加速して降ってくる
//    フェーズ3: 突進     … 走りながら残像を撒いて画面下へ突進し、
//                           大の字で爆散する
//
//  使用素材
//    小玉 … 頭の輪郭・目・口、爆散のリング
//    中玉 … 爆散のリング
//    大玉 … 爆散時の頭（自機狙い）
//    銃弾 … 胴体（爆散時は上下へ高速射出）
//    鱗弾 … 爆散のリング
//    菱形弾 … 関節（肘・膝・手足の先）
//    中楕円弾 … 腕と脚（爆散時は回転しながら広がる）
//    短レーザー … 爆散時に胴体から上下へ走る
//
//  仕様メモ
//    ・1つの「ポーズ」= 1つの ShotSet。ShotSet の弾は、人型として組み上がり、
//      一定時間静止し、その後に放出される。弾が全て画面外へ出れば ShotSet は不要になる。
//    ・弾ごとの動きは param_d[] で管理する（patternFunc 内で自前で移動）。
//        param_d[0]=移動方向  [1]=速さ  [2]=加速度  [3]=最高速（加速度0なら無視）
//        param_d[4],[5]=人型中心からの相対座標(ox,oy)  [6]=muki の回転量/フレーム
//        param_i[0]=部位ID  [1]=放出フレーム  [2]=人型内の通し番号
//    ・muki は「弾の見た目の向き」。ポーズ中・残像中は肢や胴の軸方向、
//      爆散時は飛ぶ向き（肢だけは回転）にしている。
//    ・乱数は GetRand のみ使用（リプレイ再現性あり）。
//    ・count, pEnemyShotSet->count, pEnemyShot->count の加算と
//      画面外の弾の消去はメインルーチン側に任せている。
// ============================================================
#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

namespace {

    // ------------------------------------------------------------
    //  定数
    // ------------------------------------------------------------
    // 弾の種類
    enum StkShape {
        STK_SHAPE_SMALL,    // 小玉
        STK_SHAPE_MEDIUM,   // 中玉
        STK_SHAPE_LARGE,    // 大玉
        STK_SHAPE_BULLET,   // 銃弾
        STK_SHAPE_SCALE,    // 鱗弾
        STK_SHAPE_DIAMOND,  // 菱形弾
        STK_SHAPE_OVAL,     // 中楕円弾
        STK_SHAPE_LASER     // 短レーザー
    };

    // 弾の色（img_enemyShotXxx[色] の添字）
    const int STK_COL_RED = 0;
    const int STK_COL_YELLOW = 1;
    const int STK_COL_CYAN = 3;
    const int STK_COL_MAGENTA = 5;
    const int STK_COL_WHITE = 6;
    const int STK_COL_ORANGE = 8;

    // 人型を構成する部位
    enum StkPart {
        STK_PART_HEAD,      // 頭の輪郭（小玉）
        STK_PART_HEAD_BALL, // 頭（大玉。爆散用の人型でのみ使う）
        STK_PART_FACE,      // 目・口
        STK_PART_TORSO,     // 胴体・肩・腰
        STK_PART_LIMB,      // 腕・脚（中楕円弾）
        STK_PART_JOINT      // 関節（菱形弾）
    };

    // 放出のしかた
    enum StkMode {
        STK_MODE_GHOST,     // 残像落下：形を保ったまま自機方向へ加速して飛ぶ
        STK_MODE_BURST,     // 爆散：部位ごとに違う動きで散らばる
        STK_MODE_HANG       // 残像滞空：その場で止まり、ゆっくり自機方向へ流れ出す
    };

    // ポーズ
    enum StkPoseId {
        STK_POSE_BANZAI,    // 万歳
        STK_POSE_STAR,      // 大の字
        STK_POSE_MARCH_A,   // ガッツポーズ走り（左腕・右脚）
        STK_POSE_MARCH_B,   // ガッツポーズ走り（右腕・左脚）
        STK_POSE_RUN_A,     // 横向きの走り（前脚が右）
        STK_POSE_RUN_B,     // 横向きの走り（前脚が左）
        STK_POSE_ONE_LEG,   // 片足立ち
        STK_POSE_JUMP,      // ジャンプ
        STK_POSE_NUM
    };

    // 効果音フラグ
    enum {
        STK_SE_CHARGE = 1, // 出現時に予告音
        STK_SE_RELEASE = 2  // 放出時に発射音
    };

    // 時間割（1周期 = STK_CYCLE フレーム。60fps想定）
    const int STK_CYCLE = 720;
    const int STK_FIRST_T = 20;   // 最初のポーズが出る時刻
    const int STK_FIRST_HOLD = 60;   // 最初のポーズは長めに見せる
    const int STK_POSE_T0 = 82;   // 2つ目以降のポーズの開始時刻
    const int STK_POSE_INTERVAL = 42;   // ポーズ切り替え間隔
    const int STK_POSE_HOLD = 30;   // 静止フレーム数
    const int STK_SEQ_NUM = 9;    // ポーズ列の長さ
    const int STK_DASH_T0 = 440;  // 突進開始
    const int STK_DASH_STEP = 12;   // 突進中の残像を置く間隔
    const int STK_DASH_NUM = 8;    // 残像の数（この後に爆散用の人型が出る）
    const int STK_FINAL_HOLD = 40;   // 爆散前の溜め
    const double STK_DASH_Y0 = 110.0;
    const double STK_DASH_Y1 = 320.0;

    const int STK_BUILD_INTERVAL = 3;   // 人型が組み上がる速さ（部位グループ1つあたりのフレーム数）
    const int STK_GROUP_NUM = 5;   // 0:頭 1:顔 2:胴 3:腕 4:脚
    const int STK_MAX_SPEC = 160; // 1つの人型を構成する弾の最大数

    // ポーズ列（フェーズ1〜2）
    const int stkPoseSeq[STK_SEQ_NUM] = {
        STK_POSE_BANZAI, STK_POSE_STAR, STK_POSE_MARCH_A, STK_POSE_MARCH_B, STK_POSE_ONE_LEG,
        STK_POSE_JUMP, STK_POSE_RUN_A, STK_POSE_RUN_B, STK_POSE_STAR
    };

    // ------------------------------------------------------------
    //  ポーズ表
    //  角度は度。0度=真下、+90度=右、-90度=左、180度=真上。
    //  arm[i] = {上腕, 前腕}、leg[i] = {太もも, すね}（i=0 が左寄り、i=1 が右寄り）
    // ------------------------------------------------------------
    struct StkPose {
        double lean;        // 胴体の傾き（首→腰の向き）
        double arm[2][2];
        double leg[2][2];
    };

    const StkPose stkPoseTable[STK_POSE_NUM] = {
        // 万歳
        {   0.0, { { -160.0, -170.0 }, {  160.0,  170.0 } }, { {  -10.0,   -5.0 }, {  10.0,    5.0 } } },
        // 大の字
        {   0.0, { { -125.0, -125.0 }, {  125.0,  125.0 } }, { {  -30.0,  -30.0 }, {  30.0,   30.0 } } },
        // ガッツポーズ走りA
        {   0.0, { { -100.0, -150.0 }, {   30.0,   15.0 } }, { {   -5.0,   -3.0 }, {  70.0,    5.0 } } },
        // ガッツポーズ走りB
        {   0.0, { {  -30.0,  -15.0 }, {  100.0,  150.0 } }, { {  -70.0,   -5.0 }, {   5.0,    3.0 } } },
        // 横向きの走りA
        { -14.0, { {  -60.0, -130.0 }, {   70.0,  150.0 } }, { {  -40.0, -120.0 }, {  70.0,   15.0 } } },
        // 横向きの走りB
        { -14.0, { {   70.0,  150.0 }, {  -60.0, -130.0 } }, { {   70.0,   15.0 }, { -40.0, -120.0 } } },
        // 片足立ち
        {   0.0, { {  -90.0,  -90.0 }, {   90.0,   90.0 } }, { {   -4.0,   -2.0 }, {  85.0,  100.0 } } },
        // ジャンプ
        {   0.0, { { -140.0, -160.0 }, {  140.0,  160.0 } }, { {  -45.0,   20.0 }, {  45.0,  -20.0 } } }
    };

    // ------------------------------------------------------------
    //  人型の設計図
    // ------------------------------------------------------------
    struct StkSpec {
        double ox, oy;      // 人型中心（胴の中央）からの相対位置
        double muki;        // 弾の見た目の向き
        int    shape;
        int    color;
        int    part;
        int    group;       // 出現グループ
    };

    struct StkFigure {
        StkSpec spec[STK_MAX_SPEC];
        int     num;
        double  maxR;           // 中心から最も遠い弾までの距離
        double  headX, headY;   // 頭の中心（相対位置）
    };

    // ------------------------------------------------------------
    //  ユーティリティ
    // ------------------------------------------------------------
    // 弾の種類と色から画像ハンドルを得る
    int StkImage(int shape, int color)
    {
        switch (shape) {
        case STK_SHAPE_SMALL:   return img_enemyShotSmallBall[color];
        case STK_SHAPE_MEDIUM:  return img_enemyShotMediumBall[color];
        case STK_SHAPE_LARGE:   return img_enemyShotLargeBall[color];
        case STK_SHAPE_BULLET:  return img_enemyShotBullet[color];
        case STK_SHAPE_SCALE:   return img_enemyShotScale[color];
        case STK_SHAPE_DIAMOND: return img_enemyShotDiamond[color];
        case STK_SHAPE_OVAL:    return img_enemyShotMediumOval[color];
        case STK_SHAPE_LASER:   return img_enemyShotLaser[color];
        }
        return img_enemyShotSmallBall[color];
    }

    // 角度(度)から向きベクトルを得る。mirror が -1 なら左右反転
    void StkDir(double deg, double mirror, double* dx, double* dy)
    {
        const double r = deg * DX_PI / 180.0;
        *dx = sin(r) * mirror;
        *dy = cos(r);
    }

    // 効果音（同じ音が鳴っていれば止めてから鳴らす）
    void StkPlaySe(int handle)
    {
        if (CheckSoundMem(handle)) StopSoundMem(handle);
        PlaySoundMem(handle, DX_PLAYTYPE_BACK);
    }

    // ShotSet の弾リストの末尾に弾を1つ追加する
    sEnemyShot* StkNewShot(sEnemyShotSet* pSet, double x, double y, double muki, int kind)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->kind = kind;
        pShot->param_i[1] = -1; // 放出予定なし（人型の弾は後で上書きする）
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    // 弾の動きを設定する
    void StkSetMove(sEnemyShot* pShot, double dir, double spd, double accel, double maxSpd)
    {
        pShot->param_d[0] = dir;
        pShot->param_d[1] = spd;
        pShot->param_d[2] = accel;
        pShot->param_d[3] = maxSpd;
        pShot->speed = spd;
    }

    // ------------------------------------------------------------
    //  人型の組み立て
    // ------------------------------------------------------------
    void StkAdd(StkFigure* f, double ox, double oy, double muki, int shape, int color, int part, int group)
    {
        if (f->num >= STK_MAX_SPEC) return;
        StkSpec& s = f->spec[f->num++];
        s.ox = ox;
        s.oy = oy;
        s.muki = muki;
        s.shape = shape;
        s.color = color;
        s.part = part;
        s.group = group;
    }

    // 2点間に step 間隔で弾を並べる（両端を含む）
    void StkAddLine(StkFigure* f, double x0, double y0, double x1, double y1,
        int shape, int color, double step, int part, int group)
    {
        const double dx = x1 - x0;
        const double dy = y1 - y0;
        const double len = sqrt(dx * dx + dy * dy);
        const double muki = atan2(dy, dx);
        int n = (int)ceil(len / step) + 1;
        if (n < 2) n = 2;
        for (int i = 0; i < n; i++) {
            const double t = (double)i / (double)(n - 1);
            StkAdd(f, x0 + dx * t, y0 + dy * t, muki, shape, color, part, group);
        }
    }

    // 肢の1区間：中楕円弾を並べ、終点に菱形弾（関節）を置く
    void StkAddSegment(StkFigure* f, double x0, double y0, double x1, double y1, int group)
    {
        const double dx = x1 - x0;
        const double dy = y1 - y0;
        const double len = sqrt(dx * dx + dy * dy);
        const double muki = atan2(dy, dx);
        int n = (int)ceil(len / 10.0);
        if (n < 2) n = 2;
        for (int i = 0; i < n; i++) {
            const double t = (i + 0.5) / (double)n;
            StkAdd(f, x0 + dx * t, y0 + dy * t, muki, STK_SHAPE_OVAL, STK_COL_WHITE, STK_PART_LIMB, group);
        }
        StkAdd(f, x1, y1, muki, STK_SHAPE_DIAMOND, STK_COL_ORANGE, STK_PART_JOINT, group);
    }

    // ポーズ pose の人型を組み立てる
    //   scale   : 大きさの倍率（1.0で全高およそ150px）
    //   mirror  : -1 なら左右反転
    //   bigHead : true なら頭を大玉にして顔を白くする（爆散用）
    void StkBuildFigure(StkFigure* f, int pose, double scale, int mirror, bool bigHead)
    {
        const StkPose& p = stkPoseTable[pose];
        const double m = (mirror < 0) ? -1.0 : 1.0;
        f->num = 0;

        // ---- 骨格 ----
        const double torsoLen = 56.0 * scale;
        const double armLen = 26.0 * scale;   // 上腕・前腕
        const double legLen = 30.0 * scale;   // 太もも・すね
        const double headR = bigHead ? 20.0 : 16.0 * scale;

        double ux, uy;                          // 首→腰の向き
        StkDir(p.lean, m, &ux, &uy);
        const double neckX = -ux * torsoLen * 0.5;
        const double neckY = -uy * torsoLen * 0.5;
        const double hipX = ux * torsoLen * 0.5;
        const double hipY = uy * torsoLen * 0.5;
        const double headX = neckX - ux * (headR + 3.0 * scale);
        const double headY = neckY - uy * (headR + 3.0 * scale);
        const double perpX = -uy * m;           // 胴体に直交する向き（i=0 側が正）
        const double perpY = ux * m;
        const double shBaseX = neckX + ux * 6.0 * scale;
        const double shBaseY = neckY + uy * 6.0 * scale;
        const double shHalf = 10.0 * scale;    // 肩幅の半分
        const double hipHalf = 5.0 * scale;     // 腰幅の半分

        // ---- グループ0: 頭 ----
        if (bigHead) {
            StkAdd(f, headX, headY, 0.0, STK_SHAPE_LARGE, STK_COL_RED, STK_PART_HEAD_BALL, 0);
        }
        else {
            int n = (int)(2.0 * DX_PI * headR / 4.2);
            if (n < 12) n = 12;
            for (int i = 0; i < n; i++) {
                const double a = 2.0 * DX_PI * i / n;
                StkAdd(f, headX + cos(a) * headR, headY + sin(a) * headR, a,
                    STK_SHAPE_SMALL, STK_COL_WHITE, STK_PART_HEAD, 0);
            }
        }

        // ---- グループ1: 顔（目と口） ----
        {
            const int faceColor = bigHead ? STK_COL_WHITE : STK_COL_CYAN;
            StkAdd(f, headX - headR * 0.38, headY - headR * 0.15, 0.0, STK_SHAPE_SMALL, faceColor, STK_PART_FACE, 1);
            StkAdd(f, headX + headR * 0.38, headY - headR * 0.15, 0.0, STK_SHAPE_SMALL, faceColor, STK_PART_FACE, 1);
            if (bigHead) {
                // への字ではなく真一文字の口
                for (int i = 0; i < 5; i++) {
                    StkAdd(f, headX + headR * (-0.4 + 0.2 * i), headY + headR * 0.4, 0.0,
                        STK_SHAPE_SMALL, STK_COL_WHITE, STK_PART_FACE, 1);
                }
            }
            else {
                // にっこり笑った口（下向きの弧）
                for (int i = 0; i < 5; i++) {
                    const double a = (35.0 + 27.5 * i) * DX_PI / 180.0;
                    StkAdd(f, headX + cos(a) * headR * 0.5, headY + headR * 0.1 + sin(a) * headR * 0.5, a,
                        STK_SHAPE_SMALL, STK_COL_ORANGE, STK_PART_FACE, 1);
                }
            }
        }

        // ---- グループ2: 胴体・肩・腰 ----
        StkAddLine(f, shBaseX + perpX * shHalf, shBaseY + perpY * shHalf,
            shBaseX - perpX * shHalf, shBaseY - perpY * shHalf,
            STK_SHAPE_BULLET, STK_COL_WHITE, 8.0, STK_PART_TORSO, 2);
        StkAddLine(f, neckX, neckY, hipX, hipY,
            STK_SHAPE_BULLET, STK_COL_WHITE, 8.0, STK_PART_TORSO, 2);
        StkAddLine(f, hipX + perpX * hipHalf, hipY + perpY * hipHalf,
            hipX - perpX * hipHalf, hipY - perpY * hipHalf,
            STK_SHAPE_BULLET, STK_COL_WHITE, 8.0, STK_PART_TORSO, 2);

        // ---- グループ3: 腕 ----
        for (int a = 0; a < 2; a++) {
            const double side = (a == 0) ? 1.0 : -1.0;
            const double sx = shBaseX + perpX * side * shHalf;
            const double sy = shBaseY + perpY * side * shHalf;
            double dx, dy;
            StkDir(p.arm[a][0], m, &dx, &dy);
            const double ex = sx + dx * armLen;
            const double ey = sy + dy * armLen;
            StkAddSegment(f, sx, sy, ex, ey, 3);
            StkDir(p.arm[a][1], m, &dx, &dy);
            StkAddSegment(f, ex, ey, ex + dx * armLen, ey + dy * armLen, 3);
        }

        // ---- グループ4: 脚 ----
        for (int a = 0; a < 2; a++) {
            const double side = (a == 0) ? 1.0 : -1.0;
            const double sx = hipX + perpX * side * hipHalf;
            const double sy = hipY + perpY * side * hipHalf;
            double dx, dy;
            StkDir(p.leg[a][0], m, &dx, &dy);
            const double kx = sx + dx * legLen;
            const double ky = sy + dy * legLen;
            StkAddSegment(f, sx, sy, kx, ky, 4);
            StkDir(p.leg[a][1], m, &dx, &dy);
            StkAddSegment(f, kx, ky, kx + dx * legLen, ky + dy * legLen, 4);
        }

        // ---- 付帯情報 ----
        double maxR = 1.0;
        for (int i = 0; i < f->num; i++) {
            const double r = sqrt(f->spec[i].ox * f->spec[i].ox + f->spec[i].oy * f->spec[i].oy);
            if (r > maxR) maxR = r;
        }
        f->maxR = maxR;
        f->headX = headX;
        f->headY = headY;
    }

    // ------------------------------------------------------------
    //  放出
    // ------------------------------------------------------------
    // 人型の弾を1発放出する（pSet->param_d[4] に自機方向が確定済みであること）
    void StkLaunch(sEnemyShotSet* pSet, sEnemyShot* pShot)
    {
        const double aim = pSet->param_d[4];
        const double ox = pShot->param_d[4];
        const double oy = pShot->param_d[5];
        const double radial = atan2(oy, ox);                                   // 人型中心から外向き
        const double headRad = atan2(oy - pSet->param_d[6], ox - pSet->param_d[5]); // 頭の中心から外向き

        switch (pSet->param_i[1]) {
        case STK_MODE_GHOST:
            // 形を保ったまま全弾が同じ向きへ加速する。muki は肢・胴の軸方向のまま。
            StkSetMove(pShot, aim, 0.25, 0.07, 3.6);
            break;

        case STK_MODE_HANG:
            // その場で静止し、そこから自機方向へ流れ出す（走る本体より遅れて後ろに尾を引く）。
            StkSetMove(pShot, aim, 0.0, 0.06, 3.2);
            break;

        case STK_MODE_BURST:
            switch (pShot->param_i[0]) {
            case STK_PART_HEAD_BALL:
                // 大玉の頭：ゆっくり自機狙い
                StkSetMove(pShot, aim, 1.2, 0.015, 2.4);
                pShot->muki = aim;
                break;
            case STK_PART_HEAD:
            case STK_PART_FACE: {
                // 顔のパーツ：頭の中心から広がる
                StkSetMove(pShot, headRad, 0.8, 0.05, 2.8);
                pShot->muki = headRad;
                break;
            }
            case STK_PART_TORSO: {
                // 胴体：銃弾が上下へ高速で射出される
                double d = ((pShot->param_i[2] % 2) == 0) ? DX_PI * 0.5 : -DX_PI * 0.5;
                d += (GetRand(24) - 12) / 100.0;
                StkSetMove(pShot, d, 2.0, 0.12, 6.5);
                pShot->muki = d;
                break;
            }
            case STK_PART_LIMB: {
                // 腕・脚：回転しながら外へ広がる
                const double d = radial + (GetRand(20) - 10) / 100.0;
                StkSetMove(pShot, d, 1.0, 0.045, 3.2);
                pShot->param_d[6] = (ox >= 0.0) ? 0.22 : -0.22;
                break;
            }
            default: {
                // 関節：全方位へ散る
                const double d = radial + (GetRand(60) - 30) / 100.0;
                StkSetMove(pShot, d, 1.6 + GetRand(100) / 50.0, 0.02, 4.2);
                pShot->muki = d;
                break;
            }
            }
            break;
        }
    }

    // 爆散の追加弾：衝撃波のリング3重 + 胴体からの縦レーザー
    void StkBurstExtras(sEnemyShotSet* pSet)
    {
        const double centerX = pSet->x;
        const double centerY = pSet->y;

        // 小玉・橙の密なリング
        for (int i = 0; i < 48; i++) {
            const double d = 2.0 * DX_PI * i / 48.0;
            sEnemyShot* pShot = StkNewShot(pSet, centerX, centerY, d, StkImage(STK_SHAPE_SMALL, STK_COL_ORANGE));
            StkSetMove(pShot, d, 1.6, 0.03, 2.6);
        }
        // 鱗弾・黄のリング（半ステップずらす）
        for (int i = 0; i < 36; i++) {
            const double d = 2.0 * DX_PI * (i + 0.5) / 36.0;
            sEnemyShot* pShot = StkNewShot(pSet, centerX, centerY, d, StkImage(STK_SHAPE_SCALE, STK_COL_YELLOW));
            StkSetMove(pShot, d, 1.0, 0.035, 2.2);
        }
        // 中玉・マゼンタの低速リング
        for (int i = 0; i < 18; i++) {
            const double d = 2.0 * DX_PI * i / 18.0 + DX_PI / 18.0;
            sEnemyShot* pShot = StkNewShot(pSet, centerX, centerY, d, StkImage(STK_SHAPE_MEDIUM, STK_COL_MAGENTA));
            StkSetMove(pShot, d, 0.7, 0.025, 1.8);
        }
        // 短レーザー：胴体から上下へ
        for (int i = 0; i < 2; i++) {
            const double d = (i == 0) ? -DX_PI * 0.5 : DX_PI * 0.5;
            sEnemyShot* pShot = StkNewShot(pSet, centerX, centerY, d, StkImage(STK_SHAPE_LASER, STK_COL_CYAN));
            StkSetMove(pShot, d, 2.5, 0.1, 6.0);
        }
    }

    // ------------------------------------------------------------
    //  ShotSet 本体：人型1体ぶんの弾の面倒を見る
    //   ShotSet のパラメータ
    //     kind        : ポーズ番号
    //     param_i[0]  : 左右反転(1 or -1)    [1] : 放出モード(StkMode)
    //     param_i[2]  : 静止フレーム数        [3] : 組み上がる速さ(0なら一瞬で)
    //     param_i[4]  : 頭を大玉にするか      [7] : 効果音フラグ
    //     param_d[0],[1] : 静止中の移動量/フレーム
    //     param_d[2]  : 大きさ                [3] : 自機方向への角度オフセット
    //     param_d[4]  : 放出方向（放出開始時に確定）
    //     param_d[5],[6] : 頭の中心（人型中心からの相対位置）
    //   (x, y) は人型の中心（胴の中央）
    // ------------------------------------------------------------
    void ShotStickFigure(sEnemyShotSet* pSet)
    {
        const int    mirror = pSet->param_i[0];
        const int    mode = pSet->param_i[1];
        const int    hold = pSet->param_i[2];
        const int    interval = pSet->param_i[3];
        const bool   bigHead = (pSet->param_i[4] != 0);
        const int    seFlags = pSet->param_i[7];
        const double scale = pSet->param_d[2];

        const double driftX = pSet->param_d[0];
        const double driftY = pSet->param_d[1];
        const double driftSpd = sqrt(driftX * driftX + driftY * driftY);
        const double driftDir = atan2(driftY, driftX);

        // --- 効果音・放出方向の確定 ---
        if (pSet->count == 0 && (seFlags & STK_SE_CHARGE)) {
            StkPlaySe(sound_enemyCharge);
        }
        if (pSet->count == hold) {
            // 放出開始の瞬間の自機方向。全弾で共通にして、人型の形を保つ。
            pSet->param_d[4] = atan2(player.y - pSet->y, player.x - pSet->x) + pSet->param_d[3];
            if (seFlags & STK_SE_RELEASE) {
                StkPlaySe(mode == STK_MODE_BURST ? sound_enemyShot_extreme : sound_enemyShot_light);
            }
        }

        // --- 既存の弾の放出と移動 ---
        sEnemyShot* pHead = pSet->pEnemyShotHead;
        for (sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
            if (pShot->param_i[1] == pSet->count) {
                StkLaunch(pSet, pShot);
            }
            double spd = pShot->param_d[1];
            pShot->x += spd * cos(pShot->param_d[0]);
            pShot->y += spd * sin(pShot->param_d[0]);
            const double accel = pShot->param_d[2];
            spd += accel;
            if (accel > 0.0 && spd > pShot->param_d[3]) spd = pShot->param_d[3];
            if (accel < 0.0 && spd < pShot->param_d[3]) spd = pShot->param_d[3];
            pShot->param_d[1] = spd;
            pShot->speed = spd;
            pShot->muki += pShot->param_d[6];
        }

        // --- 静止中は人型の中心が動く（突進中の人型はこれで走る） ---
        if (pSet->count < hold) {
            pSet->x += driftX;
            pSet->y += driftY;
        }

        // --- 人型を組み上げる（頭 → 顔 → 胴 → 腕 → 脚の順に出現） ---
        int groupBegin = 1, groupEnd = 0;   // 空区間
        if (interval <= 0) {
            if (pSet->count == 0) {
                groupBegin = 0;
                groupEnd = STK_GROUP_NUM - 1;
            }
        }
        else if (pSet->count % interval == 0 && pSet->count / interval < STK_GROUP_NUM) {
            groupBegin = groupEnd = pSet->count / interval;
        }
        if (groupBegin <= groupEnd) {
            StkFigure fig;
            StkBuildFigure(&fig, pSet->kind, scale, mirror, bigHead);
            pSet->param_d[5] = fig.headX;
            pSet->param_d[6] = fig.headY;
            for (int i = 0; i < fig.num; i++) {
                const StkSpec& s = fig.spec[i];
                if (s.group < groupBegin || s.group > groupEnd) continue;

                sEnemyShot* pShot = StkNewShot(pSet, pSet->x + s.ox, pSet->y + s.oy, s.muki,
                    StkImage(s.shape, s.color));
                // 残像落下では、中心から遠い弾（手足の先）から順に離れていく
                int delay = 0;
                if (mode == STK_MODE_GHOST) {
                    const double r = sqrt(s.ox * s.ox + s.oy * s.oy);
                    delay = (int)((1.0 - r / fig.maxR) * 12.0);
                }
                pShot->param_i[0] = s.part;
                pShot->param_i[1] = hold + delay;
                pShot->param_i[2] = i;
                StkSetMove(pShot, driftDir, driftSpd, 0.0, 0.0);
                pShot->param_d[4] = s.ox;
                pShot->param_d[5] = s.oy;
            }
        }

        // --- 爆散の追加弾 ---
        if (mode == STK_MODE_BURST && pSet->count == hold) {
            StkBurstExtras(pSet);
        }
    }

    // 人型を1体出現させる
    void StkSpawnFigure(double x, double y, int pose, double scale, int mirror, bool bigHead,
        int mode, int hold, int buildInterval,
        double driftX, double driftY, double aimOffset, int seFlags)
    {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotStickFigure;
        pSet->x = x;
        pSet->y = y;
        pSet->muki = 0.0;
        pSet->kind = pose;
        pSet->param_i[0] = mirror;
        pSet->param_i[1] = mode;
        pSet->param_i[2] = hold;
        pSet->param_i[3] = buildInterval;
        pSet->param_i[4] = bigHead ? 1 : 0;
        pSet->param_i[7] = seFlags;
        pSet->param_d[0] = driftX;
        pSet->param_d[1] = driftY;
        pSet->param_d[2] = scale;
        pSet->param_d[3] = aimOffset;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }

    // 突進の軌道：s=0..1。左右にうねりながら着地点へ向かい、振れ幅は次第に小さくなる
    void StkDashPos(double s, double xStart, double xEnd, double* px, double* py)
    {
        *px = xStart + (xEnd - xStart) * s + 64.0 * sin(4.0 * DX_PI * s) * (1.0 - s);
        *py = STK_DASH_Y0 + (STK_DASH_Y1 - STK_DASH_Y0) * s;
    }

} // namespace

// ------------------------------------------------------------
//  敵本体のパターン
// ------------------------------------------------------------
void EnemyPat_Stickman_Claude()
{
    static double dashX0 = 240.0;   // 突進の出発点
    static double dashX1 = 240.0;   // 突進の着地点（開始時の自機の位置）

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        dashX0 = dashX1 = 240.0;
    }
    // 敵本体は上部でゆっくり左右に揺れる
    enemy.x = 240.0 + 36.0 * sin((count - 1) * (2.0 * DX_PI / 360.0));

    const int t = (count - 1) % STK_CYCLE;

    // ===== フェーズ1〜2: 登場 → ポーズ連打 =====
    int k = -1;
    if (t == STK_FIRST_T) {
        k = 0;
    }
    else if (t >= STK_POSE_T0 && (t - STK_POSE_T0) % STK_POSE_INTERVAL == 0) {
        const int idx = (t - STK_POSE_T0) / STK_POSE_INTERVAL + 1;
        if (idx < STK_SEQ_NUM) k = idx;
    }
    if (k >= 0) {
        const int pose = stkPoseSeq[k];
        const int mirror = (k % 2 == 0) ? 1 : -1;
        const int hold = (k == 0) ? STK_FIRST_HOLD : STK_POSE_HOLD;
        const double aimOffset = ((k % 3) - 1) * 0.16;   // 残像が左・中・右の順に降る
        const int se = (k == 0) ? (STK_SE_CHARGE | STK_SE_RELEASE) : STK_SE_RELEASE;

        // 主役の棒人間
        StkSpawnFigure(enemy.x, 150.0, pose, 1.3, mirror, false,
            STK_MODE_GHOST, hold, STK_BUILD_INTERVAL, 0.0, 0.0, aimOffset, se);

        // 後半は左右に小さな棒人間が加わる（左右対称のポーズ）
        if (k >= 4) {
            const int poseSub = stkPoseSeq[(k + 3) % STK_SEQ_NUM];
            StkSpawnFigure(90.0, 215.0, poseSub, 0.8, mirror, false,
                STK_MODE_GHOST, hold, STK_BUILD_INTERVAL, 0.0, 0.0, -aimOffset, 0);
            StkSpawnFigure(390.0, 215.0, poseSub, 0.8, -mirror, false,
                STK_MODE_GHOST, hold, STK_BUILD_INTERVAL, 0.0, 0.0, -aimOffset, 0);
        }
    }

    // ===== フェーズ3: 突進 → 大の字で爆散 =====
    if (t >= STK_DASH_T0 && t < STK_DASH_T0 + STK_DASH_STEP * STK_DASH_NUM
        && (t - STK_DASH_T0) % STK_DASH_STEP == 0) {
        const int j = (t - STK_DASH_T0) / STK_DASH_STEP;
        if (j == 0) {
            dashX0 = enemy.x;
            dashX1 = player.x;
            if (dashX1 < 90.0)  dashX1 = 90.0;
            if (dashX1 > 390.0) dashX1 = 390.0;
        }
        double x0, y0, x1, y1;
        StkDashPos((double)j / STK_DASH_NUM, dashX0, dashX1, &x0, &y0);
        StkDashPos((double)(j + 1) / STK_DASH_NUM, dashX0, dashX1, &x1, &y1);
        // 次の残像の位置まで走りきったところで、その場に残像を置いていく。
        // 残像は自機方向から左右交互に約50度ずらして流し、突進の軌跡がX字に広がるようにする
        // （中央に溜まって最後の大の字が見えなくなるのを防ぐ）。
        StkSpawnFigure(x0, y0, (j % 2 == 0) ? STK_POSE_MARCH_A : STK_POSE_MARCH_B, 1.3, 1, false,
            STK_MODE_HANG, STK_DASH_STEP, 0,
            (x1 - x0) / STK_DASH_STEP, (y1 - y0) / STK_DASH_STEP,
            (j % 2 == 0) ? 0.9 : -0.9,
            (j == 0) ? STK_SE_CHARGE : 0);
    }
    if (t == STK_DASH_T0 + STK_DASH_STEP * STK_DASH_NUM) {
        double x1, y1;
        StkDashPos(1.0, dashX0, dashX1, &x1, &y1);
        // 着地して大の字：頭が大玉になり、溜めのあと爆散
        StkSpawnFigure(x1, y1, STK_POSE_STAR, 1.3, 1, true,
            STK_MODE_BURST, STK_FINAL_HOLD, 0, 0.0, 0.0, 0.0,
            STK_SE_CHARGE | STK_SE_RELEASE);
    }
}