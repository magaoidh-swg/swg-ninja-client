// w23_03_conversation_tests.cpp -- the space comm window (SwgCuiSpaceConversation ..) on a synthetic "/space.convo" page: the taunt (setTauntInfo: its reading time, the
// text, the comm target), its countdown and fade in update, the answers (updateResponses) and the activation.  The 3D face (CuiWidget3dObjectListViewer) and the
// conversation of a real NPC need the game data and are not covered here.  Expectations come from the behaviour of the original client.
#include "TestHarness.h"

#include "W2303Support.h"

#include "CuiConversationManager.h"
#include "NetworkId.h"
#include "SwgCuiSpaceConversation.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIText.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace W2303Test;

void runConversationTests();

namespace
{
    const char *const kConvoDoc =
        "<Page Name='root' Size='800,600'><Page Name='convo' Size='300,200'>"
        "<Data Name='CodeData' viewer='viewerpage.viewer' text='textpage.text' buttons='buttons' viewerpage='viewerpage' textpage='textpage'/>"
        "<Page Name='viewerpage' Size='300,100'><Page Name='viewer' Size='300,100'/></Page>"
        "<Page Name='textpage' Size='300,50' Location='0,100'><Text Name='text' Size='300,50'/></Page>"
        "<PopupMenu Name='buttons' Size='300,0' Location='0,150'/>"
        "</Page></Page>";

    std::vector<NetworkId> g_hookTargets;
    void commTargetHook(const NetworkId &target) { g_hookTargets.push_back(target); }

    SwgCuiSpaceConversation *makeWindow(UIPage *&page)
    {
        SwgCuiSpaceConversation::clearStaticStateForTest();
        g_hookTargets.clear();
        page = loadPage(kConvoDoc, "convo");
        CHECK(page != nullptr);
        if (!page)
            return nullptr;
        SwgCuiSpaceConversation *const window = new SwgCuiSpaceConversation(*page);
        window->fetch();
        return window;
    }

    void testConstruction()
    {
        std::printf("-- the constructor\n");
        CHECK_STR(SwgCuiSpaceConversation::MediatorName, "SwgCuiSpaceConversation");
        CHECK_STR(SwgCuiSpaceConversation::PagePath, "/space.convo");
        CHECK(sameBits(SwgCuiSpaceConversation::MinimumTauntSeconds, 3.0f));
        CHECK(bitsOf(SwgCuiSpaceConversation::TauntSecondsPerCharacter) == 0x3cf83e10u);

        UIPage *page = nullptr;
        SwgCuiSpaceConversation *const window = makeWindow(page);
        if (!window)
            return;
        CHECK(window->getTargetViewer() == nullptr);                      // the viewer of this page is a plain page: no 3D viewer
        CHECK(window->getTextWidget() != nullptr && window->getTextWidget()->GetLocalText().empty());
        CHECK(window->getPopup() != nullptr && window->getPopup()->GetItemCount() == 0);
        CHECK(window->getViewerPage() != nullptr && window->getTextPage() != nullptr);
        CHECK(window->getCurrentResponses().empty());
        CHECK(window->getCreatedViewerObject() == nullptr);
        CHECK(window->isStickyVisible() && window->isCloseable() && window->isCloseDeactivates());
        CHECK(!SwgCuiSpaceConversation::isTauntShowing() && !SwgCuiSpaceConversation::isFading());
        window->release();
    }

