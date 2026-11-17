#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// バスガス爆発：弾を組み合わせたバスが走行し、警告の後に連鎖爆発する弾幕。
// count / pEnemyShotSet->count / pEnemyShot->count の加算と、画面外の弾の削除は
// 既存のメインルーチン側で行う。

enum BusShotRole {
    BUS_SHOT_BODY = 1,   // 走行中のバスを構成する弾
    BUS_SHOT_NORMAL,     // 通常の飛翔弾
    BUS_SHOT_DELAYED,    // 時間差で小爆発する大玉
    BUS_SHOT_SMOKE       // 煙を表すゆっくりした渦状の弾
};

enum BusPartType {
    BUS_PART_CHASSIS = 0,
    BUS_PART_WINDOW,
    BUS_PART_WHEEL,
    BUS_PART_HUB,
    BUS_PART_LAMP
};

static sEnemyShot* AddBusShot(
    sEnemyShotSet* pEnemyShotSet,
    double x, double y,
    int kind,
    double muki, double speed,
    int role, int subType = 0, int index = 0)
{
    sEnemyShot* pEnemyShot = new sEnemyShot;
    pEnemyShot->x = x;
    pEnemyShot->y = y;
    pEnemyShot->kind = kind;
    pEnemyShot->muki = muki;
    pEnemyShot->speed = speed;
    pEnemyShot->param_i[0] = role;
    pEnemyShot->param_i[1] = subType;
    pEnemyShot->param_i[2] = index;
    pEnemyShot->margin = 240;

    pEnemyShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
    pEnemyShot->next = pEnemyShotSet->pEnemyShotHead;
    pEnemyShotSet->pEnemyShotHead->prev->next = pEnemyShot;
    pEnemyShotSet->pEnemyShotHead->prev = pEnemyShot;
    return pEnemyShot;
}

static void PlayBusSound(int sound)
{
    if (CheckSoundMem(sound)) StopSoundMem(sound);
    PlaySoundMem(sound, DX_PLAYTYPE_BACK);
}

// バス本体を、既存の中楕円弾・小玉・中玉で組み立てる。
static void CreateBus(sEnemyShotSet* pEnemyShotSet, double centerX, double centerY, int direction)
{
    // オレンジ色の中楕円弾を連ねて車体にする。
    for (int i = 0; i < 7; i++) {
        const double offsetX = (i - 3) * 15.0 * direction;
        AddBusShot(pEnemyShotSet, centerX + offsetX, centerY,
            img_enemyShotMediumOval[8], 0.0, 0.0,
            BUS_SHOT_BODY, BUS_PART_CHASSIS, i);
    }

    // シアンの小玉を窓に見立てる。
    for (int i = 0; i < 5; i++) {
        const double offsetX = (i - 2) * 15.0 * direction;
        AddBusShot(pEnemyShotSet, centerX + offsetX, centerY - 3.0,
            img_enemyShotSmallBall[3], 0.0, 0.0,
            BUS_SHOT_BODY, BUS_PART_WINDOW, i);
    }

    // 黒い中玉をタイヤ、白い小玉をホイールの中心にする。
    for (int i = 0; i < 2; i++) {
        const double offsetX = (i == 0 ? -32.0 : 32.0) * direction;
        AddBusShot(pEnemyShotSet, centerX + offsetX, centerY + 9.0,
            img_enemyShotMediumBall[7], 0.0, 0.0,
            BUS_SHOT_BODY, BUS_PART_WHEEL, i);
        AddBusShot(pEnemyShotSet, centerX + offsetX, centerY + 9.0,
            img_enemyShotSmallBall[6], 0.0, 0.0,
            BUS_SHOT_BODY, BUS_PART_HUB, i);
    }

    // 前照灯と後部灯。
    AddBusShot(pEnemyShotSet, centerX + direction * 53.0, centerY - 1.0,
        img_enemyShotSmallBall[1], 0.0, 0.0,
        BUS_SHOT_BODY, BUS_PART_LAMP, 0);
    AddBusShot(pEnemyShotSet, centerX - direction * 53.0, centerY - 1.0,
        img_enemyShotSmallBall[0], 0.0, 0.0,
        BUS_SHOT_BODY, BUS_PART_LAMP, 1);
}

