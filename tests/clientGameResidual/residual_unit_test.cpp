// residual_unit_test.cpp -- runner of the clientGame residual known-answer tests.
#include "ResidualTest.h"

#include "MemoryBlockManager.h"
#include "Object.h"
#include "PerThreadData.h"
#include "Transform.h"

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();      // the foundation services the libraries use (ExitChain)
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    Object::install(false);

    testSpecies();
    testInputActivityManager();
    testClientHeadTracking();
    testSunTrackingObject();
    testGameAnimationMessageCallback();
    testPreloadedAssetManager();
    testDroidProgramSizeManager();
    testOverheadMap();

    std::printf("\n%d checks, %d failures\n", ResidualTest::checks(), ResidualTest::failures());
    return ResidualTest::failures() == 0 ? 0 : 1;
}
