#include "Menu.h"
using namespace std;

static void playMenuSelect() {
    if (g_SoundManager) g_SoundManager->playMove();
}

//  Helper: draw menu options inside a centered box
static void drawMenuOptions(int selected, int boxX, int startY) {
    const char* options[] = { "1. New Game", "2. Load Game", "3. Settings", "4. About", "5. Quit" };
    for (int i = 0; i < 5; i++) {
        GotoXY(boxX + 5, startY + i * 2);
        if (i == selected) {
            SetColor(11); cout << "> " << options[i] << "   ";
        } else {
            SetColor(7);  cout << "  " << options[i] << "   "; 
        }
        ResetColor();
    }
}

static void getMainMenuBox(int& boxX, int& boxY, int& boxW, int& boxH) {
    boxW = 30;
    boxH = 16;
    CenterBox(boxW, boxH, boxX, boxY);
}

static void drawMainMenuFrame(int selected) {
    FastClear();
    HideCursor();
    DrawScreenBorder();

    int boxX, boxY, boxW, boxH;
    getMainMenuBox(boxX, boxY, boxW, boxH);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 3, boxY + 2);
    SetColor(14); cout << "CROSSING ROAD GAME"; ResetColor();
    drawMenuOptions(selected, boxX, boxY + 5);
}

// Main Menu 
GameState runMainMenu() {
    int selected = 0;
    drawMainMenuFrame(selected);

    while (true) {
        int key = WaitKey(); 
        if (key == KEY_LAYOUT_CHANGED) {
            drawMainMenuFrame(selected);
            continue;
        }

        if (key == '1') { playMenuSelect(); return STATE_NEW_GAME; }
        if (key == '2') { playMenuSelect(); return STATE_LOAD; }
        if (key == '3') { playMenuSelect(); return STATE_SETTINGS; }
        if (key == '4') { playMenuSelect(); return STATE_ABOUT; }
        if (key == '5') { playMenuSelect(); return STATE_QUIT; }

        if (key == 224 || key == 0) {
            int arrow = _getch();
            int prev = selected;
            if (arrow == 72 && selected > 0) selected--;       // UP
            if (arrow == 80 && selected < 4) selected++;       // DOWN
            // Only redraw option lines — no full screen reset / flicker
            if (selected != prev) {
                int boxX, boxY, boxW, boxH;
                getMainMenuBox(boxX, boxY, boxW, boxH);
                drawMenuOptions(selected, boxX, boxY + 5);
            }
        }
        else if (key == 13) { // Enter
            playMenuSelect();
            switch (selected) {
            case 0: return STATE_NEW_GAME;
            case 1: return STATE_LOAD;
            case 2: return STATE_SETTINGS;
            case 3: return STATE_ABOUT;
            case 4: return STATE_QUIT;
            }
        }
    }
}

static void drawNewGameNameEntry(const string& name) {
    FastClear();
    DrawScreenBorder();
    const int boxW = 50, boxH = 12;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 3, boxY + 2);
    SetColor(14); cout << "NEW GAME"; ResetColor();

    GotoXY(boxX + 3, boxY + 4);
    SetColor(7); cout << "Enter your name (ESC to go back):"; ResetColor();

    GotoXY(boxX + 3, boxY + 5);
    cout << name;
    ShowCursor();
}

static void drawExistingNameChoices(const string& name) {
    FastClear();
    HideCursor();
    DrawScreenBorder();
    const int boxW = 50, boxH = 12;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 3, boxY + 2);
    SetColor(14); cout << "NEW GAME"; ResetColor();

    GotoXY(boxX + 3, boxY + 4);
    SetColor(7); cout << "Name: " << name; ResetColor();

    GotoXY(boxX + 3, boxY + 6);
    SetColor(12); cout << "This name is already registered!"; ResetColor();
    GotoXY(boxX + 3, boxY + 7);
    SetColor(10); cout << "[1] Restore saved game data"; ResetColor();
    GotoXY(boxX + 3, boxY + 8);
    SetColor(10); cout << "[2] Start new game with this name"; ResetColor();
    GotoXY(boxX + 3, boxY + 9);
    SetColor(7); cout << "[B] Back"; ResetColor();
}

