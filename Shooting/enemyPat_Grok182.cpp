#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ============================================================
//  インペリシャブルシューティング風 弾幕パターン
//  完全決定論的実装（乱数不使用）。詰みにくいよう中心位置を抑制し
//  常に中央付近に安全地帯が残るように設計。
//  基本パターン:
//    1. 高速160way全方位菱形弾を撃ち、減速して半径Rで停止
//       (margin=240.0 で画面外消去を抑制)
//    2. 1秒待機
//    3. f(i) = 25 * abs(i % 16 - 8)
//    4. 2秒かけて i番目の弾の半径を R+f(i) に拡大 (速度0から加速)
//    5. 2秒かけて全弾の半径を R に戻す (速度0から加速)
//    6. 0.5秒待機
//    7. 全弾を高速で外側へ発射
//  これを中心・半径・基準角度・間隔を変えながら繰り返す
// ============================================================

// 基本パターン1発分の弾幕処理
static void ShotImperishable(sEnemyShotSet* pEnemyShotSet)
{
    sEnemyShot* pEnemyShot;

    // -------------------------------------------------------
    // 初期化フレーム: 160way 全方位弾を生成
    // -------------------------------------------------------
    if (pEnemyShotSet->count == 0) {
        // 発射音
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        const int WAY = 160;
        const double baseAngle = pEnemyShotSet->muki;          // 基準角度
        const double R = pEnemyShotSet->param_d[0];            // 目標停止半径
        const double initialSpeed = 12.0;                      // 初期高速

        for (int i = 0; i < WAY; i++) {
            pEnemyShot = new sEnemyShot;

            // 角度を均等に振り、基準角度を加える
            double angle = baseAngle + (DX_PI * 2.0) * i / WAY;

            // 中心から少し外側に生成して見た目を良くする
            pEnemyShot->x = pEnemyShotSet->x + 8.0 * cos(angle);
            pEnemyShot->y = pEnemyShotSet->y + 8.0 * sin(angle);
            pEnemyShot->muki = angle;
            pEnemyShot->speed = initialSpeed;

            // 菱形弾。色は完全固定で赤主体（ランダム性なし）
            // 16分割の周期で赤と橙を交互に使い、模様を明確にする
            int colorIndex = ((i / 10) % 2 == 0) ? 0 : 8;  // 0:赤 / 8:橙
            pEnemyShot->kind = img_enemyShotDiamond[colorIndex];

            // 画面外判定を緩くする (半径が大きくなるため)
            pEnemyShot->margin = 240.0;

            // 自由パラメータ
            // param_i[0] : 弾のインデックス i
            // param_d[0] : 目標半径 R
            // param_d[1] : 現在の目標半径 (拡大・収縮用)
            // param_d[2] : 中心X
            // param_d[3] : 中心Y
            pEnemyShot->param_i[0] = i;
            pEnemyShot->param_d[0] = R;
            pEnemyShot->param_d[1] = R;          // 現在の目標半径
            pEnemyShot->param_d[2] = pEnemyShotSet->x;
            pEnemyShot->param_d[3] = pEnemyShotSet->y;

            // リストに追加
            pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
            pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
            pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
            pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
        }

        // ShotSet 側の状態管理
        // param_i[0] : フェーズ
        //   0: 減速して半径Rへ移動中
        //   1: 停止待機 (1秒)
        //   2: 半径拡大中 (2秒)
        //   3: 半径収縮中 (2秒)
        //   4: 発射前待機 (0.5秒)
        //   5: 高速発射済み
        pEnemyShotSet->param_i[0] = 0;
        pEnemyShotSet->param_i[1] = 0;   // フェーズ内カウンタ
    }

    // -------------------------------------------------------
    // 毎フレームの弾更新
    // -------------------------------------------------------
    const int PHASE_DECEL = 0;
    const int PHASE_WAIT1 = 1;
    const int PHASE_EXPAND = 2;
    const int PHASE_SHRINK = 3;
    const int PHASE_WAIT2 = 4;
    const int PHASE_FIRE = 5;

    int phase = pEnemyShotSet->param_i[0];
    int phaseCount = pEnemyShotSet->param_i[1];

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        int i = pShot->param_i[0];
        double R = pShot->param_d[0];
        double cx = pShot->param_d[2];
        double cy = pShot->param_d[3];

        // 現在の中心からの距離
        double dx = pShot->x - cx;
        double dy = pShot->y - cy;
        double dist = sqrt(dx * dx + dy * dy);
        if (dist < 0.001) dist = 0.001;

        // 角度は初期方向を保持 (放射状を維持)
        double angle = pShot->muki;

        switch (phase) {
            // -------------------------------------------------
            // フェーズ0: 高速で外へ飛び、半径R付近で減速停止
            // -------------------------------------------------
        case PHASE_DECEL: {
            // 目標半径との差に応じて速度を調整
            double target = R;
            double remain = target - dist;

            if (remain > 4.0) {
                // まだ遠い → 減速しながら近づく
                // 初速12から徐々に落とす
                double t = 1.0 - (remain / (R + 20.0));
                if (t < 0.0) t = 0.0;
                if (t > 1.0) t = 1.0;
                pShot->speed = 12.0 * (1.0 - t * 0.85);  // 最低でも少し速度を残す
            }
            else if (remain > 0.5) {
                // 近い → ゆっくり寄せる
                pShot->speed = remain * 0.25;
            }
            else {
                // ほぼ到達 → 固定
                pShot->x = cx + R * cos(angle);
                pShot->y = cy + R * sin(angle);
                pShot->speed = 0.0;
            }

            // 位置更新
            if (pShot->speed > 0.0) {
                pShot->x += pShot->speed * cos(angle);
                pShot->y += pShot->speed * sin(angle);
            }
            break;
        }

                        // -------------------------------------------------
                        // フェーズ1: 完全停止して待機
                        // -------------------------------------------------
        case PHASE_WAIT1: {
            pShot->x = cx + R * cos(angle);
            pShot->y = cy + R * sin(angle);
            pShot->speed = 0.0;
            break;
        }

                        // -------------------------------------------------
                        // フェーズ2: 半径を R + f(i) へ拡大 (2秒)
                        //   f(i) = 25 * abs(i % 16 - 8)
                        //   速度は0から徐々に加速
                        // -------------------------------------------------
        case PHASE_EXPAND: {
            double f = 25.0 * fabs((double)(i % 16) - 8.0)*1.2;
            double targetR = R + f;

            // 2秒 = 120フレーム。イージングで加速
            double t = (double)phaseCount / 120.0;
            if (t > 1.0) t = 1.0;
            // ease-in (徐々に加速)
            double ease = t * t;

            double currentR = R + (targetR - R) * ease;

            pShot->x = cx + currentR * cos(angle);
            pShot->y = cy + currentR * sin(angle);
            pShot->speed = 0.0;   // 位置を直接制御するので速度は使わない
            pShot->param_d[1] = currentR;
            break;
        }

                         // -------------------------------------------------
                         // フェーズ3: 半径を R へ戻す (2秒)
                         //   速度は0から徐々に加速
                         // -------------------------------------------------
        case PHASE_SHRINK: {
            double f = 25.0 * fabs((double)(i % 16) - 8.0)*1.2;
            double startR = R + f;
            double targetR = R;

            double t = (double)phaseCount / 120.0;
            if (t > 1.0) t = 1.0;
            double ease = t * t;   // ease-in

            double currentR = startR + (targetR - startR) * ease;

            pShot->x = cx + currentR * cos(angle);
            pShot->y = cy + currentR * sin(angle);
            pShot->speed = 0.0;
            pShot->param_d[1] = currentR;
            break;
        }

                         // -------------------------------------------------
                         // フェーズ4: 発射前の短い待機
                         // -------------------------------------------------
        case PHASE_WAIT2: {
            pShot->x = cx + R * cos(angle);
            pShot->y = cy + R * sin(angle);
            pShot->speed = 0.0;
            break;
        }

                        // -------------------------------------------------
                        // フェーズ5: 高速で外側へ発射
                        // -------------------------------------------------
        case PHASE_FIRE: {
            // 全弾同一速度で高速発射（ランダム性・個体差なし）
            if (phaseCount == 0) {
                pShot->speed = 10.0;
            }
            else {
                // 徐々に加速
                pShot->speed += 0.12;
                if (pShot->speed > 16.0) pShot->speed = 16.0;
            }
            pShot->x += pShot->speed * cos(angle);
            pShot->y += pShot->speed * sin(angle);
            break;
        }
        }

        pShot = pShot->next;
    }

    // -------------------------------------------------------
    // フェーズ遷移管理
    // -------------------------------------------------------
    phaseCount++;
    pEnemyShotSet->param_i[1] = phaseCount;

    switch (phase) {
    case PHASE_DECEL:
        // 約1.2秒程度で半径Rに到達する想定
        if (phaseCount >= 72) {
            pEnemyShotSet->param_i[0] = PHASE_WAIT1;
            pEnemyShotSet->param_i[1] = 0;
        }
        break;

    case PHASE_WAIT1:
        // 1秒待機
        if (phaseCount >= 60) {
            pEnemyShotSet->param_i[0] = PHASE_EXPAND;
            pEnemyShotSet->param_i[1] = 0;
            // 予告音的な軽い音
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }
        break;

    case PHASE_EXPAND:
        // 2秒
        if (phaseCount >= 120) {
            pEnemyShotSet->param_i[0] = PHASE_SHRINK;
            pEnemyShotSet->param_i[1] = 0;
        }
        break;

    case PHASE_SHRINK:
        // 2秒
        if (phaseCount >= 120) {
            pEnemyShotSet->param_i[0] = PHASE_WAIT2;
            pEnemyShotSet->param_i[1] = 0;
        }
        break;

    case PHASE_WAIT2:
        // 0.5秒待機
        if (phaseCount >= 30) {
            pEnemyShotSet->param_i[0] = PHASE_FIRE;
            pEnemyShotSet->param_i[1] = 0;
            // 発射音
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        }
        break;

    case PHASE_FIRE:
        // 発射後は一定時間でShotSetを自然消滅させるためaliveを短くする
        // (メインルーチン側の処理に任せる)
        if (phaseCount >= 180) {
            pEnemyShotSet->alive = 1;  // 早めに消す
        }
        break;
    }
}

