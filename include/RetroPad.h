#pragma once

#include <windows.h>
#include <string>

enum class Encoding {
    Ansi,
    Utf8,
    Utf8Bom,
    Utf16LE,
    Utf16BE
};

struct AppState {
    HINSTANCE hInstance{};
    HWND hwnd{};
    HWND hEdit{};
    HWND hStatus{};
    bool wordWrap{true};
    bool showStatusBar{true};
    HFONT hFont{};
    std::wstring currentPath;
    bool isDirty{false};
    Encoding encoding{Encoding::Utf8};
    HWND hFindDlg{};
    FINDREPLACE findReplace{};
    WCHAR findText[256]{};
    WCHAR replaceText[256]{};
};

extern AppState gState;

void UpdateTitle();
void UpdateStatusBar();
bool PromptSaveIfDirty();
void SetModified(bool modified);
void RecreateEditControl();
