#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <math.h>

// 夢幻「幻光天極」
// 正三角形の三角格子を作り、共有する辺は一度だけ描画する。
// 弾の位置・速度は格子内のローカル座標で管理し、最後に格子全体の
// 平行移動と回転を適用する。

namespace {

    constexpr double TRI_SIDE = 300.0;
    constexpr double TRI_HEIGHT = TRI_SIDE * 0.86602540378443864676;
    constexpr int GRID_MIN = -2;
    constexpr int GRID_MAX = 2;
    constexpr int MAX_TRIANGLES = 64;
    constexpr int MAX_EDGES = 256;
    constexpr int DIAMONDS_PER_EDGE = 23;
    constexpr double SHOT_MARGIN = 2500.0;

    enum ShotMotionType {
        SHOT_DIAMOND = 0,
        SHOT_EDGE_OVAL = 1,
        SHOT_REFLECTING_BALL = 2
    };

    struct Vec2 {
        double x;
        double y;
    };

    struct Triangle {
        Vec2 v[3];
    };

    struct Edge {
        Vec2 a;
        Vec2 b;
    };

    static Vec2 MakeVec(double x, double y)
    {
        Vec2 v = { x, y };
        return v;
    }

    static Vec2 AddVec(Vec2 a, Vec2 b)
    {
        return MakeVec(a.x + b.x, a.y + b.y);
    }

    static Vec2 SubVec(Vec2 a, Vec2 b)
    {
        return MakeVec(a.x - b.x, a.y - b.y);
    }

    static Vec2 MulVec(Vec2 a, double s)
    {
        return MakeVec(a.x * s, a.y * s);
    }

    static double DotVec(Vec2 a, Vec2 b)
    {
        return a.x * b.x + a.y * b.y;
    }

    static double CrossVec(Vec2 a, Vec2 b)
    {
        return a.x * b.y - a.y * b.x;
    }

    static double LengthVec(Vec2 v)
    {
        return sqrt(DotVec(v, v));
    }

    static bool SamePoint(Vec2 a, Vec2 b)
    {
        return fabs(a.x - b.x) < 0.001 && fabs(a.y - b.y) < 0.001;
    }

    static void AddUniqueEdge(Edge* edges, int& edgeCount, Vec2 a, Vec2 b)
    {
        for (int i = 0; i < edgeCount; i++) {
            if ((SamePoint(edges[i].a, a) && SamePoint(edges[i].b, b)) ||
                (SamePoint(edges[i].a, b) && SamePoint(edges[i].b, a))) {
                return;
            }
        }

        if (edgeCount < MAX_EDGES) {
            edges[edgeCount].a = a;
            edges[edgeCount].b = b;
            edgeCount++;
        }
    }

    static sEnemyShot* CreateShot(sEnemyShotSet* pSet, int kind, int motionType)
    {
        sEnemyShot* pShot = new sEnemyShot;
        pShot->kind = kind;
        pShot->margin = SHOT_MARGIN;
        pShot->param_i[0] = motionType;

        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
        return pShot;
    }

    static void AddDiamond(sEnemyShotSet* pSet, Vec2 pos, double angle, int color)
    {
        sEnemyShot* pShot = CreateShot(pSet, img_enemyShotDiamond[color], SHOT_DIAMOND);
        pShot->param_d[0] = pos.x;
        pShot->param_d[1] = pos.y;
        pShot->param_d[2] = angle;
    }

    static void AddEdgeOval(sEnemyShotSet* pSet, const Edge& edge, double distance,
        double speed, int color)
    {
        Vec2 dir = SubVec(edge.b, edge.a);
        double length = LengthVec(dir);
        dir = MulVec(dir, 1.0 / length);

        sEnemyShot* pShot = CreateShot(pSet, img_enemyShotMediumOval[color], SHOT_EDGE_OVAL);
        pShot->param_d[4] = edge.a.x;
        pShot->param_d[5] = edge.a.y;
        pShot->param_d[6] = dir.x;
        pShot->param_d[7] = dir.y;
        pShot->param_d[8] = length;
        pShot->param_d[9] = distance;
        pShot->param_d[10] = speed;
        pShot->param_d[11] = atan2(dir.y, dir.x);
    }

