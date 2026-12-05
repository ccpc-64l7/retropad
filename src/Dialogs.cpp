#include "Dialogs.h"

#include <commdlg.h>
#include <iterator>
#include <vector>

#include "resource.h"
#include "Editor.h"

struct SaveAsHookData {
    Encoding *encoding;
};

static UINT_PTR CALLBACK SaveAsHookProc(HWND hdlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_INITDIALOG) {
        OPENFILENAMEW *ofn = reinterpret_cast<OPENFILENAMEW *>(lParam);
        SaveAsHookData *data = reinterpret_cast<SaveAsHookData *>(ofn->lCustData);
        HWND combo = GetDlgItem(hdlg, IDC_SAVEAS_ENCODING);
        if (combo) {
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"ANSI"));
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"UTF-8"));
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"UTF-8 with BOM"));
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"UTF-16 LE"));
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"UTF-16 BE"));

            int selection = 1;
            if (data && data->encoding) {
                switch (*data->encoding) {
                    case Encoding::Ansi:
                        selection = 0;
                        break;
                    case Encoding::Utf8:
                        selection = 1;
                        break;
                    case Encoding::Utf8Bom:
                        selection = 2;
                        break;
                    case Encoding::Utf16LE:
                        selection = 3;
                        break;
                    case Encoding::Utf16BE:
                        selection = 4;
                        break;
                    default:
                        selection = 1;
                        break;
                }
            }
            SendMessageW(combo, CB_SETCURSEL, selection, 0);
        }
        return TRUE;
    }

    if (msg == WM_NOTIFY) {
        OFNOTIFYW *notify = reinterpret_cast<OFNOTIFYW *>(lParam);
        if (notify && notify->hdr.code == CDN_FILEOK) {
            OPENFILENAMEW *ofn = notify->lpOFN;
            SaveAsHookData *data = reinterpret_cast<SaveAsHookData *>(ofn->lCustData);
            HWND combo = GetDlgItem(hdlg, IDC_SAVEAS_ENCODING);
            int selection = combo ? static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0)) : 1;

            if (data && data->encoding) {
                switch (selection) {
                    case 0:
                        *data->encoding = Encoding::Ansi;
                        break;
                    case 1:
                        *data->encoding = Encoding::Utf8;
                        break;
                    case 2:
                        *data->encoding = Encoding::Utf8Bom;
                        break;
                    case 3:
                        *data->encoding = Encoding::Utf16LE;
                        break;
                    case 4:
                        *data->encoding = Encoding::Utf16BE;
                        break;
                    default:
                        *data->encoding = Encoding::Utf8;
                        break;
                }
            }
        }
    }

    return FALSE;
}

bool ShowOpenDialog(std::wstring &path) {
    wchar_t fileBuffer[MAX_PATH]{};

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = gState.hwnd;
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;

    if (!GetOpenFileNameW(&ofn)) {
        return false;
    }

    path = fileBuffer;
    return true;
}

bool ShowSaveAsDialog(std::wstring &path, Encoding &encoding) {
    wchar_t fileBuffer[MAX_PATH]{};
    SaveAsHookData data{};
    data.encoding = &encoding;

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = gState.hwnd;
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = L"txt";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_ENABLETEMPLATE | OFN_EXPLORER | OFN_ENABLEHOOK;
    ofn.lpTemplateName = MAKEINTRESOURCEW(IDD_SAVEAS);
    ofn.lpfnHook = SaveAsHookProc;
    ofn.lCustData = reinterpret_cast<LPARAM>(&data);

    if (!GetSaveFileNameW(&ofn)) {
        return false;
    }

    path = fileBuffer;
    return true;
}

INT_PTR ShowAboutDialog(HWND owner) {
    return DialogBoxW(gState.hInstance, MAKEINTRESOURCEW(IDD_ABOUT), owner, nullptr);
}

struct GoToData {
    int currentLine;
    int maxLine;
    int outLine;
};

