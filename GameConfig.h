#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <iostream>
#include <fstream>
#include <thread>
#include <vector>
#include <conio.h>
#include <string>
#include <sstream>
#include <algorithm>
#include <iomanip>
#include <cerrno>
#include <direct.h>
#include <atomic>
#include <mutex>
#include <cmath>

// Playfield fills almost the whole console (small black margins all around).
// Width and height both grow; lanes scale with height for roomier graphics later.
inline const int MIN_SCREEN_WIDTH  = 100;
inline const int MIN_SCREEN_HEIGHT = 36;  // taller default than old 30

inline int SCREEN_WIDTH  = MIN_SCREEN_WIDTH;
inline int SCREEN_HEIGHT = MIN_SCREEN_HEIGHT;

// Game
inline const int MAX_LEVEL     = 5;
inline const int BASE_VEHICLE  = 2;
inline const int MAX_SCORE_PER_LEVEL = 10;
inline const int MAX_ATTEMPTS_PER_LEVEL = 10;
inline const int SAVE_FORMAT_VERSION = 2;

// Layout — recomputed by ApplyPlayfieldSize from original 80x30 proportions
inline int PLAYER_START_X = MIN_SCREEN_WIDTH / 2;
inline int PLAYER_START_Y = MIN_SCREEN_HEIGHT - 3;
inline int FINISH_Y       = 1;

inline int LANE_BIRD_Y  = 6;
inline int LANE_DINO_Y  = 11;
inline int LANE_CAR_Y   = 16;
inline int LANE_TRUCK_Y = 21;

// Apply playfield size and scale lanes (base layout = 30 rows).
// Lane order: finish → bird → dino → car → truck → player start.
inline void ApplyPlayfieldSize(int w, int h) {
    if (w < MIN_SCREEN_WIDTH)  w = MIN_SCREEN_WIDTH;
    if (h < MIN_SCREEN_HEIGHT) h = MIN_SCREEN_HEIGHT;

    SCREEN_WIDTH  = w;
    SCREEN_HEIGHT = h;

    // Scale from classic 30-row layout
    FINISH_Y      = (std::max)(1, h * 1 / 30);
    LANE_BIRD_Y   = (std::max)(FINISH_Y + 3, h * 5 / 30);
    LANE_DINO_Y   = (std::max)(LANE_BIRD_Y + 4, h * 9 / 30);
    LANE_CAR_Y    = (std::max)(LANE_DINO_Y + 4, h * 13 / 30);
    LANE_TRUCK_Y  = (std::max)(LANE_CAR_Y + 4, h * 17 / 30);

    // Keep truck lane above player start; expand lanes if height is large
    int maxLane = h - 6;
    if (LANE_TRUCK_Y > maxLane) {
        int top = FINISH_Y + 2;
        int span = (std::max)(12, maxLane - top);
        LANE_BIRD_Y  = top + span * 1 / 5;
        LANE_DINO_Y  = top + span * 2 / 5;
        LANE_CAR_Y   = top + span * 3 / 5;
        LANE_TRUCK_Y = top + span * 4 / 5;
    } else if (h > 40) {
        // Extra vertical room: spread lanes more evenly for taller graphics
        int top = FINISH_Y + 3;
        int bottom = h - 5;
        int span = bottom - top;
        LANE_BIRD_Y  = top + span * 1 / 6;
        LANE_DINO_Y  = top + span * 2 / 6;
        LANE_CAR_Y   = top + span * 3 / 6;
        LANE_TRUCK_Y = top + span * 4 / 6;
    }

    // Ensure at least 2 rows between consecutive lanes (room for lane borders ±1)
    if (LANE_DINO_Y  < LANE_BIRD_Y  + 3) LANE_DINO_Y  = LANE_BIRD_Y  + 3;
    if (LANE_CAR_Y   < LANE_DINO_Y  + 3) LANE_CAR_Y   = LANE_DINO_Y  + 3;
    if (LANE_TRUCK_Y < LANE_CAR_Y   + 3) LANE_TRUCK_Y = LANE_CAR_Y   + 3;

    PLAYER_START_X = w / 2;
    PLAYER_START_Y = h - 3;
    if (PLAYER_START_Y <= LANE_TRUCK_Y + 2)
        PLAYER_START_Y = (std::min)(h - 2, LANE_TRUCK_Y + 4);
}

