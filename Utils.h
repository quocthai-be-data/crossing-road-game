#pragma once
#include "GameConfig.h"

// Offset to center the playfield (small black margins left/right/top/bottom)
inline int g_OffsetX = 0;
inline int g_OffsetY = 0;

// Last measured visible console size (character cells)
inline int g_LastLayoutCols = 0;
inline int g_LastLayoutRows = 0;
inline int g_PrevPlayWidth  = MIN_SCREEN_WIDTH;
inline int g_PrevPlayHeight = MIN_SCREEN_HEIGHT;
inline std::atomic<bool> g_LayoutDirty{false};

// Special key code returned by WaitKey when console layout changed
inline constexpr int KEY_LAYOUT_CHANGED = -100;

// Optional callback: full in-game redraw after layout change (set by main while playing)
inline void (*g_InGameLayoutRedraw)() = nullptr;

inline void RedrawGameIfPlaying() {
    if (g_InGameLayoutRedraw) g_InGameLayoutRedraw();
}

inline void GotoXY(int x, int y) {
    COORD coord;
    coord.X = (SHORT)(x + g_OffsetX);
    coord.Y = (SHORT)(y + g_OffsetY);
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
}

inline void HideCursor() {
    CONSOLE_CURSOR_INFO ci;
    ci.dwSize   = 1;
    ci.bVisible = FALSE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

inline void ShowCursor() {
    CONSOLE_CURSOR_INFO ci;
    ci.dwSize   = 1;
    ci.bVisible = TRUE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

// Fast clear — much faster than system("cls")
inline void FastClear() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) {
        system("cls");
        return;
    }
    DWORD cells = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
    DWORD written = 0;
    COORD home = { 0, 0 };
    FillConsoleOutputCharacterA(hOut, ' ', cells, home, &written);
    FillConsoleOutputAttribute(hOut, 7, cells, home, &written);
    SetConsoleCursorPosition(hOut, home);
}

// Resize console buffer + window to exact cols x rows (safe grow/shrink order)
inline void SetConsoleBufferAndWindow(HANDLE hOut, int cols, int rows) {
    if (cols < MIN_SCREEN_WIDTH + 2)  cols = MIN_SCREEN_WIDTH + 2;
    if (rows < MIN_SCREEN_HEIGHT + 2) rows = MIN_SCREEN_HEIGHT + 2;

    COORD largest = GetLargestConsoleWindowSize(hOut);
    if (largest.X > 0 && cols > largest.X) cols = largest.X;
    if (largest.Y > 0 && rows > largest.Y) rows = largest.Y;

    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) return;

    int curWinW = csbi.srWindow.Right - csbi.srWindow.Left + 1;
    int curWinH = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;

    if (cols < curWinW || rows < curWinH) {
        int tmpW = (cols < curWinW) ? cols : curWinW;
        int tmpH = (rows < curWinH) ? rows : curWinH;
        if (tmpW < 1) tmpW = 1;
        if (tmpH < 1) tmpH = 1;
        SMALL_RECT tmp = { 0, 0, (SHORT)(tmpW - 1), (SHORT)(tmpH - 1) };
        SetConsoleWindowInfo(hOut, TRUE, &tmp);
    }

    COORD bufSz = { (SHORT)cols, (SHORT)rows };
    SetConsoleScreenBufferSize(hOut, bufSz);

    SMALL_RECT winSz = { 0, 0, (SHORT)(cols - 1), (SHORT)(rows - 1) };
    SetConsoleWindowInfo(hOut, TRUE, &winSz);
}

// Measure current window client area in character cells
inline void MeasureConsoleCells(HANDLE hOut, HWND hWnd, int& outCols, int& outRows) {
    outCols = MIN_SCREEN_WIDTH + 2;
    outRows = MIN_SCREEN_HEIGHT + 2;

    RECT rc = {};
    if (hWnd && GetClientRect(hWnd, &rc)) {
        int clientW = rc.right - rc.left;
        int clientH = rc.bottom - rc.top;
        if (clientW > 0 && clientH > 0) {
            CONSOLE_FONT_INFO cfi = {};
            GetCurrentConsoleFont(hOut, FALSE, &cfi);
            COORD fontSz = GetConsoleFontSize(hOut, cfi.nFont);
            int fontW = fontSz.X > 0 ? fontSz.X : (fontSz.Y > 0 ? fontSz.Y / 2 : 8);
            int fontH = fontSz.Y > 0 ? fontSz.Y : 16;
            if (fontW < 1) fontW = 1;
            if (fontH < 1) fontH = 1;
            outCols = clientW / fontW;
            outRows = clientH / fontH;
        }
    }

    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
        int bufCols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        int bufRows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        if (bufCols > outCols) outCols = bufCols;
        if (bufRows > outRows) outRows = bufRows;
    }

    if (outCols < MIN_SCREEN_WIDTH + 2)  outCols = MIN_SCREEN_WIDTH + 2;
    if (outRows < MIN_SCREEN_HEIGHT + 2) outRows = MIN_SCREEN_HEIGHT + 2;
}

