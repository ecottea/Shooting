// enemyPat_yuigon.cpp
//
// 弾幕「遺言弾（ゆいごんだん）」
//
//   コンセプト: 弾が「死ぬ瞬間」に、自分が生きてきた軌跡そのものを次の弾幕として吐き出す。
//
//   世代0（親弾）  : 大玉。うねりながら飛び、一定間隔で自分の位置・向き・旋回角速度を記録する。
//                    画面端に到達した瞬間に「遺言」を発動する。
//   世代1（子弾）  : 親弾の記録を画面端 → ボス側の順に、1サンプルずつ時間差で静止状態で出現させる
//                    （親の軌跡が弾の道として描かれる）。一瞬の間を置いた後、
//                    記録時点の向き・速さ・旋回角速度（を一定倍したもの）を引き継いで動き出す。
//                    子弾の一部は自分の飛行も記録しており、死ぬ瞬間にさらに遺言を残す。
//   世代2（孫弾）  : 子弾の軌跡（円弧）の上に出現し、各点の接線方向へ直進する。
//
//   ※ 画面外の弾の消去はメインルーチン側で行われ、消滅の瞬間にフックできないため、
//      「画面端(0〜480)に到達した瞬間」を死亡として扱う（弾本体はそのままメインルーチンが消す）。
//   ※ 弾の履歴（軌跡）は弾1個あたりのparamに収まらないので、このファイル内の静的な
//      軌跡バッファに保存する。pEnemyShotにはバッファの番号だけを持たせる。
//   ※ 乱数はGetRandのみ使用（リプレイ再現性あり）。

#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>
#include <vector>

namespace {

    // ============================================================
    //  調整用定数
    // ============================================================
    const int    YG_WAVE_INTERVAL = 300;      // 親弾を撃つ間隔(フレーム)
    const int    YG_CHARGE_PHASE = 10;       // 予告音を鳴らす位相
    const int    YG_FIRE_PHASE = 40;       // 親弾を撃つ位相
    const int    YG_PARENT_NUM = 11/3;       // 1回に撃つ親弾の数
    const double YG_PARENT_SPREAD = DX_PI * 0.9; // 親弾の扇の開き角

    const int    YG_REC_INTERVAL[2] = { 6, 5 }; // 世代ごとの軌跡記録間隔(フレーム) [親, 子]
    const int    YG_SPAWN_STEP[3] = { 0, 2, 2 };   // 遺言弾の出現間隔(フレーム) [添字=生まれる世代]
    const int    YG_WAIT_FRAMES[3] = { 0, 36, 28 }; // 出現してから動き出すまでの間(フレーム)
    const int    YG_CHILD_LIFE = 72;       // 子弾の寿命(飛行フレーム数)。超えたら遺言を残して直進退場
    const int    YG_GRANDCHILD_MOD = 3;        // 子弾のうち軌跡を記録して孫の遺言を残すものの間隔(3なら1/3)
    const double YG_OMEGA_SCALE = 0.35;     // 子弾が引き継ぐ旋回角速度の倍率
    const double YG_CHILD_SPEED_RATE = 1.0;      // 子弾が引き継ぐ速さの倍率
    const int    YG_MIN_TRAIL = 3;        // 遺言を残すのに必要な最小サンプル数

    const int    YG_SOFT_CAP = 3400;     // 場の弾数がこれ以上なら遺言弾の出現を保留する(プール枯渇防止)
    const int    YG_REQ_MAX = 6000;     // 出現予約の最大数

    const double YG_SCREEN_W = 480.0;
    const double YG_SCREEN_H = 480.0;

    const int    YG_TRAIL_SLOTS = 256;      // 同時に軌跡を記録できる弾の数
    const int    YG_TRAIL_LEN = 64;       // 1つの軌跡の最大サンプル数

    // 彩色用の虹色パレット（色番号: 0:赤 8:橙 1:黄 2:緑 3:シアン 4:青 5:マゼンタ）
    const int    YG_PALETTE[7] = { 0, 8, 1, 2, 3, 4, 5 };

    // 弾の状態
    enum {
        YG_ST_WAIT = 0,     // 出現直後で静止中
        YG_ST_FLY,          // 飛行中
        YG_ST_RETIRED       // 遺言を残して直進退場中
    };

