#include "CGAME.h"
#include "Menu.h"
#include "CAccount.h"
#include "CRecordManager.h"
#include "CSaveManager.h"
#include "CSoundManager.h"
#include <cctype>
#include <cstring>
using namespace std;

std::atomic<bool> IS_RUNNING{true};
std::mutex GAME_MUTEX;

CGAME           cg;
CSoundManager   soundManager;
CRecordManager  recordManager;
CSaveManager    saveManager;
vector<CAccount> accounts;

void drawPausedHint() {
    const char* line1 = "GAME PAUSED";
    const char* line2 = "[L] Save  [R] Records  [P] Resume  [ESC] Quit";
    GotoXY(CenterX((int)strlen(line1)), SCREEN_HEIGHT / 2);
    SetColor(11); cout << line1; ResetColor();
    GotoXY(CenterX((int)strlen(line2)), SCREEN_HEIGHT / 2 + 1);
    SetColor(7); cout << line2; ResetColor();
}

void redrawPausedGame() {
    lock_guard<mutex> lock(GAME_MUTEX);
    cg.redrawAll();
    if (cg.isPaused()) drawPausedHint();
}

void pauseCurrentGame() {
    lock_guard<mutex> lock(GAME_MUTEX);
    cg.pause();
}

GameplayState currentGameState() {
    lock_guard<mutex> lock(GAME_MUTEX);
    return cg.getState();
}

Record currentRecord() {
    lock_guard<mutex> lock(GAME_MUTEX);
    return cg.buildRecord();
}

void showLoadError() {
    auto draw = []() {
        FastClear();
        HideCursor();
        DrawScreenBorder();
        const int boxW = 60, boxH = 12;
        int boxX, boxY;
        CenterBox(boxW, boxH, boxX, boxY);
        DrawBox(boxX, boxY, boxW, boxH);
        GotoXY(boxX + 3, boxY + 4);
        SetColor(12); cout << "Invalid or corrupted save file."; ResetColor();
        GotoXY(boxX + 3, boxY + 7);
        SetColor(7); cout << "Press any key to return..."; ResetColor();
    };

    draw();
    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            draw();
            continue;
        }
        return;
    }
}

CAccount* ensureAccount(const string& playerName, int initialPlayCount = 0) {
    CAccount* account = CAccount::findByName(accounts, playerName);
    if (account) return account;
    accounts.emplace_back(playerName, (std::max)(0, initialPlayCount));
    CAccount::saveAll(accounts, PLAYERS_FILE);
    return &accounts.back();
}

void startFreshGame(const string& playerName) {
    CAccount* account = ensureAccount(playerName);
    account->incrementPlayCount();
    CAccount::saveAll(accounts, PLAYERS_FILE);

    lock_guard<mutex> lock(GAME_MUTEX);
    cg.setPlayerInfo(playerName, account->getPlayCount());
    cg.startGame();
}

// World updates and all state transitions occur while holding GAME_MUTEX.
// This keeps resize, save, keyboard movement, and the render/update worker
// from observing partially updated game data.
void SubThread() {
    while (IS_RUNNING) {
        {
            lock_guard<mutex> lock(GAME_MUTEX);
            if (cg.canUpdateWorld()) {
                cg.updatePosVehicle();
                cg.updatePosAnimal();
                if (cg.checkCollision()) {
                    cg.handleCollision();
                } else if (cg.playerFinish()) {
                    cg.handleFinish();
                }
                cg.drawScoreBoard();
            }
        }
        Sleep(80);
    }
}

// The game must already be paused before this function is called.  The game
// file is committed first; the index is updated only after that succeeds.
bool saveCurrentGame() {
    SaveEntry entry;
    string fullPath;
    {
        lock_guard<mutex> lock(GAME_MUTEX);
        if (!cg.isPaused()) return false;
        entry.playCount = cg.getPlayCount();
        entry.playerName = cg.getPlayerName();
        entry.level = cg.getLevel();
        entry.score = cg.getTotalScore();
        entry.saveFileName = saveManager.createSaveFileName();
        if (entry.saveFileName.empty()) return false;
        fullPath = saveManager.getSavePath(entry.saveFileName);
        if (!cg.saveGame(fullPath)) return false;
    }

    if (saveManager.commitSave(entry)) return true;
    // A generated filename never overwrites an existing save.  Remove the
    // unindexed file so a failed save remains all-or-nothing to the player.
    DeleteFileA(fullPath.c_str());
    return false;
}

