// fileOpenClose.cpp

#include "DxLib.h"
#include "gv.h"
#include "fileOpenClose.h"
#include "stageData.h"
#include "stateManager.h"
#include "recordController.h"
#include "tasController.h"
#include "tasAutoMaker.h"
#include "fps.h"
#include <fstream>
#include <string>
#include <cstring> 
#include "json.hpp"

using json = nlohmann::json;

// 既存のステージ記録を読み込み、現在定義されていないステージのデータも保持する
static json loadExistingStageJson(const char* filePath)
{
    json j = json::object();

    std::ifstream ifs(filePath);
    if (!ifs.is_open())
        return j;

    try
    {
        ifs >> j;
        if (!j.is_object())
            j = json::object();
    }
    catch (...)
    {
        // 読み込みに失敗した場合は空のオブジェクトから作成する
        j = json::object();
    }

    return j;
}

void fileOpen()
{
    // まず全ステージのベストタイムをデフォルト値（59999）で初期化
    for (int i = 0; i < stageDataSize; i++)
    {
        stageData[i].bestTime = 59999;
    }

    std::ifstream ifs("saveData/bestTime.json");
    if (!ifs.is_open())
        return;   // ファイルがなければデフォルト値のまま

    try
    {
        json j;
        ifs >> j;

        // JSONがオブジェクト（キー：ステージID, 値：ベストタイム）の場合のみ処理
        if (j.is_object())
        {
            for (auto it = j.begin(); it != j.end(); ++it)
            {
                std::string key = it.key();
                unsigned int value = it.value();

                // stageData から該当するステージIDを探す
                for (int i = 0; i < stageDataSize; i++)
                {
                    if (key == stageData[i].stageId)
                    {
                        stageData[i].bestTime = value;
                        break;
                    }
                }
            }
        }
        // 配列など想定外の形式は無視（全ステージデフォルト値のまま）
    }
    catch (...)
    {
        // パースエラー時もデフォルト値のまま
    }

    loadPlayCount();
    loadRecordConfig();
}

void fileClose()
{
    // 既存データを引き継いでから、現在存在するステージの記録だけを更新する
    json j = loadExistingStageJson("saveData/bestTime.json");

    for (int i = 0; i < stageDataSize; i++)
    {
        j[stageData[i].stageId] = stageData[i].bestTime;
    }

    std::ofstream ofs("saveData/bestTime.json");
    if (ofs.is_open())
    {
        ofs << j.dump(4);   // インデント付きで出力
    }

    savePlayCount();

    saveCursorPos();
}

// 追加する読み込み関数
void loadCursorPos()
{
    std::ifstream ifs("saveData/cursor.json");
    if (!ifs.is_open())
        return;   // ファイルがなければデフォルトのまま

    try
    {
        json j;
        ifs >> j;

        if (j.is_object())
        {
            if (j.contains("x")) cursor.x = j["x"];
            if (j.contains("y")) cursor.y = j["y"];
            if (j.contains("page")) cursor.page = j["page"];
        }
    }
    catch (...)
    {
        // 読み込みエラー時はデフォルト値のまま
    }
}

// 追加する保存関数
void saveCursorPos()
{
    json j;
    j["x"] = cursor.x;
    j["y"] = cursor.y;
    j["page"] = cursor.page;

    std::ofstream ofs("saveData/cursor.json");
    if (ofs.is_open())
    {
        ofs << j.dump(4);
    }
}

