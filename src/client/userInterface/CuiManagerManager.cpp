// CuiManagerManager.cpp -- see CuiManagerManager.h.
#include "CuiManagerManager.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "DebugFlags.h"
#include "Fatal.h"

#include <cstdio>
#include <map>

namespace
{
    // install: the calls of in order
    const unsigned int kInstall[] = {
        0x8cc0c0, 0xa02d60, 0x9051b0, 0x883ba0, 0x91b6c0, 0x8a0bf0, 0x9ea920, 0x8d8c60, 0x8c74a0, 0x8e70d0, 0x9c8500, 0x969680, 0xa45cc0,
        0x9530f0,    // takes the root page
        0x895780, 0x9d4000, 0x8afd90, 0x9704b0, 0x989320, 0x99d0b0, 0x9e8ab0, 0xa27ad0, 0x9004c0, 0x978350, 0x8a58b0, 0x8efd90, 0x898490, 0x8abd20,
        0x9566c0, 0x929610, 0xa19480, 0x97fd60, 0xa149b0, 0xa12880, 0x90fa10, 0x9ccb50, 0xa110c0, 0x93f1c0, 0xa0f380, 0x9430b0, 0xa0d800
    };
    // remove: the calls of in order; 0 = the mediator garbage collection loop
    const unsigned int kRemove[] = {
        0xa0d8f0, 0x9431a0, 0xa0f3a0, 0x93f220, 0xa11320, 0x9ccb70, 0xa12b90, 0xa14a40, 0x97fd70, 0xa1a120, 0x929970, 0x8abe80, 0x8988e0, 0x8f0380, 0x8a5c80,
        0x9785f0, 0x900930, 0xa27ae0, 0x99d780, 0x989da0, 0x9706b0, 0x8b0070, 0x9d4fc0, 0x895960, 0x953940, 0xa463b0, 0x969820, 0x9c8510, 0x8e71b0, 0x8c7c30,
        0x8d9020, 0x9eaa40, 0x8a0e50, 0x91b920, 0x883cd0, 0xa08c90,
        0,
        0x9106d0, 0x9e8c50, 0x9051d0, 0x8cc240, 0x956850
    };
    // update: the calls of in order (the ones marked take the frame time)
    const unsigned int kUpdate[] = { 0x8a8a00, 0x9d6620, 0x4d3150, 0x9cd340, 0x97b560, 0x940ce0, 0x9698c0, 0x8d9170, 0x8f3400, 0xa4a320, 0x943300 };

    typedef std::map<unsigned int, CuiManagerManager::Handler> HandlerMap;
    HandlerMap s_handlers[3];

    std::vector<unsigned int> *s_steps[3] = { nullptr, nullptr, nullptr };

    bool s_testSkillSystem = false;           // debug flag ClientUserInterface/testSkillSystem
    bool s_testSkillSystemVerbose = false;    // debug flag ClientUserInterface/testSkillSystemVerbose

    void defaultFactoryInstall(const CuiManagerManager::StepArgs &) { CuiMediatorFactory::install(); }
    void defaultFactoryRemove(const CuiManagerManager::StepArgs &) { CuiMediatorFactory::remove(); }
    void defaultMessageBoxInstall(const CuiManagerManager::StepArgs &) { CuiMessageBox::install(); }
    void defaultMessageBoxRemove(const CuiManagerManager::StepArgs &) { CuiMessageBox::remove(); }

    void installDefaults()
    {
        s_handlers[CuiManagerManager::Install][0x883ba0] = &defaultFactoryInstall;
        s_handlers[CuiManagerManager::Remove][0x883cd0] = &defaultFactoryRemove;
        s_handlers[CuiManagerManager::Install][0x895780] = &defaultMessageBoxInstall;
        s_handlers[CuiManagerManager::Remove][0x895960] = &defaultMessageBoxRemove;
    }

    bool defaultsInstalled = false;

    void ensureDefaults()
    {
        if (!defaultsInstalled)
        {
            defaultsInstalled = true;
            installDefaults();
        }
    }

