// Cui3dTestSupport.h -- shared set-up of the cuiWidgets3d tests.
#ifndef SWG_TESTS_CUIWIDGETS3D_CUI3DTESTSUPPORT_H
#define SWG_TESTS_CUIWIDGETS3D_CUI3DTESTSUPPORT_H

#include "AbstractFile.h"
#include "CellProperty.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Transform.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace Cui3dTest
{
    // every string table is missing: StringId::localize gives "[table]:text"
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return nullptr; }
    };

    // a crash prints the faulting address (the test executables are linked with /MAP) instead of ending silently
    inline LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
    {
        std::printf("CRASH: exception 0x%08lx at 0x%p (module base 0x%p)\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress,
                    static_cast<void *>(GetModuleHandleA(nullptr)));
        std::fflush(stdout);
        return EXCEPTION_EXECUTE_HANDLER;
    }

    // The engine state the tests touch: per-thread data, Transform, the block managers, Object / CellProperty with the NetworkIdManager hooks and a
    // LocalizationManager without string tables.  Fatal throws.
    inline void installEnvironment()
    {
        static bool installed = false;
        if (installed)
            return;
        installed = true;
        SetUnhandledExceptionFilter(&crashFilter);
        FoundationDebug::setThrowOnFatal(true);
        PerThreadData::install();
        Transform::install();
        Transform::useSseMultiply(false);
        MemoryBlockManager::install(false);
        ObjectExternals::resetHooks();
        ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        ObjectExternals::installContainerHooks();
        Object::install(true);
        CellProperty::install();
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }
}

#endif