// ============================================================
//  敵本体パターン
//  基本パターンを中心・半径・角度・間隔を変えながら連続で撃つ
// ============================================================
void EnemyPat_ImperishableShooting_Grok()
{
    // 敵の初期化と簡単な移動
    static int moveDir = 1;
    static int patternIndex = 0;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 80.0;
        enemy.maxHp = enemy.hp = 200;   // 指定通り変更しない
        moveDir = 1;
        patternIndex = 0;
    }
    else {
        // ゆっくり左右に揺れる
        enemy.x += 0.6 * (double)moveDir;
        if (enemy.x > 360.0) moveDir = -1;
        if (enemy.x < 120.0) moveDir = 1;
    }

    // -------------------------------------------------------
    // 基本パターンの発射タイミング制御
    // 完全固定スケジュール（ランダム性なし）。間隔と位置を意図的に変化させて単調さを避ける
    // -------------------------------------------------------
    static const int schedule[] = {
          30,
         120-80,
         230-160,
         200 + 320,
         200 + 440-80,
         200 + 530-160,
         400 + 650,
         400 + 740-80,
         400 + 870-160,
         600 + 960,
        600 + 1090-80,
        600 + 1180-160,
      800 + 1310,
        800 + 1400-80,
        800 + 1530-160,
        1000 + 1620
    };
    static const int scheduleNum = sizeof(schedule) / sizeof(schedule[0]);

    if (patternIndex < scheduleNum && count == schedule[patternIndex]) {
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = ShotImperishable;
        pSet->alive = 600;

        // 中心・半径・角度はすべて固定値。極端なオフセットを避け、常に中央付近に安全地帯が残るようにする
        double offsetX = 0.0;
        double offsetY = 0.0;
        double R = 90.0;
        double baseAngle = 0.0;

        switch (patternIndex % 8) {
        case 0:
            offsetX = 0.0;
            offsetY = 15.0;
            R = 88.0;
            baseAngle = 0.0;
            break;
        case 1:
            offsetX = 28.0;
            offsetY = 8.0;
            R = 96.0;
            baseAngle = DX_PI / 20.0;
            break;
        case 2:
            offsetX = -30.0;
            offsetY = 22.0;
            R = 82.0;
            baseAngle = -DX_PI / 18.0;
            break;
        case 3:
            offsetX = 8.0;
            offsetY = 45.0;
            R = 92.0;
            baseAngle = DX_PI / 12.0;
            break;
        case 4:
            offsetX = -12.0;
            offsetY = -5.0;
            R = 100.0;
            baseAngle = -DX_PI / 15.0;
            break;
        case 5:
            offsetX = 35.0;
            offsetY = 35.0;
            R = 85.0;
            baseAngle = DX_PI / 10.0;
            break;
        case 6:
            offsetX = -32.0;
            offsetY = 5.0;
            R = 98.0;
            baseAngle = -DX_PI / 14.0;
            break;
        case 7:
            offsetX = 5.0;
            offsetY = 28.0;
            R = 90.0;
            baseAngle = DX_PI / 24.0;
            break;
        }

        // 進行に応じて半径を段階的に拡大（固定増加）
        R += (double)(patternIndex / 4) * 6.0;
        if (R > 125.0) R = 125.0;

        pSet->x = enemy.x + offsetX;
        pSet->y = enemy.y + offsetY+100;
        pSet->muki = baseAngle;
        pSet->param_d[0] = R;
        pSet->kind = patternIndex;

        // 弾リストのダミーヘッド
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

        // ShotSetリストに追加
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;

        patternIndex++;
    }
}