    // ============================================================
    //  pEnemyShot のパラメータ割り当て
    //    param_i[0]: 状態  [1]: 世代  [2]: 軌跡バッファ番号(-1:なし)
    //    param_i[3]: 動き出すまでの残りフレーム  [4]: 親の軌跡内での番号
    //    param_i[5]: 飛行フレーム数  [6]: パレット番号
    //    param_d[0]: 旋回角速度(世代1)
    //    param_d[1..6]: 親弾のうねり a1, w1, ph1, a2, w2, ph2   [7]: 親弾の基準角
    // ============================================================

    // 軌跡バッファ
    struct YgTrail {
        bool   used;
        int    stamp;               // 最後に持ち主の弾が確認されたフレーム(持ち主消失時の回収用)
        int    n;
        double x[YG_TRAIL_LEN];
        double y[YG_TRAIL_LEN];
        double h[YG_TRAIL_LEN];     // その時点の向き
        double w[YG_TRAIL_LEN];     // その時点の旋回角速度
    };

    // 弾の出現予約
    struct YgSpawnReq {
        int    frame;               // この値以上のcountで出現
        int    gen;
        int    pal;
        int    index;
        double x, y, heading, omega, speed;
        double prm[6];              // 親弾のうねりパラメータ
    };

    YgTrail                 g_trail[YG_TRAIL_SLOTS];
    std::vector<YgSpawnReq> g_req;

    // ============================================================
    //  ユーティリティ
    // ============================================================
    void YgReset()
    {
        g_req.clear();
        for (int i = 0; i < YG_TRAIL_SLOTS; i++) {
            g_trail[i].used = false;
            g_trail[i].n = 0;
            g_trail[i].stamp = 0;
        }
    }

    int YgAllocTrail()
    {
        for (int i = 0; i < YG_TRAIL_SLOTS; i++) {
            if (!g_trail[i].used) {
                g_trail[i].used = true;
                g_trail[i].n = 0;
                g_trail[i].stamp = count;
                return i;
            }
        }
        return -1;  // 空きなし: この弾は遺言を残さない
    }

    // 世代とパレット番号から弾画像を決める
    int YgKind(int gen, int pal)
    {
        int color = YG_PALETTE[((pal % 7) + 7) % 7];
        switch (gen) {
        case 0:  return img_enemyShotLargeBall[6];      // 親弾: 白の大玉
        case 1:  return img_enemyShotSmallBall[color];  // 子弾: 小玉(虹色の道)
        default: return img_enemyShotScale[color];      // 孫弾: 鱗弾(進行方向を向く)
        }
    }

    // 現在の位置・向き・旋回角速度を軌跡に記録する
    void YgRecord(sEnemyShot* s, double omega)
    {
        int slot = s->param_i[2];
        if (slot < 0) return;
        YgTrail& tr = g_trail[slot];
        if (tr.n >= YG_TRAIL_LEN) return;
        tr.x[tr.n] = s->x;
        tr.y[tr.n] = s->y;
        tr.h[tr.n] = s->muki;
        tr.w[tr.n] = omega;
        tr.n++;
    }

    // 遺言の発動: 軌跡を画面端側(末尾)からボス側(先頭)の順に時間差で出現予約する
    void YgEmitTestament(const YgTrail& tr, const sEnemyShot* s)
    {
        const int parentGen = s->param_i[1];
        const int childGen = parentGen + 1;
        const int n = tr.n;
        const int span = (parentGen == 0) ? 7 : 4;   // 道に沿った色の変化幅

        for (int k = n - 1; k >= 0; k--) {
            if (g_req.size() >= (size_t)YG_REQ_MAX) return;

            const int order = n - 1 - k;
            YgSpawnReq r = {};
            r.frame = count + order * YG_SPAWN_STEP[childGen];
            r.gen = childGen;
            r.pal = s->param_i[6] + order * span / n;
            r.index = k;
            r.x = tr.x[k];
            r.y = tr.y[k];
            r.heading = tr.h[k];                                     // 当時の向きを引き継ぐ
            r.speed = s->speed * (childGen == 1 ? YG_CHILD_SPEED_RATE : 1.0);
            r.omega = (childGen == 1) ? tr.w[k] * YG_OMEGA_SCALE : 0.0; // 孫弾は直進
            g_req.push_back(r);
        }
    }