    static void AddReflectingBall(sEnemyShotSet* pSet, const Triangle& tri,
        int triangleIndex, int ballIndex)
    {
        // 3発を頂点間で巡回対称に配置し、格子の回転・鏡映にも馴染ませる。
        double w[3] = { 0.225, 0.225, 0.225 };
        w[ballIndex] = 0.55;
        Vec2 pos = AddVec(AddVec(MulVec(tri.v[0], w[0]), MulVec(tri.v[1], w[1])),
            MulVec(tri.v[2], w[2]));

        Vec2 baseEdge = SubVec(tri.v[1], tri.v[0]);
        Vec2 edgeDir = MulVec(baseEdge, 1.0 / LengthVec(baseEdge));
        double orientation = CrossVec(baseEdge, SubVec(tri.v[2], tri.v[0])) >= 0.0 ? 1.0 : -1.0;
        Vec2 inwardNormal = MakeVec(-edgeDir.y * orientation, edgeDir.x * orientation);
        double angle = 0.62 + ballIndex * (2.0 * DX_PI / 3.0);
        double speed = 0.72 + ballIndex * 0.06;
        Vec2 velocity = MulVec(AddVec(MulVec(edgeDir, cos(angle)),
            MulVec(inwardNormal, sin(angle))), speed);

        // 赤・シアン・マゼンタの大玉を交互に配置する。
        const int colors[3] = { 0, 3, 5 };
        int color = colors[(triangleIndex + ballIndex) % 3];
        sEnemyShot* pShot = CreateShot(pSet, img_enemyShotLargeBall[color], SHOT_REFLECTING_BALL);

        pShot->param_d[0] = pos.x;
        pShot->param_d[1] = pos.y;
        pShot->param_d[2] = velocity.x;
        pShot->param_d[3] = velocity.y;

        // 反射判定に使う三角形の頂点を弾自身に保持する。
        for (int i = 0; i < 3; i++) {
            pShot->param_d[4 + i * 2] = tri.v[i].x;
            pShot->param_d[5 + i * 2] = tri.v[i].y;
        }
    }

    static void BuildPattern(sEnemyShotSet* pSet)
    {
        Triangle triangles[MAX_TRIANGLES];
        Edge edges[MAX_EDGES];
        int triangleCount = 0;
        int edgeCount = 0;

        // 三角格子の各平行四辺形を、上向き・下向きの正三角形に分割する。
        // 格子の重心がローカル原点付近に来るよう、平行四辺形の中心分を引く。
        for (int j = GRID_MIN; j <= GRID_MAX; j++) {
            for (int i = GRID_MIN; i <= GRID_MAX; i++) {
                double baseX = TRI_SIDE * (i + 0.5 * j) - TRI_SIDE * 0.75;
                double baseY = TRI_HEIGHT * j - TRI_HEIGHT * 0.5;
                Vec2 p = MakeVec(baseX, baseY);
                Vec2 a = MakeVec(baseX + TRI_SIDE, baseY);
                Vec2 b = MakeVec(baseX + TRI_SIDE * 0.5, baseY + TRI_HEIGHT);
                Vec2 c = MakeVec(baseX + TRI_SIDE * 1.5, baseY + TRI_HEIGHT);

                if (triangleCount + 1 < MAX_TRIANGLES) {
                    // 上向きの三角形
                    triangles[triangleCount].v[0] = p;
                    triangles[triangleCount].v[1] = a;
                    triangles[triangleCount].v[2] = b;
                    triangleCount++;

                    // 下向きの三角形。頂点対応を保ち、上向き三角形を辺で鏡映した向きにする。
                    triangles[triangleCount].v[0] = c;
                    triangles[triangleCount].v[1] = a;
                    triangles[triangleCount].v[2] = b;
                    triangleCount++;
                }
            }
        }

        // 共有辺は同じ線分として判定し、菱形弾と楕円弾を重ねて生成しない。
        for (int i = 0; i < triangleCount; i++) {
            for (int side = 0; side < 3; side++) {
                AddUniqueEdge(edges, edgeCount,
                    triangles[i].v[side], triangles[i].v[(side + 1) % 3]);
            }
        }

        // 正三角形の全ての辺に、等間隔の菱形弾を並べる。
        const int diamondColors[3] = { 3, 5, 6 }; // シアン、マゼンタ、白
        for (int edgeIndex = 0; edgeIndex < edgeCount; edgeIndex++) {
            Vec2 dir = SubVec(edges[edgeIndex].b, edges[edgeIndex].a);
            double length = LengthVec(dir);
            double angle = atan2(dir.y, dir.x);

            for (int k = 1; k <= DIAMONDS_PER_EDGE; k++) {
                double t = (double)k / (DIAMONDS_PER_EDGE + 1);
                Vec2 pos = AddVec(edges[edgeIndex].a, MulVec(dir, t));
                int color = diamondColors[(edgeIndex + k / 4) % 3];
                AddDiamond(pSet, pos, angle, color);
            }

            // 辺上を低速で往復する楕円弾。2発を逆方向へ流す。
            AddEdgeOval(pSet, edges[edgeIndex], length * 0.30, 0.48,
                (edgeIndex % 2) ? 5 : 3);
            AddEdgeOval(pSet, edges[edgeIndex], length * 0.70, -0.48,
                (edgeIndex % 2) ? 3 : 5);
        }

        // 各正三角形の内部に大玉を3発、巡回対称に配置して辺で鏡面反射させる。
        for (int i = 0; i < triangleCount; i++) {
            AddReflectingBall(pSet, triangles[i], i, 0);
            AddReflectingBall(pSet, triangles[i], i, 1);
            AddReflectingBall(pSet, triangles[i], i, 2);
        }
    }

