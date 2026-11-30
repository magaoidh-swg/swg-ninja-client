// ResidualTest.h -- assertion helpers of the clientGame residual tests.
#ifndef SWG_TESTS_RESIDUAL_RESIDUALTEST_H
#define SWG_TESTS_RESIDUAL_RESIDUALTEST_H

#include <cstdio>
#include <cstdlib>
#include <string>

namespace ResidualTest
{
    inline int &checks() { static int n = 0; return n; }
    inline int &failures() { static int n = 0; return n; }
    inline void check(bool ok, const char *what, const char *file, int line)
    {
        ++checks();
        if (!ok)
        {
            ++failures();
            std::printf("FAIL %s:%d  %s\n", file, line, what);
        }
    }
}

#define CHK(cond, what) ResidualTest::check((cond), what, __FILE__, __LINE__)

// the test sections (one per file)
void testSpecies();
void testInputActivityManager();
void testClientHeadTracking();
void testSunTrackingObject();
void testGameAnimationMessageCallback();
void testPreloadedAssetManager();
void testDroidProgramSizeManager();
void testOverheadMap();

#endif