    // 弾の死亡処理: 遺言を残して直進退場状態へ
    void YgDie(sEnemyShot* s)
    {
        int slot = s->param_i[2];
        if (slot >= 0) {
            YgTrail& tr = g_trail[slot];
            if (tr.n >= YG_MIN_TRAIL) {
                YgEmitTestament(tr, s);
                if (s->param_i[1] == 0) StopAndPlaySoundMem(sound_enemyShot_light);
            }
            tr.used = false;
            s->param_i[2] = -1;
        }
        s->param_i[0] = YG_ST_RETIRED;
    }

    // 出現予約から弾を実体化する
    void YgCreateShot(sEnemyShotSet* pSet, const YgSpawnReq& r)
    {
        sEnemyShot* s = new sEnemyShot;
        s->x = r.x;
        s->y = r.y;
        s->muki = r.heading;
        s->speed = r.speed;
        s->kind = YgKind(r.gen, r.pal);

        s->param_i[1] = r.gen;
        s->param_i[2] = -1;
        s->param_i[4] = r.index;
        s->param_i[5] = 0;
        s->param_i[6] = r.pal;
        s->param_d[0] = r.omega;

        if (r.gen == 0) {
            s->param_i[0] = YG_ST_FLY;
            for (int i = 0; i < 6; i++) s->param_d[1 + i] = r.prm[i];
            s->param_d[7] = r.heading;
            s->param_i[2] = YgAllocTrail();
        }
        else {
            s->param_i[0] = YG_ST_WAIT;
            s->param_i[3] = YG_WAIT_FRAMES[r.gen];
        }

        sEnemyShot* head = pSet->pEnemyShotHead;
        s->prev = head->prev;
        s->next = head;
        head->prev->next = s;
        head->prev = s;
    }

    // 弾1個の更新
    void YgUpdateShot(sEnemyShot* s)
    {
        const int gen = s->param_i[1];
        const int state = s->param_i[0];

        // 出現直後の静止
        if (state == YG_ST_WAIT) {
            if (--s->param_i[3] > 0) return;
            s->param_i[0] = YG_ST_FLY;
            // 一部の子弾だけが自分の軌跡を記録して孫の遺言を残す
            if (gen == 1 && s->param_i[4] % YG_GRANDCHILD_MOD == 0) {
                s->param_i[2] = YgAllocTrail();
            }
            return;
        }

        // 遺言を残した後の弾 / 孫弾: 向きを保ったまま直進
        if (state == YG_ST_RETIRED || gen >= 2) {
            s->x += s->speed * cos(s->muki);
            s->y += s->speed * sin(s->muki);
            return;
        }

        // 飛行中（親弾・子弾）
        s->param_i[5]++;
        const int age = s->param_i[5];
        double omega;

        if (gen == 0) {
            // 親弾: 2つのサイン波を重ねたうねり。向き = 基準角 + うねり
            const double* q = s->param_d;
            const double u1 = q[2] * age + q[3];
            const double u2 = q[5] * age + q[6];
            s->muki = q[7] + q[1] * sin(u1) + q[4] * sin(u2);
            omega = q[1] * q[2] * cos(u1) + q[4] * q[5] * cos(u2);
        }
        else {
            // 子弾: 引き継いだ旋回角速度で円弧を描く
            omega = s->param_d[0];
            s->muki += omega;
        }

        s->x += s->speed * cos(s->muki);
        s->y += s->speed * sin(s->muki);

        if (age % YG_REC_INTERVAL[gen] == 0) YgRecord(s, omega);

        const bool outside = (s->x < 0.0 || s->x > YG_SCREEN_W || s->y < 0.0 || s->y > YG_SCREEN_H);
        if (outside || (gen == 1 && age >= YG_CHILD_LIFE)) {
            YgDie(s);
        }
    }

