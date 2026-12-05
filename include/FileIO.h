#pragma once

#include <windows.h>
#include <string>
#include "RetroPad.h"

bool LoadFileToEdit(HWND hEdit, const std::wstring &path, Encoding &encoding);
bool SaveEditToFile(HWND hEdit, const std::wstring &path, Encoding encoding);
