#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 棒人間弾幕『マリオネット・ステップ』
// 既存の弾素材のみで棒人間を描画する

#define PI DX_PI

// ------------------------------------------------------------
// 定数
// ------------------------------------------------------------
static const double TORSO_LEN = 20.0*2;
static const double NECK_LEN = 20.0*2;
static const double UPPER_ARM_LEN = 15.0*2;
static const double FOREARM_LEN = 15.0*2;
static const double THIGH_LEN = 20.0*2;
static const double SHIN_LEN = 20.0*2;
static const double SHOULDER_OFFSET = 10.0*2;

// 棒人間の関節ロール
enum Role {
    ROLE_HEAD = 0,
    ROLE_CHEST,
    ROLE_HIP,
    ROLE_LEFT_SHOULDER,
    ROLE_LEFT_ELBOW,
    ROLE_LEFT_HAND,
    ROLE_RIGHT_SHOULDER,
    ROLE_RIGHT_ELBOW,
    ROLE_RIGHT_HAND,
    ROLE_LEFT_KNEE,
    ROLE_LEFT_FOOT,
    ROLE_RIGHT_KNEE,
    ROLE_RIGHT_FOOT,
    ROLE_LINE_BASE = 100
};

// 線分セグメントID
enum Segment {
    SEG_TORSO = 0,
    SEG_NECK,
    SEG_LEFT_UPPER_ARM,
    SEG_LEFT_FOREARM,
    SEG_RIGHT_UPPER_ARM,
    SEG_RIGHT_FOREARM,
    SEG_LEFT_THIGH,
    SEG_LEFT_SHIN,
    SEG_RIGHT_THIGH,
    SEG_RIGHT_SHIN
};

// ポーズ定義（角度はラジアン、+x右、+y下）
struct Pose {
    double leftUpperArm;
    double leftForearm;
    double rightUpperArm;
    double rightForearm;
    double leftThigh;
    double leftShin;
    double rightThigh;
    double rightShin;
};

static Pose poses[4] = {
    // 0: Tポーズ
    { PI, PI, 0, 0, PI / 2 + 0.1, PI / 2, PI / 2 - 0.1, PI / 2 },
    // 1: 歩行
    { PI / 2 + 0.5, PI / 2, PI / 2 - 0.5, PI / 2, PI / 2 + 0.3, PI / 2 - 0.2, PI / 2 - 0.3, PI / 2 + 0.2 },
    // 2: ジャンプ
    { -PI / 2 - 0.2, -PI / 2, -PI / 2 + 0.2, -PI / 2, PI / 2 + 0.4, PI / 2 - 0.8, PI / 2 - 0.4, PI / 2 + 0.8 },
    // 3: ウェーブ
    { PI / 2, PI / 2, -PI / 2 + 0.5, -PI / 2 + 0.2, PI / 2 + 0.1, PI / 2, PI / 2 - 0.1, PI / 2 }
};

// ------------------------------------------------------------
// 弾画像取得（白で統一）
// ------------------------------------------------------------
static int GetBulletImage(int type, int color) {
    switch (type) {
    case 0: return img_enemyShotSmallBall[6];
    case 1: return img_enemyShotMediumBall[6];
    case 2: return img_enemyShotLargeBall[6];
    }
    return img_enemyShotSmallBall[6];
}

// ------------------------------------------------------------
// 弾を1個追加するヘルパー
// ------------------------------------------------------------
static sEnemyShot* AddStickBullet(sEnemyShotSet* pSet, int role, int seg, double t, int imgType) {
    sEnemyShot* p = new sEnemyShot;
    p->kind = GetBulletImage(imgType, 6);
    p->param_i[0] = role;
    if (role == ROLE_LINE_BASE) {
        p->param_i[1] = seg;
        p->param_d[0] = t;
    }
    p->margin = 120;
    p->prev = pSet->pEnemyShotHead->prev;
    p->next = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->prev->next = p;
    pSet->pEnemyShotHead->prev = p;
    return p;
}

