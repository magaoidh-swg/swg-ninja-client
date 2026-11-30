// UnitCommon.h -- TEST-ONLY helpers of the community manager unit test (check macros, scratch directory and file helpers, a Crc shortcut).
#ifndef SWG_TESTS_COMMUNITYMANAGERS_UNITCOMMON_H
#define SWG_TESTS_COMMUNITYMANAGERS_UNITCOMMON_H

#include "TestHarness.h"
#include "TestHosts.h"
#include "TestTables.h"

#include "Crc.h"

#include <cstdio>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define CHK(cond, msg)                                                                                                \
    do {                                                                                                              \
        ++TestHarness::checks();                                                                                      \
        if (!(cond)) {                                                                                                \
            ++TestHarness::failures();                                                                                \
            std::printf("FAIL %s:%d  %s  [%s]\n", __FILE__, __LINE__, #cond, msg);                                    \
        }                                                                                                             \
    } while (0)

// compares two Unicode::Strings, printing both on a mismatch
#define CHKU(actual, expected, msg)                                                                                   \
    do {                                                                                                              \
        ++TestHarness::checks();                                                                                      \
        const Unicode::String a_ = (actual);                                                                          \
        const Unicode::String e_ = (expected);                                                                        \
        if (a_ != e_) {                                                                                               \
            ++TestHarness::failures();                                                                                \
            std::printf("FAIL %s:%d  %s\n    actual:   %s\n    expected: %s\n", __FILE__, __LINE__, msg,              \
                        CommunityTest::hexOf(a_).c_str(), CommunityTest::hexOf(e_).c_str());                          \
        }                                                                                                             \
    } while (0)

// compares two std::strings, printing both on a mismatch
#define CHKS(actual, expected, msg)                                                                                   \
    do {                                                                                                              \
        ++TestHarness::checks();                                                                                      \
        const std::string a_ = (actual);                                                                              \
        const std::string e_ = (expected);                                                                            \
        if (a_ != e_) {                                                                                               \
            ++TestHarness::failures();                                                                                \
            std::printf("FAIL %s:%d  %s\n    actual:   %s\n    expected: %s\n", __FILE__, __LINE__, msg,              \
                        a_.c_str(), e_.c_str());                                                                      \
        }                                                                                                             \
    } while (0)

void testMatchMakingId();
void testProse();
void testCommunityManager();
void testClientTextManager();
void testCustomerServiceManager();
void testMatchMakingManager();

namespace UnitCommon
{
    inline uint32_t crc(const char *s) { return Crc::normalizeAndCalculate(s); }

    // a UTF-16 string as the IFF chunks store it: int32 count, then the units
    inline std::string utf16Chunk(const Unicode::String &s)
    {
        std::string out;
        CmTables::le32(out, static_cast<uint32_t>(s.size()));
        for (size_t i = 0; i < s.size(); ++i)
        {
            out += static_cast<char>(s[i] & 0xff);
            out += static_cast<char>(s[i] >> 8);
        }
        return out;
    }

    inline std::string readFileBytes(const std::string &path, bool *exists = nullptr)
    {
        std::string out;
        FILE *fp = std::fopen(path.c_str(), "rb");
        if (exists)
            *exists = fp != nullptr;
        if (!fp)
            return out;
        char b[1024];
        size_t n;
        while ((n = std::fread(b, 1, sizeof(b), fp)) > 0)
            out.append(b, n);
        std::fclose(fp);
        return out;
    }
    inline void writeFileBytes(const std::string &path, const std::string &bytes)
    {
        FILE *fp = std::fopen(path.c_str(), "wb");
        if (fp)
        {
            std::fwrite(bytes.data(), 1, bytes.size(), fp);
            std::fclose(fp);
        }
    }

    // makes `name` (beside the working directory) the working directory: the profile paths are relative; returns the previous directory
    inline std::string enterScratchDirectory(const char *name)
    {
        char original[MAX_PATH];
        GetCurrentDirectoryA(MAX_PATH, original);
        const std::string dir = std::string(original) + "\\" + name;
        CreateDirectoryA(dir.c_str(), 0);
        SetCurrentDirectoryA(dir.c_str());
        return original;
    }
    inline void makeProfileDirectories(const CommunityTest::World &world)
    {
        CreateDirectoryA("profiles", 0);
        CreateDirectoryA(("profiles\\" + world.login).c_str(), 0);
        CreateDirectoryA(("profiles\\" + world.login + "\\" + world.cluster).c_str(), 0);
    }
    inline void removeFile(const std::string &p) { DeleteFileA(p.c_str()); }
}

#endif
