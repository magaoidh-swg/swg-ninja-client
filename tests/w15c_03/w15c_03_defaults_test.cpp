// ensureDefaultAppearanceExists (SetupSharedObjectCore::Data +0x15 -> AppearanceTemplateList::install) and the SetupClientObject::Data SPI_GETMOUSE hook.
#include "AppearanceTemplateList.h"
#include "ConfigSharedObject.h"
#include "SetupClientObject.h"
#include "SetupSharedObjectCore.h"

#include <cstdio>
#include <cstring>
#include <exception>
#include <vector>
#include <cstdint>

#include "Fatal.h"
#include "PerThreadData.h"

namespace
{
    int g_failures = 0;
    void check(bool ok, const char *what) { std::printf("%s: %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++g_failures; }

    bool existsDefault(const char *path) { return std::strcmp(path, "appearance/defaultappearance.apt") == 0; }
    bool existsNothing(const char *) { return false; }
    bool readNothing(const char *, std::vector<uint8_t> &) { return false; }
    bool notLogging() { return false; }
    void touchNothing(const char *) {}
}

int main()
{
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();

    // the original Data constructor leaves +0x15 true for WinMain; the generic default here stays false for the older tests, SwgClient sets it (ClientMain.cpp)
    SetupSharedObjectCore::Data data;
    check(!data.ensureDefaultAppearanceExists, "SetupSharedObjectCore::Data generic default unchanged (false)");
    SetupClientObject::Data clientData;
    check(clientData.applyMouseAcceleration == nullptr, "SetupClientObject::Data hook defaults to null (tests log UNIMPLEMENTED)");

    AppearanceTemplateList::FileProvider missing = { &existsNothing, &readNothing, &notLogging, &touchNothing };
    AppearanceTemplateList::setFileProvider(&missing);
    bool threw = false;
    try { AppearanceTemplateList::install(true, true); } catch (const std::exception &e) { threw = true; std::printf("  (%s)%c", e.what(), 10); }
    check(threw, "install(ensureDefaultAppearanceExists = true) Fatals when the default appearance is missing");

    AppearanceTemplateList::remove();   // install marks itself installed before it Fatals

    AppearanceTemplateList::FileProvider present = { &existsDefault, &readNothing, &notLogging, &touchNothing };
    AppearanceTemplateList::setFileProvider(&present);
    threw = false;
    try { AppearanceTemplateList::install(true, true); } catch (const std::exception &e) { threw = true; std::printf("  (%s)%c", e.what(), 10); }
    check(!threw, "install(ensureDefaultAppearanceExists = true) passes when appearance/defaultappearance.apt exists");

    return g_failures ? 1 : 0;
}
