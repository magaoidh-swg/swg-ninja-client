// SetupTestSupport.cpp -- see SetupTestSupport.h.
#include "SetupTestSupport.h"

#include <cstdarg>

namespace SetupTest
{

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const char *expression, const char *file, int line)
{
    ++g_checks;
    if (!condition)
    {
        ++g_failures;
        std::printf("FAILED %s(%d): %s\n", file, line, expression);
    }
}

void checkEqual(const std::wstring &expected, const std::wstring &actual, const char *what, const char *file, int line)
{
    ++g_checks;
    if (expected != actual)
    {
        ++g_failures;
        std::printf("FAILED %s(%d): %s\n  expected: \"%ls\"\n  actual:   \"%ls\"\n", file, line, what, expected.c_str(), actual.c_str());
    }
}

void checkEqual(const std::string &expected, const std::string &actual, const char *what, const char *file, int line)
{
    ++g_checks;
    if (expected != actual)
    {
        ++g_failures;
        std::printf("FAILED %s(%d): %s\n  expected: \"%s\"\n  actual:   \"%s\"\n", file, line, what, expected.c_str(), actual.c_str());
    }
}

void checkEqual(long long expected, long long actual, const char *what, const char *file, int line)
{
    ++g_checks;
    if (expected != actual)
    {
        ++g_failures;
        std::printf("FAILED %s(%d): %s expected %lld, actual %lld\n", file, line, what, expected, actual);
    }
}

int summary(const char *name)
{
    std::printf("%s: %d checks, %d failed\n", name, g_checks, g_failures);
    std::fflush(stdout);
    return g_failures ? 1 : 0;
}

namespace
{
    void removeTree(const std::wstring &path)
    {
        WIN32_FIND_DATAW found;
        const HANDLE find = FindFirstFileW((path + L"\\*").c_str(), &found);
        if (find != INVALID_HANDLE_VALUE)
        {
            do
            {
                const std::wstring name = found.cFileName;
                if (name == L"." || name == L"..")
                    continue;
                const std::wstring full = path + L"\\" + name;
                // never follow reparse points
                if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                    removeTree(full);
                else
                {
                    SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                    DeleteFileW(full.c_str());
                }
            } while (FindNextFileW(find, &found));
            FindClose(find);
        }
        RemoveDirectoryW(path.c_str());
    }
}

TempDirectory::TempDirectory(const wchar_t *prefix, bool makeCurrent)
{
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    static unsigned counter = 0;
    wchar_t name[MAX_PATH];
    swprintf_s(name, L"%sswgsetup_%s_%lu_%u_%u", temp, prefix, GetCurrentProcessId(), GetTickCount(), ++counter);
    m_path = name;
    CreateDirectoryW(m_path.c_str(), nullptr);
    if (makeCurrent)
    {
        wchar_t current[MAX_PATH];
        GetCurrentDirectoryW(MAX_PATH, current);
        m_previous = current;
        SetCurrentDirectoryW(m_path.c_str());
    }
}

TempDirectory::~TempDirectory()
{
    if (!m_previous.empty())
        SetCurrentDirectoryW(m_previous.c_str());
    removeTree(m_path);
}

RegistrySandbox::RegistrySandbox(const wchar_t *name) : m_key(nullptr)
{
    wchar_t subKey[256];
    swprintf_s(subKey, L"Software\\SwgPreCU-Reconstruction-Tests\\%s-%lu", name, GetCurrentProcessId());
    m_subKey = subKey;
    DWORD disposition = 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, m_subKey.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &m_key, &disposition) != ERROR_SUCCESS)
    {
        m_key = nullptr;
        return;
    }
    if (RegOverridePredefKey(HKEY_CURRENT_USER, m_key) != ERROR_SUCCESS)
    {
        RegCloseKey(m_key);
        m_key = nullptr;
    }
}

void RegistrySandbox::clear()
{
    if (m_key)
        RegDeleteTreeW(m_key, nullptr);
}

RegistrySandbox::~RegistrySandbox()
{
    if (!m_key)
        return;
    RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
    RegCloseKey(m_key);
    RegDeleteTreeW(HKEY_CURRENT_USER, m_subKey.c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, m_subKey.c_str());
    HKEY parent = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\SwgPreCU-Reconstruction-Tests", 0, KEY_READ, &parent) == ERROR_SUCCESS)
    {
        DWORD subKeys = 0;
        DWORD values = 0;
        RegQueryInfoKeyW(parent, nullptr, nullptr, nullptr, &subKeys, nullptr, nullptr, &values, nullptr, nullptr, nullptr, nullptr);
        RegCloseKey(parent);
        if (subKeys == 0 && values == 0)
            RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\SwgPreCU-Reconstruction-Tests");
    }
}

std::vector<unsigned char> readFile(const std::wstring &path)
{
    std::vector<unsigned char> bytes;
    FILE *file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"rb") != 0 || !file)
        return bytes;
    unsigned char buffer[4096];
    size_t read = 0;
    while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
        bytes.insert(bytes.end(), buffer, buffer + read);
    std::fclose(file);
    return bytes;
}

bool writeFile(const std::wstring &path, const std::string &bytes)
{
    FILE *file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"wb") != 0 || !file)
        return false;
    const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    std::fclose(file);
    return ok;
}

bool copyFile(const std::wstring &from, const std::wstring &to)
{
    return CopyFileW(from.c_str(), to.c_str(), FALSE) != FALSE;
}

std::string bytesToPrintable(const std::vector<unsigned char> &bytes)
{
    std::string out;
    for (unsigned char c : bytes)
    {
        if (c == '\r')
            out += "\\r";
        else if (c == '\n')
            out += "\\n\n";
        else if (c == '\t')
            out += "\\t";
        else if (c < 32 || c > 126)
        {
            char hex[8];
            std::snprintf(hex, sizeof(hex), "\\x%02x", c);
            out += hex;
        }
        else
            out += static_cast<char>(c);
    }
    return out;
}

unsigned Random::next()
{
    m_state ^= m_state >> 12;
    m_state ^= m_state << 25;
    m_state ^= m_state >> 27;
    return static_cast<unsigned>((m_state * 0x2545F4914F6CDD1Dull) >> 32);
}

int Random::range(int lower, int upper)
{
    return lower + static_cast<int>(next() % static_cast<unsigned>(upper - lower + 1));
}

}
