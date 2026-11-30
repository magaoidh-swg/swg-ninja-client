// w10i_03_misc_unit_test.cpp -- SwgCuiNews and SwgCuiIMEIndicator with hand-derived expectations:
//   * SwgCuiNews looks up buttonBack, buttonNext, buttonIntro, text and image in the CodeData of its page (FATAL when one is missing); performActivate gives the three
//     buttons the mediator as their callback, performDeactivate takes it away again;
//   * SwgCuiIMEIndicator makes the window sticky visible and sizes it with its saved settings;
//   * SwgCuiMiscSetup registers "News" -> "/News" and "WS_IMEIndicator" -> "/pda.ime" (a workspace window);
//   * CuiIMEIndicator shows the window only for the Win32 IME's own enabled flag, not for the flag text boxes set in the UI's IME manager.
#include "TestHarness.h"
#include "../inventory/InventoryTestSupport.h"

#include "CuiIMEIndicator.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "PerThreadData.h"
#include "SwgCuiIMEIndicator.h"
#include "SwgCuiMiscSetup.h"
#include "SwgCuiNews.h"
#include "UIButton.h"
#include "UIIMEManager.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UIText.h"

using namespace InventoryTest;

namespace
{
    void testNews()
    {
        std::printf("-- SwgCuiNews: the CodeData lookups of and the button callbacks of\n");
        UIPage *const top = loadPage("<Page Name='top' Size='800,600'><Page Name='news' Size='400,300'><Data Name='CodeData'/><Button Name='buttonBack'/><Button Name='buttonNext'/>"
                                     "<Button Name='buttonIntro'/><Text Name='text'/><Image Name='image'/></Page></Page>", "news");
        CHECK(top != nullptr);
        if (!top)
            return;
        SwgCuiNews *const news = new SwgCuiNews(*top);
        news->fetch();
        CHECK(news->getButtonBack() && news->getButtonNext() && news->getButtonIntro() && news->getText() && news->getImage());
        CHECK(news->getButtonBack()->GetName() == "buttonBack" && news->getButtonIntro()->GetName() == "buttonIntro" && news->getText()->GetName() == "text");
        UIEventCallback *const callback = news;
        CHECK(!news->getButtonBack()->HasCallback(callback) && !news->getButtonNext()->HasCallback(callback) && !news->getButtonIntro()->HasCallback(callback));
        news->activate();
        CHECK(news->isActive());
        CHECK(news->getButtonBack()->HasCallback(callback) && news->getButtonNext()->HasCallback(callback) && news->getButtonIntro()->HasCallback(callback));
        news->deactivate();
        CHECK(!news->getButtonBack()->HasCallback(callback) && !news->getButtonNext()->HasCallback(callback) && !news->getButtonIntro()->HasCallback(callback));
        news->release();
        CuiMediator::garbageCollect(true);
    }

    void testNewsMissingWidget()
    {
        std::printf("-- SwgCuiNews: a page without the image is a FATAL, like the CodeData lookup of the original\n");
        UIPage *const top = loadPage("<Page Name='top' Size='800,600'><Page Name='news' Size='400,300'><Data Name='CodeData'/><Button Name='buttonBack'/><Button Name='buttonNext'/>"
                                     "<Button Name='buttonIntro'/><Text Name='text'/></Page></Page>", "news");
        CHECK(top != nullptr);
        if (!top)
            return;
        bool threw = false;
        try
        {
            SwgCuiNews *const news = new SwgCuiNews(*top);
            news->fetch();
            news->release();
        }
        catch (const std::exception &)
        {
            threw = true;
        }
        CHECK(threw);
        CuiMediator::garbageCollect(true);
    }