void handleSave() {
    pauseCurrentGame();
    if (!showSaveDialog()) {
        redrawPausedGame();
        return;
    }

    const bool didSave = saveCurrentGame();
    redrawPausedGame();
    const char* msg = didSave
        ? "Game saved successfully. Press P to resume."
        : "Failed to save game.";
    GotoXY(CenterX((int)strlen(msg)), SCREEN_HEIGHT / 2 + 3);
    SetColor(didSave ? 10 : 12);
    cout << msg;
    ResetColor();
    Sleep(1200);
    redrawPausedGame();
}

void handleRecords() {
    pauseCurrentGame();
    string playerName;
    {
        lock_guard<mutex> lock(GAME_MUTEX);
        playerName = cg.getPlayerName();
    }
    recordManager.displayRecords(playerName);
    redrawPausedGame();
}

int main() {
    InitResourcePaths();
    FixConsoleWindow();
    HideCursor();
    EnsureDir(DATA_DIR);
    EnsureDir(SAVES_DIR);

    recordManager = CRecordManager(RECORDS_FILE);
    saveManager = CSaveManager(SAVES_INDEX, SAVES_DIR);
    accounts = CAccount::loadAll(PLAYERS_FILE);
    recordManager.load();
    saveManager.loadIndex();
    g_SoundManager = &soundManager;
    cg.setSoundManager(&soundManager);

    while (true) {
        GameState menuState = runMainMenu();
        if (menuState == STATE_QUIT) {
            if (runQuitConfirm()) break;
            continue;
        }
        if (menuState == STATE_SETTINGS) {
            runSettingsScreen(soundManager);
            continue;
        }
        if (menuState == STATE_ABOUT) {
            runAboutScreen();
            continue;
        }

        string playerName;
        if (menuState == STATE_NEW_GAME) {
            string result = runNewGameScreen(accounts, PLAYERS_FILE);
            if (result.empty()) continue;

            if (result.rfind("LOAD:", 0) == 0) {
                playerName = result.substr(5);
                string savePath = saveManager.selectAndGetPath(playerName);
                if (savePath.empty()) continue;
                if (savePath.rfind("NEW:", 0) == 0) {
                    startFreshGame(playerName);
                } else if (!cg.loadGame(savePath)) {
                    showLoadError();
                    continue;
                }
            } else {
                playerName = result;
                startFreshGame(playerName);
            }
        } else if (menuState == STATE_LOAD) {
            string savePath = saveManager.selectAndGetPath("");
            if (savePath.empty()) continue;
            if (!cg.loadGame(savePath)) {
                showLoadError();
                continue;
            }
            playerName = cg.getPlayerName();
            ensureAccount(playerName, cg.getPlayCount());
        }

        if (playerName.empty()) {
            playerName = cg.getPlayerName();
            if (playerName.empty()) continue;
        }

        IS_RUNNING = true;
        g_InGameLayoutRedraw = []() {
            lock_guard<mutex> lock(GAME_MUTEX);
            cg.onPlayfieldResized();
            cg.redrawAll();
            if (cg.isPaused()) drawPausedHint();
        };
        thread worker(SubThread);
        bool backToMenu = false;

        while (!backToMenu) {
            GameplayState state = currentGameState();
            if (state == GameplayState::Won) {
                Record record = currentRecord();
                recordManager.addRecord(record);
                showEndGameScreen(true, record.totalScore, record.highestLevel);
                if (showPlayAgainDialog()) {
                    startFreshGame(playerName);
                } else {
                    backToMenu = true;
                }
                continue;
            }

            if (state == GameplayState::GameOver) {
                if (soundManager.isSFXEnabled()) soundManager.playLose();
                Record record = currentRecord();
                recordManager.addRecord(record);
                int choice = showDeathPanel(record.totalScore, record.highestLevel, playerName);
                if (choice == 1) {
                    startFreshGame(playerName);
                } else if (choice == 2) {
                    IS_RUNNING = false;
                    if (worker.joinable()) worker.join();
                    g_InGameLayoutRedraw = nullptr;

                    string result = runNewGameScreen(accounts, PLAYERS_FILE);
                    if (result.empty() || result.rfind("LOAD:", 0) == 0) {
                        backToMenu = true;
                        continue;
                    }
                    playerName = result;
                    startFreshGame(playerName);
                    IS_RUNNING = true;
                    g_InGameLayoutRedraw = []() {
                        lock_guard<mutex> lock(GAME_MUTEX);
                        cg.onPlayfieldResized();
                        cg.redrawAll();
                        if (cg.isPaused()) drawPausedHint();
                    };
                    worker = thread(SubThread);
                } else {
                    backToMenu = true;
                }
                continue;
            }

            if (state == GameplayState::AwaitingRetry) {
                int key = WaitKey();
                if (key == KEY_LAYOUT_CHANGED) continue;
                if (key == -32 || key == 0 || key == 224) {
                    if (_kbhit()) _getch();
                    continue;
                }
                const char k = static_cast<char>(toupper(static_cast<unsigned char>(key)));
                if (k == 'Y') {
                    lock_guard<mutex> lock(GAME_MUTEX);
                    if (cg.getState() == GameplayState::AwaitingRetry) cg.resetLevel();
                } else if (k == 'N' || key == 27) {
                    recordManager.addRecord(currentRecord());
                    backToMenu = true;
                }
                continue;
            }

            bool resized = false;
            {
                lock_guard<mutex> lock(GAME_MUTEX);
                resized = SyncConsoleLayout();
                if (resized) {
                    cg.onPlayfieldResized();
                    cg.redrawAll();
                    if (cg.isPaused()) drawPausedHint();
                }
            }
            if (resized) continue;

            if (!_kbhit()) {
                Sleep(10);
                continue;
            }

            int rawKey = _getch();
            if (rawKey == -32 || rawKey == 0 || rawKey == 224) {
                _getch();
                continue;
            }
            char key = static_cast<char>(toupper(static_cast<unsigned char>(rawKey)));

            if (key == 'P') {
                lock_guard<mutex> lock(GAME_MUTEX);
                if (cg.isPaused()) {
                    cg.redrawAll();
                    cg.resume();
                } else if (cg.canUpdateWorld()) {
                    cg.pause();
                    cg.redrawAll();
                    drawPausedHint();
                }
                continue;
            }

            if (key == 27) {
                bool resumeAfterCancel = false;
                {
                    lock_guard<mutex> lock(GAME_MUTEX);
                    if (cg.canUpdateWorld()) {
                        cg.pause();
                        resumeAfterCancel = true;
                    }
                    if (cg.getState() != GameplayState::Paused) continue;
                }

                int exitChoice = showExitConfirm();
                if (exitChoice == 0) {
                    lock_guard<mutex> lock(GAME_MUTEX);
                    cg.redrawAll();
                    if (resumeAfterCancel) cg.resume();
                    else drawPausedHint();
                } else {
                    if (exitChoice == 2 && !saveCurrentGame()) {
                        redrawPausedGame();
                        const char* msg = "Failed to save game.";
                        GotoXY(CenterX((int)strlen(msg)), SCREEN_HEIGHT / 2 + 3);
                        SetColor(12); cout << msg; ResetColor();
                        Sleep(1000);
                    }
                    recordManager.addRecord(currentRecord());
                    backToMenu = true;
                }
                continue;
            }

            if (key == 'L') {
                if (currentGameState() == GameplayState::Playing || currentGameState() == GameplayState::Paused) {
                    handleSave();
                }
                continue;
            }
            if (key == 'R') {
                if (currentGameState() == GameplayState::Playing || currentGameState() == GameplayState::Paused) {
                    handleRecords();
                }
                continue;
            }
            if (key == 'W' || key == 'A' || key == 'S' || key == 'D') {
                lock_guard<mutex> lock(GAME_MUTEX);
                cg.updatePosPeople(key);
            }
        }

        g_InGameLayoutRedraw = nullptr;
        IS_RUNNING = false;
        if (worker.joinable()) worker.join();
    }
    return 0;
}
