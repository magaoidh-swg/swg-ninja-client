// cuinetworkmanagers_unit_test.cpp -- behaviour of the network facing CUI managers (src/client/cuiGame/managers).  The expected values are derived by hand.
#include "NmTestSupport.h"

#include "PerThreadData.h"

#include <filesystem>

namespace nm
{
    void testSystemMessage();   // unit_system.cpp
    void testPoi();             // unit_system.cpp
    void testSkill();           // unit_skill.cpp
    void testConversation();    // unit_conversation.cpp
    void testPersistentMessage();   // unit_mail.cpp
    void testInventory();           // unit_inventory.cpp
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // CuiSkillManager::setExpMonitorSkill saves the option files into the working directory: run in a scratch directory
    {
        std::error_code ec;
        const std::filesystem::path scratch = std::filesystem::temp_directory_path(ec) / "swg_cuinetworkmanagers_test";
        std::filesystem::create_directories(scratch, ec);
        std::filesystem::current_path(scratch, ec);
    }
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *text) { std::printf("FATAL: %s\n", text); });
    FoundationDebug::setReportSink(&nm::warnSink);

    nm::testSystemMessage();
    nm::testPoi();
    nm::testSkill();
    nm::testConversation();
    nm::testPersistentMessage();
    nm::testInventory();

    std::printf("cuinetworkmanagers_unit_test: %d checks, %d failures\n", nm::checks(), nm::failures());
    return nm::failures() == 0 ? 0 : 1;
}
