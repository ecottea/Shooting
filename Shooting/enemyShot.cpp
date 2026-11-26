#include "DxLib.h"
#include "gv.h"
#include "enemyShot.h"
#include "imgSoundLoad.h"
#include "stateManager.h"
#include "player.h"
#include "tasController.h"
#include "gameScreen.h"


void enemyShotControl(){
	sEnemyShotSet *pEnemyShotSet;
	
	pEnemyShotSet = enemyShotSetHead.next;
	while(pEnemyShotSet != &enemyShotSetHead){
		sEnemyShotSet* pNext = pEnemyShotSet->next;

		pEnemyShotSet->patternFunc(pEnemyShotSet);

		pEnemyShotSet = pNext;
	}
}

void enemyShotCalc()
{
	sEnemyShotSet *pEnemyShotSet, *pNextEnemyShotSet;
	sEnemyShot *pEnemyShot, *pNextEnemyShot;

	pEnemyShotSet = enemyShotSetHead.next;
	while(pEnemyShotSet != &enemyShotSetHead){
		pEnemyShotSet->count++;
		
		pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
		while(pEnemyShot != pEnemyShotSet->pEnemyShotHead){
			pEnemyShot->count++;
			
			pNextEnemyShot = pEnemyShot->next;

			if (pEnemyShot->x < -pEnemyShot->margin || pEnemyShot->x > 480.0 + pEnemyShot->margin //画面外の弾は削除
				|| pEnemyShot->y < -pEnemyShot->margin || pEnemyShot->y > 480.0 + pEnemyShot->margin) {
				pEnemyShot->prev->next = pEnemyShot->next;
				pEnemyShot->next->prev = pEnemyShot->prev;
				delete pEnemyShot;
			}
			
			pEnemyShot = pNextEnemyShot;
		}
		
		pNextEnemyShotSet = pEnemyShotSet->next;
		
		if(pEnemyShotSet->pEnemyShotHead->next==pEnemyShotSet->pEnemyShotHead && pEnemyShotSet->count > pEnemyShotSet->alive){ //空のセットは削除
			delete pEnemyShotSet->pEnemyShotHead;
			
			pEnemyShotSet->prev->next = pEnemyShotSet->next;
			pEnemyShotSet->next->prev = pEnemyShotSet->prev;
			delete pEnemyShotSet;
		}
		
		pEnemyShotSet = pNextEnemyShotSet;
	}
}

void enemyShotDisp()
{
	// TASモードの場合、あらかじめブレンドモードと色を設定しておく
	unsigned int tasColor = 0;
	if (g_isTasMode) {
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 196);
		tasColor = GetColor(255, 255, 255);
	}

	sEnemyShotSet* pEnemyShotSet = enemyShotSetHead.next;
	while (pEnemyShotSet != &enemyShotSetHead) {
		sEnemyShot* pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
		while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {

			int type = imageData[pEnemyShot->kind].type;

			if (g_isTasMode) {
				// ==========================================
				// TASモード：敵弾画像の代わりに当たり判定を描画
				// ==========================================
				double rx = imageData[pEnemyShot->kind].radiusX;
				double ry = imageData[pEnemyShot->kind].radiusY;

				// 実際の判定領域（自機半径加算）で描きたい場合はこちら
				// rx += imageData[img_player].radiusX;
				// ry += imageData[img_player].radiusY;

				if (type == 0) {
					// 回転しない楕円弾
					DrawOval(GAME_AREA_X + (int)pEnemyShot->x, (int)pEnemyShot->y,
						(int)rx, (int)ry, tasColor, TRUE);
				}
				else if (type == 1) {
					// 回転する楕円弾：三角形を敷き詰めて近似描画
					int cx = (int)pEnemyShot->x;
					int cy = (int)pEnemyShot->y;
					double muki = pEnemyShot->muki;

					const int DIV = 32;
					double c = cos(muki);
					double s = sin(muki);

					for (int i = 0; i < DIV; i++) {
						double a1 = DX_PI * 2.0 * i / DIV;
						double a2 = DX_PI * 2.0 * (i + 1) / DIV;

						double lx1 = rx * cos(a1);
						double ly1 = ry * sin(a1);
						double lx2 = rx * cos(a2);
						double ly2 = ry * sin(a2);

						int px1 = cx + (int)(lx1 * c - ly1 * s);
						int py1 = cy + (int)(lx1 * s + ly1 * c);
						int px2 = cx + (int)(lx2 * c - ly2 * s);
						int py2 = cy + (int)(lx2 * s + ly2 * c);

						DrawTriangle(GAME_AREA_X + cx, cy,
							GAME_AREA_X + px1, py1,
							GAME_AREA_X + px2, py2,
							tasColor, TRUE);
					}
				}
				else if (type == 2) {
					// ==========================================
					// 矩形弾：4隅を muki で回転し、三角形2枚で塗りつぶす
					// ==========================================
					int cx = (int)pEnemyShot->x;
					int cy = (int)pEnemyShot->y;
					double c = cos(pEnemyShot->muki);
					double s = sin(pEnemyShot->muki);

					// ローカル座標系での4隅（左上→右上→右下→左下）
					double lx[4] = { -rx,  rx, rx, -rx };
					double ly[4] = { -ry, -ry, ry,  ry };

					int px[4], py[4];
					for (int i = 0; i < 4; i++) {
						px[i] = cx + (int)(lx[i] * c - ly[i] * s);
						py[i] = cy + (int)(lx[i] * s + ly[i] * c);
					}

					DrawTriangle(GAME_AREA_X + px[0], py[0],
						GAME_AREA_X + px[1], py[1],
						GAME_AREA_X + px[2], py[2],
						tasColor, TRUE);
					DrawTriangle(GAME_AREA_X + px[0], py[0],
						GAME_AREA_X + px[2], py[2],
						GAME_AREA_X + px[3], py[3],
						tasColor, TRUE);
				}
			}
			else {
				// ==========================================
				// 通常モード：従来通りの画像描画
				// （type==1 と type==2 は muki で回転、type==0 は回転なし）
				// ==========================================
				double angle = (type == 0) ? 0.0 : pEnemyShot->muki;
				DrawRotaGraph(GAME_AREA_X + (int)pEnemyShot->x, (int)pEnemyShot->y,
					imageData[pEnemyShot->kind].mag, angle,
					imageData[pEnemyShot->kind].handle, TRUE, FALSE);
			}

			pEnemyShot = pEnemyShot->next;
		}

		pEnemyShotSet = pEnemyShotSet->next;
	}

	// 描画が終わったらブレンドモードを元に戻す
	if (g_isTasMode) {
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	}
}