// 一点から全方向へ弾を放つ。
static void SpawnRadial(
    sEnemyShotSet* pEnemyShotSet,
    double centerX, double centerY,
    int shotCount, int kind,
    double speed, double angleOffset)
{
    for (int i = 0; i < shotCount; i++) {
        const double angle = angleOffset + 2.0 * DX_PI * i / shotCount;
        AddBusShot(pEnemyShotSet, centerX, centerY,
            kind, angle, speed,
            BUS_SHOT_NORMAL, 0, i);
    }
}

// 大玉が飛び散った後、時間差で小さな爆発を起こす。
static void SpawnDelayedBombs(
    sEnemyShotSet* pEnemyShotSet,
    double centerX, double centerY,
    int shotCount, double angleOffset, double speed)
{
    for (int i = 0; i < shotCount; i++) {
        const double angle = angleOffset + 2.0 * DX_PI * i / shotCount;
        AddBusShot(pEnemyShotSet, centerX, centerY,
            img_enemyShotLargeBall[8], angle, speed,
            BUS_SHOT_DELAYED, i, i);
    }
}

static void TransformBusIntoFragments(sEnemyShotSet* pEnemyShotSet, double centerX, double centerY)
{
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == BUS_SHOT_BODY) {
            const int partType = pShot->param_i[1];
            const int index = pShot->param_i[2];
            double angle = atan2(pShot->y - centerY, pShot->x - centerX);
            if (fabs(pShot->x - centerX) < 0.001 && fabs(pShot->y - centerY) < 0.001) {
                angle = index * 2.399963229728653;
            }
            angle += ((index % 3) - 1) * 0.18;

            switch (partType) {
            case BUS_PART_WINDOW:
                pShot->kind = img_enemyShotSmallBall[3];
                pShot->speed = 3.4;
                break;
            case BUS_PART_WHEEL:
                pShot->kind = img_enemyShotMediumBall[7];
                pShot->speed = 2.2;
                break;
            case BUS_PART_HUB:
                pShot->kind = img_enemyShotSmallBall[6];
                pShot->speed = 3.7;
                break;
            case BUS_PART_LAMP:
                pShot->kind = img_enemyShotSmallBall[index == 0 ? 1 : 0];
                pShot->speed = 3.8;
                break;
            default:
                pShot->kind = img_enemyShotMediumBall[8];
                pShot->speed = 2.7;
                break;
            }

            pShot->muki = angle;
            pShot->param_i[0] = BUS_SHOT_NORMAL;
        }
        pShot = pShot->next;
    }
}

