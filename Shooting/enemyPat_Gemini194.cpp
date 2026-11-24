#include "DxLib.h"
#include "gv.h"
#include "imgSoundLoad.h"
#include <cmath>

namespace {

    // 弾幕内で使う弾の役割識別子（sEnemyShot::param_i[0]）
    enum ShotRole {
        ROLE_HEAD = 0, // 雫の丸い先端（大・中玉）
        ROLE_TAIL = 1, // 雫の尻尾（衝撃トリガー対象）
        ROLE_SHARD = 2, // 粉砕時に外向きへ弾けるガラス片（菱形弾・銃弾）
        ROLE_ECHO = 3  // 粉砕後の残響・ガラス粉（減速して漂う小玉）
    };

    // 画面範囲の定数（480x480）
    constexpr double FIELD_W = 480.0;
    constexpr double FIELD_H = 480.0;

    // 効果音再生ヘルパー（連打時の音割れ・重なりを抑制）
    void PlaySeSafe(int soundHandle) {
        if (CheckSoundMem(soundHandle)) {
            StopSoundMem(soundHandle);
        }
        PlaySoundMem(soundHandle, DX_PLAYTYPE_BACK);
    }

    // 双方向リストから単一の sEnemyShot を切り離して解放する
    void RemoveAndDeleteShot(sEnemyShotSet* pSet, sEnemyShot* pTarget) {
        if (!pSet || !pTarget || pTarget == pSet->pEnemyShotHead) return;
        pTarget->prev->next = pTarget->next;
        pTarget->next->prev = pTarget->prev;
        delete pTarget;
    }

    // 双方向リストの末尾に sEnemyShot を追加する
    void AppendShot(sEnemyShotSet* pSet, sEnemyShot* pShot) {
        pShot->prev = pSet->pEnemyShotHead->prev;
        pShot->next = pSet->pEnemyShotHead;
        pSet->pEnemyShotHead->prev->next = pShot;
        pSet->pEnemyShotHead->prev = pShot;
    }

    // 自機弾と尻尾弾の接近判定（尻尾への接触トリガー）
    bool IsPlayerShotNearTail(const sEnemyShotSet* pSet) {
        constexpr double HIT_RADIUS_SQ = 18.0 * 18.0;
        const sEnemyShot* pHead = pSet->pEnemyShotHead;
        for (const sEnemyShot* pShot = pHead->next; pShot != pHead; pShot = pShot->next) {
            if (pShot->param_i[0] != ROLE_TAIL) continue;

            for (const sPlayerShot* pPs = playerShotHead.next; pPs != &playerShotHead; pPs = pPs->next) {
                double dx = pPs->x - pShot->x;
                double dy = pPs->y - pShot->y;
                if (dx * dx + dy * dy <= HIT_RADIUS_SQ) {
                    return true;
                }
            }
        }
        return false;
    }