// ウィンドウ設定の読み込み
void loadWindowSettings()
{
    std::ifstream ifs("saveData/window.json");
    if (!ifs.is_open())
        return;

    try
    {
        json j;
        ifs >> j;
        if (j.is_object())
        {
            int x = j.value("x", -1);
            int y = j.value("y", -1);
            int w = j.value("w", 0);
            int h = j.value("h", 0);

            // ある程度の妥当性（最小サイズを確保）
            if (w >= 200 && h >= 200)
            {
                SetWindowSize(w, h);
            }

            if (x != -1 && y != -1)
            {
                // DXLib SetWindowPosition does not work on hidden windows.
                // Use Win32 SetWindowPos directly via GetMainWindowHandle().
                HWND hwnd = (HWND)GetMainWindowHandle();
                if (hwnd)
                {
                    ::SetWindowPos(hwnd, NULL, x, y, 0, 0,
                        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
                }
            }
        }
    }
    catch (...) {}
}

// ウィンドウ設定の保存
void saveWindowSettings()
{
    int x, y, w, h;

    // ウィンドウが生きているかチェック（失敗時は保存しない）
    GetWindowSize(&w, &h);
    GetWindowPosition(&x, &y);

    json j;
    j["x"] = x;
    j["y"] = y;
    j["w"] = w;
    j["h"] = h;

    std::ofstream ofs("saveData/window.json");
    if (ofs.is_open())
    {
        ofs << j.dump(4);
    }
}

void loadPlayCount()
{
    // デフォルトは0
    for (int i = 0; i < stageDataSize; i++)
        stageData[i].playCount = 0;

    std::ifstream ifs("saveData/playCount.json");
    if (!ifs.is_open()) return;

    try {
        json j;
        ifs >> j;
        if (j.is_object()) {
            for (auto it = j.begin(); it != j.end(); ++it) {
                std::string key = it.key();
                unsigned int value = it.value();
                for (int i = 0; i < stageDataSize; i++) {
                    if (key == stageData[i].stageId) {
                        stageData[i].playCount = value;
                        break;
                    }
                }
            }
        }
    }
    catch (...) {}
}

void savePlayCount()
{
    // 既存データを引き継いでから、現在存在するステージのプレイ回数だけを更新する
    json j = loadExistingStageJson("saveData/playCount.json");
    for (int i = 0; i < stageDataSize; i++)
        j[stageData[i].stageId] = stageData[i].playCount;

    std::ofstream ofs("saveData/playCount.json");
    if (ofs.is_open())
        ofs << j.dump(4);
}

// 録画設定の読み込み
void loadRecordConfig()
{
    // デフォルト値
    recordingMode = true;
    std::strncpy(recordingStageTitle, "DeepSeek75", sizeof(recordingStageTitle) - 1);
    recordingStageTitle[sizeof(recordingStageTitle) - 1] = '\0';
    replayLoopCount = 8;
    is_tate = false;

    std::ifstream ifs("saveData/recordConfig.json");
    if (!ifs.is_open())
        return;

    try
    {
        json j;
        ifs >> j;

        if (j.is_object())
        {
            if (j.contains("recordingMode") && j["recordingMode"].is_boolean())
                recordingMode = j["recordingMode"].get<bool>();

            if (j.contains("recordingStageTitle") && j["recordingStageTitle"].is_string())
            {
                std::string s = j["recordingStageTitle"].get<std::string>();
                std::strncpy(recordingStageTitle, s.c_str(), sizeof(recordingStageTitle) - 1);
                recordingStageTitle[sizeof(recordingStageTitle) - 1] = '\0';
            }

            if (j.contains("replayLoopCount") && j["replayLoopCount"].is_number_integer())
                replayLoopCount = j["replayLoopCount"].get<int>();

            if (j.contains("is_tate") && j["is_tate"].is_boolean())
                is_tate = j["is_tate"].get<bool>();

            if (j.contains("g_isTasMode") && j["g_isTasMode"].is_boolean())
                g_isTasMode = j["g_isTasMode"].get<bool>();

            if (j.contains("frameDurationMs") && j["frameDurationMs"].is_number_integer())
                frameDurationMs = j["frameDurationMs"].get<int>();

            if (j.contains("rollbackFrames") && j["rollbackFrames"].is_number_integer())
                rollbackFrames = j["rollbackFrames"].get<int>();

            if (j.contains("g_isAutoTasMode") && j["g_isAutoTasMode"].is_boolean())
                g_isAutoTasMode = j["g_isAutoTasMode"].get<bool>();
        }
    }
    catch (...) {}
}