// New Game Screen 
string runNewGameScreen(vector<CAccount>& accounts, const string& playersFile) {
    string name = "";
    drawNewGameNameEntry(name);

    while (true) {
        int ch = WaitKey();
        if (ch == KEY_LAYOUT_CHANGED) {
            drawNewGameNameEntry(name);
            continue;
        }
        if (ch == 27) { // ESC
            HideCursor();
            return "";
        }
        if (ch == 13) { // Enter
            if (!name.empty()) break;
        }
        else if (ch == 8) { // Backspace
            if (!name.empty()) {
                name.pop_back();
                cout << "\b \b";
            }
        }
        else if (ch >= 32 && ch <= 126 && ch != '|' && name.length() < 20) {
            name += (char)ch;
            cout << (char)ch;
        }
    }
    HideCursor();

    if (name.empty()) return "";

    CAccount* existing = CAccount::findByName(accounts, name);
    if (existing) {
        drawExistingNameChoices(name);

        while (true) {
            int key = WaitKey();
            if (key == KEY_LAYOUT_CHANGED) {
                drawExistingNameChoices(name);
                continue;
            }
            key = toupper(key);
            if (key == '1') return "LOAD:" + name;
            if (key == '2') return name;
            if (key == 'B' || key == 27) return "";
        }
    }

    accounts.emplace_back(name, 0);
    CAccount::saveAll(accounts, playersFile);
    return name;
}

static void drawSettingsScreen(CSoundManager& sound) {
    FastClear();
    HideCursor();
    DrawScreenBorder();
    const int boxW = 40, boxH = 12;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 3, boxY + 2);
    SetColor(14); cout << "SETTINGS"; ResetColor();

    GotoXY(boxX + 3, boxY + 4);
    SetColor(7); cout << "[1] Game Sounds: ";
    if (sound.isSFXEnabled()) { SetColor(10); cout << "ON "; }
    else                      { SetColor(12); cout << "OFF"; }
    ResetColor();

    GotoXY(boxX + 3, boxY + 6);
    SetColor(7); cout << "[2] Game Rules"; ResetColor();

    GotoXY(boxX + 3, boxY + 8);
    SetColor(7); cout << "[B] Back"; ResetColor();
}

static void drawGameRulesScreen() {
    FastClear();
    HideCursor();
    DrawScreenBorder();
    const int boxW = 70, boxH = 24;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);
    GotoXY(boxX + 3, boxY + 2);
    SetColor(14); cout << "GAME RULES"; ResetColor();

    ifstream ruleFile(RULE_FILE);
    if (ruleFile.is_open()) {
        string line;
        int y = boxY + 4;
        int maxY = boxY + boxH - 3;
        while (getline(ruleFile, line) && y < maxY) {
            if ((int)line.size() > boxW - 6) line = line.substr(0, boxW - 6);
            GotoXY(boxX + 3, y);
            SetColor(7); cout << line; ResetColor();
            y++;
        }
        ruleFile.close();
        if (y == boxY + 4) {
            GotoXY(boxX + 3, boxY + 4);
            SetColor(7); cout << "Cannot find rule.txt next to the game files."; ResetColor();
        }
    } else {
        GotoXY(boxX + 3, boxY + 4);
        SetColor(12); cout << "Cannot find rule.txt next to the game files."; ResetColor();
    }

    GotoXY(boxX + 3, boxY + boxH - 2);
    SetColor(7); cout << "Press any key to go back..."; ResetColor();
}

void runSettingsScreen(CSoundManager& sound) {
    while (true) {
        drawSettingsScreen(sound);

        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) continue;
        key = toupper(key);

        if (key == '1') {
            playMenuSelect();
            sound.toggleSFX();
        }
        else if (key == '2') {
            playMenuSelect();
            drawGameRulesScreen();
            while (true) {
                int k = WaitKey();
                if (k == KEY_LAYOUT_CHANGED) {
                    drawGameRulesScreen();
                    continue;
                }
                break;
            }
        }
        else if (key == 'B' || key == 27) {
            return;
        }
    }
}

static void drawAboutScreen() {
    FastClear();
    HideCursor();
    DrawScreenBorder();
    const int boxW = 40, boxH = 12;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 3, boxY + 2);
    SetColor(14); cout << "ABOUT"; ResetColor();

    GotoXY(boxX + 3, boxY + 4);
    SetColor(11); cout << "Game: Crossing Road Game"; ResetColor();

    GotoXY(boxX + 3, boxY + 5);
    SetColor(7); cout << "Group: 12"; ResetColor();

    GotoXY(boxX + 3, boxY + 6);
    SetColor(10); cout << "Members: TRUONG MINH QUOC THAI"; ResetColor();

    GotoXY(boxX + 3, boxY + 7);
    SetColor(10); cout << "MSSV: 24127537"; ResetColor();

    GotoXY(boxX + 3, boxY + 10);
    SetColor(7); cout << "Press any key to go back..."; ResetColor();
}

