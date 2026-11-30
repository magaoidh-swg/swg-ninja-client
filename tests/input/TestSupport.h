// TestSupport.h -- assertion helpers for the input tests (same shape as tests/foundation/TestHarness.h; kept local so tests/input builds standalone).
#ifndef SWG_INPUT_TESTSUPPORT_H
#define SWG_INPUT_TESTSUPPORT_H

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace TestSupport
{
    inline int &failures() { static int f = 0; return f; }
    inline int &checks() { static int c = 0; return c; }
    inline int finish(const char *name)
    {
        std::printf("%s: %d checks, %d failures\n", name, checks(), failures());
        return failures() ? 1 : 0;
    }
}

#define CHECK(cond)                                                                                           \
    do {                                                                                                      \
        ++TestSupport::checks();                                                                              \
        if (!(cond)) {                                                                                        \
            ++TestSupport::failures();                                                                        \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                       \
        }                                                                                                     \
    } while (0)

#define CHECK_EQ(a, b)                                                                                        \
    do {                                                                                                      \
        ++TestSupport::checks();                                                                              \
        if (!((a) == (b))) {                                                                                  \
            ++TestSupport::failures();                                                                        \
            std::printf("FAIL %s:%d  %s == %s\n", __FILE__, __LINE__, #a, #b);                                \
        }                                                                                                     \
    } while (0)

#define CHECK_STR(a, b)                                                                                       \
    do {                                                                                                      \
        ++TestSupport::checks();                                                                              \
        if (std::string(a) != std::string(b)) {                                                               \
            ++TestSupport::failures();                                                                        \
            std::printf("FAIL %s:%d  \"%s\" != \"%s\"  (%s vs %s)\n", __FILE__, __LINE__, std::string(a).c_str(), std::string(b).c_str(), #a, #b); \
        }                                                                                                     \
    } while (0)

#endif