    void runStep(CuiManagerManager::Phase phase, unsigned int address, const CuiManagerManager::StepArgs &args)
    {
        ensureDefaults();
        const HandlerMap::const_iterator it = s_handlers[phase].find(address);
        if (it != s_handlers[phase].end() && it->second)
        {
            it->second(args);
            return;
        }
        char text[96];
        std::snprintf(text, sizeof(text), "CuiManagerManager %s step 0x%06x", phase == CuiManagerManager::Install ? "install" : phase == CuiManagerManager::Remove ? "remove" : "update", address);
        CuiMediatorHost::reportUnimplemented(text);
    }
}

const std::vector<unsigned int> &CuiManagerManager::steps(Phase phase)
{
    if (!s_steps[phase])
    {
        s_steps[phase] = new std::vector<unsigned int>;
        switch (phase)
        {
        case Install: s_steps[phase]->assign(kInstall, kInstall + sizeof(kInstall) / sizeof(kInstall[0])); break;
        case Remove: s_steps[phase]->assign(kRemove, kRemove + sizeof(kRemove) / sizeof(kRemove[0])); break;
        case Update: s_steps[phase]->assign(kUpdate, kUpdate + sizeof(kUpdate) / sizeof(kUpdate[0])); break;
        }
    }
    return *s_steps[phase];
}

bool CuiManagerManager::setHandler(Phase phase, unsigned int address, const Handler &handler)
{
    ensureDefaults();
    const std::vector<unsigned int> &list = steps(phase);
    bool found = false;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i] == address && address != 0)
            found = true;
    if (!found)
        return false;
    s_handlers[phase][address] = handler;
    return true;
}

void CuiManagerManager::clearHandlers()
{
    for (int i = 0; i < 3; ++i)
        s_handlers[i].clear();
    defaultsInstalled = false;
}

void CuiManagerManager::install(UIPage *rootPage)
{
    StepArgs args;
    args.rootPage = rootPage;
    const std::vector<unsigned int> &list = steps(Install);
    for (size_t i = 0; i < list.size(); ++i)
        runStep(Install, list[i], args);

    // after the last step the two skill system debug flags are registered (DebugFlags::registerFlag, every install) and, when
    // testSkillSystem is set, the skill system self test(testSkillSystemVerbose) runs.  That test belongs to the skill system, not to this package.
    DebugFlags::registerFlag(s_testSkillSystem, "ClientUserInterface", "testSkillSystem");
    DebugFlags::registerFlag(s_testSkillSystemVerbose, "ClientUserInterface", "testSkillSystemVerbose");
    if (s_testSkillSystem)
        CuiMediatorHost::reportUnimplemented(s_testSkillSystemVerbose ? "CuiManagerManager install: skill system test (verbose)"
                                                                      : "CuiManagerManager install: skill system test");
}

void CuiManagerManager::remove()
{
    StepArgs args;
    const std::vector<unsigned int> &list = steps(Remove);
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (list[i] != 0)
        {
            runStep(Remove, list[i], args);
            continue;
        }

        // the mediator garbage collection loop
        int count = CuiMediator::getRemainingMediatorCount();
        bool stuck = false;
        while (count != 0)
        {
            CuiMediator::garbageCollect(true);
            const int after = CuiMediator::getRemainingMediatorCount();
            const bool changed = after != count;
            count = after;
            if (!changed)
            {
                stuck = count != 0;
                break;
            }
        }
        if (stuck)
        {
            Warning("Possibly unable to garbage collect all mediators:");
            std::string report;
            CuiMediator::debugPrintMediators(report);
            Warning("\n%s", report.c_str());
        }
    }
}

void CuiManagerManager::update(float elapsedTime)
{
    StepArgs args;
    args.elapsedTime = elapsedTime;
    const std::vector<unsigned int> &list = steps(Update);
    for (size_t i = 0; i < list.size(); ++i)
        runStep(Update, list[i], args);
}
