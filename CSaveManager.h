#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <sstream>

struct SaveEntry {
    int         playCount = 0;
    std::string playerName;
    int         level = 0;
    int         score = 0;
    std::string savedAt;
    std::string saveFileName;
};

class CSaveManager {
    std::vector<SaveEntry> mEntries;
    std::string mIndexPath;
    std::string mSaveDir;
public:
    CSaveManager();
    CSaveManager(const std::string& indexPath, const std::string& saveDir);
    void loadIndex();
    bool saveIndex() const;
    std::string createSaveFileName() const;
    std::string getSavePath(const std::string& saveFileName) const;
    bool commitSave(SaveEntry entry);
    std::string selectAndGetPath(const std::string& playerName);
    std::vector<SaveEntry> getByPlayer(const std::string& name) const;
    int displaySaveList(const std::string& playerName);
};
