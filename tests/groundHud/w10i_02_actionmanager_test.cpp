// w10i_02_actionmanager_test -- CuiActionManager with expectations derived by hand from the behaviour of the original client:
//   * install creates the map of scene type -1 and sets the installed flag; the scene type starts as -1;
//   * addAction files the id under the CURRENT scene type through std::map::insert: a second add of an id is refused and the first action stays;
//   * performAction asks the current scene type's map first, then the map of -1, calls slot 1 (performAction) of the action found and answers its
//     result; false when no map has the id;
//   * removeAction(action) erases every entry holding the pointer from every scene type's map and answers the count; removeAction(id) erases the entry of the
//     current scene type, answering the action;
//   * remove frees an action marked as owned once even when it is filed under several ids (later entries with the same pointer are cleared first), never frees an
//     unowned action, and uninstalls.
#include "TestHarness.h"

#include "CuiActionManager.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <string>
#include <vector>

namespace
{
    struct CountingAction : CuiAction
    {
        CountingAction(bool result, int *destroyed = nullptr) : result(result), destroyed(destroyed), calls(0) {}
        ~CountingAction() { if (destroyed) ++*destroyed; }
        virtual bool performAction(const std::string &id, const Unicode::String &params) const
        {
            ++const_cast<CountingAction *>(this)->calls;
            const_cast<CountingAction *>(this)->lastId = id;
            const_cast<CountingAction *>(this)->lastParams = params;
            return result;
        }
        bool result;
        int *destroyed;
        int calls;
        std::string lastId;
        Unicode::String lastParams;
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    // ---- install: scene type -1, nothing registered ---------------------------------------------------------------------------------------------------
    CHECK(!CuiActionManager::isInstalled());
    CuiActionManager::install();
    CHECK(CuiActionManager::isInstalled());
    CHECK_EQ(CuiActionManager::getSceneType(), -1);
    CHECK_EQ(CuiActionManager::getActionCount(-1), 0);
    CHECK(!CuiActionManager::performAction("nothing", Unicode::String()));

    // ---- add under -1 (the initial scene type): found from every scene type ------------------------------------------------------------------------------
    CountingAction global(true);
    CHECK(CuiActionManager::addAction("global", &global, false));
    CHECK(!CuiActionManager::addAction("global", &global, false));                 // std::map::insert refuses a second add of the id
    CountingAction other(false);
    CHECK(!CuiActionManager::addAction("global", &other, false));
    CHECK(CuiActionManager::performAction("global", Unicode::narrowToWide("p")));
    CHECK_EQ(global.calls, 1);
    CHECK_EQ(other.calls, 0);                                                      // the first action stayed
    CHECK_STR(global.lastId.c_str(), "global");
    CHECK(global.lastParams == Unicode::narrowToWide("p"));
    CuiActionManager::setSceneType(1);
    CHECK_EQ(CuiActionManager::getSceneType(), 1);
    CHECK(CuiActionManager::performAction("global", Unicode::String()));           // scene 1 has no map: the -1 map answers
    CHECK_EQ(global.calls, 2);

    // ---- an action filed while scene type 0 is current belongs to that scene only --------------------------------------------------------------------------
    CuiActionManager::setSceneType(0);
    CountingAction ground(true);
    CHECK(CuiActionManager::addAction("ground", &ground, false));
    CHECK_EQ(CuiActionManager::getActionCount(0), 1);
    CHECK(CuiActionManager::performAction("ground", Unicode::String()));
    CuiActionManager::setSceneType(1);
    CHECK(!CuiActionManager::performAction("ground", Unicode::String()));          // not in the map of scene 1, not in the map of -1
    CuiActionManager::setSceneType(0);

    // the scene's own entry wins over the -1 entry of the same id; the other scene sees the -1 one
    CountingAction groundGlobal(false);
    CHECK(CuiActionManager::addAction("global", &groundGlobal, false));            // scene 0 has no "global" yet
    CHECK(!CuiActionManager::performAction("global", Unicode::String()));          // groundGlobal answers false
    CHECK_EQ(groundGlobal.calls, 1);
    CuiActionManager::setSceneType(-1);
    CHECK(CuiActionManager::performAction("global", Unicode::String()));
    CHECK_EQ(groundGlobal.calls, 1);

    // ---- removal ------------------------------------------------------------------------------------------------------------------------------------
    CuiActionManager::setSceneType(0);
    CountingAction shared(true);
    CHECK(CuiActionManager::addAction("a", &shared, false));
    CHECK(CuiActionManager::addAction("b", &shared, false));
    CuiActionManager::setSceneType(1);
    CHECK(CuiActionManager::addAction("c", &shared, false));
    CHECK_EQ(CuiActionManager::removeAction(&shared), 3);                          // every scene type's map is searched
    CHECK_EQ(CuiActionManager::removeAction(&shared), 0);
    CHECK(!CuiActionManager::performAction("c", Unicode::String()));
    CuiActionManager::setSceneType(0);
    CHECK(!CuiActionManager::performAction("a", Unicode::String()));
    CHECK(CuiActionManager::removeAction(std::string("ground")) == &ground);       // by id: the current scene type's entry, the action is returned
    CHECK(CuiActionManager::removeAction(std::string("ground")) == nullptr);
    CHECK(CuiActionManager::removeAction(std::string("global")) == &groundGlobal);
    CuiActionManager::setSceneType(-1);
    CHECK(CuiActionManager::removeAction(std::string("global")) == &global);
    CHECK_EQ(CuiActionManager::getActionCount(-1), 0);

    // ---- remove: an owned action registered under two ids is freed once, an unowned one never -------------------------------------------------------------
    int destroyedOwned = 0;
    int destroyedLoose = 0;
    CuiActionManager::setSceneType(-1);
    CountingAction *const owned = new CountingAction(true, &destroyedOwned);
    CountingAction *const loose = new CountingAction(true, &destroyedLoose);
    CHECK(CuiActionManager::addAction("owned1", owned, true));
    CHECK(CuiActionManager::addAction("owned2", owned, true));
    CHECK(CuiActionManager::addAction("loose", loose, false));
    CuiActionManager::remove();                                                    // the later entry's pointer is cleared before the first is freed: one delete
    CHECK(!CuiActionManager::isInstalled());
    CHECK_EQ(destroyedOwned, 1);
    CHECK_EQ(destroyedLoose, 0);
    delete loose;
    CHECK_EQ(destroyedLoose, 1);
    CHECK(!CuiActionManager::performAction("owned1", Unicode::String()));          // not installed: nothing answers

    // reinstall: a clean manager
    CuiActionManager::install();
    CHECK_EQ(CuiActionManager::getActionCount(-1), 0);
    CuiActionManager::remove();

    if (TestHarness::failures())
    {
        std::printf("%d FAILURES of %d checks\n", TestHarness::failures(), TestHarness::checks());
        return 1;
    }
    std::printf("w10i_02_actionmanager_test: %d checks passed\n", TestHarness::checks());
    return 0;
}
