// w20_03_biography_flow_test.cpp -- the biography of a player end to end with the bytes the server sends:
//   the "editBiography" action opens the administrator's editor (SwgCuiCreationSetup::openBiographyEdit -> CuiMediatorFactory::activateInWorkspace ->
//   SwgCuiBiographyEdit::requestBiography), the editor asks the creature for the biography ("requestBiography" to the creature's id), Core3's Biography packet
//   (ObjectControllerMessage 0x1B / 0x1DB: the creature's id, then the text as a Unicode string) goes through ObjControllerMessage -> ControllerWireBridge ->
//   PlayerCreatureController::handleMessage case 0x1db -> PlayerObject::setBiography / setBiographyRetrieved -> the BiographyRetrieved
//   transceiver of the original -> the editor (status "success", the text) and the character sheet / examine tags; a changed text is saved as "setBiographyAdmin".
// The Core3 layouts are written by hand (its packets/object/Biography.h, ObjectControllerMessage.h).  No client assets are needed.
#include "W2003Support.h"
#include "W821Support.h"

#include "Callback.h"
#include "ControllerPayloads.h"
#include "ControllerWireBridge.h"
#include "CreationPlayerBindings.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "ExamineMessages.h"
#include "ObjControllerMessages.h"
#include "PlayerCreatureController.h"
#include "PlayerMessageBindings.h"
#include "PlayerMessageExternals.h"
#include "SwgCuiBiographyEdit.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCreationSetup.h"

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

using namespace W2003;