static void ShotBusExplosion(sEnemyShotSet* pEnemyShotSet)
{
    const int c = pEnemyShotSet->count;
    const int direction = pEnemyShotSet->param_i[0];

    if (c == 0) {
        const double startX = direction > 0 ? -112.0 : 592.0;
        const double baseY = 184.0;
        const double finalX = startX + direction * 1.65 * 190.0;
        pEnemyShotSet->param_d[0] = startX; // 前フレームのバス中心X
        pEnemyShotSet->param_d[1] = baseY;  // 前フレームのバス中心Y
        pEnemyShotSet->param_d[2] = finalX; // 爆発の基準X
        pEnemyShotSet->param_d[3] = baseY;  // 爆発の基準Y
        CreateBus(pEnemyShotSet, startX, baseY, direction);
    }

    const double finalX = pEnemyShotSet->param_d[2];
    const double baseY = pEnemyShotSet->param_d[3];
    double centerX;
    double centerY;

    if (c <= 190) {
        centerX = (direction > 0 ? -112.0 : 592.0) + direction * 1.65 * c;
        centerY = baseY + sin(c * 0.045) * 1.5;
    }
    else {
        // 爆発前に車体が小刻みに震える。
        centerX = finalX + sin((c - 190) * 0.72) * 4.0;
        centerY = baseY + sin((c - 190) * 0.85) * 3.5;
    }

    // 車体を中心位置の移動量だけ動かす。弾の個数カウンタは変更しない。
    const double moveX = centerX - pEnemyShotSet->param_d[0];
    const double moveY = centerY - pEnemyShotSet->param_d[1];
    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        if (pShot->param_i[0] == BUS_SHOT_BODY) {
            pShot->x += moveX;
            pShot->y += moveY;
        }
        pShot = pShot->next;
    }
    pEnemyShotSet->param_d[0] = centerX;
    pEnemyShotSet->param_d[1] = centerY;

    // 予告：車体が震え始めると、黄色い小玉が警告音のように周囲へ飛び出す。
    if (c == 180) {
        PlayBusSound(sound_enemyCharge);
    }
    if (c == 190 || c == 202 || c == 214) {
        SpawnRadial(pEnemyShotSet, centerX, centerY,
            12, img_enemyShotSmallBall[1], 2.1,
            (c / 12) * 0.17);
    }

    // 大爆発。車体そのものも破片に変わり、爆風が何重にも広がる。
    if (c == 230) {
        PlayBusSound(sound_enemyShot_extreme);
        TransformBusIntoFragments(pEnemyShotSet, centerX, centerY);
        SpawnRadial(pEnemyShotSet, centerX, centerY,
            24, img_enemyShotLargeBall[8], 1.75, 0.0);
        SpawnRadial(pEnemyShotSet, centerX, centerY,
            30, img_enemyShotMediumBall[1], 2.65, DX_PI / 30.0);
        SpawnRadial(pEnemyShotSet, centerX, centerY,
            30, img_enemyShotSmallBall[0], 3.35, DX_PI / 60.0);
        SpawnDelayedBombs(pEnemyShotSet, centerX, centerY,
            10, DX_PI / 10.0, 1.55);
    }

    // 車体の後方から前方へ、少しずつ位置をずらして連鎖爆発させる。
    if (c == 252 || c == 272 || c == 292) {
        const int chainIndex = (c - 252) / 20;
        const double chainX = finalX + direction * (chainIndex - 1) * 38.0;
        const double chainY = baseY;
        if (c == 252) PlayBusSound(sound_enemyShot_heavy);

        SpawnRadial(pEnemyShotSet, chainX, chainY,
            12, img_enemyShotMediumBall[8], 2.35,
            chainIndex * 0.21);
        SpawnRadial(pEnemyShotSet, chainX, chainY,
            16, img_enemyShotSmallBall[1], 3.15,
            DX_PI / 16.0 + chainIndex * 0.13);
        SpawnDelayedBombs(pEnemyShotSet, chainX, chainY,
            3, chainIndex * 0.31, 1.35);
    }

    // 煙のような白黒の中玉を渦状に放ち、爆発の余韻を作る。
    if (c >= 330 && c <= 426 && c % 12 == 6) {
        for (int i = 0; i < 4; i++) {
            const double angle = c * 0.105 + i * DX_PI / 2.0;
            const double radius = 8.0 + i * 3.0;
            sEnemyShot* pSmoke = AddBusShot(
                pEnemyShotSet,
                finalX + cos(angle) * radius,
                baseY + sin(angle) * radius,
                img_enemyShotMediumBall[(i % 2 == 0) ? 7 : 6],
                angle + DX_PI / 2.0,
                0.55,
                BUS_SHOT_SMOKE, i, i);
            pSmoke->param_d[0] = ((i % 2 == 0) ? 0.014 : -0.014) * direction;
            pSmoke->param_d[1] = 0.11;
        }
    }

    // 既存弾を移動させる。新しく追加した弾は次フレームから移動する。
    pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        sEnemyShot* pNext = pShot->next;
        const int role = pShot->param_i[0];

        if (role == BUS_SHOT_BODY) {
            // 車体は上で一括移動済み。
        }
        else if (role == BUS_SHOT_SMOKE) {
            pShot->muki += pShot->param_d[0];
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki) - pShot->param_d[1];
        }
        else {
            pShot->x += pShot->speed * cos(pShot->muki);
            pShot->y += pShot->speed * sin(pShot->muki);

            // 大玉が一定時間飛んだら、その位置で小玉を放射して二次爆発する。
            if (role == BUS_SHOT_DELAYED && pShot->count == 22) {
                const int index = pShot->param_i[1];
                SpawnRadial(pEnemyShotSet, pShot->x, pShot->y,
                    8, img_enemyShotSmallBall[(index % 2 == 0) ? 8 : 0],
                    2.55, index * 0.19);
                pShot->kind = img_enemyShotSmallBall[8];
                pShot->speed = 3.2;
                pShot->muki += 0.12;
                pShot->param_i[0] = BUS_SHOT_NORMAL;
            }
        }

        pShot = pNext;
    }
}

// 敵本体の弾幕パターン
void EnemyPat_BasuGasuBakuhatsu_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200; // 変更しないこと
    }
    else {
        enemy.x = 240.0;
        enemy.y = 40.0;
    }

    // バスは左右交互に登場する。1台分の演出が終わる間隔を空けて再発射する。
    if (count % 300 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotBusExplosion;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y + 140.0;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = ((count / 300) % 2 == 0) ? 1 : -1;
        pEnemyShotSet->param_i[0] = pEnemyShotSet->kind; // 走行方向

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
