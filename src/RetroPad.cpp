#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shlwapi.h>
#include <string>
#include <vector>

#include "RetroPad.h"
#include "Editor.h"
#include "FileIO.h"
#include "Dialogs.h"
#include "resource.h"

AppState gState{};

static UINT gFindMsg = 0;
static HACCEL gAccel = nullptr;
static bool gIgnoreChange = false;

static const wchar_t *GetEncodingLabel(Encoding encoding) {
    switch (encoding) {
        case Encoding::Ansi:
            return L"ANSI";
        case Encoding::Utf8:
            return L"UTF-8";
        case Encoding::Utf8Bom:
            return L"UTF-8 BOM";
        case Encoding::Utf16LE:
            return L"UTF-16 LE";
        case Encoding::Utf16BE:
            return L"UTF-16 BE";
        default:
            return L"Unknown";
    }
}

static void ApplyDefaultFont(HWND hEdit) {
    LOGFONTW lf{};
    lf.lfHeight = -16;
    lf.lfWeight = FW_NORMAL;
    wcscpy_s(lf.lfFaceName, L"Consolas");
    HFONT hFont = CreateFontIndirectW(&lf);
    if (!hFont) {
        hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }
    if (gState.hFont && gState.hFont != hFont) {
        DeleteObject(gState.hFont);
    }
    gState.hFont = hFont;
    SetEditorFont(hEdit, hFont);
}

static void LayoutControls(HWND hwnd) {
    RECT rcClient{};
    GetClientRect(hwnd, &rcClient);

    int statusHeight = 0;
    if (gState.hStatus && IsWindowVisible(gState.hStatus)) {
        SendMessageW(gState.hStatus, WM_SIZE, 0, 0);
        RECT rcStatus{};
        GetWindowRect(gState.hStatus, &rcStatus);
        statusHeight = rcStatus.bottom - rcStatus.top;
    }

    MoveWindow(gState.hEdit, 0, 0, rcClient.right, rcClient.bottom - statusHeight, TRUE);
}

void UpdateStatusBar() {
    if (!gState.hStatus || !IsWindowVisible(gState.hStatus)) {
        return;
    }

    int line = 1;
    int col = 1;
    GetLineCol(gState.hEdit, line, col);

    wchar_t posText[64]{};
    swprintf_s(posText, L"Ln %d, Col %d", line, col);

    RECT rcClient{};
    GetClientRect(gState.hwnd, &rcClient);
    int widths[2]{};
    widths[0] = rcClient.right - 140;
    widths[1] = -1;
    SendMessageW(gState.hStatus, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(widths));
    SendMessageW(gState.hStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(posText));
    SendMessageW(gState.hStatus, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(GetEncodingLabel(gState.encoding)));
}

