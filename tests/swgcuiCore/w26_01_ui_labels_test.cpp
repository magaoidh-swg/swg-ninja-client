// w26_01_ui_labels_test.cpp -- the command name in the tooltips of the HUD button bar.  A key in the wrong case shows the raw tooltip "cmd_ui_n:[CMD_uiInventoryClose] (CTRL+I)":
// CuiMessageQueueManager::constructTooltipForObject calls CuiKeymap::getCommandName, which lower cases the command (Unicode::toLower)
// before it builds StringId("cmd_ui_n", name); the string table keys are lower case.  This test checks the tooltip with an in-memory "cmd_ui_n" table whose key is lower case
// (as in the client's cmd_ui_n.stf), for a command given in mixed case, as the .ui files give it.  No client install is needed.
#include "TestHarness.h"
#include "CuiCoreTestSupport.h"
#include "CuiMessageQueueManager.h"
#include "Fatal.h"
#include "InputMap.h"
#include "LocalizationManager.h"
#include "PerThreadData.h"
#include "SwgCuiCoreHost.h"
#include "TreeFileFactory.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace CuiTest;

namespace
{
    void installTable(const char *key, const char *text)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        std::vector<uint8_t> v;
        auto put32 = [&v](uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
        const std::string t(text), k(key);
        put32(0xabcd);
        v.push_back(1);
        put32(100);
        put32(1);
        put32(1); put32(0); put32(static_cast<uint32_t>(t.size()));
        for (size_t i = 0; i < t.size(); ++i) { v.push_back(static_cast<uint8_t>(t[i])); v.push_back(0); }
        put32(1); put32(static_cast<uint32_t>(k.size()));
        for (size_t i = 0; i < k.size(); ++i) v.push_back(static_cast<uint8_t>(k[i]));
        MemoryFileFactory *f = new MemoryFileFactory;
        f->add("string/en/cmd_ui_n.stf", v);
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    void testTooltip()
    {
        std::printf("-- command icon tooltip\n");
        installTable("cmd_uiinventoryclose", "Inventory");
        UIPage *top = loadPage("<Page Name='top' Size='200,100'>"
                               "<Button Name='inv' DragType='Command' CmdName='CMD_uiInventoryClose'/>"
                               "</Page>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        SwgCuiCoreHost::services().getGameInputMap = []() -> InputMap * { return reinterpret_cast<InputMap *>(0x1000); };
        SwgCuiCoreHost::services().getInputMapKeyBinding = [](InputMap &, const std::string &, Unicode::String &binding) { binding = Unicode::narrowToWide("CTRL+I"); return true; };
        UIString tooltip;
        CHECK(CuiMessageQueueManager::constructTooltipForObject(*top->GetChild("inv"), tooltip));
        const std::string text = UIUnicode::wideToNarrow(tooltip);
        std::printf("   tooltip: %s\n", text.c_str());
        CHECK_EQ(text, std::string("Inventory (CTRL+I)"));
        CHECK(text.find("cmd_ui_n") == std::string::npos && text.find('[') == std::string::npos);
        SwgCuiCoreHost::services().getGameInputMap = nullptr;
        SwgCuiCoreHost::services().getInputMapKeyBinding = nullptr;
        LocalizationManager::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        PerThreadData::install();
        testTooltip();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
