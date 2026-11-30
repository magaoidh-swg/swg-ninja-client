// swg_cui_chat_unit_test -- behaviour of the chat window routing core that needs no localized text, with hand-derived expectations.
// Nothing here builds a ChannelId (the display names come from the localization tables) or appends text.
#include "SwgCuiChatWindow.h"
#include "TestHarness.h"

namespace
{
    typedef SwgCuiChatWindow W;

    Unicode::String wide(const char *s)
    {
        Unicode::String r;
        while (*s)
            r.push_back(static_cast<Unicode::unicode_char_t>(*s++));
        return r;
    }

    class Pane : public W::TabPane
    {
    public:
        Pane() : count(0), active(0) {}
        int count, active;
        int getTabCount() const override { return count; }
        int getActiveTabIndex() const override { return active; }
        void setActiveTab(int i) override { active = i; }
        void tabAdded(W::Tab &) override { ++count; }
    };
}

int main()
{
    // channel numbering of the 2005 client
    CHECK_EQ(static_cast<int>(W::CT_spatial), 2);
    CHECK_EQ(static_cast<int>(W::CT_named), 10);
    CHECK_EQ(static_cast<int>(W::CT_quest), 11);

    // tab navigation over a strip of three tabs
    Pane pane;
    pane.count = 3;
    W window(0, &pane);
    CHECK_EQ(window.getTabCount(), 0);
    CHECK(window.getTab(0) == nullptr);
    CHECK(window.getActiveTab() == nullptr);
    window.nextTab(); CHECK_EQ(pane.active, 1);
    window.nextTab(); CHECK_EQ(pane.active, 2);
    window.nextTab(); CHECK_EQ(pane.active, 0);       // wraps
    window.prevTab(); CHECK_EQ(pane.active, 2);       // wraps back
    window.prevTab(); CHECK_EQ(pane.active, 1);
    window.setActiveTab(99); CHECK_EQ(pane.active, 2);   // clamped
    window.setActiveTab(-5); CHECK_EQ(pane.active, 0);
    pane.count = 0;
    pane.active = 0;
    window.nextTab(); CHECK_EQ(pane.active, 0);
    window.prevTab(); CHECK_EQ(pane.active, 0);       // an empty strip is left alone
    CHECK_EQ(window.findChatTabByTabId(5), -1);

    // window registry
    window.registerWindow();
    CHECK_EQ(static_cast<int>(W::getWindows(0).size()), 1);
    window.unregisterWindow();
    CHECK_EQ(static_cast<int>(W::getWindows(0).size()), 0);

    // history: empty text ignored, entries leave from the front while the total is above 0x4000
    W::clearChatHistory();
    W::pushChatHistory(Unicode::String());
    CHECK_EQ(static_cast<int>(W::getChatHistory().size()), 0);
    W::pushChatHistory(wide("abc"));
    CHECK_EQ(W::getChatHistoryCharacterCount(), 3);
    W::pushChatHistory(Unicode::String(0x4000, 'x'));
    CHECK_EQ(W::getChatHistoryCharacterCount(), 0x4003);
    W::pushChatHistory(wide("z"));                    // 0x4003 > 0x4000: "abc" leaves first
    CHECK_EQ(static_cast<int>(W::getChatHistory().size()), 2);
    CHECK_EQ(W::getChatHistoryCharacterCount(), 0x4001);

    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