    // 雫ユニットが粉砕したときのガラス片＆残響生成
    void ShatterTearUnit(sEnemyShotSet* pSet) {
        const int colorIdx = pSet->param_i[1];
        const int shardColor = (colorIdx == 3) ? 6 : 3; // シアン基調なら白ガラス、別色ならシアンガラスを混ぜる

        // 現在の頭部位置と進行方向を基準に、元の雫の輪郭から外向きに弾けるベクトルを作る
        double centerX = pSet->x;
        double centerY = pSet->y;
        double baseAngle = pSet->muki;

        const sEnemyShot* pHeadNode = pSet->pEnemyShotHead;
        for (const sEnemyShot* pShot = pHeadNode->next; pShot != pHeadNode; pShot = pShot->next) {
            if (pShot->param_i[0] == ROLE_HEAD) {
                centerX = pShot->x;
                centerY = pShot->y;
                baseAngle = pShot->muki;
                break;
            }
        }

        // 既存の頭部・尻尾弾をすべて除去
        sEnemyShot* pCur = pHeadNode->next;
        while (pCur != pHeadNode) {
            sEnemyShot* pNext = pCur->next;
            if (pCur->param_i[0] == ROLE_HEAD || pCur->param_i[0] == ROLE_TAIL) {
                RemoveAndDeleteShot(pSet, pCur);
            }
            pCur = pNext;
        }

        // 1. ガラス片（菱形弾・銃弾）：雫の進行方向＋外向き放射成分を持たせて飛散
        const int shardCount = 14;
        for (int i = 0; i < shardCount; ++i) {
            // -135度〜+135度の扇形＋前方への勢いを組み合わせ、輪郭から弾けるように配置
            double ratio = (shardCount > 1) ? (static_cast<double>(i) / (shardCount - 1)) : 0.5;
            double spread = (ratio - 0.5) * (DX_PI * 1.45); // 約 -130.5° 〜 +130.5°
            double jitter = (static_cast<double>(GetRand(20)) - 10.0) / 180.0 * DX_PI;

            sEnemyShot* pShard = new sEnemyShot;
            pShard->x = centerX + cos(baseAngle + spread) * 6.0;
            pShard->y = centerY + sin(baseAngle + spread) * 6.0;
            pShard->muki = baseAngle + spread * 0.75 + jitter;
            pShard->speed = 2.2 + static_cast<double>(GetRand(180)) / 100.0; // 2.20 〜 4.00
            pShard->param_i[0] = ROLE_SHARD;

            // 菱形弾と銃弾を交互に織り交ぜて鋭いガラス片感を演出
            if (i % 3 == 0) {
                pShard->kind = img_enemyShotBullet[shardColor];
            }
            else {
                pShard->kind = img_enemyShotDiamond[(i % 2 == 0) ? colorIdx : 6];
            }

            AppendShot(pSet, pShard);
        }

        // 2. 残響（小さな粒弾）：一瞬減速してから漂うガラス粉・光の余韻
        const int echoCount = 6;
        for (int i = 0; i < echoCount; ++i) {
            double angle = (DX_PI * 2.0 * i) / echoCount + static_cast<double>(GetRand(30)) / 100.0;
            sEnemyShot* pEcho = new sEnemyShot;
            pEcho->x = centerX;
            pEcho->y = centerY;
            pEcho->muki = angle;
            pEcho->speed = 1.6 + static_cast<double>(GetRand(80)) / 100.0; // 初速はやや速め→すぐ減速
            pEcho->param_i[0] = ROLE_ECHO;
            pEcho->param_i[1] = 18; // 減速フェーズの残りフレーム数
            pEcho->kind = img_enemyShotSmallBall[shardColor];

            AppendShot(pSet, pEcho);
        }

        // 粉砕完了フラグ
        pSet->param_i[2] = 1;
        PlaySeSafe((colorIdx % 2 == 0) ? sound_enemyShot_heavy : sound_enemyShot_extreme);
    }

