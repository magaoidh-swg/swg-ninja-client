// SetupTestSupport.h -- helpers shared by the SwgClientSetup tests (not part of the product).
#ifndef SWG_TESTS_SETUP_TEST_SUPPORT_H
#define SWG_TESTS_SETUP_TEST_SUPPORT_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

namespace SetupTest
{
    extern int g_failures;
    extern int g_checks;

    void check(bool condition, const char *expression, const char *file, int line);
    void checkEqual(const std::wstring &expected, const std::wstring &actual, const char *what, const char *file, int line);
    void checkEqual(const std::string &expected, const std::string &actual, const char *what, const char *file, int line);
    void checkEqual(long long expected, long long actual, const char *what, const char *file, int line);
    int summary(const char *name);   // prints the totals, returns the process exit code

    // a fresh directory under %TEMP% (removed by the destructor) that is also the current directory while the object lives
    class TempDirectory
    {
    public:
        explicit TempDirectory(const wchar_t *prefix, bool makeCurrent = true);
        ~TempDirectory();
        TempDirectory(const TempDirectory &) = delete;
        TempDirectory &operator=(const TempDirectory &) = delete;
        const std::wstring &path() const { return m_path; }
        std::wstring file(const wchar_t *name) const { return m_path + L"\\" + name; }

    private:
        std::wstring m_path;
        std::wstring m_previous;
    };

    // HKEY_CURRENT_USER redirected to HKCU\Software\SwgPreCU-Reconstruction-Tests\<name>-<pid> for the lifetime of the object
    // (RegOverridePredefKey): code under test that opens HKEY_CURRENT_USER\... never reaches the user's real keys
    class RegistrySandbox
    {
    public:
        explicit RegistrySandbox(const wchar_t *name);
        ~RegistrySandbox();
        RegistrySandbox(const RegistrySandbox &) = delete;
        RegistrySandbox &operator=(const RegistrySandbox &) = delete;
        bool ok() const { return m_key != nullptr; }
        void clear();   // deletes everything below the sandbox root

    private:
        HKEY m_key;
        std::wstring m_subKey;
    };

    std::vector<unsigned char> readFile(const std::wstring &path);
    bool writeFile(const std::wstring &path, const std::string &bytes);
    bool copyFile(const std::wstring &from, const std::wstring &to);
    std::string bytesToPrintable(const std::vector<unsigned char> &bytes);

    // deterministic generator (xorshift64*)
    class Random
    {
    public:
        explicit Random(unsigned long long seed) : m_state(seed ? seed : 0x9e3779b97f4a7c15ull) {}
        unsigned next();
        int range(int lower, int upper);   // inclusive
        bool chance(int percent) { return range(0, 99) < percent; }

    private:
        unsigned long long m_state;
    };
}

#define SETUP_CHECK(x) SetupTest::check((x), #x, __FILE__, __LINE__)
#define SETUP_CHECK_EQ(expected, actual) SetupTest::checkEqual((expected), (actual), #actual, __FILE__, __LINE__)

#endif