// ------------------------------------------------------------
// 弾セットを生成してリンクするヘルパー
// ------------------------------------------------------------
static sEnemyShotSet* CreateShotSet(sEnemyShotSet::PatternFunc func, double x, double y, double muki) {
    sEnemyShotSet* pSet = new sEnemyShotSet;
    pSet->count = 0;
    pSet->patternFunc = func;
    pSet->x = x;
    pSet->y = y;
    pSet->muki = muki;
    pSet->pEnemyShotHead = new sEnemyShot;
    pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
    pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
    pSet->prev = enemyShotSetHead.prev;
    pSet->next = &enemyShotSetHead;
    enemyShotSetHead.prev->next = pSet;
    enemyShotSetHead.prev = pSet;
    return pSet;
}

// ------------------------------------------------------------
// 攻撃パターン：3-way 自機狙い
// ------------------------------------------------------------
static void ShotAimed3Way(sEnemyShotSet* pSet) {
    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_light)) StopSoundMem(sound_enemyShot_light);
        PlaySoundMem(sound_enemyShot_light, DX_PLAYTYPE_BACK);
        for (int i = -2; i <= 2; i++) {
            sEnemyShot* p = new sEnemyShot;
            p->x = pSet->x;
            p->y = pSet->y;
            p->muki = pSet->muki + i * 0.2;
            p->speed = 2.5;
            p->kind = img_enemyShotSmallBall[6];
            p->prev = pSet->pEnemyShotHead->prev;
            p->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = p;
            pSet->pEnemyShotHead->prev = p;
        }
    }
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        p->x += p->speed * cos(p->muki);
        p->y += p->speed * sin(p->muki);
        p = p->next;
    }
}

// ------------------------------------------------------------
// 攻撃パターン：中玉リング
// ------------------------------------------------------------
static void ShotRing(sEnemyShotSet* pSet) {
    if (pSet->count == 0) {
        if (CheckSoundMem(sound_enemyShot_medium)) StopSoundMem(sound_enemyShot_medium);
        PlaySoundMem(sound_enemyShot_medium, DX_PLAYTYPE_BACK);
        int num = 24*2;
        for (int i = 0; i < num; i++) {
            sEnemyShot* p = new sEnemyShot;
            p->x = pSet->x;
            p->y = pSet->y;
            p->muki = i * 2.0 * PI / num;
            p->speed = 2.0;
            p->kind = img_enemyShotMediumBall[6];
            p->prev = pSet->pEnemyShotHead->prev;
            p->next = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->prev->next = p;
            pSet->pEnemyShotHead->prev = p;
        }
    }
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        p->x += p->speed * cos(p->muki);
        p->y += p->speed * sin(p->muki);
        p = p->next;
    }
}