void runAboutScreen() {
    drawAboutScreen();
    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            drawAboutScreen();
            continue;
        }
        break;
    }
}

static void drawQuitConfirm() {
    const int boxW = 40, boxH = 7;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 3, boxY + 2);
    SetColor(14); cout << "Do you want to exit the game?"; ResetColor();

    GotoXY(boxX + 5, boxY + 4);
    SetColor(7); cout << "[Y] Yes        [N] No"; ResetColor();
}

bool runQuitConfirm() {
    drawQuitConfirm();

    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            drawMainMenuFrame(4);
            drawQuitConfirm();
            continue;
        }
        key = toupper(key);
        if (key == 'Y') return true;
        if (key == 'N' || key == 27) return false;
    }
}

static void drawExitConfirmYesNo() {
    const int boxW = 44, boxH = 9;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 6, boxY + 2);
    SetColor(14); cout << "Do you want to quit?"; ResetColor();

    GotoXY(boxX + 8, boxY + 4);
    SetColor(7); cout << "[Y] Yes        [N] No"; ResetColor();
}

static void drawExitConfirmSave() {
    const int boxW = 44, boxH = 9;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 4, boxY + 2);
    SetColor(14); cout << "Save game before quitting?"; ResetColor();

    GotoXY(boxX + 8, boxY + 4);
    SetColor(7); cout << "[Y] Yes        [N] No"; ResetColor();
}

// Returns: 0 = cancel, 1 = quit without saving, 2 = quit with save
int showExitConfirm() {
    drawExitConfirmYesNo();

    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            RedrawGameIfPlaying();
            drawExitConfirmYesNo();
            continue;
        }
        key = toupper(key);
        if (key == 'N' || key == 27) return 0;
        if (key == 'Y') {
            drawExitConfirmSave();

            while (true) {
                int key2 = WaitKey();
                if (key2 == KEY_LAYOUT_CHANGED) {
                    RedrawGameIfPlaying();
                    drawExitConfirmSave();
                    continue;
                }
                key2 = toupper(key2);
                if (key2 == 'Y') return 2;
                if (key2 == 'N' || key2 == 27) return 1;
            }
        }
    }
}

static void drawSaveDialog() {
    const int boxW = 30, boxH = 7;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 8, boxY + 2);
    SetColor(14); cout << "Save game?"; ResetColor();

    GotoXY(boxX + 5, boxY + 4);
    SetColor(7); cout << "[Y] Yes    [N] No"; ResetColor();
}

bool showSaveDialog() {
    drawSaveDialog();

    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            RedrawGameIfPlaying();
            drawSaveDialog();
            continue;
        }
        key = toupper(key);
        if (key == 'Y') return true;
        if (key == 'N' || key == 27) return false;
    }
}

static void drawPlayAgainDialog() {
    const int boxW = 44, boxH = 9;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    GotoXY(boxX + 10, boxY + 2);
    SetColor(14); cout << "Congratulations!"; ResetColor();

    GotoXY(boxX + 6, boxY + 3);
    SetColor(10); cout << "You completed all levels!"; ResetColor();

    GotoXY(boxX + 5, boxY + 5);
    SetColor(10); cout << "[Y] Continue"; ResetColor();

    GotoXY(boxX + 5, boxY + 6);
    SetColor(7); cout << "[N] Return to Menu"; ResetColor();
}

bool showPlayAgainDialog() {
    drawPlayAgainDialog();

    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            RedrawGameIfPlaying();
            drawPlayAgainDialog();
            continue;
        }
        key = toupper(key);
        if (key == 'Y') return true;
        if (key == 'N' || key == 27) return false;
    }
}

