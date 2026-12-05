#pragma once

#include <windows.h>
#include <string>

HWND CreateEditor(HWND parent, bool wordWrap);
void SetEditorFont(HWND hEdit, HFONT hFont);
std::wstring GetEditorText(HWND hEdit);
void SetEditorText(HWND hEdit, const std::wstring &text);
void InsertTextAtCaret(HWND hEdit, const std::wstring &text);
void GetLineCol(HWND hEdit, int &line, int &col);
bool FindNextInEdit(HWND hEdit, const std::wstring &term, DWORD flags, bool wrap);
bool ReplaceNextInEdit(HWND hEdit, const std::wstring &term, const std::wstring &replacement, DWORD flags, bool wrap);
int ReplaceAllInEdit(HWND hEdit, const std::wstring &term, const std::wstring &replacement, DWORD flags);