    // 弾幕1ユニット（1粒のプリンス・ルパートの涙）の更新処理
    void ShotPrinceRupertTear(sEnemyShotSet* pEnemyShotSet) {
        const int colorIdx = pEnemyShotSet->param_i[1];
        const int tailCount = 9; // 尻尾を構成する小弾の数

        // 初期生成（pEnemyShotSet->count == 0）
        if (pEnemyShotSet->count == 0) {
            PlaySeSafe(sound_enemyShot_medium);

            const double startX = pEnemyShotSet->x;
            const double startY = pEnemyShotSet->y;
            const double dir = pEnemyShotSet->muki;
            const double headSpeed = pEnemyShotSet->param_d[0];
            const double curveRate = pEnemyShotSet->param_d[1];

            // 1. 雫の頭部（丸い先端）
            sEnemyShot* pHeadShot = new sEnemyShot;
            pHeadShot->x = startX;
            pHeadShot->y = startY;
            pHeadShot->muki = dir;
            pHeadShot->speed = headSpeed;
            pHeadShot->param_i[0] = ROLE_HEAD;
            pHeadShot->kind = img_enemyShotMediumBall[colorIdx];
            AppendShot(pEnemyShotSet, pHeadShot);

            // 2. 雫の尻尾（進行方向と逆側へ連ねて細くすぼめる）
            // 頭部に近いほど間隔を少し広げ、尾の先端へ向かって密に並べる
            double accumulatedDist = 11.0;
            for (int i = 1; i <= tailCount; ++i) {
                double stepGap = 9.5 - (static_cast<double>(i - 1) * 0.45);
                if (stepGap < 5.5) stepGap = 5.5;
                accumulatedDist += stepGap;

                // 緩やかなカーブに合わせて尻尾もわずかにしならせる
                double tailAngle = dir - curveRate * (accumulatedDist * 0.045);

                sEnemyShot* pTailShot = new sEnemyShot;
                pTailShot->x = startX - cos(tailAngle) * accumulatedDist;
                pTailShot->y = startY - sin(tailAngle) * accumulatedDist;
                pTailShot->muki = tailAngle;
                pTailShot->speed = headSpeed;
                pTailShot->param_i[0] = ROLE_TAIL;
                pTailShot->param_i[1] = i; // 尻尾の何番目か（1が頭部側、tailCountが先端側）
                pTailShot->kind = img_enemyShotSmallBall[(i % 3 == 0) ? 6 : colorIdx];
                AppendShot(pEnemyShotSet, pTailShot);
            }

            // 粉砕予定フレーム（42〜58フレームの間で雫ごとに少しズラす）
            pEnemyShotSet->param_i[2] = 0; // 0: 未粉砕, 1: 粉砕済み
            pEnemyShotSet->param_i[3] = 42 + GetRand(16)+60;
        }

        // 未粉砕フェーズ：雫の形状を維持しながら移動し、尻尾への衝撃または時間経過で粉砕
        if (pEnemyShotSet->param_i[2] == 0) {
            const double curveRate = pEnemyShotSet->param_d[1];
            const int shatterFrame = pEnemyShotSet->param_i[3];

            // 粉砕トリガー判定（自機弾が尻尾に近づく、または設定フレーム到達）
            bool shouldShatter = (pEnemyShotSet->count >= shatterFrame) || IsPlayerShotNearTail(pEnemyShotSet);

            // 破裂直前（残り6フレーム）は尻尾側から白弾へ点滅させて予兆を出す
            bool isPreShatterWarning = (!shouldShatter) && (pEnemyShotSet->count >= shatterFrame - 6);

            sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
            while (pShot != pEnemyShotSet->pEnemyShotHead) {
                if (pShot->param_i[0] == ROLE_HEAD) {
                    pShot->muki += curveRate;
                    pShot->x += pShot->speed * cos(pShot->muki);
                    pShot->y += pShot->speed * sin(pShot->muki);
                    pEnemyShotSet->x = pShot->x;
                    pEnemyShotSet->y = pShot->y;
                    pEnemyShotSet->muki = pShot->muki;
                }
                else if (pShot->param_i[0] == ROLE_TAIL) {
                    int idxFromHead = pShot->param_i[1];
                    pShot->muki += curveRate * 0.92;
                    pShot->x += pShot->speed * cos(pShot->muki);
                    pShot->y += pShot->speed * sin(pShot->muki);

                    if (isPreShatterWarning && ((pEnemyShotSet->count + idxFromHead) % 2 == 0)) {
                        pShot->kind = img_enemyShotSmallBall[6];
                    }
                }
                pShot = pShot->next;
            }

            if (shouldShatter) {
                ShatterTearUnit(pEnemyShotSet);
            }
        }

        // 粉砕後のガラス片・残響の移動更新
        sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
        while (pShot != pEnemyShotSet->pEnemyShotHead) {
            if (pShot->param_i[0] == ROLE_SHARD) {
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            else if (pShot->param_i[0] == ROLE_ECHO) {
                // 一瞬減速してから漂う残響表現
                if (pShot->param_i[1] > 0) {
                    pShot->speed *= 0.91;
                    pShot->param_i[1] -= 1;
                }
                else if (pShot->speed < 0.65) {
                    pShot->speed += 0.02;
                }
                pShot->x += pShot->speed * cos(pShot->muki);
                pShot->y += pShot->speed * sin(pShot->muki);
            }
            pShot = pShot->next;
        }
    }

} // namespace

// 敵本体のパターン
void EnemyPat_PrinceRupertsDrop_Gemini() {
    static int moveDir = 1;
    static int waveIndex = 0;

    if (count == 1) {
        enemy.x = FIELD_W * 0.5;
        enemy.y = 68.0;
        enemy.maxHp = enemy.hp = 200; // 固定
        moveDir = 1;
        waveIndex = 0;
    }
    else {
        // 画面上部で滑らかに左右往復
        enemy.x += 1.05 * static_cast<double>(moveDir);
        if (enemy.x < 100.0) {
            enemy.x = 100.0;
            moveDir = 1;
        }
        else if (enemy.x > FIELD_W - 100.0) {
            enemy.x = FIELD_W - 100.0;
            moveDir = -1;
        }
    }

    // 一定間隔で「プリンス・ルパートの涙」を1〜2粒ずつ送り込む
    if (count % 42 == 1) {
        const int palette[] = { 3, 4, 3, 6 }; // シアン / 青 / シアン / 白
        const int colorIdx = palette[waveIndex % 4];

        // 1粒目：自機方向へわずかにカーブしながら飛ぶ雫
        {
            sEnemyShotSet* pSet = new sEnemyShotSet;
            pSet->count = 0;
            pSet->patternFunc = ShotPrinceRupertTear;
            pSet->x = enemy.x;
            pSet->y = enemy.y + 12.0;

            double aimAngle = atan2(player.y - pSet->y, player.x - pSet->x);
            double spreadAngle = (static_cast<double>(GetRand(30)) - 15.0) / 180.0 * DX_PI;
            pSet->muki = aimAngle + spreadAngle;
            pSet->kind = colorIdx;
            pSet->param_i[1] = colorIdx;
            pSet->param_d[0] = 3.1 + static_cast<double>(GetRand(50)) / 100.0; // 雫の速さ：3.10〜3.60
            pSet->param_d[1] = ((waveIndex % 2 == 0) ? 1.0 : -1.0) * 0.0045;    // 緩やかなカーブ

            pSet->pEnemyShotHead = new sEnemyShot;
            pSet->pEnemyShotHead->prev = pSet->pEnemyShotHead;
            pSet->pEnemyShotHead->next = pSet->pEnemyShotHead;

            pSet->prev = enemyShotSetHead.prev;
            pSet->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet;
            enemyShotSetHead.prev = pSet;
        }

        // 2粒目（偶数ウェーブ時）：画面端側へ斜めに流す交差雫
        if (waveIndex % 2 == 1) {
            sEnemyShotSet* pSet2 = new sEnemyShotSet;
            pSet2->count = 0;
            pSet2->patternFunc = ShotPrinceRupertTear;
            pSet2->x = (enemy.x < FIELD_W * 0.5) ? (FIELD_W - 70.0) : 70.0;
            pSet2->y = 54.0;

            double targetX = (pSet2->x > FIELD_W * 0.5) ? 140.0 : (FIELD_W - 140.0);
            double targetY = FIELD_H * 0.65;
            pSet2->muki = atan2(targetY - pSet2->y, targetX - pSet2->x);
            pSet2->kind = 6;
            pSet2->param_i[1] = 6; // 白の涙
            pSet2->param_d[0] = 2.85;
            pSet2->param_d[1] = (pSet2->x > FIELD_W * 0.5) ? -0.0035 : 0.0035;

            pSet2->pEnemyShotHead = new sEnemyShot;
            pSet2->pEnemyShotHead->prev = pSet2->pEnemyShotHead;
            pSet2->pEnemyShotHead->next = pSet2->pEnemyShotHead;

            pSet2->prev = enemyShotSetHead.prev;
            pSet2->next = &enemyShotSetHead;
            enemyShotSetHead.prev->next = pSet2;
            enemyShotSetHead.prev = pSet2;
        }

        waveIndex += 1;
    }
}