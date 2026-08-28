#include "CSaveManager.h"
#include "Utils.h"
#include <cctype>
#include <cstdio>
#include <limits>
using namespace std;

namespace {
bool parseNonNegativeInt(const string& text, int& value) {
    if (text.empty() || text.size() > 10) return false;
    long long parsed = 0;
    for (unsigned char ch : text) {
        if (!isdigit(ch)) return false;
        parsed = parsed * 10 + (ch - '0');
        if (parsed > (numeric_limits<int>::max)()) return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

vector<string> splitFields(const string& line) {
    vector<string> fields;
    size_t start = 0;
    while (true) {
        size_t separator = line.find('|', start);
        fields.push_back(line.substr(start, separator - start));
        if (separator == string::npos) return fields;
        start = separator + 1;
    }
}

bool isPrintableName(const string& name) {
    if (name.empty() || name.size() > 20 || name.find('|') != string::npos) return false;
    return all_of(name.begin(), name.end(), [](unsigned char ch) {
        return ch >= 32 && ch <= 126;
    });
}

bool isSafeSaveFileName(const string& fileName) {
    if (fileName.empty() || fileName.size() > 120 || fileName.find("..") != string::npos ||
        fileName.find_first_of("\\/:") != string::npos) return false;
    return all_of(fileName.begin(), fileName.end(), [](unsigned char ch) {
        return isalnum(ch) || ch == '_' || ch == '-' || ch == '.' || ch == ' ';
    });
}

bool saveFileExists(const string& path) {
    DWORD attributes = GetFileAttributesA(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

string makeTimestamp() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char buffer[24] = {};
    snprintf(buffer, sizeof(buffer), "%04u%02u%02u-%02u%02u%02u-%03u",
             now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
             now.wSecond, now.wMilliseconds);
    return buffer;
}

bool isValidEntry(const SaveEntry& entry) {
    return entry.playCount >= 1 && entry.level >= 1 && entry.level <= MAX_LEVEL &&
           entry.score >= 0 && entry.score <= MAX_LEVEL * MAX_SCORE_PER_LEVEL &&
           isPrintableName(entry.playerName) && isSafeSaveFileName(entry.saveFileName);
}
}

CSaveManager::CSaveManager() {}
CSaveManager::CSaveManager(const string& indexPath, const string& saveDir)
    : mIndexPath(indexPath), mSaveDir(saveDir) {}

void CSaveManager::loadIndex() {
    mEntries.clear();
    ifstream f(mIndexPath);
    if (!f.is_open()) return;

    vector<SaveEntry> loaded;
    bool needsRewrite = false;
    string line;
    while (getline(f, line)) {
        if (line.empty()) continue;
        vector<string> fields = splitFields(line);
        SaveEntry entry;

        if (fields.size() == 5) {
            // Legacy index: play|name|level|score|fileName
            if (!parseNonNegativeInt(fields[0], entry.playCount) ||
                !parseNonNegativeInt(fields[2], entry.level) ||
                !parseNonNegativeInt(fields[3], entry.score)) {
                needsRewrite = true;
                continue;
            }
            entry.playerName = fields[1];
            entry.savedAt = "legacy";
            entry.saveFileName = fields[4];
            needsRewrite = true;
        } else if (fields.size() == 6) {
            // Current index: play|name|level|score|savedAt|fileName
            if (!parseNonNegativeInt(fields[0], entry.playCount) ||
                !parseNonNegativeInt(fields[2], entry.level) ||
                !parseNonNegativeInt(fields[3], entry.score)) {
                needsRewrite = true;
                continue;
            }
            entry.playerName = fields[1];
            entry.savedAt = fields[4];
            entry.saveFileName = fields[5];
        } else {
            needsRewrite = true;
            continue;
        }

        if (!isValidEntry(entry) || !saveFileExists(getSavePath(entry.saveFileName))) {
            needsRewrite = true;
            continue;
        }
        bool duplicate = any_of(loaded.begin(), loaded.end(), [&](const SaveEntry& existing) {
            return existing.saveFileName == entry.saveFileName;
        });
        if (duplicate) {
            needsRewrite = true;
            continue;
        }
        loaded.push_back(entry);
    }
    f.close();

    mEntries = move(loaded);
    if (needsRewrite) saveIndex();
}

bool CSaveManager::saveIndex() const {
    const string temporaryPath = mIndexPath + ".tmp";
    ofstream f(temporaryPath, ios::trunc);
    if (!f.is_open()) return false;

    for (const SaveEntry& entry : mEntries) {
        f << entry.playCount << '|' << entry.playerName << '|'
          << entry.level << '|' << entry.score << '|'
          << entry.savedAt << '|' << entry.saveFileName << '\n';
    }
    f.flush();
    const bool writeSucceeded = f.good();
    f.close();
    if (!writeSucceeded || !MoveFileExA(temporaryPath.c_str(), mIndexPath.c_str(),
                                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(temporaryPath.c_str());
        return false;
    }
    return true;
}

string CSaveManager::createSaveFileName() const {
    static unsigned long long sequence = 0;
    for (int attempt = 0; attempt < 1000; ++attempt) {
        const string fileName = "save_" + makeTimestamp() + "_" +
            to_string(++sequence) + ".dat";
        if (!saveFileExists(getSavePath(fileName))) return fileName;
        Sleep(1);
    }
    return "";
}

string CSaveManager::getSavePath(const string& saveFileName) const {
    return mSaveDir + saveFileName;
}

bool CSaveManager::commitSave(SaveEntry entry) {
    if (entry.savedAt.empty()) entry.savedAt = makeTimestamp();
    if (!isValidEntry(entry)) return false;

    vector<SaveEntry> previous = mEntries;
    mEntries.erase(remove_if(mEntries.begin(), mEntries.end(), [&](const SaveEntry& existing) {
        return existing.saveFileName == entry.saveFileName;
    }), mEntries.end());
    mEntries.push_back(entry);

    if (saveIndex()) return true;
    mEntries = move(previous);
    return false;
}

vector<SaveEntry> CSaveManager::getByPlayer(const string& name) const {
    vector<SaveEntry> result;
    for (const SaveEntry& entry : mEntries) {
        if (name.empty() || entry.playerName == name) result.push_back(entry);
    }
    sort(result.begin(), result.end(), [](const SaveEntry& left, const SaveEntry& right) {
        if (left.savedAt != right.savedAt) return left.savedAt > right.savedAt;
        return left.saveFileName > right.saveFileName;
    });
    return result;
}

int CSaveManager::displaySaveList(const string& playerName) {
    vector<SaveEntry> filtered = getByPlayer(playerName);

    auto drawEmpty = [&]() {
        FastClear();
        HideCursor();
        DrawScreenBorder();
        const int boxW = 60, boxH = 22;
        int boxX, boxY;
        CenterBox(boxW, boxH, boxX, boxY);
        DrawBox(boxX, boxY, boxW, boxH);

        GotoXY(boxX + 3, boxY + 2);
        SetColor(14); cout << "LOAD GAME"; ResetColor();
        GotoXY(boxX + 3, boxY + 5);
        SetColor(7); cout << "No valid saved games."; ResetColor();
        GotoXY(boxX + 3, boxY + boxH - 4);
        SetColor(10); cout << "[N] Want to start a new game?"; ResetColor();
        GotoXY(boxX + 3, boxY + boxH - 3);
        SetColor(7); cout << "[B] Back to menu"; ResetColor();
    };

    if (filtered.empty()) {
        drawEmpty();
        while (true) {
            int key = WaitKey();
            if (key == KEY_LAYOUT_CHANGED) {
                drawEmpty();
                continue;
            }
            key = toupper(key);
            if (key == 'B' || key == 27) return -1;
            if (key == 'N') return -2;
        }
    }

    constexpr int pageSize = 12;
    int selected = 0;
    int firstVisible = 0;

    auto drawList = [&]() {
        FastClear();
        HideCursor();
        DrawScreenBorder();
        const int boxW = 60, boxH = 22;
        int boxX, boxY;
        CenterBox(boxW, boxH, boxX, boxY);
        DrawBox(boxX, boxY, boxW, boxH);

        GotoXY(boxX + 3, boxY + 2);
        SetColor(14); cout << "LOAD GAME"; ResetColor();

        const int lastVisible = (std::min)(firstVisible + pageSize, static_cast<int>(filtered.size()));
        for (int i = firstVisible; i < lastVisible; ++i) {
            const SaveEntry& entry = filtered[i];
            GotoXY(boxX + 3, boxY + 5 + i - firstVisible);
            SetColor(i == selected ? 11 : 7);
            cout << (i == selected ? "> " : "  ") << (i + 1) << ". "
                 << entry.playerName << " - Lv " << entry.level
                 << " - " << entry.score << "p  ";
            ResetColor();
        }

        GotoXY(boxX + 3, boxY + boxH - 4);
        SetColor(7); cout << "Arrows + Enter to select (" << (selected + 1)
                           << "/" << filtered.size() << ")"; ResetColor();
        GotoXY(boxX + 3, boxY + boxH - 3);
        SetColor(7); cout << "[B] Back to menu"; ResetColor();
    };

    drawList();
    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            drawList();
            continue;
        }
        if (key == 224 || key == 0) {
            int arrow = _getch();
            if (arrow == 72 && selected > 0) --selected;
            if (arrow == 80 && selected + 1 < static_cast<int>(filtered.size())) ++selected;
            if (selected < firstVisible) firstVisible = selected;
            if (selected >= firstVisible + pageSize) firstVisible = selected - pageSize + 1;
            drawList();
        } else if (key == 13) {
            return selected;
        } else if (toupper(key) == 'B' || key == 27) {
            return -1;
        }
    }
}

string CSaveManager::selectAndGetPath(const string& playerName) {
    vector<SaveEntry> filtered = getByPlayer(playerName);
    int index = displaySaveList(playerName);
    if (index == -2) return "NEW:" + playerName;
    if (index >= 0 && index < static_cast<int>(filtered.size())) {
        return getSavePath(filtered[index].saveFileName);
    }
    return "";
}
