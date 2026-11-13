#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// ナックルボールを構成する弾を追加する。
// 白い中楕円弾をボール本体、赤い小玉を縫い目に見立てる。
static void AddKnuckleBallPart(sEnemyShotSet* pEnemyShotSet, int part,
    double baseAngle, double phase1, double phase2, double phase3,
    double speed, double amp1, double amp2, double amp3,
    double freq1, double freq2, double freq3)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;

    pEnemyShot->x = pEnemyShotSet->x;
    pEnemyShot->y = pEnemyShotSet->y;
    pEnemyShot->muki = baseAngle;
    pEnemyShot->speed = speed;
    pEnemyShot->kind = (part == 0)
        ? img_enemyShotMediumOval[6]  // 白：ボール本体
        : img_enemyShotSmallBall[0]; // 赤：縫い目

    pEnemyShot->param_i[0] = part;
    pEnemyShot->param_d[0] = pEnemyShotSet->x;
    pEnemyShot->param_d[1] = pEnemyShotSet->y;
    pEnemyShot->param_d[2] = baseAngle;
    pEnemyShot->param_d[3] = phase1;
    pEnemyShot->param_d[4] = phase2;
    pEnemyShot->param_d[5] = phase3;
    pEnemyShot->param_d[6] = speed;
    pEnemyShot->param_d[7] = amp1;
    pEnemyShot->param_d[8] = amp2;
    pEnemyShot->param_d[9] = amp3;
    pEnemyShot->param_d[10] = freq1;
    pEnemyShot->param_d[11] = freq2;
    pEnemyShot->param_d[12] = freq3;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
}

// ナックルボールの軌道更新。
// 周期・振幅の異なる三つの揺れを重ね、投球ごとに異なる変化を生み出す。
static void UpdateKnuckleBall(sEnemyShot* pShot)
{
    const double t = (double)pShot->count;
    const double originX = pShot->param_d[0];
    const double originY = pShot->param_d[1];
    const double baseAngle = pShot->param_d[2];
    const double phase1 = pShot->param_d[3];
    const double phase2 = pShot->param_d[4];
    const double phase3 = pShot->param_d[5];
    const double speed = pShot->param_d[6];
    const double amp1 = pShot->param_d[7];
    const double amp2 = pShot->param_d[8];
    const double amp3 = pShot->param_d[9];
    const double freq1 = pShot->param_d[10];
    const double freq2 = pShot->param_d[11];
    const double freq3 = pShot->param_d[12];

    const double wave1 = freq1 * t + phase1;
    const double wave2 = freq2 * t + phase2;
    const double wave3 = freq3 * t + phase3;

    // 発射時の位置から連続的に変化するため、出現直後に軌道が跳ねない。
    const double lateral =
        amp1 * (sin(wave1) - sin(phase1)) +
        amp2 * (sin(wave2) - sin(phase2)) +
        amp3 * (sin(wave3) - sin(phase3));

    const double lateralSpeed =
        amp1 * freq1 * (cos(wave1) - cos(phase1)) +
        amp2 * freq2 * (cos(wave2) - cos(phase2)) +
        amp3 * freq3 * (cos(wave3) - cos(phase3));

    const double dirX = cos(baseAngle);
    const double dirY = sin(baseAngle);
    const double sideX = -dirY;
    const double sideY = dirX;

    const double centerX = originX + dirX * speed * t + sideX * lateral;
    const double centerY = originY + dirY * speed * t + sideY * lateral;
    const double currentAngle = baseAngle + atan2(lateralSpeed, speed);

    if (pShot->param_i[0] == 0) {
        // ボール本体は、その瞬間の進行方向に合わせて楕円弾を傾ける。
        pShot->x = centerX;
        pShot->y = centerY;
    }
    else {
        // 赤い二つの縫い目を回転させ、ボールらしい見た目を保つ。
        const double spin = currentAngle + 0.075 * t + phase1 + phase2 * 0.25;
        const double seamAngle = spin + (pShot->param_i[0] == 2 ? DX_PI : 0.0);
        pShot->x = centerX + 3.5 * cos(seamAngle);
        pShot->y = centerY + 3.5 * sin(seamAngle);
    }

    pShot->muki = currentAngle;
}

// 弾幕本体：ナックルボール
static void ShotKnuckleBall(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 一度に五球を投げる。中央はプレイヤー狙い、左右は扇状に広がる。
        // GetRand() はリプレイ用seedで再現可能なため、球ごとに変化量を変える。
        static const double angleOffsets[5] = {
            -0.24, -0.12, 0.0, 0.12, 0.24
        };

        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        for (int ball = 0; ball < 5; ball++) {
            if (ball == 0 || ball == 4) continue;
            const double baseAngle = pEnemyShotSet->muki + angleOffsets[ball];
            const double phase1 = GetRand(628) / 100.0;
            const double phase2 = GetRand(628) / 100.0;
            const double phase3 = GetRand(628) / 100.0;
            const double speed = 4.0 + GetRand(100) / 100.0;
            const double amp1 = 21.0 + GetRand(100) / 10.0;
            const double amp2 = 8.0 + GetRand(70) / 10.0;
            const double amp3 = 3.0 + GetRand(40) / 10.0;
            const double freq1 = 0.040 + GetRand(20) / 1000.0;
            const double freq2 = 0.095 + GetRand(45) / 1000.0;
            const double freq3 = 0.180 + GetRand(90) / 1000.0;

            // 一つの球を本体と二つの縫い目で表現する。
            AddKnuckleBallPart(pEnemyShotSet, 0, baseAngle,
                phase1, phase2, phase3, speed, amp1, amp2, amp3,
                freq1, freq2, freq3);
            AddKnuckleBallPart(pEnemyShotSet, 1, baseAngle,
                phase1, phase2, phase3, speed, amp1, amp2, amp3,
                freq1, freq2, freq3);
            AddKnuckleBallPart(pEnemyShotSet, 2, baseAngle,
                phase1, phase2, phase3, speed, amp1, amp2, amp3,
                freq1, freq2, freq3);
        }
    }

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        UpdateKnuckleBall(pShot);
        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_KnuckleBall_ChatGPT()
{
    static int moveDirection;
    static int pitchCount;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 48.0;
        enemy.maxHp = enemy.hp = 200; // 変更しないこと
        moveDirection = 1;
        pitchCount = 0;
    }
    else {
        // 左右への移動を少し速くし、投球位置を頻繁に変える。
        enemy.x += 1.25 * (double)moveDirection;
        if (enemy.x >= 410.0) {
            enemy.x = 410.0;
            moveDirection = -1;
        }
        else if (enemy.x <= 70.0) {
            enemy.x = 70.0;
            moveDirection = 1;
        }
    }

    // 五球の変化球を短い間隔で投げ続ける。
    if (count % 26 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotKnuckleBall;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 12.0;
        pEnemyShotSet->muki = atan2(player.y - pEnemyShotSet->y,
            player.x - pEnemyShotSet->x);
        pEnemyShotSet->kind = pitchCount++;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}