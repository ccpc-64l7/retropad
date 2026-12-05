#include "Editor.h"

#include <cwctype>
#include <string>

#include "resource.h"

HWND CreateEditor(HWND parent, bool wordWrap) {
    DWORD style = WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL | ES_NOHIDESEL;
    if (!wordWrap) {
        style |= ES_AUTOHSCROLL | WS_HSCROLL;
    }

    HWND hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr, style,
        0, 0, 0, 0, parent, reinterpret_cast<HMENU>(IDC_MAIN_EDIT), GetModuleHandleW(nullptr), nullptr);

    SendMessageW(hEdit, EM_LIMITTEXT, 0, 0);
    return hEdit;
}

void SetEditorFont(HWND hEdit, HFONT hFont) {
    SendMessageW(hEdit, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
}

std::wstring GetEditorText(HWND hEdit) {
    int length = GetWindowTextLengthW(hEdit);
    std::wstring text(static_cast<size_t>(length), L'\0');
    GetWindowTextW(hEdit, &text[0], length + 1);
    return text;
}

void SetEditorText(HWND hEdit, const std::wstring &text) {
    SetWindowTextW(hEdit, text.c_str());
}

void InsertTextAtCaret(HWND hEdit, const std::wstring &text) {
    SendMessageW(hEdit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(text.c_str()));
}

void GetLineCol(HWND hEdit, int &line, int &col) {
    DWORD selStart = 0;
    DWORD selEnd = 0;
    SendMessageW(hEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), reinterpret_cast<LPARAM>(&selEnd));

    int lineIndex = static_cast<int>(SendMessageW(hEdit, EM_LINEFROMCHAR, selStart, 0));
    int lineStart = static_cast<int>(SendMessageW(hEdit, EM_LINEINDEX, lineIndex, 0));

    line = lineIndex + 1;
    col = static_cast<int>(selStart) - lineStart + 1;
}

static bool SelectFoundText(HWND hEdit, const FINDTEXTEXW &ft) {
    if (ft.chrgText.cpMin < 0) {
        return false;
    }

    SendMessageW(hEdit, EM_SETSEL, ft.chrgText.cpMin, ft.chrgText.cpMax);
    SendMessageW(hEdit, EM_SCROLLCARET, 0, 0);
    SetFocus(hEdit);
    return true;
}

bool FindNextInEdit(HWND hEdit, const std::wstring &term, DWORD flags, bool wrap) {
    if (term.empty()) {
        return false;
    }

    int textLen = GetWindowTextLengthW(hEdit);
    DWORD selStart = 0;
    DWORD selEnd = 0;
    SendMessageW(hEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), reinterpret_cast<LPARAM>(&selEnd));

    FINDTEXTEXW ft{};
    ft.lpstrText = const_cast<LPWSTR>(term.c_str());

    if (flags & FR_DOWN) {
        ft.chrg.cpMin = selEnd;
        ft.chrg.cpMax = textLen;
    } else {
        ft.chrg.cpMin = selStart;
        ft.chrg.cpMax = 0;
    }

    LRESULT result = SendMessageW(hEdit, EM_FINDTEXTEXW, flags, reinterpret_cast<LPARAM>(&ft));
    if (result != -1) {
        return SelectFoundText(hEdit, ft);
    }

    if (!wrap) {
        MessageBoxW(hEdit, L"Cannot find the text.", L"note++", MB_OK | MB_ICONINFORMATION);
        return false;
    }

    if (flags & FR_DOWN) {
        ft.chrg.cpMin = 0;
        ft.chrg.cpMax = selStart;
    } else {
        ft.chrg.cpMin = textLen;
        ft.chrg.cpMax = selStart;
    }

    result = SendMessageW(hEdit, EM_FINDTEXTEXW, flags, reinterpret_cast<LPARAM>(&ft));
    if (result != -1) {
        return SelectFoundText(hEdit, ft);
    }

    MessageBoxW(hEdit, L"Cannot find the text.", L"note++", MB_OK | MB_ICONINFORMATION);
    return false;
}

static bool SelectionMatches(HWND hEdit, const std::wstring &term, DWORD flags) {
    if (term.empty()) {
        return false;
    }

    DWORD selStart = 0;
    DWORD selEnd = 0;
    SendMessageW(hEdit, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), reinterpret_cast<LPARAM>(&selEnd));
    if (selEnd <= selStart) {
        return false;
    }

    std::wstring text = GetEditorText(hEdit);
    if (selEnd > text.size()) {
        return false;
    }

    std::wstring selected = text.substr(selStart, selEnd - selStart);
    if (flags & FR_MATCHCASE) {
        return selected == term;
    }

    if (selected.size() != term.size()) {
        return false;
    }

    for (size_t i = 0; i < term.size(); ++i) {
        if (towlower(selected[i]) != towlower(term[i])) {
            return false;
        }
    }
    return true;
}

bool ReplaceNextInEdit(HWND hEdit, const std::wstring &term, const std::wstring &replacement, DWORD flags, bool wrap) {
    if (SelectionMatches(hEdit, term, flags)) {
        SendMessageW(hEdit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(replacement.c_str()));
        return FindNextInEdit(hEdit, term, flags, wrap);
    }

    if (!FindNextInEdit(hEdit, term, flags, wrap)) {
        return false;
    }

    SendMessageW(hEdit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(replacement.c_str()));
    return FindNextInEdit(hEdit, term, flags, wrap);
}

int ReplaceAllInEdit(HWND hEdit, const std::wstring &term, const std::wstring &replacement, DWORD flags) {
    if (term.empty()) {
        return 0;
    }

    int count = 0;
    int textLen = GetWindowTextLengthW(hEdit);
    int start = 0;

    while (start <= textLen) {
        FINDTEXTEXW ft{};
        ft.lpstrText = const_cast<LPWSTR>(term.c_str());
        ft.chrg.cpMin = start;
        ft.chrg.cpMax = textLen;

        LRESULT result = SendMessageW(hEdit, EM_FINDTEXTEXW, flags | FR_DOWN, reinterpret_cast<LPARAM>(&ft));
        if (result == -1) {
            break;
        }

        SendMessageW(hEdit, EM_SETSEL, ft.chrgText.cpMin, ft.chrgText.cpMax);
        SendMessageW(hEdit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(replacement.c_str()));

        start = ft.chrgText.cpMin + static_cast<int>(replacement.size());
        textLen = GetWindowTextLengthW(hEdit);
        ++count;
    }

    return count;
}
