// Checks the production GroundScene/LocalMachineOptionManager save and reload
// path using an isolated working directory, never the user's client options.
#include "ConfigClientGame.h"
#include "Game.h"
#include "GroundScene.h"
#include "IffSource.h"
#include "LocalMachineOptionManager.h"
#include "PerThreadData.h"
#include "TestHarness.h"

#include <direct.h>
#include <process.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    class LocalFileProvider : public IffProvider
    {
    public:
        bool exists(const std::string &path) const override { std::ifstream f(path.c_str(), std::ios::binary); return f.good(); }
        bool read(const std::string &path, std::vector<uint8_t> &out) const override
        {
            std::ifstream f(path.c_str(), std::ios::binary);
            if (!f) return false;
            out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
            return !f.bad();
        }
    };
}

int main()
{
    char originalDirectory[4096];
    if (!_getcwd(originalDirectory, sizeof(originalDirectory))) return 2;
    char directory[96];
    std::snprintf(directory, sizeof(directory), "camera-persistence-%d", _getpid());
    // Fail if this directory already exists: never overwrite any previous run.
    if (_mkdir(directory) != 0 || _chdir(directory) != 0) return 2;

    PerThreadData::install();
    LocalFileProvider files;
    IffSource::setProvider(&files);
    ConfigClientGame::installDefaults();
    LocalMachineOptionManager::install();
    GroundScene::install();
    Game::setSpace(false);
    GroundScene::setFieldOfViewDegrees(91.0f);
    GroundScene::setFarPlane(1536.0f);
    Game::setSpace(true);
    GroundScene::setFarPlaneSpace(4096.0f);
    LocalMachineOptionManager::save();
    CHECK(files.exists("swgemu_machineoptions.iff"));
    GroundScene::remove();
    LocalMachineOptionManager::remove();

    // Reinstall is the process-start sequence: defaults then saved options.
    GroundScene::setFieldOfViewDegrees(70.0f);
    GroundScene::setFarPlane(512.0f);
    GroundScene::setFarPlaneSpace(1024.0f);
    LocalMachineOptionManager::install();
    GroundScene::install();
    CHECK(GroundScene::getFieldOfViewDegrees() == 91.0f);
    CHECK(GroundScene::getFarPlane() == 1536.0f);
    CHECK(GroundScene::getFarPlaneSpace() == 4096.0f);
    GroundScene::remove();
    LocalMachineOptionManager::remove();
    IffSource::setProvider(nullptr);
    std::remove("swgemu_machineoptions.iff");
    _chdir(originalDirectory);
    _rmdir(directory);
    std::printf("camera_option_persistence_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