    void testTaunt()
    {
        std::printf("-- setTauntInfo: the reading time, the text, the comm target\n");
        UIPage *page = nullptr;
        SwgCuiSpaceConversation *const window = makeWindow(page);
        if (!window)
            return;
        SwgCuiSpaceConversation::setCommTargetHook(&commTargetHook);
        window->activate();
        CHECK(window->isUpdating());

        // a short text: the minimum of three seconds; the viewer cannot show the target (no 3D viewer), the text and the comm target are set anyway
        const bool shown = window->setTauntInfo(NetworkId(500), W("You will not escape!"), 0);
        CHECK(!shown);
        CHECK(SwgCuiSpaceConversation::isTauntShowing());
        CHECK(sameBits(SwgCuiSpaceConversation::getTauntTimer(), 3.0f));
        CHECK(window->getText() == W("You will not escape!"));
        CHECK(window->getTextWidget()->GetLocalText() == W("You will not escape!"));
        CHECK((window->getTextWidget()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK(SwgCuiSpaceConversation::getCommTarget() == NetworkId(500));
        CHECK(!g_hookTargets.empty() && g_hookTargets.back() == NetworkId(500));
        CHECK_EQ(window->getPopup()->GetItemCount(), 0L);                  // the answers are cleared

        // a long text: 0.030303 seconds per character (one over 33)
        const std::string longText(200, 'x');
        window->setTauntInfo(NetworkId(501), W(longText), 0);
        CHECK(std::fabs(SwgCuiSpaceConversation::getTauntTimer() - 6.0606f) < 1e-3f);
        CHECK(SwgCuiSpaceConversation::getCommTarget() == NetworkId(501));
        window->setTauntInfo(NetworkId(502), W(std::string(100, 'y')), 0);      // 100 characters: 3.0303 seconds, just above the minimum
        CHECK(std::fabs(SwgCuiSpaceConversation::getTauntTimer() - 3.0303f) < 1e-3f);
        window->setTauntInfo(NetworkId(503), W(std::string(99, 'y')), 0);       // 99 characters: 2.9999 seconds, the minimum wins
        CHECK(sameBits(SwgCuiSpaceConversation::getTauntTimer(), 3.0f));
        window->setTauntInfo(NetworkId(504), Unicode::String(), 0);             // no text at all
        CHECK(sameBits(SwgCuiSpaceConversation::getTauntTimer(), 3.0f));
        CHECK(window->getText().empty());

        window->deactivate();
        CHECK(!window->isUpdating());
        CHECK(SwgCuiSpaceConversation::getCommTarget() == NetworkId::cms_invalid);        // performDeactivate clears the comm target
        CHECK(g_hookTargets.back() == NetworkId::cms_invalid);
        SwgCuiSpaceConversation::setCommTargetHook(nullptr);
        window->release();
    }

    void testTauntCountdownAndFade()
    {
        std::printf("-- update: the taunt countdown, the fade and the close\n");
        UIPage *page = nullptr;
        SwgCuiSpaceConversation *const window = makeWindow(page);
        if (!window)
            return;
        window->activate();
        window->setTauntInfo(NetworkId(600), W("Prepare to die"), 0);
        CHECK(sameBits(SwgCuiSpaceConversation::getTauntTimer(), 3.0f));
        CHECK(sameBits(page->GetOpacity(), 1.0f));

        // the countdown: the text stays, the page is not faded
        window->update(1.0f);
        CHECK(sameBits(SwgCuiSpaceConversation::getTauntTimer(), 2.0f));
        CHECK(window->getText() == W("Prepare to die"));                    // the taunt is not replaced by the (empty) conversation message
        CHECK(!SwgCuiSpaceConversation::isFading() && sameBits(page->GetOpacity(), 1.0f));
        window->update(1.5f);
        CHECK(sameBits(SwgCuiSpaceConversation::getTauntTimer(), 0.5f));
        CHECK(!SwgCuiSpaceConversation::isFading());

        // the timer reaches zero: the fade starts, the page loses one second of opacity per second of time
        window->update(0.5f);
        CHECK(sameBits(SwgCuiSpaceConversation::getTauntTimer(), 0.0f));
        CHECK(SwgCuiSpaceConversation::isFading());
        CHECK(sameBits(page->GetOpacity(), 0.5f));
        window->update(0.25f);
        CHECK(sameBits(page->GetOpacity(), 0.25f));
        CHECK(SwgCuiSpaceConversation::isTauntShowing() && !window->isCloseNextFrame());

        // the test is on the opacity BEFORE the step: the window closes in the update after the opacity reached zero
        window->update(0.25f);
        CHECK(sameBits(page->GetOpacity(), 0.0f));
        CHECK(SwgCuiSpaceConversation::isTauntShowing() && !window->isCloseNextFrame());
        window->update(0.1f);
        CHECK(!SwgCuiSpaceConversation::isTauntShowing() && !SwgCuiSpaceConversation::isFading());
        CHECK(sameBits(page->GetOpacity(), 1.0f));
        CHECK(window->isCloseNextFrame());

        // a size that fits the contents is set each update
        UISize extent(0, 0);
        page->GetScrollExtent(extent);
        CHECK(page->GetSize().x == extent.x && page->GetSize().y == extent.y);
        window->deactivate();
        window->release();
    }

    void testConversationMirror()
    {
        std::printf("-- update without a taunt follows the conversation manager; updateResponses\n");
        StringTables tables;
        tables["ui"]["convo_stop_conversing"] = "Stop conversing";
        installLocalization(tables);

        UIPage *page = nullptr;
        SwgCuiSpaceConversation *const window = makeWindow(page);
        if (!window)
            return;
        window->activate();

        // a text that is not the conversation's last message (empty) is replaced by it on the next update
        window->setText(W("stale"));
        CHECK(window->getText() == W("stale"));
        window->update(0.1f);
        CHECK(window->getText().empty());
        CHECK(!SwgCuiSpaceConversation::isTauntShowing());

        // the answers: with no responses the list holds just "Stop conversing" under the name "-1"
        window->updateResponses();
        CHECK_EQ(window->getPopup()->GetItemCount(), 1L);
        UIDataSourceContainer *const items = window->getPopup()->GetDataSourceContainer();
        CHECK(items != nullptr);
        if (items)
        {
            UIBaseObject::UIObjectList kids;
            items->GetChildren(kids);
            CHECK_EQ(kids.size(), static_cast<size_t>(1));
            if (!kids.empty())
                CHECK(kids.front()->IsName("-1"));
        }
        // the window is as high as the text page, the viewer page, 16 and the popup
        const long expected = window->getTextPage()->GetSize().y + window->getViewerPage()->GetSize().y + 0x10 + window->getPopup()->GetSize().y;
        CHECK_EQ(page->GetSize().y, expected);
        CHECK(window->getPopup()->GetMinimumDesiredWidth() == page->GetSize().x);

        // clearResponses empties the list
        window->clearResponses();
        CHECK_EQ(window->getPopup()->GetItemCount(), 0L);

        // onConversationEnded closes the window on the next frame
        CHECK(!window->isCloseNextFrame());
        const bool ended = true;
        window->onConversationEnded(ended);
        CHECK(window->isCloseNextFrame());
        window->deactivate();
        window->release();
    }

    void testCommTargetStore()
    {
        std::printf("-- the comm target store (SpaceTargetBracketOverlay::setCommTarget)\n");
        SwgCuiSpaceConversation::clearStaticStateForTest();
        g_hookTargets.clear();
        CHECK(SwgCuiSpaceConversation::getCommTarget() == NetworkId::cms_invalid);
        SwgCuiSpaceConversation::setCommTarget(NetworkId(77));                    // no hook: the store alone
        CHECK(SwgCuiSpaceConversation::getCommTarget() == NetworkId(77));
        CHECK(g_hookTargets.empty());
        SwgCuiSpaceConversation::setCommTargetHook(&commTargetHook);
        SwgCuiSpaceConversation::setCommTarget(NetworkId(78));
        CHECK(g_hookTargets.size() == 1 && g_hookTargets[0] == NetworkId(78));
        SwgCuiSpaceConversation::setCommTargetHook(nullptr);
        SwgCuiSpaceConversation::clearStaticStateForTest();
    }
}

void runConversationTests()
{
    testConstruction();
    testTaunt();
    testTauntCountdownAndFade();
    testConversationMirror();
    testCommTargetStore();
}
