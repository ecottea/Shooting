#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 棒人間弾幕：踊る棒人間が両手から弾を放ち、最後に身体を構成する弾が飛び出す。
namespace {
    enum {
        SHOT_STICKMAN_BODY = 1,
        SHOT_PROJECTILE = 2,

        PART_TORSO = 0,
        PART_ARM_L = 1,
        PART_ARM_R = 2,
        PART_LEG_L = 3,
        PART_LEG_R = 4,
        PART_HEAD = 10,
        PART_HAND_L = 11,
        PART_HAND_R = 12,
        PART_FOOT_L = 13,
        PART_FOOT_R = 14
    };

    struct Vec2 {
        double x;
        double y;
    };

    struct StickmanPose {
        Vec2 torsoTop;
        Vec2 waist;
        Vec2 shoulderL;
        Vec2 shoulderR;
        Vec2 head;
        Vec2 handL;
        Vec2 handR;
        Vec2 footL;
        Vec2 footR;
    };

    static Vec2 RotateAround(const Vec2& point, double cx, double cy, double angle)
    {
        const double dx = point.x - cx;
        const double dy = point.y - cy;
        const double c = cos(angle);
        const double s = sin(angle);
        Vec2 result;
        result.x = cx + dx * c - dy * s;
        result.y = cy + dx * s + dy * c;
        return result;
    }

    // frame に応じた棒人間のポーズを作る。後半はプレイヤーの方向へ身体全体を向ける。
    static StickmanPose MakeStickmanPose(sEnemyShotSet* pSet, int figure, int frame)
    {
        const double phase = figure * 2.0943951023931953;
        const double wave = frame * 0.105 + phase;
        const double x = pSet->x + (figure - 1) * 126.0 + sin(frame * 0.032 + phase) * 18.0;
        const double y = pSet->y + 120.0 + sin(wave) * 6.0;
        const bool attackPose = (frame >= 78);

        const double armSpan = attackPose ? 43.0 : 25.0 + sin(wave) * 12.0;
        const double armHeight = attackPose ? -27.0 : -7.0 + cos(wave) * 9.0;
        const double legSwing = sin(frame * 0.085 + phase);

        StickmanPose pose;
        pose.torsoTop = { x, y - 27.0 };
        pose.waist = { x, y + 20.0 };
        pose.shoulderL = { x - 2.0, y - 25.0 };
        pose.shoulderR = { x + 2.0, y - 25.0 };
        pose.head = { x, y - 52.0 };
        pose.handL = { x - armSpan, y + armHeight + (attackPose ? 0.0 : sin(wave) * 4.0) };
        pose.handR = { x + armSpan, y + armHeight - (attackPose ? 0.0 : sin(wave) * 4.0) };
        pose.footL = { x - 22.0 - legSwing * 12.0, y + 59.0 + legSwing * 4.0 };
        pose.footR = { x + 22.0 + legSwing * 12.0, y + 59.0 - legSwing * 4.0 };

        if (attackPose) {
            const double facing = atan2(player.y - y, player.x - x) - DX_PI / 2.0;
            pose.torsoTop = RotateAround(pose.torsoTop, x, y, facing);
            pose.waist = RotateAround(pose.waist, x, y, facing);
            pose.shoulderL = RotateAround(pose.shoulderL, x, y, facing);
            pose.shoulderR = RotateAround(pose.shoulderR, x, y, facing);
            pose.head = RotateAround(pose.head, x, y, facing);
            pose.handL = RotateAround(pose.handL, x, y, facing);
            pose.handR = RotateAround(pose.handR, x, y, facing);
            pose.footL = RotateAround(pose.footL, x, y, facing);
            pose.footR = RotateAround(pose.footR, x, y, facing);
        }
        return pose;
    }

    static sEnemyShot* AddShot(
        sEnemyShotSet* pSet,
        int kind,
        double x,
        double y,
        double muki,
        double speed,
        int role,
        int figure,
        int part)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->x = x;
        pShot->y = y;
        pShot->muki = muki;
        pShot->speed = speed;
        pShot->kind = kind;
        pShot->param_i[0] = role;
        pShot->param_i[1] = figure;
        pShot->param_i[2] = part;

        // pShot->count はメインルーチン側で更新する。
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    static void SetLaserSegment(sEnemyShot* pShot, const Vec2& a, const Vec2& b)
    {
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        pShot->x = (a.x + b.x) * 0.5;
        pShot->y = (a.y + b.y) * 0.5;
        pShot->muki = atan2(dy, dx);
        pShot->speed = 0.0;
    }

    static Vec2 GetPartPosition(const StickmanPose& pose, int part)
    {
        switch (part) {
        case PART_HEAD:   return pose.head;
        case PART_HAND_L: return pose.handL;
        case PART_HAND_R: return pose.handR;
        case PART_FOOT_L: return pose.footL;
        case PART_FOOT_R: return pose.footR;
        default:          return pose.waist;
        }
    }