// Nearly full console: ~2-cell black margin on all sides; lanes scale with height.
inline bool SyncConsoleLayout() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    HWND hWnd = GetConsoleWindow();

    int visCols = 0, visRows = 0;
    MeasureConsoleCells(hOut, hWnd, visCols, visRows);

    // ~2 black cells each side (+ border drawn at -1 needs 1 cell of offset)
    int targetW = visCols - 4;
    int targetH = visRows - 4;
    if (targetW < MIN_SCREEN_WIDTH)  targetW = MIN_SCREEN_WIDTH;
    if (targetH < MIN_SCREEN_HEIGHT) targetH = MIN_SCREEN_HEIGHT;
    if (targetW > visCols - 2) targetW = visCols - 2;
    if (targetH > visRows - 2) targetH = visRows - 2;
    if (targetW < MIN_SCREEN_WIDTH)  targetW = MIN_SCREEN_WIDTH;
    if (targetH < MIN_SCREEN_HEIGHT) targetH = MIN_SCREEN_HEIGHT;

    int newOffX = (visCols - targetW) / 2;
    int newOffY = (visRows - targetH) / 2;
    if (newOffX < 1) newOffX = 1;
    if (newOffY < 1) newOffY = 1;

    bool changed = (visCols != g_LastLayoutCols || visRows != g_LastLayoutRows
                    || targetW != SCREEN_WIDTH || targetH != SCREEN_HEIGHT
                    || newOffX != g_OffsetX || newOffY != g_OffsetY);

    if (!changed) {
        g_LayoutDirty.store(false);
        return false;
    }

    g_PrevPlayWidth  = SCREEN_WIDTH;
    g_PrevPlayHeight = SCREEN_HEIGHT;
    SetConsoleBufferAndWindow(hOut, visCols, visRows);
    ApplyPlayfieldSize(targetW, targetH);

    g_OffsetX = newOffX;
    g_OffsetY = newOffY;
    g_LastLayoutCols = visCols;
    g_LastLayoutRows = visRows;
    g_LayoutDirty.store(false);
    return true;
}

inline bool ApplyLayoutIfNeeded(bool clearScreen = true) {
    if (!SyncConsoleLayout()) return false;
    if (clearScreen) FastClear();
    return true;
}

// Block until a key is pressed OR the console layout changes.
inline int WaitKey() {
    while (true) {
        if (SyncConsoleLayout()) {
            return KEY_LAYOUT_CHANGED;
        }
        if (_kbhit()) {
            return _getch();
        }
        Sleep(16);
    }
}

// Console window lock: enforce MINIMUM size only + detect resize
inline WNDPROC g_OrigConsoleWndProc = nullptr;
inline int g_LockedW = 0;
inline int g_LockedH = 0;

inline LRESULT CALLBACK LockedConsoleProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SIZING: {
        RECT* pRect = (RECT*)lParam;
        int width  = pRect->right  - pRect->left;
        int height = pRect->bottom - pRect->top;

        if (width < g_LockedW) {
            if (wParam == WMSZ_LEFT || wParam == WMSZ_TOPLEFT || wParam == WMSZ_BOTTOMLEFT) {
                pRect->left = pRect->right - g_LockedW;
            } else {
                pRect->right = pRect->left + g_LockedW;
            }
        }
        if (height < g_LockedH) {
            if (wParam == WMSZ_TOP || wParam == WMSZ_TOPLEFT || wParam == WMSZ_TOPRIGHT) {
                pRect->top = pRect->bottom - g_LockedH;
            } else {
                pRect->bottom = pRect->top + g_LockedH;
            }
        }
        return TRUE;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mmi = (MINMAXINFO*)lParam;
        mmi->ptMinTrackSize.x = g_LockedW;
        mmi->ptMinTrackSize.y = g_LockedH;
        mmi->ptMaxTrackSize.x = GetSystemMetrics(SM_CXSCREEN);
        mmi->ptMaxTrackSize.y = GetSystemMetrics(SM_CYSCREEN);
        return 0;
    }
    case WM_WINDOWPOSCHANGING: {
        WINDOWPOS* wp = (WINDOWPOS*)lParam;
        if (!(wp->flags & SWP_NOSIZE)) {
            if (wp->cx < g_LockedW) wp->cx = g_LockedW;
            if (wp->cy < g_LockedH) wp->cy = g_LockedH;
        }
        break;
    }
    case WM_SIZE:
    case WM_EXITSIZEMOVE:
    case WM_DISPLAYCHANGE:
        g_LayoutDirty.store(true);
        break;
    case WM_SYSCOMMAND: {
        WPARAM cmd = wParam & 0xFFF0;
        if (cmd == SC_MAXIMIZE || cmd == SC_RESTORE || cmd == SC_SIZE) {
            g_LayoutDirty.store(true);
        }
        break;
    }
    }
    return CallWindowProcA(g_OrigConsoleWndProc, hWnd, msg, wParam, lParam);
}

