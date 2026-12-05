#pragma once

#include <windows.h>
#include <string>
#include "RetroPad.h"

bool ShowOpenDialog(std::wstring &path);
bool ShowSaveAsDialog(std::wstring &path, Encoding &encoding);
INT_PTR ShowAboutDialog(HWND owner);
INT_PTR ShowGoToDialog(HWND owner, int currentLine, int maxLine, int &outLine);
void ShowFindDialog(HWND owner, bool replace);
void HandleFindReplace(HWND owner, LPFINDREPLACE findReplace);