    static void UpdateBodyShot(sEnemyShot* pShot, const StickmanPose& pose, int part)
    {
        switch (part) {
        case PART_TORSO:
            SetLaserSegment(pShot, pose.torsoTop, pose.waist);
            break;
        case PART_ARM_L:
            SetLaserSegment(pShot, pose.shoulderL, pose.handL);
            break;
        case PART_ARM_R:
            SetLaserSegment(pShot, pose.shoulderR, pose.handR);
            break;
        case PART_LEG_L:
            SetLaserSegment(pShot, pose.waist, pose.footL);
            break;
        case PART_LEG_R:
            SetLaserSegment(pShot, pose.waist, pose.footR);
            break;
        default: {
            const Vec2 point = GetPartPosition(pose, part);
            pShot->x = point.x;
            pShot->y = point.y;
            pShot->speed = 0.0;
            break;
        }
        }
    }

    static void CreateStickman(sEnemyShotSet* pSet, int figure)
    {
        const StickmanPose pose = MakeStickmanPose(pSet, figure, 0);

        // 身体は白い短レーザー、頭は黄色い中玉、手足の先はシアンの小玉で表現する。
        AddShot(pSet, img_enemyShotLaser[6], 0.0, 0.0, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_TORSO);
        AddShot(pSet, img_enemyShotLaser[6], 0.0, 0.0, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_ARM_L);
        AddShot(pSet, img_enemyShotLaser[6], 0.0, 0.0, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_ARM_R);
        AddShot(pSet, img_enemyShotLaser[6], 0.0, 0.0, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_LEG_L);
        AddShot(pSet, img_enemyShotLaser[6], 0.0, 0.0, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_LEG_R);
        AddShot(pSet, img_enemyShotMediumBall[1], pose.head.x, pose.head.y, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_HEAD);
        AddShot(pSet, img_enemyShotSmallBall[3], pose.handL.x, pose.handL.y, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_HAND_L);
        AddShot(pSet, img_enemyShotSmallBall[3], pose.handR.x, pose.handR.y, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_HAND_R);
        AddShot(pSet, img_enemyShotSmallBall[3], pose.footL.x, pose.footL.y, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_FOOT_L);
        AddShot(pSet, img_enemyShotSmallBall[3], pose.footR.x, pose.footR.y, 0.0, 0.0, SHOT_STICKMAN_BODY, figure, PART_FOOT_R);
    }

    static void FireFromHand(sEnemyShotSet* pSet, const Vec2& hand, int figure, int handIndex)
    {
        // 両手それぞれから全方向へ小玉を放つ。
        const double phase = figure * 0.17 + handIndex * DX_PI / 8.0;
        for (int i = 0; i < 8*8; i++) {
            const double angle = phase + DX_PI * 2.0 * i / 8.0/8;
            AddShot(
                pSet,
                img_enemyShotSmallBall[5],
                hand.x,
                hand.y,
                angle,
                2.8 + (i % 8) * -0.5,
                SHOT_PROJECTILE,
                figure,
                0);
        }
    }

    static void StickmanPattern(sEnemyShotSet* pSet)
    {
        if (pSet->count == 0) {
            for (int figure = 0; figure < 3; figure++) {
                CreateStickman(pSet, figure);
            }
        }

        if (pSet->count == 72) {
            if (CheckSoundMem(sound_enemyCharge)) StopSoundMem(sound_enemyCharge);
            PlaySoundMem(sound_enemyCharge, DX_PLAYTYPE_BACK);
        }

        if (pSet->count == 105) {
            if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
            PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

            for (int figure = 0; figure < 3; figure++) {
                const StickmanPose pose = MakeStickmanPose(pSet, figure, pSet->count);
                FireFromHand(pSet, pose.handL, figure, 0);
                FireFromHand(pSet, pose.handR, figure, 1);
            }
        }

        if (pSet->count == 155) {
            if (CheckSoundMem(sound_enemyShot_extreme)) StopSoundMem(sound_enemyShot_extreme);
            PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);
        }

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            if (pShot->param_i[0] == SHOT_STICKMAN_BODY) {
                const int figure = pShot->param_i[1];
                const int part = pShot->param_i[2];
                const StickmanPose pose = MakeStickmanPose(pSet, figure, pSet->count);
                UpdateBodyShot(pShot, pose, part);

                // 踊り終わったら、頭・胴体・手足がそれぞれプレイヤー狙いの弾になる。
                if (pSet->count >= 155 + pShot->param_i[1] * 30) {
                    pShot->kind = img_enemyShotMediumBall[8];
                    pShot->muki = atan2(player.y - pShot->y, player.x - pShot->x);
                    pShot->speed = 3.2 + (part % 3) * 0.25;
                    pShot->param_i[0] = SHOT_PROJECTILE;
                }
            }

            if (pShot->param_i[0] == SHOT_PROJECTILE) {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            pShot = pShot->next;
        }
    }
}

// 敵本体のパターン
void EnemyPat_Stickman_ChatGPT()
{
    static int moveDirection;

    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 55.0;
        enemy.maxHp = enemy.hp = 200; // 200から変更しないこと
        moveDirection = 1;
    }
    else {
        enemy.x += 0.72 * moveDirection;
        if (enemy.x < 195.0 || enemy.x > 285.0) {
            moveDirection *= -1;
        }
    }

    // 棒人間の一団を一定間隔で登場させる。
    if (count % 240 == 1) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = StickmanPattern;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
}