// Data paths — resolved from the executable folder (see InitResourcePaths)
inline std::string DATA_DIR      = "data\\";
inline std::string PLAYERS_FILE  = "data\\players.txt";
inline std::string RECORDS_FILE  = "data\\records.txt";
inline std::string SAVES_DIR     = "data\\saves\\";
inline std::string SAVES_INDEX   = "data\\saves\\saves_index.txt";
inline std::string RULE_FILE     = "rule.txt";
inline std::string RESOURCE_ROOT = "";

inline bool FileExistsA(const std::string& path) {
    DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool DirExistsA(const std::string& path) {
    DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

inline std::string JoinPathA(const std::string& dir, const std::string& name) {
    if (dir.empty()) return name;
    const char last = dir.back();
    if (last == '\\' || last == '/') return dir + name;
    return dir + "\\" + name;
}

inline std::string WithSlashA(std::string dir) {
    if (dir.empty()) return dir;
    const char last = dir.back();
    if (last != '\\' && last != '/') dir += '\\';
    return dir;
}

inline std::string ParentDirA(std::string dir) {
    while (!dir.empty() && (dir.back() == '\\' || dir.back() == '/')) dir.pop_back();
    const size_t pos = dir.find_last_of("\\/");
    if (pos == std::string::npos) return "";
    return dir.substr(0, pos + 1);
}

inline std::string GetExecutableDirA() {
    char buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return "";
    std::string path(buf, n);
    const size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos) return "";
    return path.substr(0, pos + 1);
}

inline bool LooksLikeResourceRoot(const std::string& dir) {
    return DirExistsA(JoinPathA(dir, "data")) || DirExistsA(JoinPathA(dir, "data\\"));
}

inline void ApplyResourceRoot(const std::string& root) {
    RESOURCE_ROOT = WithSlashA(root);
    DATA_DIR      = JoinPathA(RESOURCE_ROOT, "data\\");
    PLAYERS_FILE  = JoinPathA(RESOURCE_ROOT, "data\\players.txt");
    RECORDS_FILE  = JoinPathA(RESOURCE_ROOT, "data\\records.txt");
    SAVES_DIR     = JoinPathA(RESOURCE_ROOT, "data\\saves\\");
    SAVES_INDEX   = JoinPathA(RESOURCE_ROOT, "data\\saves\\saves_index.txt");

    const std::string ruleHere = JoinPathA(RESOURCE_ROOT, "rule.txt");
    if (FileExistsA(ruleHere)) {
        RULE_FILE = ruleHere;
    } else {
        const std::string ruleParent = JoinPathA(ParentDirA(RESOURCE_ROOT), "rule.txt");
        RULE_FILE = FileExistsA(ruleParent) ? ruleParent : ruleHere;
    }
}

// Locate data/ and rule.txt from the exe folder, then parent folders.
// Also accepts a nested crossing-road-game\data layout used by the VS project.
inline void InitResourcePaths() {
    std::string start = GetExecutableDirA();
    if (start.empty()) start = ".\\";

    std::string dir = start;
    std::string found;
    for (int i = 0; i < 6 && !dir.empty(); ++i) {
        if (LooksLikeResourceRoot(dir)) {
            found = dir;
            break;
        }
        const std::string nested = JoinPathA(dir, "crossing-road-game");
        if (LooksLikeResourceRoot(nested)) {
            found = nested;
            break;
        }
        dir = ParentDirA(dir);
    }
    if (found.empty()) found = start;
    ApplyResourceRoot(found);
}

// Thread control (atomic for thread safety)
extern std::atomic<bool> IS_RUNNING;
extern std::mutex GAME_MUTEX;
