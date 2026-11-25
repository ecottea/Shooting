// enemyPat_sampleForAI.cpp

#include <cmath>

// 弾幕：神秘「ヤマトトーラス」
static void ShotYamatoTorus(sEnemyShotSet* pEnemyShotSet)
{
    if (pEnemyShotSet->count == 0) {
        // 符卡予告音
        StopAndPlaySoundMem(sound_enemyCharge);

        double R = 100.0*2; // トーラスの大半径（中心から管の中心までの距離）
        double r = 60.0+2;  // トーラスの小半径（管の太さ）
        int uDiv = 36;    // 大円の分割数
        int vDiv = 12;    // 小円の分割数

        for (int i = 0; i < uDiv; i++) {
            for (int j = 0; j < vDiv; j++) {
                double u = (DX_PI * 2.0 / uDiv) * i;
                double v = (DX_PI * 2.0 / vDiv) * j;

                sEnemyShot* pShot = new sEnemyShot;

                // 1. 3Dローカル座標を計算し、自由パラメータに保存
                pShot->param_d[0] = (R + r * cos(v)) * cos(u); // X
                pShot->param_d[1] = (R + r * cos(v)) * sin(u); // Y
                pShot->param_d[2] = r * sin(v);                // Z

                // 2. 色の決定（神秘枠なのでシアン(3)、青(4)、マゼンタ(5)、白(6)を基調）
                int baseColor = 3 + (j % 4);
                // GetRand(10) は 0~10 の11種類を返す。0,1,2 の3/11の確率で白に置き換えて輝きを出す
                if (GetRand(10) < 3) {
                    baseColor = 6;
                }
                pShot->param_i[0] = baseColor; // 色インデックスを保存

                // 初期種類は仮で中玉にしておく（毎フレームの投影計算で上書きされる）
                pShot->kind = img_enemyShotMediumBall[baseColor];
                pShot->margin = 240;

                // 3. リストに繋ぐ
                pShot->prev = pEnemyShotSet->pEnemyShotHead->prev;
                pShot->next = pEnemyShotSet->pEnemyShotHead;
                pEnemyShotSet->pEnemyShotHead->prev->next = pShot;
                pEnemyShotSet->pEnemyShotHead->prev = pShot;
            }
        }
    }

    // --- 毎フレームの更新処理 ---

    // 時間経過に応じた回転角度（複合回転で立体的なうねりを表現）
    double t = pEnemyShotSet->count * 0.015;
    double angleX = t * 1.2;
    double angleY = t * 0.8;

    // 回転行列の事前計算（パフォーマンス最適化）
    double cosY = cos(angleY);
    double sinY = sin(angleY);
    double cosX = cos(angleX);
    double sinX = sin(angleX);

    double f = 200.0;       // 焦点距離（カメラのズーム）
    double zOffset = 100.0; // カメラと原点の距離（分母が0になるのを防ぐ）

    sEnemyShot* pShot = pEnemyShotSet->pEnemyShotHead->next;
    while (pShot != pEnemyShotSet->pEnemyShotHead) {
        // 1. ローカル座標の取得
        double X = pShot->param_d[0];
        double Y = pShot->param_d[1];
        double Z = pShot->param_d[2];

        // 2. Y軸回転
        double X1 = X * cosY + Z * sinY;
        double Z1 = -X * sinY + Z * cosY;

        // 3. X軸回転
        double Y2 = Y * cosX - Z1 * sinX;
        double Z2 = Y * sinX + Z1 * cosX;

        // 4. 透視投影（3D → 2Dスクリーン座標変換）
        double perspective = f / (f + Z2 + zOffset);

        pShot->x = pEnemyShotSet->x + X1 * perspective;
        pShot->y = pEnemyShotSet->y + Y2 * perspective;

        // 5. 奥行きに応じた弾の大きさ変更（擬似3D表現のキモ）
        // perspective は約 0.55(奥) 〜 0.83(手前) の範囲で変動する
        int c = pShot->param_i[0];
        if (perspective > 0.75) {
            // 手前：大きく
            pShot->kind = img_enemyShotLargeBall[c];
        }
        else if (perspective > 0.65) {
            // 中距離：標準
            pShot->kind = img_enemyShotMediumBall[c];
        }
        else {
            // 奥：小さく
            pShot->kind = img_enemyShotSmallBall[c];
        }

        pShot = pShot->next;
    }
}

// 敵本体のパターン
void EnemyPat_YamatoTorras_Qwen() // AI が作成する場合、名前は void EnemyPat_YamatoTorras_Qwen() にすること。
{
    if (count == 1) {
        // ゲーム画面は 480x480
        enemy.x = 240.0;
        enemy.y = 60.0+100; // やや中央寄りに配置
        enemy.maxHp = enemy.hp = 150; // 200から変更しないこと
    }
    else {
        // 優雅な左右移動（サイン波）
        enemy.x = 240.0 + sin(count * 0.015) * 160.0;
        enemy.y = 60.0+100 + cos(count * 0.02) * 20.0;
    }

    // 60フレーム(1秒)後にヤマトトーラスを発動
    if (count == 60) {
        sEnemyShotSet* pEnemyShotSet = new sEnemyShotSet;
        pEnemyShotSet->count = 0;
        pEnemyShotSet->patternFunc = ShotYamatoTorus;
        pEnemyShotSet->x = enemy.x;
        pEnemyShotSet->y = enemy.y;
        pEnemyShotSet->muki = 0.0;
        pEnemyShotSet->kind = 0;
        pEnemyShotSet->alive = 600; // 10秒間(600フレーム)は存在を保証

        pEnemyShotSet->pEnemyShotHead = new sEnemyShot;
        pEnemyShotSet->pEnemyShotHead->prev = pEnemyShotSet->pEnemyShotHead;
        pEnemyShotSet->pEnemyShotHead->next = pEnemyShotSet->pEnemyShotHead;

        pEnemyShotSet->prev = enemyShotSetHead.prev;
        pEnemyShotSet->next = &enemyShotSetHead;
        enemyShotSetHead.prev->next = pEnemyShotSet;
        enemyShotSetHead.prev = pEnemyShotSet;
    }

    // 発動中、トーラスの中心座標を敵の現在位置に追従させる
    // (countインクリメントはメイン側で行われるため、ここでは座標同期のみ行う)
    if (count > 60 && count < 660) {
        sEnemyShotSet* pSet = enemyShotSetHead.next;
        while (pSet != &enemyShotSetHead) {
            if (pSet->patternFunc == ShotYamatoTorus) {
                pSet->x = enemy.x;
                pSet->y = enemy.y;
            }
            pSet = pSet->next;
        }
    }
}