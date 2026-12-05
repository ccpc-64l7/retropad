#include "FileIO.h"

#include <vector>

static bool ReadAllBytes(const std::wstring &path, std::vector<unsigned char> &out) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER size{};
    if (!GetFileSizeEx(hFile, &size)) {
        CloseHandle(hFile);
        return false;
    }

    if (size.QuadPart > static_cast<LONGLONG>(DWORD_MAX)) {
        CloseHandle(hFile);
        return false;
    }

    out.resize(static_cast<size_t>(size.QuadPart));
    DWORD readBytes = 0;
    bool ok = ReadFile(hFile, out.data(), static_cast<DWORD>(out.size()), &readBytes, nullptr) != FALSE;
    CloseHandle(hFile);

    if (!ok) {
        return false;
    }

    out.resize(readBytes);
    return true;
}

static bool WriteAllBytes(const std::wstring &path, const std::vector<unsigned char> &data) {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD written = 0;
    bool ok = WriteFile(hFile, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) != FALSE;
    CloseHandle(hFile);
    return ok && written == data.size();
}

static std::wstring DecodeBytes(const std::vector<unsigned char> &bytes, Encoding encoding) {
    if (bytes.empty()) {
        return L"";
    }

    if (encoding == Encoding::Utf16LE || encoding == Encoding::Utf16BE) {
        size_t wcharCount = bytes.size() / 2;
        std::wstring text(wcharCount, L'\0');
        for (size_t i = 0; i < wcharCount; ++i) {
            unsigned char b0 = bytes[i * 2];
            unsigned char b1 = bytes[i * 2 + 1];
            wchar_t ch = encoding == Encoding::Utf16LE ? static_cast<wchar_t>(b0 | (b1 << 8))
                                                       : static_cast<wchar_t>((b0 << 8) | b1);
            text[i] = ch;
        }
        return text;
    }

    UINT codePage = (encoding == Encoding::Utf8 || encoding == Encoding::Utf8Bom) ? CP_UTF8 : CP_ACP;
    int length = MultiByteToWideChar(codePage, 0, reinterpret_cast<LPCCH>(bytes.data()), static_cast<int>(bytes.size()), nullptr, 0);
    if (length <= 0) {
        return L"";
    }

    std::wstring text(length, L'\0');
    MultiByteToWideChar(codePage, 0, reinterpret_cast<LPCCH>(bytes.data()), static_cast<int>(bytes.size()), &text[0], length);
    return text;
}

static std::vector<unsigned char> EncodeText(const std::wstring &text, Encoding encoding) {
    std::vector<unsigned char> data;

    if (encoding == Encoding::Utf16LE || encoding == Encoding::Utf16BE) {
        size_t byteCount = text.size() * 2;
        data.resize(byteCount);
        for (size_t i = 0; i < text.size(); ++i) {
            wchar_t ch = text[i];
            unsigned char b0 = static_cast<unsigned char>(ch & 0xFF);
            unsigned char b1 = static_cast<unsigned char>((ch >> 8) & 0xFF);
            if (encoding == Encoding::Utf16LE) {
                data[i * 2] = b0;
                data[i * 2 + 1] = b1;
            } else {
                data[i * 2] = b1;
                data[i * 2 + 1] = b0;
            }
        }
        return data;
    }

    UINT codePage = (encoding == Encoding::Utf8 || encoding == Encoding::Utf8Bom) ? CP_UTF8 : CP_ACP;
    int length = WideCharToMultiByte(codePage, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return data;
    }

    data.resize(length);
    WideCharToMultiByte(codePage, 0, text.c_str(), static_cast<int>(text.size()), reinterpret_cast<LPSTR>(data.data()), length, nullptr, nullptr);
    return data;
}

bool LoadFileToEdit(HWND hEdit, const std::wstring &path, Encoding &encoding) {
    std::vector<unsigned char> bytes;
    if (!ReadAllBytes(path, bytes)) {
        return false;
    }

    encoding = Encoding::Ansi;
    size_t offset = 0;

    if (bytes.size() >= 2) {
        if (bytes[0] == 0xFF && bytes[1] == 0xFE) {
            encoding = Encoding::Utf16LE;
            offset = 2;
        } else if (bytes[0] == 0xFE && bytes[1] == 0xFF) {
            encoding = Encoding::Utf16BE;
            offset = 2;
        }
    }

    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        encoding = Encoding::Utf8Bom;
        offset = 3;
    }

    std::vector<unsigned char> content(bytes.begin() + offset, bytes.end());
    std::wstring text = DecodeBytes(content, encoding);
    SetWindowTextW(hEdit, text.c_str());
    SendMessageW(hEdit, EM_SETMODIFY, FALSE, 0);
    return true;
}

bool SaveEditToFile(HWND hEdit, const std::wstring &path, Encoding encoding) {
    int length = GetWindowTextLengthW(hEdit);
    std::wstring text(static_cast<size_t>(length), L'\0');
    GetWindowTextW(hEdit, &text[0], length + 1);

    std::vector<unsigned char> data;

    if (encoding == Encoding::Utf8Bom) {
        data = {0xEF, 0xBB, 0xBF};
        std::vector<unsigned char> body = EncodeText(text, Encoding::Utf8);
        data.insert(data.end(), body.begin(), body.end());
    } else if (encoding == Encoding::Utf16LE) {
        data = {0xFF, 0xFE};
        std::vector<unsigned char> body = EncodeText(text, Encoding::Utf16LE);
        data.insert(data.end(), body.begin(), body.end());
    } else if (encoding == Encoding::Utf16BE) {
        data = {0xFE, 0xFF};
        std::vector<unsigned char> body = EncodeText(text, Encoding::Utf16BE);
        data.insert(data.end(), body.begin(), body.end());
    } else {
        data = EncodeText(text, encoding);
    }

    return WriteAllBytes(path, data);
}