    static void ReflectBallInsideTriangle(sEnemyShot* pShot)
    {
        Vec2 pos = MakeVec(pShot->param_d[0], pShot->param_d[1]);
        Vec2 velocity = MakeVec(pShot->param_d[2], pShot->param_d[3]);
        Triangle tri;

        for (int i = 0; i < 3; i++) {
            tri.v[i] = MakeVec(pShot->param_d[4 + i * 2], pShot->param_d[5 + i * 2]);
        }

        // 三角形の頂点順に応じて内向き法線を求め、辺の外へ出た分だけ
        // 位置を鏡映し、速度も反射する。角付近での複数辺越えにも対応する。
        for (int pass = 0; pass < 3; pass++) {
            bool reflected = false;
            for (int side = 0; side < 3; side++) {
                Vec2 a = tri.v[side];
                Vec2 edge = SubVec(tri.v[(side + 1) % 3], a);
                double edgeLength = LengthVec(edge);
                double orientation = CrossVec(SubVec(tri.v[1], tri.v[0]),
                    SubVec(tri.v[2], tri.v[0])) >= 0.0 ? 1.0 : -1.0;
                Vec2 inwardNormal = MakeVec(-edge.y * orientation / edgeLength,
                    edge.x * orientation / edgeLength);
                double signedDistance = DotVec(SubVec(pos, a), inwardNormal);

                if (signedDistance < 0.0) {
                    pos = SubVec(pos, MulVec(inwardNormal, 2.0 * signedDistance));
                    double normalSpeed = DotVec(velocity, inwardNormal);
                    velocity = SubVec(velocity, MulVec(inwardNormal, 2.0 * normalSpeed));
                    reflected = true;
                }
            }
            if (!reflected) break;
        }

        pShot->param_d[0] = pos.x;
        pShot->param_d[1] = pos.y;
        pShot->param_d[2] = velocity.x;
        pShot->param_d[3] = velocity.y;
    }

    static void UpdatePattern(sEnemyShotSet* pSet)
    {
        if (pSet->count == 0) {
            BuildPattern(pSet);
        }

        // 格子全体をゆっくり平行移動させながら、一定速度で回転させる。
        double t = (double)pSet->count;
        double rotation = t * 0.0075;
        double moveX = 42.0 * sin(t * 0.010);
        double moveY = 34.0 * sin(t * 0.008 + 1.1);
        double cs = cos(rotation);
        double sn = sin(rotation);

        sEnemyShot* pShot = pSet->pEnemyShotHead->next;
        while (pShot != pSet->pEnemyShotHead) {
            int motionType = pShot->param_i[0];
            double localX = 0.0;
            double localY = 0.0;
            double localAngle = 0.0;

            if (motionType == SHOT_DIAMOND) {
                localX = pShot->param_d[0];
                localY = pShot->param_d[1];
                localAngle = pShot->param_d[2];
            }
            else if (motionType == SHOT_EDGE_OVAL) {
                double distance = pShot->param_d[9] + pShot->param_d[10];
                double length = pShot->param_d[8];
                const double endMargin = 16.0;
                const double minDistance = endMargin;
                const double maxDistance = length - endMargin;

                if (distance < minDistance) {
                    distance = minDistance + (minDistance - distance);
                    pShot->param_d[10] = fabs(pShot->param_d[10]);
                }
                else if (distance > maxDistance) {
                    distance = maxDistance - (distance - maxDistance);
                    pShot->param_d[10] = -fabs(pShot->param_d[10]);
                }
                pShot->param_d[9] = distance;

                localX = pShot->param_d[4] + pShot->param_d[6] * distance;
                localY = pShot->param_d[5] + pShot->param_d[7] * distance;
                localAngle = pShot->param_d[11];
            }
            else if (motionType == SHOT_REFLECTING_BALL) {
                pShot->param_d[0] += pShot->param_d[2];
                pShot->param_d[1] += pShot->param_d[3];
                ReflectBallInsideTriangle(pShot);
                localX = pShot->param_d[0];
                localY = pShot->param_d[1];
                localAngle = 0.0;
            }

            pShot->x = 240.0 + moveX + localX * cs - localY * sn;
            pShot->y = 240.0 + moveY + localX * sn + localY * cs;
            pShot->muki = rotation + localAngle;

            pShot = pShot->next;
        }
    }

} // namespace

// 敵本体の弾幕パターン
void EnemyPat_GenkoTenkyoku_ChatGPT()
{
    if (count == 1) {
        enemy.x = 240.0;
        enemy.y = 40.0;
        enemy.maxHp = enemy.hp = 200;
        player.y -= 20;

        if (CheckSoundMem(sound_enemyShot_extreme)) {
            StopSoundMem(sound_enemyShot_extreme);
        }
        PlaySoundMem(sound_enemyShot_extreme, DX_PLAYTYPE_BACK);

        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = UpdatePattern;
        pEnemyShotSet->x = 240.0;
        pEnemyShotSet->y = 240.0;

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }
    else {
        enemy.x = 240.0 + 42.0 * sin(count * 0.004);
        enemy.y = 40.0 + 8.0 * sin(count * 0.006);
    }
}