    void testIMEIndicator()
    {
        std::printf("-- SwgCuiIMEIndicator: sticky visible, saved size / location settings\n");
        UIPage *const top = loadPage("<Page Name='top' Size='800,600'><Page Name='ime' Size='120,30'/></Page>", "ime");
        CHECK(top != nullptr);
        if (!top)
            return;
        SwgCuiIMEIndicator *const indicator = new SwgCuiIMEIndicator(*top);
        indicator->fetch();
        CHECK(indicator->hasState(CuiMediator::MS_stickyVisible));
        CHECK(!indicator->hasState(CuiMediator::MS_settingsAutoSize));      // the size is not saved
        CHECK(indicator->hasState(CuiMediator::MS_settingsAutoLoc));        // the location is
        indicator->release();
        CuiMediator::garbageCollect(true);
    }

    // A former bug: the chat box enables the UI's IME manager (a UINullIMEManager on a non-"ja" client, CuiManager::install), and the indicator asked that
    // manager, so every HUD rebuild after typing in chat opened /pda.ime with "[ui_ime_indicator_text:ime_indicator]".  The original asks the CuiIMEManager's own
    // flag, which only the Win32 IME's SetEnabled sets.
    void testIMEIndicatorFlag()
    {
        std::printf("-- CuiIMEIndicator: shown only for the Win32 IME's own flag, not for what a text box sets in the UI's IME manager\n");
        CuiIMEIndicator::reset();
        CHECK(!CuiIMEIndicator::isEnabled());
        UIIMEManager &uiIme = UIManager::gUIManager().getUIIMEManager();
        uiIme.SetEnabled(true);                                             // what a selected chat text box does
        CHECK(uiIme.GetEnabled());
        CHECK(!CuiIMEIndicator::isEnabled());                               // the indicator's GetEnabled does not follow it
        CuiMediatorFactory::install();
        CuiIMEIndicator::setIndicator("WS_IMEIndicator");
        CuiIMEIndicator::activate(true);                                    // createHud's call: flag off -> deactivate, no window
        CHECK(CuiIMEIndicator::getIndicatorName() == "WS_IMEIndicator");
        CHECK(!CuiIMEIndicator::isEnabled());
        CuiIMEIndicator::setEnabled(true);                                  // a Win32 IME ("ja" locale) would set it
        CHECK(CuiIMEIndicator::isEnabled());
        CuiIMEIndicator::reset();
        CHECK(!CuiIMEIndicator::isEnabled() && CuiIMEIndicator::getIndicatorName().empty());
        CuiMediatorFactory::remove();
        uiIme.SetEnabled(false);
    }

    void testRegistrations()
    {
        std::printf("-- SwgCuiMiscSetup: News -> /News, WS_IMEIndicator -> /pda.ime (workspace window) as registers them\n");
        CuiMediatorFactory::install();
        CHECK(CuiMediatorFactory::findConstructor("News") == nullptr && CuiMediatorFactory::findConstructor("WS_IMEIndicator") == nullptr);
        SwgCuiMiscSetup::installMediators();
        CuiMediatorFactory::ConstructorBase *const news = CuiMediatorFactory::findConstructor("News");
        CuiMediatorFactory::ConstructorBase *const ime = CuiMediatorFactory::findConstructor("WS_IMEIndicator");
        CHECK(news != nullptr && ime != nullptr);
        if (news && ime)
        {
            CHECK(news->getPath() == "/News" && !news->isDuplicateOnly());
            CHECK(ime->getPath() == "/pda.ime" && ime->isDuplicateOnly());
            CHECK(std::string(news->getTypeId().name()).find("SwgCuiNews") != std::string::npos);
            CHECK(std::string(ime->getTypeId().name()).find("SwgCuiIMEIndicator") != std::string::npos);
        }
        SwgCuiMiscSetup::installMediators();                                // a second install keeps the first constructors
        CHECK(CuiMediatorFactory::findConstructor("News") == news);
        CuiMediatorFactory::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    testNews();
    testNewsMissingWidget();
    testIMEIndicator();
    testIMEIndicatorFlag();
    testRegistrations();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