inline void FixConsoleWindow() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE hIn  = GetStdHandle(STD_INPUT_HANDLE);
    HWND hWnd = GetConsoleWindow();

    SetConsoleTitleA("Crossing Road Game");

    // Faster iostream for bulk console drawing
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    // Comfortable fixed font (do NOT maximize on start)
    int fontSize = 16;
    if (fontSize > screenH / (MIN_SCREEN_HEIGHT + 4))
        fontSize = (std::max)(12, screenH / (MIN_SCREEN_HEIGHT + 4));

    CONSOLE_FONT_INFOEX cfi = {};
    cfi.cbSize = sizeof(cfi);
    cfi.dwFontSize.X = 0;
    cfi.dwFontSize.Y = (SHORT)fontSize;
    cfi.FontFamily = FF_DONTCARE;
    cfi.FontWeight = FW_NORMAL;
    wcscpy_s(cfi.FaceName, L"Consolas");
    SetCurrentConsoleFontEx(hOut, FALSE, &cfi);

    ShowWindow(hWnd, SW_RESTORE);

    // Wide + tall default window
    ApplyPlayfieldSize(MIN_SCREEN_WIDTH, MIN_SCREEN_HEIGHT);
    int cols = MIN_SCREEN_WIDTH + 2;
    int rows = MIN_SCREEN_HEIGHT + 2;

    SMALL_RECT tiny = { 0, 0, 1, 1 };
    SetConsoleWindowInfo(hOut, TRUE, &tiny);
    COORD bufSz = { (SHORT)cols, (SHORT)rows };
    SetConsoleScreenBufferSize(hOut, bufSz);
    SMALL_RECT winSz = { 0, 0, (SHORT)(cols - 1), (SHORT)(rows - 1) };
    SetConsoleWindowInfo(hOut, TRUE, &winSz);

    g_OffsetX = 1;
    g_OffsetY = 1;
    g_LastLayoutCols = cols;
    g_LastLayoutRows = rows;
    g_PrevPlayWidth  = SCREEN_WIDTH;
    g_PrevPlayHeight = SCREEN_HEIGHT;

    LONG_PTR style = GetWindowLongPtrA(hWnd, GWL_STYLE);
    style &= ~(WS_VSCROLL | WS_HSCROLL);
    style |= WS_MAXIMIZEBOX | WS_SIZEBOX | WS_THICKFRAME;
    SetWindowLongPtrA(hWnd, GWL_STYLE, style);

    // Center window on screen
    RECT wr;
    GetWindowRect(hWnd, &wr);
    int wW = wr.right - wr.left;
    int wH = wr.bottom - wr.top;
    int posX = (screenW - wW) / 2;
    int posY = (screenH - wH) / 2 - 20;
    if (posX < 0) posX = 0;
    if (posY < 0) posY = 0;
    SetWindowPos(hWnd, NULL, posX, posY, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    // Disable Quick Edit
    DWORD consoleMode;
    GetConsoleMode(hIn, &consoleMode);
    consoleMode &= ~ENABLE_QUICK_EDIT_MODE;
    consoleMode |= ENABLE_EXTENDED_FLAGS;
    SetConsoleMode(hIn, consoleMode);

    // Min size = game-fit size at start
    GetWindowRect(hWnd, &wr);
    g_LockedW = wr.right - wr.left;
    g_LockedH = wr.bottom - wr.top;
    if (g_LockedW < 200) g_LockedW = 200;
    if (g_LockedH < 150) g_LockedH = 150;

    g_OrigConsoleWndProc = (WNDPROC)SetWindowLongPtrA(hWnd, GWLP_WNDPROC, (LONG_PTR)LockedConsoleProc);

    HideCursor();
    g_LastLayoutCols = 0;
    g_LastLayoutRows = 0;
    SyncConsoleLayout();
    FastClear();
}