// ------------------------------------------------------------
// 棒人間本体のパターン関数
// ------------------------------------------------------------
static void StickFigurePattern(sEnemyShotSet* pSet) {
    // 初期化
    if (pSet->count == 0) {
        pSet->param_i[0] = 1; // 状態: アクティブ
        pSet->x = 240.0;
        pSet->y = 40.0;

        // 関節（中玉・大玉）
        AddStickBullet(pSet, ROLE_HEAD, 0, 0, 2); // 大玉
        AddStickBullet(pSet, ROLE_CHEST, 0, 0, 1);
        AddStickBullet(pSet, ROLE_HIP, 0, 0, 1);
        AddStickBullet(pSet, ROLE_LEFT_SHOULDER, 0, 0, 1);
        AddStickBullet(pSet, ROLE_LEFT_ELBOW, 0, 0, 1);
        AddStickBullet(pSet, ROLE_LEFT_HAND, 0, 0, 0);
        AddStickBullet(pSet, ROLE_RIGHT_SHOULDER, 0, 0, 1);
        AddStickBullet(pSet, ROLE_RIGHT_ELBOW, 0, 0, 1);
        AddStickBullet(pSet, ROLE_RIGHT_HAND, 0, 0, 0);
        AddStickBullet(pSet, ROLE_LEFT_KNEE, 0, 0, 1);
        AddStickBullet(pSet, ROLE_LEFT_FOOT, 0, 0, 0);
        AddStickBullet(pSet, ROLE_RIGHT_KNEE, 0, 0, 1);
        AddStickBullet(pSet, ROLE_RIGHT_FOOT, 0, 0, 0);

        // 線分（小玉）
        for (int i = 1; i <= 4; i++)
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_TORSO, i / 5.0, 0);
        for (int i = 1; i <= 2; i++)
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_NECK, i / 3.0, 0);
        for (int i = 1; i <= 3; i++) {
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_LEFT_UPPER_ARM, i / 4.0, 0);
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_LEFT_FOREARM, i / 4.0, 0);
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_RIGHT_UPPER_ARM, i / 4.0, 0);
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_RIGHT_FOREARM, i / 4.0, 0);
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_LEFT_THIGH, i / 4.0, 0);
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_LEFT_SHIN, i / 4.0, 0);
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_RIGHT_THIGH, i / 4.0, 0);
            AddStickBullet(pSet, ROLE_LINE_BASE, SEG_RIGHT_SHIN, i / 4.0, 0);
        }
        return;
    }

    // 崩壊状態
    if (pSet->param_i[0] == 2) {
        if (CheckSoundMem(sound_enemyShot_heavy)) StopSoundMem(sound_enemyShot_heavy);
        PlaySoundMem(sound_enemyShot_heavy, DX_PLAYTYPE_BACK);

        // 棒人間の弾を四方に飛ばす
        sEnemyShot* p = pSet->pEnemyShotHead->next;
        while (p != pSet->pEnemyShotHead) {
            double dx = p->x - pSet->x;
            double dy = p->y - pSet->y;
            p->muki = atan2(dy, dx) + (GetRand(100) - 50) / 100.0 * 0.5;
            p->speed = 2.0 + GetRand(100) / 100.0;
            p = p->next;
        }
        // 中心からリング
        CreateShotSet(ShotRing, pSet->x, pSet->y, 0.0);
        pSet->param_i[0] = 3;
        return;
    }

    // 終了状態：弾だけ移動
    if (pSet->param_i[0] == 3) {
        sEnemyShot* p = pSet->pEnemyShotHead->next;
        while (p != pSet->pEnemyShotHead) {
            p->x += p->speed * cos(p->muki);
            p->y += p->speed * sin(p->muki);
            p = p->next;
        }
        return;
    }

    // --------------------------------------------------------
    // アクティブ状態（状態1）
    // --------------------------------------------------------
    // ポーズ補間
    const int totalPoseTime = 120;
    const int transitionTime = 30;
    int t = pSet->count % (totalPoseTime * 4);
    int poseIndex = t / totalPoseTime;
    int poseTime = t % totalPoseTime;
    double blend = 0.0;
    int nextPoseIndex = (poseIndex + 1) % 4;
    if (poseTime >= totalPoseTime - transitionTime) {
        blend = (double)(poseTime - (totalPoseTime - transitionTime)) / transitionTime;
    }
    Pose& p0 = poses[poseIndex];
    Pose& p1 = poses[nextPoseIndex];
    double leftUpperArm = p0.leftUpperArm + (p1.leftUpperArm - p0.leftUpperArm) * blend;
    double leftForearm = p0.leftForearm + (p1.leftForearm - p0.leftForearm) * blend;
    double rightUpperArm = p0.rightUpperArm + (p1.rightUpperArm - p0.rightUpperArm) * blend;
    double rightForearm = p0.rightForearm + (p1.rightForearm - p0.rightForearm) * blend;
    double leftThigh = p0.leftThigh + (p1.leftThigh - p0.leftThigh) * blend;
    double leftShin = p0.leftShin + (p1.leftShin - p0.leftShin) * blend;
    double rightThigh = p0.rightThigh + (p1.rightThigh - p0.rightThigh) * blend;
    double rightShin = p0.rightShin + (p1.rightShin - p0.rightShin) * blend;

    // 関節位置（原点=腰中心）
    double hip_x = 0.0, hip_y = 0.0;
    double chest_x = 0.0, chest_y = -TORSO_LEN;
    double head_x = 0.0, head_y = chest_y - NECK_LEN;
    double leftShoulder_x = chest_x - SHOULDER_OFFSET, leftShoulder_y = chest_y;
    double rightShoulder_x = chest_x + SHOULDER_OFFSET, rightShoulder_y = chest_y;
    double leftElbow_x = leftShoulder_x + cos(leftUpperArm) * UPPER_ARM_LEN;
    double leftElbow_y = leftShoulder_y + sin(leftUpperArm) * UPPER_ARM_LEN;
    double leftHand_x = leftElbow_x + cos(leftForearm) * FOREARM_LEN;
    double leftHand_y = leftElbow_y + sin(leftForearm) * FOREARM_LEN;
    double rightElbow_x = rightShoulder_x + cos(rightUpperArm) * UPPER_ARM_LEN;
    double rightElbow_y = rightShoulder_y + sin(rightUpperArm) * UPPER_ARM_LEN;
    double rightHand_x = rightElbow_x + cos(rightForearm) * FOREARM_LEN;
    double rightHand_y = rightElbow_y + sin(rightForearm) * FOREARM_LEN;
    double leftKnee_x = hip_x + cos(leftThigh) * THIGH_LEN;
    double leftKnee_y = hip_y + sin(leftThigh) * THIGH_LEN;
    double leftFoot_x = leftKnee_x + cos(leftShin) * SHIN_LEN;
    double leftFoot_y = leftKnee_y + sin(leftShin) * SHIN_LEN;
    double rightKnee_x = hip_x + cos(rightThigh) * THIGH_LEN;
    double rightKnee_y = hip_y + sin(rightThigh) * THIGH_LEN;
    double rightFoot_x = rightKnee_x + cos(rightShin) * SHIN_LEN;
    double rightFoot_y = rightKnee_y + sin(rightShin) * SHIN_LEN;

    // 全体移動（降下＆揺れ）
    if (pSet->y < 100.0*3) pSet->y += 0.2*3;
    pSet->x = 240.0 + sin(pSet->count * 0.02) * 60.0;

    // 弾の位置更新
    sEnemyShot* p = pSet->pEnemyShotHead->next;
    while (p != pSet->pEnemyShotHead) {
        int role = p->param_i[0];
        if (role != ROLE_LINE_BASE) {
            double jx = 0.0, jy = 0.0;
            switch (role) {
            case ROLE_HEAD:           jx = head_x;           jy = head_y;           break;
            case ROLE_CHEST:          jx = chest_x;          jy = chest_y;          break;
            case ROLE_HIP:            jx = hip_x;            jy = hip_y;            break;
            case ROLE_LEFT_SHOULDER:  jx = leftShoulder_x;   jy = leftShoulder_y;   break;
            case ROLE_LEFT_ELBOW:     jx = leftElbow_x;      jy = leftElbow_y;      break;
            case ROLE_LEFT_HAND:      jx = leftHand_x;       jy = leftHand_y;       break;
            case ROLE_RIGHT_SHOULDER: jx = rightShoulder_x;  jy = rightShoulder_y;  break;
            case ROLE_RIGHT_ELBOW:    jx = rightElbow_x;     jy = rightElbow_y;     break;
            case ROLE_RIGHT_HAND:     jx = rightHand_x;      jy = rightHand_y;      break;
            case ROLE_LEFT_KNEE:      jx = leftKnee_x;       jy = leftKnee_y;       break;
            case ROLE_LEFT_FOOT:      jx = leftFoot_x;       jy = leftFoot_y;       break;
            case ROLE_RIGHT_KNEE:     jx = rightKnee_x;      jy = rightKnee_y;      break;
            case ROLE_RIGHT_FOOT:     jx = rightFoot_x;      jy = rightFoot_y;      break;
            }
            p->x = pSet->x + jx;
            p->y = pSet->y + jy;
        }
        else {
            int seg = p->param_i[1];
            double tt = p->param_d[0];
            double sx, sy, ex, ey;
            switch (seg) {
            case SEG_TORSO:           sx = chest_x;          sy = chest_y;          ex = hip_x;          ey = hip_y;          break;
            case SEG_NECK:            sx = head_x;           sy = head_y;           ex = chest_x;        ey = chest_y;        break;
            case SEG_LEFT_UPPER_ARM:  sx = leftShoulder_x;   sy = leftShoulder_y;   ex = leftElbow_x;    ey = leftElbow_y;    break;
            case SEG_LEFT_FOREARM:    sx = leftElbow_x;      sy = leftElbow_y;      ex = leftHand_x;     ey = leftHand_y;     break;
            case SEG_RIGHT_UPPER_ARM: sx = rightShoulder_x;  sy = rightShoulder_y;  ex = rightElbow_x;   ey = rightElbow_y;   break;
            case SEG_RIGHT_FOREARM:   sx = rightElbow_x;     sy = rightElbow_y;     ex = rightHand_x;    ey = rightHand_y;    break;
            case SEG_LEFT_THIGH:      sx = hip_x;            sy = hip_y;            ex = leftKnee_x;     ey = leftKnee_y;     break;
            case SEG_LEFT_SHIN:       sx = leftKnee_x;       sy = leftKnee_y;       ex = leftFoot_x;     ey = leftFoot_y;     break;
            case SEG_RIGHT_THIGH:     sx = hip_x;            sy = hip_y;            ex = rightKnee_x;    ey = rightKnee_y;    break;
            case SEG_RIGHT_SHIN:      sx = rightKnee_x;      sy = rightKnee_y;      ex = rightFoot_x;    ey = rightFoot_y;    break;
            default: sx = sy = ex = ey = 0.0; break;
            }
            p->x = pSet->x + sx + (ex - sx) * tt;
            p->y = pSet->y + sy + (ey - sy) * tt;
        }
        p = p->next;
    }

    // 攻撃：ポーズ中盤で手足から3-way
    if (pSet->count % 120 == 60) {
        double ang;
        ang = atan2(player.y - (pSet->y + leftHand_y), player.x - (pSet->x + leftHand_x));
        CreateShotSet(ShotAimed3Way, pSet->x + leftHand_x, pSet->y + leftHand_y, ang);
        ang = atan2(player.y - (pSet->y + rightHand_y), player.x - (pSet->x + rightHand_x));
        CreateShotSet(ShotAimed3Way, pSet->x + rightHand_x, pSet->y + rightHand_y, ang);
        ang = atan2(player.y - (pSet->y + leftFoot_y), player.x - (pSet->x + leftFoot_x));
        CreateShotSet(ShotAimed3Way, pSet->x + leftFoot_x, pSet->y + leftFoot_y, ang);
        ang = atan2(player.y - (pSet->y + rightFoot_y), player.x - (pSet->x + rightFoot_x));
        CreateShotSet(ShotAimed3Way, pSet->x + rightFoot_x, pSet->y + rightFoot_y, ang);
    }
    // 頭部リング
    if (pSet->count % 240 == 120) {
        CreateShotSet(ShotRing, pSet->x + head_x, pSet->y + head_y, 0.0);
    }

    // 崩壊開始
    if (pSet->count >= 600) {
        pSet->param_i[0] = 2;
    }
}

// ------------------------------------------------------------
// 敵本体パターン
// ------------------------------------------------------------
void EnemyPat_Stickman_DeepSeek() {
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;       
    }

    if (count % 330 == 1) {
        // 棒人間弾幕セットを1つ生成
        sEnemyShotSet* pSet = new sEnemyShotSet;
        pSet->count = 0;
        pSet->patternFunc = StickFigurePattern;
        pSet->x = 240.0;
        pSet->y = 40.0;
        pSet->muki = 0.0;
        pSet->kind = 0;
        pSet->pEnemyShotHead = new sEnemyShot;
        pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;
        pSet->prev = enemyShotSetHead.prev;
        pSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pSet;
        enemyShotSetHead.prev = pSet;
    }
}