// w29_06_config_test -- ConfigClientGame::getShowClientRegionChanges: the install reads [ClientGame] showClientRegionChanges with the
// default TRUE (ConfigFile::getKeyBool(section, key, true)), so "You have entered <region>" is shown unless the config switches it off.
#include "ConfigClientGame.h"
#include "ConfigFile.h"

#include <cstdio>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    ConfigClientGame::installDefaults();
    CHECK(ConfigClientGame::getShowClientRegionChanges());

    ConfigFile none;
    ConfigClientGame::install(none);
    CHECK(ConfigClientGame::getShowClientRegionChanges());          // no key: the install's default is true

    ConfigFile off;
    CHECK(off.loadString("[ClientGame]\nshowClientRegionChanges=0\n", "."));
    ConfigClientGame::install(off);
    CHECK(!ConfigClientGame::getShowClientRegionChanges());

    ConfigFile on;
    CHECK(on.loadString("[ClientGame]\nshowClientRegionChanges=1\n", "."));
    ConfigClientGame::install(on);
    CHECK(ConfigClientGame::getShowClientRegionChanges());

    ConfigClientGame::remove();
    std::printf("w29_06_config_test: %d failures\n", g_failures);
    return g_failures ? 1 : 0;
}