void enemyShotHit()
{
	sEnemyShotSet* pEnemyShotSet = enemyShotSetHead.next;
	while (pEnemyShotSet != &enemyShotSetHead) {
		sEnemyShot* pEnemyShot = pEnemyShotSet->pEnemyShotHead->next;
		while (pEnemyShot != pEnemyShotSet->pEnemyShotHead) {
			// プレイヤーとの相対座標
			double dx = player.x - pEnemyShot->x;
			double dy = player.y - pEnemyShot->y;

			int type = imageData[pEnemyShot->kind].type;

			// 回転する弾（楕円・矩形）は逆回転してローカル座標系に変換
			if (type == 1 || type == 2) {
				double c = cos(-pEnemyShot->muki);
				double s = sin(-pEnemyShot->muki);
				double lx = dx * c - dy * s;
				double ly = dx * s + dy * c;
				dx = lx;
				dy = ly;
			}

			bool isHit = false;

			if (type == 2) {
				// ==========================================
				// 矩形弾：円（プレイヤー）と矩形（弾）の厳密な当たり判定
				// ==========================================
				// 矩形の半辺（ローカル座標系）
				double hx = imageData[pEnemyShot->kind].radiusX;
				double hy = imageData[pEnemyShot->kind].radiusY;

				// プレイヤーは円として扱う（radiusX == radiusY を想定）
				double pr = imageData[img_player].radiusX;

				// プレイヤー中心に最も近い矩形上の点（各軸を [-h, h] にクランプ）
				double cx = dx < -hx ? -hx : (dx > hx ? hx : dx);
				double cy = dy < -hy ? -hy : (dy > hy ? hy : dy);

				// 最近接点とプレイヤー中心との距離の二乗
				double ex = dx - cx;
				double ey = dy - cy;
				double dist2 = ex * ex + ey * ey;

				if (dist2 < pr * pr) {
					isHit = true;
				}
			}
			else {
				// ==========================================
				// 楕円弾：従来通り（半径を加算した楕円で近似判定）
				// ==========================================
				double rx = imageData[pEnemyShot->kind].radiusX + imageData[img_player].radiusX;
				double ry = imageData[pEnemyShot->kind].radiusY + imageData[img_player].radiusY;

				if ((dx * dx) / (rx * rx) + (dy * dy) / (ry * ry) < 1.0) {
					isHit = true;
				}
			}

			if (isHit) {
				if (CheckSoundMem(sound_playerDestroyed)) StopSoundMem(sound_playerDestroyed);
				PlaySoundMem(sound_playerDestroyed, DX_PLAYTYPE_BACK);

				if (!isMuteki) {
					StateManager::ChangeState(Joutai::Lose);
				}
			}

			pEnemyShot = pEnemyShot->next;
		}
		pEnemyShotSet = pEnemyShotSet->next;
	}
}