static void drawEndGameScreen(bool isWin, int score, int level) {
    const int boxW = 40, boxH = 10;
    int boxX, boxY;
    CenterBox(boxW, boxH, boxX, boxY);
    DrawBox(boxX, boxY, boxW, boxH);

    if (isWin) {
        GotoXY(boxX + 14, boxY + 2);
        SetColor(10); cout << "YOU WIN!"; ResetColor();

        GotoXY(boxX + 7, boxY + 4);
        SetColor(14); cout << "Total Score: " << score << "p"; ResetColor();
    } else {
        GotoXY(boxX + 13, boxY + 2);
        SetColor(12); cout << "GAME OVER"; ResetColor();

        GotoXY(boxX + 7, boxY + 3);
        SetColor(7); cout << "Highest Level: " << level; ResetColor();

        GotoXY(boxX + 7, boxY + 4);
        SetColor(7); cout << "Total Score: " << score << "p"; ResetColor();
    }

    GotoXY(boxX + 10, boxY + 6);
    SetColor(10); cout << "Record saved!"; ResetColor();

    GotoXY(boxX + 5, boxY + 7);
    SetColor(7); cout << "Press any key to continue..."; ResetColor();
}

void showEndGameScreen(bool isWin, int score, int level) {
    drawEndGameScreen(isWin, score, level);
    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            RedrawGameIfPlaying();
            drawEndGameScreen(isWin, score, level);
            continue;
        }
        break;
    }
}

// Returns: 0 = back to menu, 1 = new game same name, 2 = new game new name
int showDeathPanel(int score, int level, const std::string& playerName) {
    const int panelW = 40;
    const int panelH = 13;

    auto panelPos = [&](int& panelX, int& panelY) {
        panelX = SCREEN_WIDTH - panelW - 2;
        panelY = SCREEN_HEIGHT - panelH - 2;
        if (panelX < 0) panelX = 0;
        if (panelY < 0) panelY = 0;
    };

    auto drawStep1 = [&]() {
        int panelX, panelY;
        panelPos(panelX, panelY);
        DrawBox(panelX, panelY, panelW, panelH);

        int innerX = panelX + 2;
        int innerY = panelY + 1;

        int titleX = panelX + (panelW - 8) / 2;
        GotoXY(titleX, innerY);
        SetColor(12); cout << "YOU DIED"; ResetColor();

        GotoXY(innerX, innerY + 2);
        SetColor(14); cout << "Score: " << score << "p"; ResetColor();

        GotoXY(innerX, innerY + 3);
        SetColor(14); cout << "Died at Level: " << level; ResetColor();

        GotoXY(innerX, innerY + 5);
        SetColor(7);
        for (int i = 0; i < panelW - 4; i++) cout << (char)196;
        ResetColor();

        GotoXY(innerX, innerY + 7);
        SetColor(10); cout << "[Y] Continue"; ResetColor();
        GotoXY(innerX, innerY + 8);
        SetColor(12); cout << "[N] Return to Menu"; ResetColor();
    };

    auto drawStep2 = [&]() {
        int panelX, panelY;
        panelPos(panelX, panelY);
        DrawBox(panelX, panelY, panelW, panelH);

        int innerX = panelX + 2;
        int innerY = panelY + 1;

        int titleX = panelX + (panelW - 8) / 2;
        GotoXY(titleX, innerY);
        SetColor(12); cout << "YOU DIED"; ResetColor();

        GotoXY(innerX, innerY + 2);
        SetColor(14); cout << "Score: " << score << "p"; ResetColor();

        GotoXY(innerX, innerY + 3);
        SetColor(14); cout << "Died at Level: " << level; ResetColor();

        GotoXY(innerX, innerY + 5);
        SetColor(7);
        for (int i = 0; i < panelW - 4; i++) cout << (char)196;
        ResetColor();

        string nameLine = "Name: " + playerName;
        if ((int)nameLine.length() > panelW - 4)
            nameLine = nameLine.substr(0, panelW - 4);
        GotoXY(innerX, innerY + 6);
        SetColor(11); cout << nameLine; ResetColor();

        GotoXY(innerX, innerY + 8);
        SetColor(10); cout << "[T] Retry with current name"; ResetColor();
        GotoXY(innerX, innerY + 9);
        SetColor(13); cout << "[N] Start with new name"; ResetColor();
    };

    drawStep1();

    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            RedrawGameIfPlaying();
            drawStep1();
            continue;
        }
        key = toupper(key);
        if (key == 'N' || key == 27) return 0;
        if (key == 'Y') break;
    }

    drawStep2();

    while (true) {
        int key = WaitKey();
        if (key == KEY_LAYOUT_CHANGED) {
            RedrawGameIfPlaying();
            drawStep2();
            continue;
        }
        key = toupper(key);
        if (key == 'T') return 1;
        if (key == 'N') return 2;
        if (key == 27) return 0;
    }
}