inline void SetColor(int color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), (WORD)color);
}

inline void ResetColor() {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), 7);
}

inline void ClearCell(int x, int y) {
    GotoXY(x, y);
    std::cout << ' ';
}

inline char getBackgroundChar(int x, int y) {
    (void)x;
    if (y == 0) return ' ';
    if (y == FINISH_Y) return '=';
    int lanes[] = { LANE_BIRD_Y - 1,  LANE_BIRD_Y + 1,
                    LANE_DINO_Y - 1,  LANE_DINO_Y + 1,
                    LANE_CAR_Y - 1,   LANE_CAR_Y + 1,
                    LANE_TRUCK_Y - 1, LANE_TRUCK_Y + 1 };
    for (int lane : lanes)
        if (y == lane) return '-';
    return ' ';
}

inline void RestoreCell(int x, int y) {
    char bg = getBackgroundChar(x, y);
    GotoXY(x, y);
    if (bg == '=') {
        SetColor(10); std::cout << '='; ResetColor();
    } else if (bg == '-') {
        SetColor(8); std::cout << '-'; ResetColor();
    } else {
        std::cout << ' ';
    }
}

// Write a full horizontal run with ONE cursor move (fast)
inline void WriteHLine(int x, int y, int count, char ch) {
    if (count <= 0) return;
    GotoXY(x, y);
    static char buf[512];
    int n = count;
    if (n > 511) n = 511;
    memset(buf, ch, n);
    buf[n] = '\0';
    // for very long lines, chunk
    int left = count;
    int pos = 0;
    while (left > 0) {
        int chunk = left > 511 ? 511 : left;
        memset(buf, ch, chunk);
        buf[chunk] = '\0';
        if (pos > 0) GotoXY(x + pos, y);
        std::cout << buf;
        pos += chunk;
        left -= chunk;
    }
}

inline void DrawBox(int x, int y, int w, int h) {
    SetColor(15);
    GotoXY(x, y);
    std::cout << (char)201;
    for (int i = 1; i < w - 1; i++) std::cout << (char)205;
    std::cout << (char)187;
    for (int j = 1; j < h - 1; j++) {
        GotoXY(x, y + j);
        std::cout << (char)186;
        for (int i = 1; i < w - 1; i++) std::cout << ' ';
        std::cout << (char)186;
    }
    GotoXY(x, y + h - 1);
    std::cout << (char)200;
    for (int i = 1; i < w - 1; i++) std::cout << (char)205;
    std::cout << (char)188;
    ResetColor();
}

inline void ClearArea(int x, int y, int w, int h) {
    for (int j = 0; j < h; j++) {
        WriteHLine(x, y + j, w, ' ');
    }
}

inline void EnsureDir(const std::string& path) {
    const int result = _mkdir(path.c_str());
    if (result != 0 && errno != EEXIST) {
        // Keep going; later file I/O reports the real failure.
    }
}

inline int CenterX(int textLen) {
    return (SCREEN_WIDTH - textLen) / 2;
}

inline int CenterY(int boxH) {
    return (SCREEN_HEIGHT - boxH) / 2;
}

inline void CenterBox(int boxW, int boxH, int& outX, int& outY) {
    outX = (SCREEN_WIDTH - boxW) / 2;
    outY = (SCREEN_HEIGHT - boxH) / 2;
    if (outX < 0) outX = 0;
    if (outY < 0) outY = 0;
}

// Fast white border: full rows written in one shot (no per-cell GotoXY)
inline void DrawScreenBorder() {
    SetColor(15);
    int x0 = -1;
    int y0 = -1;
    int x1 = SCREEN_WIDTH;
    int y1 = SCREEN_HEIGHT;

    // Top row: corner + line + corner
    GotoXY(x0, y0);
    std::cout << (char)201;
    WriteHLine(0, y0, SCREEN_WIDTH, (char)205);
    GotoXY(x1, y0);
    std::cout << (char)187;

    // Sides
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        GotoXY(x0, y); std::cout << (char)186;
        GotoXY(x1, y); std::cout << (char)186;
    }

    // Bottom
    GotoXY(x0, y1);
    std::cout << (char)200;
    WriteHLine(0, y1, SCREEN_WIDTH, (char)205);
    GotoXY(x1, y1);
    std::cout << (char)188;

    ResetColor();
}
