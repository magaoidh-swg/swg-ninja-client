// SetupText.cpp -- see SetupText.h.
#include "SetupText.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdarg>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <vector>

namespace SetupText
{

int find(const std::wstring &s, const wchar_t *sub, int start)
{
    // CStringT::Find(PCXSTR, int): start beyond the length -> -1; wcsstr from start
    if (start < 0)
        start = 0;
    if (start > static_cast<int>(s.size()))
        return -1;
    const wchar_t *found = std::wcsstr(s.c_str() + start, sub);
    return found ? static_cast<int>(found - s.c_str()) : -1;
}

int find(const std::wstring &s, wchar_t ch, int start)
{
    // CStringT::Find(XCHAR, int): start must be inside the string
    if (start < 0 || start >= static_cast<int>(s.size()))
        return -1;
    const wchar_t *found = std::wcschr(s.c_str() + start, ch);
    return found ? static_cast<int>(found - s.c_str()) : -1;
}

int reverseFind(const std::wstring &s, wchar_t ch)
{
    const wchar_t *found = std::wcsrchr(s.c_str(), ch);
    return found ? static_cast<int>(found - s.c_str()) : -1;
}

std::wstring left(const std::wstring &s, int count)
{
    if (count < 0)
        count = 0;
    if (count >= static_cast<int>(s.size()))
        return s;
    return s.substr(0, static_cast<size_t>(count));
}

std::wstring right(const std::wstring &s, int count)
{
    if (count < 0)
        count = 0;
    if (count >= static_cast<int>(s.size()))
        return s;
    return s.substr(s.size() - static_cast<size_t>(count));
}

std::wstring mid(const std::wstring &s, int first, int count)
{
    const int length = static_cast<int>(s.size());
    if (first < 0)
        first = 0;
    if (count < 0)
        count = 0;
    if (first > length)
        count = 0;
    else if (count > length - first)
        count = length - first;
    if (count == 0)
        return std::wstring();
    if (first == 0 && count == length)
        return s;
    return s.substr(static_cast<size_t>(first), static_cast<size_t>(count));
}

std::wstring mid(const std::wstring &s, int first)
{
    return mid(s, first, static_cast<int>(s.size()) - (first < 0 ? 0 : first));
}

std::wstring removeChar(const std::wstring &s, wchar_t ch)
{
    std::wstring result;
    result.reserve(s.size());
    for (wchar_t c : s)
        if (c != ch)
            result.push_back(c);
    return result;
}

std::wstring trimLeft(const std::wstring &s)
{
    size_t i = 0;
    while (i < s.size() && std::iswspace(s[i]))
        ++i;
    return s.substr(i);
}

std::wstring trimRight(const std::wstring &s)
{
    // CStringT::TrimRight: remembers the start of the last whitespace run and cuts there
    size_t cut = std::wstring::npos;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (std::iswspace(s[i]))
        {
            if (cut == std::wstring::npos)
                cut = i;
        }
        else
            cut = std::wstring::npos;
    }
    return cut == std::wstring::npos ? s : s.substr(0, cut);
}

std::wstring format(const wchar_t *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    const int length = _vscwprintf(fmt, copy);
    va_end(copy);
    std::wstring result;
    if (length > 0)
    {
        std::vector<wchar_t> buffer(static_cast<size_t>(length) + 1);
        _vsnwprintf_s(buffer.data(), buffer.size(), _TRUNCATE, fmt, args);
        result.assign(buffer.data(), static_cast<size_t>(length));
    }
    va_end(args);
    return result;
}

int toInt(const std::wstring &s)
{
    return static_cast<int>(std::wcstol(s.c_str(), nullptr, 10));
}

std::wstring fromUtf8(const char *text)
{
    wchar_t buffer[2048];
    buffer[0] = 0;
    buffer[2047] = 0;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, buffer, 0x7ff);
    return std::wstring(buffer);
}

std::string toAnsi(const std::wstring &text)
{
    char buffer[2048];
    buffer[0] = 0;
    buffer[2047] = 0;   // the original leaves this byte uninitialised; it is only read when the conversion overflows 2047 bytes
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, text.c_str(), -1, buffer, 0x7ff, nullptr, nullptr);
    return std::string(buffer);
}

TextFile::TextFile() : m_file(nullptr)
{
}

TextFile::~TextFile()
{
    close();
}

bool TextFile::open(const std::wstring &path, Mode mode)
{
    close();
    const wchar_t *crtMode = mode == Read ? L"rt" : (mode == Write ? L"wt" : L"at");
    if (_wfopen_s(&m_file, path.c_str(), crtMode) != 0)
        m_file = nullptr;
    return m_file != nullptr;
}

void TextFile::close()
{
    if (m_file)
    {
        std::fclose(m_file);
        m_file = nullptr;
    }
}

bool TextFile::readString(std::wstring &line)
{
    line.clear();
    if (!m_file)
        return false;
    const int maxSize = 128;
    wchar_t chunk[maxSize + 1];
    for (;;)
    {
        chunk[0] = 0;
        const wchar_t *result = std::fgetws(chunk, maxSize + 1, m_file);
        if (result)
            line.append(chunk);   // ReleaseBuffer: up to the first NUL
        const int length = static_cast<int>(std::wcslen(chunk));
        if (result == nullptr || length < maxSize || chunk[length - 1] == L'\n')
            break;
    }
    if (!line.empty() && line.back() == L'\n')
    {
        line.pop_back();
        return true;   // nLen was taken before the '\n' was removed
    }
    return !line.empty();
}

bool TextFile::writeString(const std::wstring &text)
{
    if (!m_file)
        return false;
    return std::fputws(text.c_str(), m_file) != WEOF;
}

bool fileExists(const std::wstring &path)
{
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(file);
    return true;
}

}