namespace
{
    // a workspace that hands out its page and remembers its windows
    class FakeWorkspace : public CuiWorkspaceHost
    {
    public:
        explicit FakeWorkspace(UIPage &page) : m_page(page) {}
        std::vector<const CuiMediator *> members;
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &m) const
        {
            for (size_t i = 0; i < members.size(); ++i)
                if (members[i] == &m)
                    return true;
            return false;
        }
        virtual void addMediator(CuiMediator &m) { members.push_back(&m); }
        virtual void focusMediator(CuiMediator &, bool) {}
        virtual void close(CuiMediator &m) { m.close(); }
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return m_page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &) { return nullptr; }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &, bool) {}

    private:
        UIPage &m_page;
    };
    FakeWorkspace *s_workspace = nullptr;
    CuiWorkspaceHost *getWorkspace() { return s_workspace; }

    const char *const kDocument =
        "<Page Name='root' Size='800,600'><Page Name='pda' Size='800,600'><Page Name='EditBiography' Size='400,300'>"
        "<Data Name='CodeData' textBiography='textBiography' textCharacterName='textCharacterName' textStatus='textStatus' buttonSave='buttonSave' buttonCancel='buttonCancel'/>"
        "<Text Name='textBiography'/><Text Name='textCharacterName'/><Text Name='textStatus'/><Button Name='buttonSave'/><Button Name='buttonCancel'/></Page></Page>"
        "<Page Name='workspace' Size='800,600'/></Page>";

    struct Listener : public MessageDispatch::Callback
    {
        Listener() : character(0), examine(0)
        {
            connect(*this, &Listener::onCharacter, static_cast<SwgCuiCharacterMessages::BiographyRetrieved *>(nullptr));
            connect(*this, &Listener::onExamine, static_cast<ExamineMessages::BiographyRetrieved *>(nullptr));
        }
        void onCharacter(const SwgCuiCharacterMessages::BiographyPayload &) { ++character; }
        void onExamine(const ExamineMessages::BiographyRetrieved::Payload &) { ++examine; }
        int character, examine;
    };

    // Core3's Biography packet: ObjectControllerMessage(receiver id, 0x1B, 0x1DB) + the id of the player the biography belongs to + insertUnicode(biography)
    Archive::ByteStream core3Biography(int64_t receiver, int64_t owner, const std::u16string &text)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(5));            // insertShort(0x05): the operand count
        Archive::put(s, static_cast<uint32_t>(0x80CE5E46u));  // insertInt(0x80CE5E46): the ObjControllerMessage crc
        Archive::put(s, static_cast<uint32_t>(0x1B));         // header 1
        Archive::put(s, static_cast<uint32_t>(0x1DB));        // header 2: Biography
        Archive::put(s, receiver);                            // insertLong(object id)
        Archive::put(s, static_cast<uint32_t>(0));            // insertInt(0): the tick count
        Archive::put(s, owner);                               // insertLong(player->getObjectID())
        Archive::put(s, text);                                // insertUnicode: u32 length + 16 bit characters
        return s;
    }

    void dispatch(PlayerCreatureController &controller, const Archive::ByteStream &bytes)
    {
        Archive::ReadIterator ri = bytes.begin();
        const ObjControllerMessage message(ri);
        CHECK_EQ(message.getMessageId(), 0x1db);
        CHECK(message.getData() != nullptr);
        std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
        controller.handleMessage(message.getMessageId(), 0.0f, data.get(), 0);
    }

    void testBiographyFlow()
    {
        std::printf("-- editBiography -> requestBiography -> Core3's Biography packet -> the editor; save -> setBiographyAdmin\n");
        bindHooks();
        Ghost world = makeGhost(9100, 9101, true);
        world.creature->setObjectName(Unicode::narrowToWide("Target Person"));

        // the receivers of the player controller's messages and the editor's hooks
        PlayerMessageExternals::resetHooks();
        PlayerMessageBindings::install();
        CreationPlayerBindings::installBiographyEditor();
        SwgCuiCreationHost::Services &host = SwgCuiCreationHost::services();
        host.isAdminEnabled = []() { return true; };                                              // [ClientGame] administrator switch
        host.getCreatureNetworkId = [](const void *creature) { return static_cast<const Object *>(creature)->getNetworkId().getValue(); };

        // the factory, the workspace and the page of the editor
        UIPage *root = W821::loadPage(kDocument, nullptr);
        CHECK(root != nullptr);
        if (!root)
            return;
        UIPage *workspacePage = dynamic_cast<UIPage *>(root->GetObjectFromPath("workspace"));
        CHECK(workspacePage != nullptr);
        if (!workspacePage)
            return;
        FakeWorkspace workspace(*workspacePage);
        s_workspace = &workspace;
        CuiMediatorHost::services().getGameWorkspace = &getWorkspace;
        CuiMediatorFactory::install();

        // not registered: the action opens nothing and asks for nothing
        CHECK(SwgCuiCreationSetup::openBiographyEdit(9100) == nullptr);
        CHECK(g_sent.empty());
        SwgCuiCreationSetup::installMediators();

        SwgCuiBiographyEdit *editor = SwgCuiCreationSetup::openBiographyEdit(9100);
        CHECK(editor != nullptr);
        if (!editor)
            return;
        CHECK_EQ(editor->getPlayer(), 9100);
        CHECK_EQ(editor->getStatus(), SwgCuiBiographyEdit::BES_waiting);
        CHECK(W821::N(editor->getCharacterName()->GetLocalText()) == "Target Person");
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));                    // the request, addressed to the creature that holds the player object
        if (g_sent.size() == 1)
        {
            CHECK_EQ(g_sent[0].crc, crcOf("requestBiography"));
            CHECK_EQ(g_sent[0].target, 9100);
            CHECK(g_sent[0].params.empty());
        }
        CHECK(!world.player->isBiographyRetrieved());

        // Core3's answer
        Listener listener;
        std::unique_ptr<PlayerCreatureController> controllerOwner(new PlayerCreatureController(world.creature));
        PlayerCreatureController &controller = *controllerOwner;
        const std::u16string text = u"Born on Tatooine, raised by moisture farmers.";
        dispatch(controller, core3Biography(9100, 9100, text));
        CHECK(world.player->getBiography() == text);
        CHECK(world.player->isBiographyRetrieved());
        CHECK_EQ(listener.character, 1);                                 // the character sheet / community page tag
        CHECK_EQ(listener.examine, 1);                                   // the examine page tag
        CHECK_EQ(editor->getStatus(), SwgCuiBiographyEdit::BES_success); // the editor's own tag: the biography belongs to the player it asked for
        {
            const UIString shown = editor->getBiographyText()->GetLocalText();
            CHECK(Unicode::String(shown.begin(), shown.end()) == text);
        }
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));                 // not the local player: the stored text is not sent back (with sendToServer false)

        // a biography of another player does not satisfy the editor (the status leaves "waiting" only for the player it asked for)
        editor->setStatus(SwgCuiBiographyEdit::BES_waiting);
        Ghost other = makeGhost(9200, 9201, true);
        dispatch(controller, core3Biography(9100, 9200, u"Somebody else."));
        CHECK(other.player->getBiography() == u"Somebody else.");
        CHECK_EQ(editor->getStatus(), SwgCuiBiographyEdit::BES_failed);
        CHECK(world.player->getBiography() == text);

        // an administrator edits and saves: the changed text goes out as setBiographyAdmin to the creature
        editor->setStatus(SwgCuiBiographyEdit::BES_success);
        editor->getBiographyText()->SetLocalText(UIString(text.begin(), text.end()));
        g_sent.clear();
        editor->OnButtonPressed(editor->getSaveButton());                // unchanged text: nothing
        CHECK(g_sent.empty());
        const UIString edited = W821::W("A changed story.");
        editor->getBiographyText()->SetLocalText(edited);
        editor->OnButtonPressed(editor->getSaveButton());
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        if (g_sent.size() == 1)
        {
            CHECK_EQ(g_sent[0].crc, crcOf("setBiographyAdmin"));
            CHECK_EQ(g_sent[0].target, 9100);
            CHECK(g_sent[0].params == "A changed story.");
        }
        CHECK(!world.player->isBiographyRetrieved());                    // the next answer is awaited

        controllerOwner.reset();
        destroy(other);
        CuiMediatorFactory::remove();
        CuiMediatorHost::services().getGameWorkspace = nullptr;
        s_workspace = nullptr;
        CuiMediator::garbageCollect(true);
        CreationPlayerBindings::removeBiographyEditor();
        destroy(world);
    }

    void testWithoutPlayerObject()
    {
        std::printf("-- the editor with a target that has no PlayerObject / is out of range\n");
        bindHooks();
        Ghost bare = makeGhost(9300, 9301, false);
        CreationPlayerBindings::installBiographyEditor();
        SwgCuiCreationHost::Services &host = SwgCuiCreationHost::services();
        CHECK(host.findPlayerObject(9300) == nullptr);                   // a creature without a ghost
        CHECK(host.findPlayerObject(77) == nullptr);                     // nothing with that id
        CHECK(host.playerHaveBiography(nullptr) == false);
        CHECK(host.getPlayerCreature(nullptr) == nullptr);
        CreationPlayerBindings::removeBiographyEditor();
        destroy(bare);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        setUpEnvironment();
        FoundationDebug::setReportSink([](int, const char *) {});
        testBiographyFlow();
        testWithoutPlayerObject();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("w20_03_biography_flow_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