    // ============================================================
    //  弾幕: 遺言弾（全世代の弾を1つのShotSetで管理する）
    // ============================================================
    void ShotYuigon(sEnemyShotSet* pEnemyShotSet)
    {
        sEnemyShot* head = pEnemyShotSet->pEnemyShotHead;

        // 1. 全弾の更新
        int bulletCount = 0;
        for (sEnemyShot* p = head->next; p != head; p = p->next) {
            YgUpdateShot(p);
            bulletCount++;
            if (p->param_i[2] >= 0) g_trail[p->param_i[2]].stamp = count;
        }

        // 持ち主が消えた(ボムなどで消された)軌跡バッファを回収
        for (int i = 0; i < YG_TRAIL_SLOTS; i++) {
            if (g_trail[i].used && g_trail[i].stamp != count) g_trail[i].used = false;
        }

        // 2. 出現予約の処理（時刻が来たものを実体化。弾数が多すぎる間は保留）
        size_t w = 0;
        for (size_t i = 0; i < g_req.size(); i++) {
            if (g_req[i].frame <= count && bulletCount < YG_SOFT_CAP) {
                YgCreateShot(pEnemyShotSet, g_req[i]);
                bulletCount++;
            }
            else {
                if (w != i) g_req[w] = g_req[i];
                w++;
            }
        }
        g_req.resize(w);
    }

} // namespace

// ============================================================
//  敵本体のパターン
// ============================================================
void EnemyPat_WorldsFirst_Claude()
{
    static int waveNo;

    // ボスはゆるやかに左右へ揺れる（count==1で(240, 60)）
    enemy.x = 240.0 + 70.0 * sin((count - 1) * 2.0 * DX_PI / 520.0);
    enemy.y = 60.0 + 10.0 * sin((count - 1) * 2.0 * DX_PI / 300.0);

    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        waveNo = 0;
        YgReset();

        // 全世代の弾を管理するShotSet。フェーズ中ずっと使い回すのでaliveを大きくする
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->alive = 99999;
        pEnemyShotSet->patternFunc = ShotYuigon;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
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

    const int phase = (count - 1) % YG_WAVE_INTERVAL;

    // 予告音
    if (phase == YG_CHARGE_PHASE) {
        StopAndPlaySoundMem(sound_enemyCharge);
    }

    // 親弾の発射: 自機方向を中心とした扇状。各親弾は固有のうねりパラメータを持つ
    if (phase == YG_FIRE_PHASE) {
        StopAndPlaySoundMem(sound_enemyShot_medium);

        const double sx = enemy.x;
        const double sy = enemy.y + 10.0;
        double aim = atan2(player.y - sy, player.x - sx);
        if (aim < 0.3 * DX_PI) aim = 0.3 * DX_PI;   // 下向き(道が長くなる方向)に寄せる
        if (aim > 0.7 * DX_PI) aim = 0.7 * DX_PI;

        // 偶数回: 全親弾が同位相でうねる / 奇数回: 位相がずれて進行波になる
        const double basePh = GetRand(627) / 100.0;
        const double dPh = (waveNo % 2 == 0) ? 0.0 : 0.7;

        for (int k = 0; k < YG_PARENT_NUM; k++) {
            const double P1 = 60.0 + GetRand(30);   // 大きなうねりの周期
            const double P2 = 23.0 + GetRand(14);   // 細かなうねりの周期

            YgSpawnReq r = {};
            r.frame = count;
            r.gen = 0;
            r.pal = k;
            r.index = k;
            r.x = sx;
            r.y = sy;
            r.heading = aim + YG_PARENT_SPREAD * ((k + 0.5) / YG_PARENT_NUM - 0.5);
            r.speed = 1.9 + GetRand(30) / 100.0;
            r.prm[0] = 0.45 + GetRand(30) / 100.0;       // a1: 大きなうねりの振れ幅(rad)
            r.prm[1] = 2.0 * DX_PI / P1;                 // w1
            r.prm[2] = basePh + dPh * k;                 // ph1
            r.prm[3] = 0.10 + GetRand(15) / 100.0;       // a2: 細かなうねりの振れ幅(rad)
            r.prm[4] = 2.0 * DX_PI / P2;                 // w2
            r.prm[5] = GetRand(627) / 100.0;             // ph2
            g_req.push_back(r);
        }
        waveNo++;
    }
}