#pragma once

#include <vector>

constexpr double DX_PI_2 = DX_PI / 2;

constexpr int COL_VAR = 9;

// ---------- 画像管理用の構造体とグローバル変数 ----------
struct ImageData {
    int    handle = -1;
    double mag = 1.0;
    int    type = 0;
    double radiusX = 0.0;
    double radiusY = 0.0;
};
extern std::vector<ImageData> imageData;

// 画像ID
extern int img_player;
extern int img_playerShot;
extern int img_enemy;
extern int img_enemyDestroyed;
extern int img_enemy2;
extern int img_enemyDestroyed2;
extern int img_enemyShotSmallBall[COL_VAR];
extern int img_enemyShotMediumBall[COL_VAR];
extern int img_enemyShotLargeBall[COL_VAR];
extern int img_enemyShotBullet[COL_VAR];
extern int img_enemyShotScale[COL_VAR];
extern int img_enemyShotDiamond[COL_VAR];
extern int img_enemyShotMediumOval[COL_VAR];
extern int img_enemyShotLaser[COL_VAR];
extern int img_enemyShotCard[COL_VAR];

extern int sound_menuCursor;
extern int sound_enemyShot_light;
extern int sound_enemyShot_medium;
extern int sound_enemyShot_heavy;
extern int sound_enemyShot_extreme;
extern int sound_enemyShot_noize;
extern int sound_enemyCharge;
extern int sound_enemyDestroyed;
extern int sound_playerShotHit_default;
extern int sound_playerShotHit_bossLowHP;
extern int sound_playerDestroyed;

extern int bgm_menu;
extern int currentBGMHandle; 
extern int bgm_masterpiece;


void imgSoundLoad();
void loadStageBGM(int stageIndex);
void StopAndPlaySoundMem(int soundHandle);