static INT_PTR CALLBACK GoToProc(HWND hdlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_INITDIALOG) {
        GoToData *data = reinterpret_cast<GoToData *>(lParam);
        SetWindowLongPtrW(hdlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(data));
        SetDlgItemInt(hdlg, IDC_GOTO_LINE, data->currentLine, FALSE);
        return TRUE;
    }

    if (msg == WM_COMMAND) {
        switch (LOWORD(wParam)) {
            case IDOK: {
                GoToData *data = reinterpret_cast<GoToData *>(GetWindowLongPtrW(hdlg, GWLP_USERDATA));
                BOOL translated = FALSE;
                int value = static_cast<int>(GetDlgItemInt(hdlg, IDC_GOTO_LINE, &translated, FALSE));
                if (!translated || value < 1 || value > data->maxLine) {
                    wchar_t msgText[128]{};
                    swprintf_s(msgText, L"Enter a number between 1 and %d.", data->maxLine);
                    MessageBoxW(hdlg, msgText, L"note++", MB_OK | MB_ICONWARNING);
                    return TRUE;
                }
                data->outLine = value;
                EndDialog(hdlg, IDOK);
                return TRUE;
            }
            case IDCANCEL:
                EndDialog(hdlg, IDCANCEL);
                return TRUE;
            default:
                break;
        }
    }

    return FALSE;
}

INT_PTR ShowGoToDialog(HWND owner, int currentLine, int maxLine, int &outLine) {
    GoToData data{};
    data.currentLine = currentLine;
    data.maxLine = maxLine;
    data.outLine = currentLine;

    INT_PTR result = DialogBoxParamW(gState.hInstance, MAKEINTRESOURCEW(IDD_GOTO), owner, GoToProc, reinterpret_cast<LPARAM>(&data));
    if (result == IDOK) {
        outLine = data.outLine;
        return TRUE;
    }

    return FALSE;
}

void ShowFindDialog(HWND owner, bool replace) {
    if (gState.hFindDlg) {
        SetForegroundWindow(gState.hFindDlg);
        return;
    }

    ZeroMemory(&gState.findReplace, sizeof(gState.findReplace));
    gState.findReplace.lStructSize = sizeof(gState.findReplace);
    gState.findReplace.hwndOwner = owner;
    gState.findReplace.Flags = FR_DOWN;
    gState.findReplace.lpstrFindWhat = gState.findText;
    gState.findReplace.wFindWhatLen = static_cast<WORD>(std::size(gState.findText));
    gState.findReplace.lpstrReplaceWith = gState.replaceText;
    gState.findReplace.wReplaceWithLen = static_cast<WORD>(std::size(gState.replaceText));

    if (replace) {
        gState.hFindDlg = ReplaceTextW(&gState.findReplace);
    } else {
        gState.hFindDlg = FindTextW(&gState.findReplace);
    }
}

void HandleFindReplace(HWND owner, LPFINDREPLACE findReplace) {
    if (!findReplace) {
        return;
    }

    if (findReplace->Flags & FR_DIALOGTERM) {
        gState.hFindDlg = nullptr;
        return;
    }

    if (findReplace->Flags & FR_FINDNEXT) {
        FindNextInEdit(gState.hEdit, findReplace->lpstrFindWhat, findReplace->Flags, true);
        return;
    }

    if (findReplace->Flags & FR_REPLACE) {
        ReplaceNextInEdit(gState.hEdit, findReplace->lpstrFindWhat, findReplace->lpstrReplaceWith, findReplace->Flags, true);
        return;
    }

    if (findReplace->Flags & FR_REPLACEALL) {
        int count = ReplaceAllInEdit(gState.hEdit, findReplace->lpstrFindWhat, findReplace->lpstrReplaceWith, findReplace->Flags);
        wchar_t message[128]{};
        swprintf_s(message, L"Replaced %d occurrence(s).", count);
        MessageBoxW(owner, message, L"note++", MB_OK | MB_ICONINFORMATION);
        return;
    }
}
