// TestHarness.h -- minimal assertion helpers for the localization / messageDispatch tests.
#ifndef SWG_TESTS_LOWIMAGE_TESTHARNESS_H
#define SWG_TESTS_LOWIMAGE_TESTHARNESS_H

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace TestHarness
{
    inline int &failures() { static int f = 0; return f; }
    inline int &checks() { static int c = 0; return c; }
}

#define CHECK(cond)                                                                                                   \
    do {                                                                                                              \
        ++TestHarness::checks();                                                                                      \
        if (!(cond)) {                                                                                                \
            ++TestHarness::failures();                                                                                \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                               \
        }                                                                                                             \
    } while (0)

#define CHECK_EQ(a, b)                                                                                                \
    do {                                                                                                              \
        ++TestHarness::checks();                                                                                      \
        if (!((a) == (b))) {                                                                                          \
            ++TestHarness::failures();                                                                                \
            std::printf("FAIL %s:%d  %s == %s\n", __FILE__, __LINE__, #a, #b);                                        \
        }                                                                                                             \
    } while (0)

#define CHECK_STR(a, b)                                                                                               \
    do {                                                                                                              \
        ++TestHarness::checks();                                                                                      \
        if (std::strcmp((a), (b)) != 0) {                                                                             \
            ++TestHarness::failures();                                                                                \
            std::printf("FAIL %s:%d  \"%s\" != \"%s\"  (%s vs %s)\n", __FILE__, __LINE__, (a), (b), #a, #b);          \
        }                                                                                                             \
    } while (0)

#endif