static void UpdateMenuStates(HMENU hMenu) {
    UINT wordWrapCheck = gState.wordWrap ? MF_CHECKED : MF_UNCHECKED;
    CheckMenuItem(hMenu, IDM_FORMAT_WORDWRAP, MF_BYCOMMAND | wordWrapCheck);

    UINT statusCheck = gState.showStatusBar ? MF_CHECKED : MF_UNCHECKED;
    CheckMenuItem(hMenu, IDM_VIEW_STATUSBAR, MF_BYCOMMAND | statusCheck);

    EnableMenuItem(hMenu, IDM_VIEW_STATUSBAR, MF_BYCOMMAND | (gState.wordWrap ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(hMenu, IDM_EDIT_GOTO, MF_BYCOMMAND | (gState.wordWrap ? MF_GRAYED : MF_ENABLED));

    BOOL canUndo = static_cast<BOOL>(SendMessageW(gState.hEdit, EM_CANUNDO, 0, 0));
    EnableMenuItem(hMenu, IDM_EDIT_UNDO, MF_BYCOMMAND | (canUndo ? MF_ENABLED : MF_GRAYED));

    DWORD selStart = 0;
    DWORD selEnd = 0;
    SendMessageW(gState.hEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), reinterpret_cast<LPARAM>(&selEnd));
    bool hasSelection = selEnd > selStart;

    EnableMenuItem(hMenu, IDM_EDIT_CUT, MF_BYCOMMAND | (hasSelection ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_EDIT_COPY, MF_BYCOMMAND | (hasSelection ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(hMenu, IDM_EDIT_DELETE, MF_BYCOMMAND | (hasSelection ? MF_ENABLED : MF_GRAYED));

    bool canPaste = IsClipboardFormatAvailable(CF_UNICODETEXT) || IsClipboardFormatAvailable(CF_TEXT);
    EnableMenuItem(hMenu, IDM_EDIT_PASTE, MF_BYCOMMAND | (canPaste ? MF_ENABLED : MF_GRAYED));

    EnableMenuItem(hMenu, IDM_FILE_SAVE, MF_BYCOMMAND | (gState.isDirty ? MF_ENABLED : MF_GRAYED));
}

void UpdateTitle() {
    std::wstring title;
    if (gState.currentPath.empty()) {
        title = L"Untitled";
    } else {
        title = PathFindFileNameW(gState.currentPath.c_str());
    }

    if (gState.isDirty) {
        title = L"*" + title;
    }
    title += L" - note++";
    SetWindowTextW(gState.hwnd, title.c_str());
}

void SetModified(bool modified) {
    gState.isDirty = modified;
    SendMessageW(gState.hEdit, EM_SETMODIFY, modified ? TRUE : FALSE, 0);
    UpdateTitle();
}

static bool SaveToPath(const std::wstring &path, Encoding encoding) {
    if (!SaveEditToFile(gState.hEdit, path, encoding)) {
        MessageBoxW(gState.hwnd, L"Failed to save the file.", L"note++", MB_OK | MB_ICONERROR);
        return false;
    }

    gState.currentPath = path;
    gState.encoding = encoding;
    SetModified(false);
    return true;
}

static bool DoSaveAs() {
    std::wstring path;
    Encoding encoding = gState.encoding;
    if (!ShowSaveAsDialog(path, encoding)) {
        return false;
    }
    return SaveToPath(path, encoding);
}

static bool DoSave() {
    if (gState.currentPath.empty()) {
        return DoSaveAs();
    }
    return SaveToPath(gState.currentPath, gState.encoding);
}

static bool DoOpen() {
    std::wstring path;
    if (!ShowOpenDialog(path)) {
        return false;
    }

    Encoding encoding = Encoding::Utf8;
    gIgnoreChange = true;
    if (!LoadFileToEdit(gState.hEdit, path, encoding)) {
        gIgnoreChange = false;
        MessageBoxW(gState.hwnd, L"Failed to load the file.", L"note++", MB_OK | MB_ICONERROR);
        return false;
    }
    gIgnoreChange = false;

    gState.currentPath = path;
    gState.encoding = encoding;
    SetModified(false);
    return true;
}

static bool DoNew() {
    if (!PromptSaveIfDirty()) {
        return false;
    }

    gIgnoreChange = true;
    SetEditorText(gState.hEdit, L"");
    gIgnoreChange = false;

    gState.currentPath.clear();
    gState.encoding = Encoding::Utf8;
    SetModified(false);
    return true;
}

bool PromptSaveIfDirty() {
    if (!gState.isDirty) {
        return true;
    }

    int result = MessageBoxW(gState.hwnd,
        L"Do you want to save changes to your document?",
        L"note++",
        MB_YESNOCANCEL | MB_ICONWARNING);

    if (result == IDYES) {
        return DoSave();
    }

    return result == IDNO;
}

static void ToggleStatusBar(bool show) {
    gState.showStatusBar = show;
    if (gState.hStatus) {
        ShowWindow(gState.hStatus, show ? SW_SHOW : SW_HIDE);
    }
    LayoutControls(gState.hwnd);
    UpdateStatusBar();
}

void RecreateEditControl() {
    std::wstring text = GetEditorText(gState.hEdit);
    DWORD selStart = 0;
    DWORD selEnd = 0;
    SendMessageW(gState.hEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), reinterpret_cast<LPARAM>(&selEnd));

    DestroyWindow(gState.hEdit);
    gState.hEdit = CreateEditor(gState.hwnd, gState.wordWrap);
    ApplyDefaultFont(gState.hEdit);

    gIgnoreChange = true;
    SetEditorText(gState.hEdit, text);
    gIgnoreChange = false;

    SendMessageW(gState.hEdit, EM_SETSEL, selStart, selEnd);
    LayoutControls(gState.hwnd);
    SetModified(gState.isDirty);
}

static void ToggleWordWrap(bool enabled) {
    gState.wordWrap = enabled;
    if (gState.wordWrap) {
        ToggleStatusBar(false);
    }
    RecreateEditControl();
}

static void InsertTimeDate() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t date[64]{};
    wchar_t time[64]{};
    GetDateFormatW(LOCALE_USER_DEFAULT, 0, &st, L"MM'/'dd'/'yyyy", date, 64);
    GetTimeFormatW(LOCALE_USER_DEFAULT, 0, &st, L"HH':'mm", time, 64);

    std::wstring stamp = std::wstring(time) + L" " + date;
    InsertTextAtCaret(gState.hEdit, stamp);
}

static void ApplyFontDialog() {
    LOGFONTW lf{};
    if (gState.hFont) {
        GetObjectW(gState.hFont, sizeof(lf), &lf);
    }

    CHOOSEFONTW cf{};
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner = gState.hwnd;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT;

    if (!ChooseFontW(&cf)) {
        return;
    }

    HFONT hNewFont = CreateFontIndirectW(&lf);
    if (!hNewFont) {
        return;
    }

    if (gState.hFont && gState.hFont != hNewFont) {
        DeleteObject(gState.hFont);
    }
    gState.hFont = hNewFont;
    SetEditorFont(gState.hEdit, hNewFont);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == gFindMsg) {
        HandleFindReplace(hwnd, reinterpret_cast<LPFINDREPLACE>(lParam));
        return 0;
    }

    switch (msg) {
        case WM_CREATE: {
            gState.hwnd = hwnd;

            gState.hEdit = CreateEditor(hwnd, gState.wordWrap);
            ApplyDefaultFont(gState.hEdit);

            gState.hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(IDC_STATUSBAR), gState.hInstance, nullptr);

            if (gState.wordWrap) {
                gState.showStatusBar = false;
                ShowWindow(gState.hStatus, SW_HIDE);
            }

            gFindMsg = RegisterWindowMessageW(FINDMSGSTRINGW);

            HICON hIcon = LoadIconW(gState.hInstance, MAKEINTRESOURCEW(IDI_RETROPAD));
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hIcon));
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hIcon));

            SetTimer(hwnd, 1, 250, nullptr);
            UpdateTitle();
            UpdateStatusBar();
            return 0;
        }
        case WM_SIZE:
            LayoutControls(hwnd);
            UpdateStatusBar();
            return 0;
        case WM_TIMER:
            UpdateStatusBar();
            return 0;
        case WM_INITMENU:
            UpdateMenuStates(reinterpret_cast<HMENU>(wParam));
            return 0;
        case WM_COMMAND: {
            if (reinterpret_cast<HWND>(lParam) == gState.hEdit) {
                if (HIWORD(wParam) == EN_CHANGE && !gIgnoreChange) {
                    SetModified(true);
                }
                return 0;
            }

            switch (LOWORD(wParam)) {
                case IDM_FILE_NEW:
                    DoNew();
                    return 0;
                case IDM_FILE_OPEN:
                    if (PromptSaveIfDirty()) {
                        DoOpen();
                    }
                    return 0;
                case IDM_FILE_SAVE:
                    DoSave();
                    return 0;
                case IDM_FILE_SAVEAS:
                    DoSaveAs();
                    return 0;
                case IDM_FILE_PAGESETUP:
                    MessageBoxW(hwnd, L"Page setup is not implemented yet.", L"note++", MB_OK | MB_ICONINFORMATION);
                    return 0;
                case IDM_FILE_PRINT:
                    MessageBoxW(hwnd, L"Printing is not implemented.", L"note++", MB_OK | MB_ICONINFORMATION);
                    return 0;
                case IDM_FILE_EXIT:
                    SendMessageW(hwnd, WM_CLOSE, 0, 0);
                    return 0;
                case IDM_EDIT_UNDO:
                    SendMessageW(gState.hEdit, EM_UNDO, 0, 0);
                    return 0;
                case IDM_EDIT_CUT:
                    SendMessageW(gState.hEdit, WM_CUT, 0, 0);
                    return 0;
                case IDM_EDIT_COPY:
                    SendMessageW(gState.hEdit, WM_COPY, 0, 0);
                    return 0;
                case IDM_EDIT_PASTE:
                    SendMessageW(gState.hEdit, WM_PASTE, 0, 0);
                    return 0;
                case IDM_EDIT_DELETE:
                    SendMessageW(gState.hEdit, WM_CLEAR, 0, 0);
                    return 0;
                case IDM_EDIT_FIND:
                    ShowFindDialog(hwnd, false);
                    return 0;
                case IDM_EDIT_FINDNEXT: {
                    if (wcslen(gState.findText) == 0) {
                        ShowFindDialog(hwnd, false);
                    } else {
                        DWORD flags = gState.findReplace.Flags | FR_DOWN;
                        FindNextInEdit(gState.hEdit, gState.findText, flags, true);
                    }
                    return 0;
                }
                case IDM_EDIT_REPLACE:
                    ShowFindDialog(hwnd, true);
                    return 0;
                case IDM_EDIT_GOTO: {
                    int currentLine = 1;
                    int col = 1;
                    GetLineCol(gState.hEdit, currentLine, col);
                    int maxLine = static_cast<int>(SendMessageW(gState.hEdit, EM_GETLINECOUNT, 0, 0));
                    int outLine = 0;
                    if (ShowGoToDialog(hwnd, currentLine, maxLine, outLine)) {
                        int index = static_cast<int>(SendMessageW(gState.hEdit, EM_LINEINDEX, outLine - 1, 0));
                        SendMessageW(gState.hEdit, EM_SETSEL, index, index);
                        SendMessageW(gState.hEdit, EM_SCROLLCARET, 0, 0);
                    }
                    return 0;
                }
                case IDM_EDIT_SELECTALL:
                    SendMessageW(gState.hEdit, EM_SETSEL, 0, -1);
                    return 0;
                case IDM_EDIT_TIMEDATE:
                    InsertTimeDate();
                    return 0;
                case IDM_FORMAT_WORDWRAP:
                    ToggleWordWrap(!gState.wordWrap);
                    return 0;
                case IDM_FORMAT_FONT:
                    ApplyFontDialog();
                    return 0;
                case IDM_VIEW_STATUSBAR:
                    if (!gState.wordWrap) {
                        ToggleStatusBar(!gState.showStatusBar);
                    }
                    return 0;
                case IDM_HELP_ABOUT:
                    ShowAboutDialog(hwnd);
                    return 0;
                default:
                    return 0;
            }
        }
        case WM_CLOSE:
            if (PromptSaveIfDirty()) {
                DestroyWindow(hwnd);
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    gState.hInstance = hInstance;

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES | ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_RETROPAD));
    wc.hIconSm = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_RETROPAD));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"RetroPadMain";
    wc.lpszMenuName = MAKEINTRESOURCEW(IDR_MAINMENU);
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"note++",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 880, 600,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) {
        return 0;
    }

    gAccel = LoadAcceleratorsW(hInstance, MAKEINTRESOURCEW(IDR_ACCELERATOR));

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (gAccel && TranslateAcceleratorW(hwnd, gAccel, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return static_cast<int>(msg.wParam);
}
