// w21_02_network_status_test -- the NetworkStatusManager listener of CuiManager (CuiManagerNamespace::NetworkStatusManager, constructor, receiveMessage, the
// mouse mode callback) with expectations derived by hand from the behaviour of the original:
//   * "ErrorMessage" (from any emitter): the listener's previous box is closed first, then a modal information box with the text
//     "<error name> : <description>" (the first string, the literal " : ", the second string) is built and the listener is connected to it;
//   * the CLOSED message of that box clears the listener's pointer (the dynamic_cast to BoxMessage, the box compare and the type compare at the end);
//   * "NewbieTutorialRequest" "changeMouseMode": CuiIoWin::setModeCallback with the mouse mode callback, which answers the next change of the pointer mode with a reliable
//     NewbieTutorialResponse("changeMouseMode") (GameNetwork::send, a hook here); any other request does nothing;
//   * install creates the listener, remove deletes it.
// The information box is a stand-in (the "/MsgBox" page is part of the UI tree); the message flow runs through the real MessageDispatch objects.
#include "ByteStream.h"
#include "ClientEffectMessages.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "Emitter.h"
#include "IffWriter.h"
#include "InputMap.h"
#include "IoEvent.h"
#include "LoginMessages.h"
#include "Message.h"
#include "Tag.h"
#include "TestHarness.h"
#include "UIPage.h"
#include "UIString.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    // a box that never needs the "/MsgBox" page: its main page is a plain visible page
    class FakeBox : public CuiMessageBox
    {
    public:
        FakeBox() : CuiMessageBox(true, nullptr), page(new UIPage)
        {
            page->Attach(nullptr);
            page->SetVisible(true);
            setWidgets(page, nullptr, nullptr);
        }
        virtual ~FakeBox() {}
        UIPage *page;
    };

    std::vector<std::string> s_texts;        // the texts the information boxes were asked for
    std::vector<FakeBox *> s_boxes;
    std::vector<std::string> s_responses;    // the NewbieTutorialResponse names that went out
    std::vector<std::string> s_log;          // "create n" / "closed n" in order

    CuiMessageBox *createFake(const UIString &text)
    {
        s_texts.push_back(UIUnicode::wideToNarrow(text));
        FakeBox *const box = new FakeBox;
        CuiMessageBox::registerBox(box);
        s_boxes.push_back(box);
        s_log.push_back("create " + std::to_string(s_boxes.size()));
        return box;
    }

    void emit(const GameNetworkMessage &message)
    {
        static const MessageDispatch::Emitter emitter;
        const MessageDispatch::Message<Archive::ByteStream> envelope(message.getType(), message.pack());
        emitter.emitMessage(envelope);
    }

    bool isClosed(const FakeBox *box) { return !box->page->IsVisible(); }

    void testErrorMessages()
    {
        std::printf("-- ErrorMessage -> information box\n");
        CuiMessageBox::install();
        CuiManager::networkStatusHooks().createInfoBox = &createFake;
        CHECK(!CuiManager::hasNetworkStatusListener());
        emit(ErrorMessage("early", "nobody listens", false));
        CHECK(s_texts.empty());                                                    // no listener, no box

        CuiManager::installNetworkStatusListener();
        CHECK(CuiManager::hasNetworkStatusListener());
        CHECK(CuiManager::getNetworkStatusMessageBox() == nullptr);

        emit(ErrorMessage("Login Error", "Bad password", false));
        CHECK_EQ(static_cast<int>(s_texts.size()), 1);
        CHECK(s_texts[0] == "Login Error : Bad password");                         // the name, the literal " : ", then the description
        CHECK_EQ(static_cast<int>(s_boxes.size()), 1);
        CHECK(CuiManager::getNetworkStatusMessageBox() == s_boxes[0]);
        CHECK(!isClosed(s_boxes[0]));

        // the second error closes the first box before it builds the next one
        FakeBox *const first = s_boxes[0];
        emit(ErrorMessage("Server", "Second", true));
        CHECK_EQ(static_cast<int>(s_boxes.size()), 2);
        CHECK(s_texts[1] == "Server : Second");
        CHECK(isClosed(first));
        CHECK(first->pleaseKillMe());                                              // killme := 1
        CHECK(CuiManager::getNetworkStatusMessageBox() == s_boxes[1]);             // the CLOSED message of the first box did not clear the new pointer
        CHECK(!isClosed(s_boxes[1]));

        // the user closes the box: the listener forgets it
        s_boxes[1]->closeMessageBox();
        CHECK(isClosed(s_boxes[1]));
        CHECK(CuiManager::getNetworkStatusMessageBox() == nullptr);
        s_boxes[1]->closeMessageBox();                                             // already closed: nothing (tests the visible flag)
        CHECK(CuiManager::getNetworkStatusMessageBox() == nullptr);

        // with no box to close the next error simply builds one; an empty description keeps the separator
        emit(ErrorMessage("Name", "", false));
        CHECK_EQ(static_cast<int>(s_boxes.size()), 3);
        CHECK(s_texts[2] == "Name : ");
        CHECK(CuiManager::getNetworkStatusMessageBox() == s_boxes[2]);

        // a malformed payload is dropped (the unpack throws ReadException); a message type nobody asked for is ignored
        {
            static const MessageDispatch::Emitter emitter;
            const MessageDispatch::Message<Archive::ByteStream> broken(MessageDispatch::MessageBase::makeMessageTypeFromString("ErrorMessage"), Archive::ByteStream());
            emitter.emitMessage(broken);
            CHECK_EQ(static_cast<int>(s_boxes.size()), 3);
            CHECK(isClosed(s_boxes[2]));                                           // the box of the listener was closed first (closes before it unpacks)
            const MessageDispatch::MessageBase plain("SomethingElse");
            emitter.emitMessage(plain);
            CHECK_EQ(static_cast<int>(s_boxes.size()), 3);
        }

        // an error text with a name only containing the separator characters stays as it is
        emit(ErrorMessage("a : b", "c : d", false));
        CHECK(s_texts.back() == "a : b : c : d");

        CuiManager::removeNetworkStatusListener();
        CHECK(!CuiManager::hasNetworkStatusListener());
        const size_t boxes = s_boxes.size();
        emit(ErrorMessage("late", "after remove", false));
        CHECK_EQ(static_cast<int>(s_boxes.size()), static_cast<int>(boxes));      // the receiver is gone

        CuiManager::networkStatusHooks().createInfoBox = nullptr;
        CuiMessageBox::remove();
    }

    // a one command input map: the CuiIoWin needs an InputMap to process the update event that runs its mode callback
    std::vector<uint8_t> miniCommandFile()
    {
        IffWriter w;
        w.insertForm(TAG_STR("CMDS"));
        w.insertForm(TAG_STR("0006"));
        w.insertForm(TAG_STR("CATE"));
        w.insertChunk(TAG_STR("NAME"));
        w.insertChunkString("character");
        w.exitChunk();
        w.insertChunk(TAG_STR("CMD "));
        w.insertChunkString("CMD_x");
        w.insertChunkData<uint32_t>(1);
        w.insertChunkData<uint8_t>(0);
        w.insertChunkData<uint8_t>(0);
        for (int e = 0; e < 4; ++e)
        {
            w.insertChunkData<int32_t>(0);
            w.insertChunkData<float>(0.0f);
            w.insertChunkString("");
        }
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        w.exitForm();
        return w.data();
    }

    std::vector<uint8_t> miniMapFile()
    {
        IffWriter w;
        w.insertForm(TAG_STR("IMAP"));
        w.insertForm(TAG_STR("0006"));
        w.insertForm(TAG_STR("CMDS"));
        w.insertChunk(TAG_STR("NAME"));
        w.insertChunkString("input/mini_cmds.iff");
        w.exitChunk();
        w.exitForm();
        w.insertForm(TAG_STR("SHFT"));
        w.insertForm(TAG_STR("KEY "));
        w.exitForm();
        w.insertForm(TAG_STR("MOSB"));
        w.exitForm();
        w.insertForm(TAG_STR("JOYB"));
        w.exitForm();
        w.exitForm();
        w.insertForm(TAG_STR("MAP "));
        w.insertChunk(TAG_STR("INFO"));
        w.insertChunkData<uint32_t>(0);
        w.insertChunkData<uint8_t>(0);
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        w.exitForm();
        return w.data();
    }

    std::map<std::string, std::vector<uint8_t> > s_inputFiles;

    void testMouseMode()
    {
        std::printf("-- NewbieTutorialRequest changeMouseMode -> CuiIoWin mode callback -> NewbieTutorialResponse\n");
        s_inputFiles["input/mini_cmds.iff"] = miniCommandFile();
        s_inputFiles["input/ui_inputmap.iff"] = miniMapFile();
        InputMap::setFileReader([](const char *path, std::vector<uint8_t> &out) -> bool {
            const std::map<std::string, std::vector<uint8_t> >::const_iterator it = s_inputFiles.find(path);
            if (it == s_inputFiles.end())
                return false;
            out = it->second;
            return true;
        });
        CuiIoWin::Services &services = CuiIoWin::services();
        services = CuiIoWin::Services();
        services.getRenderTargetSize = []() { return UISize(800, 600); };
        services.getUiRootSize = []() { return UISize(800, 600); };
        services.getUseModelessInterface = []() { return true; };
        services.getMouseModeDefault = []() { return false; };
        CuiIoWin *const ioWin = new CuiIoWin;
        CuiManager::networkStatusHooks().getIoWin = [ioWin]() { return ioWin; };
        CuiManager::networkStatusHooks().sendNewbieTutorialResponse = [](const std::string &name) { s_responses.push_back(name); };
        CuiManager::installNetworkStatusListener();

        IoEvent update;
        std::memset(&update, 0, sizeof(update));
        update.type = IOET_Update;
        update.arg3 = 0.1f;

        // another request does not touch the callback: toggling the pointer reports nothing
        emit(NewbieTutorialRequest("zoomCamera"));
        ioWin->setPointerToggledOn(true);
        ioWin->processEvent(&update);
        CHECK(s_responses.empty());
        ioWin->setPointerToggledOn(false);

        // the request installs the callback with the current mode (pointer off); the next change of the mode (pointer on) reports it, once
        emit(NewbieTutorialRequest("changeMouseMode"));
        ioWin->processEvent(&update);
        CHECK(s_responses.empty());                                                // nothing changed yet
        ioWin->setPointerToggledOn(true);
        ioWin->processEvent(&update);
        CHECK_EQ(static_cast<int>(s_responses.size()), 1);
        CHECK(s_responses[0] == "changeMouseMode");
        ioWin->setPointerToggledOn(false);
        ioWin->processEvent(&update);
        CHECK_EQ(static_cast<int>(s_responses.size()), 1);                         // the callback fired once and was cleared

        // asked again while the pointer is on: reported when it goes off
        ioWin->setPointerToggledOn(true);
        emit(NewbieTutorialRequest("changeMouseMode"));
        ioWin->processEvent(&update);
        CHECK_EQ(static_cast<int>(s_responses.size()), 1);
        ioWin->setPointerToggledOn(false);
        ioWin->processEvent(&update);
        CHECK_EQ(static_cast<int>(s_responses.size()), 2);

        // the request name is compared exactly
        emit(NewbieTutorialRequest("changemousemode"));
        ioWin->setPointerToggledOn(true);
        ioWin->processEvent(&update);
        CHECK_EQ(static_cast<int>(s_responses.size()), 2);

        CuiManager::removeNetworkStatusListener();
        CuiManager::networkStatusHooks().getIoWin = nullptr;
        CuiManager::networkStatusHooks().sendNewbieTutorialResponse = nullptr;
        delete ioWin;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testErrorMessages();
    testMouseMode();
    std::printf("w21_02_network_status_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
