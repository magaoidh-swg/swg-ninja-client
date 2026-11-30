// ChatRoomTestSupport.h -- a recording CuiChatRoomManager::Host and transceiver probes for the chat room manager tests.
#ifndef SWG_TESTS_CUICHATROOMS_CHATROOMTESTSUPPORT_H
#define SWG_TESTS_CUICHATROOMS_CHATROOMTESTSUPPORT_H

#include "ChatMessages.h"
#include "CuiChatRoomManager.h"
#include "GameMessages.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace ChatRoomTest
{
    // what a message sent through the host looked like
    struct Sent
    {
        std::string type;
        uint32_t sequence = 0;
        uint32_t roomId = 0;
        std::string text;      // path / room name / title
        ChatAvatarId avatar;
        bool flagA = false;    // isPublic
        bool flagB = false;    // isModerated
        Unicode::String message;
        Unicode::String outOfBand;
    };

    inline Unicode::String wide(const char *s) { return Unicode::narrowToWide(std::string(s)); }
    inline std::string narrow(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    class TestHost : public CuiChatRoomManager::Host
    {
    public:
        TestHost() : self(), scene("tatooine"), autoJoin(false) { self.game = "SWG"; self.galaxy = "Bria"; self.name = "Tester"; }

        void sendNetworkMessage(const GameNetworkMessage &message, bool) override
        {
            Sent s;
            if (const ChatEnterRoomById *m1 = dynamic_cast<const ChatEnterRoomById *>(&message)) { s.type = "ChatEnterRoomById"; s.sequence = m1->getSequence(); s.roomId = m1->getRoomId(); }
            else if (const ChatCreateRoom *m2 = dynamic_cast<const ChatCreateRoom *>(&message)) { s.type = "ChatCreateRoom"; s.sequence = m2->getSequence(); s.text = m2->getPath(); s.flagA = m2->getIsPublic(); s.flagB = m2->getIsModerated(); s.message = wide(m2->getTitle().c_str()); }
            else if (const ChatSendToRoom *m3 = dynamic_cast<const ChatSendToRoom *>(&message)) { s.type = "ChatSendToRoom"; s.sequence = m3->getSequence(); s.roomId = m3->getRoomId(); s.message = m3->getMessage(); s.outOfBand = m3->getOutOfBand(); }
            else if (const ChatDestroyRoom *m4 = dynamic_cast<const ChatDestroyRoom *>(&message)) { s.type = "ChatDestroyRoom"; s.sequence = m4->getSequence(); s.roomId = m4->getRoomId(); }
            else if (const ChatQueryRoom *m5 = dynamic_cast<const ChatQueryRoom *>(&message)) { s.type = "ChatQueryRoom"; s.sequence = m5->getSequence(); s.text = m5->getPath(); }
            else if (const ChatRemoveAvatarFromRoom *m6 = dynamic_cast<const ChatRemoveAvatarFromRoom *>(&message)) { s.type = "ChatRemoveAvatarFromRoom"; s.avatar = m6->getAvatarId(); s.text = m6->getRoomName(); }
            else if (const ChatInviteAvatarToRoom *m7 = dynamic_cast<const ChatInviteAvatarToRoom *>(&message)) { s.type = "ChatInviteAvatarToRoom"; fillAvatarRoom(s, *m7); }
            else if (const ChatUninviteFromRoom *m8 = dynamic_cast<const ChatUninviteFromRoom *>(&message)) { s.type = "ChatUninviteFromRoom"; fillAvatarRoom(s, *m8); }
            else if (const ChatBanAvatarFromRoom *m9 = dynamic_cast<const ChatBanAvatarFromRoom *>(&message)) { s.type = "ChatBanAvatarFromRoom"; fillAvatarRoom(s, *m9); }
            else if (const ChatUnbanAvatarFromRoom *m10 = dynamic_cast<const ChatUnbanAvatarFromRoom *>(&message)) { s.type = "ChatUnbanAvatarFromRoom"; fillAvatarRoom(s, *m10); }
            else if (const ChatAddModeratorToRoom *m11 = dynamic_cast<const ChatAddModeratorToRoom *>(&message)) { s.type = "ChatAddModeratorToRoom"; fillAvatarRoom(s, *m11); }
            else if (const ChatRemoveModeratorFromRoom *m12 = dynamic_cast<const ChatRemoveModeratorFromRoom *>(&message)) { s.type = "ChatRemoveModeratorFromRoom"; fillAvatarRoom(s, *m12); }
            else if (const ChatAddFriend *m13 = dynamic_cast<const ChatAddFriend *>(&message)) { s.type = "ChatAddFriend"; s.sequence = m13->getSequence(); s.avatar = m13->getCharacterName(); }
            else if (dynamic_cast<const ChatRequestRoomList *>(&message)) { s.type = "ChatRequestRoomList"; }
            else s.type = "?";
            sent.push_back(s);
        }

        ChatAvatarId getSelfAvatarId() override { return self; }

        // the avatar id of a name, with the test player's game and galaxy as the defaults
        bool constructChatAvatarId(const std::string &name, ChatAvatarId &avatar) override
        {
            avatar = CuiChatRoomAvatar::fromString(name);
            if (avatar.name.empty())
                return false;
            if (avatar.game.empty())
                avatar.game = self.game;
            if (avatar.galaxy.empty())
                avatar.galaxy = self.galaxy;
            return true;
        }

        // the short name: just the name for the own game and cluster, "cluster." for another cluster, "game.cluster." for another game
        Unicode::String getShortName(const ChatAvatarId &a) override
        {
            std::string prefix;
            if (a.game.empty() || _stricmp(a.game.c_str(), self.game.c_str()) == 0)
            {
                if (!(a.galaxy.empty() || _stricmp(a.galaxy.c_str(), self.galaxy.c_str()) == 0))
                    prefix = a.galaxy + ".";
            }
            else
                prefix = a.game + "." + a.galaxy + ".";
            return wide((prefix + a.name).c_str());
        }

        std::string getSceneId() override { return scene; }

        // "<text>": the string id's text in brackets, so that every id is distinguishable
        Unicode::String localize(const StringId &id) override { return wide(("<" + id.getText() + ">").c_str()); }

        Unicode::String process(const StringId &id, const std::string &source, const std::string &target) override
        {
            return wide((id.getText() + "|" + source + "|" + target).c_str());
        }

        Unicode::String process(const StringId &id, const Unicode::String &source, const Unicode::String &target, const Unicode::String &other) override
        {
            return wide((id.getText() + "|" + narrow(source) + "|" + narrow(target) + "|" + narrow(other)).c_str());
        }

        void sendFakeSystemMessage(const Unicode::String &message) override { systemMessages.push_back(narrow(message)); }
        bool getAutoJoinChatRoomOnCreate() override { return autoJoin; }
        void installListener() override { ++listenerInstalls; }
        void removeListener() override { ++listenerRemoves; }

        const Sent *last() const { return sent.empty() ? nullptr : &sent.back(); }

        ChatAvatarId self;
        std::string scene;
        bool autoJoin;
        std::vector<Sent> sent;
        std::vector<std::string> systemMessages;
        int listenerInstalls = 0;
        int listenerRemoves = 0;

    private:
        template <typename M>
        static void fillAvatarRoom(Sent &s, const M &m)
        {
            s.sequence = m.getSequence();
            s.avatar = m.getAvatarId();
            s.text = m.getRoomName();
        }
    };

    // ---- transceiver probes ---------------------------------------------------------------------------------------------------------------------------
    inline std::string avatarText(const CuiChatAvatarId *a) { return a ? a->chatId.game + "." + a->chatId.galaxy + "." + a->chatId.name : std::string("null"); }
    inline std::string nodeText(const CuiChatRoomDataNode *n) { return n ? n->data.path : std::string("null"); }

    inline std::string describe(const CuiChatRoomDataNode &n) { return n.data.path; }
    inline std::string describe(const uint32_t &v) { std::ostringstream o; o << v; return o.str(); }
    inline std::string describe(const Unicode::String &s) { return narrow(s); }
    inline std::string describe(const CuiChatRoomManagerStatusMessage &m) { std::ostringstream o; o << m.sequenceId << "/" << m.roomId << ":" << narrow(m.text); return o.str(); }
    inline std::string describe(const CuiChatRoomMessage &m) { std::ostringstream o; o << m.roomId << ":" << avatarText(&m.from) << ":" << narrow(m.message) << ":" << narrow(m.outOfBand); return o.str(); }
    inline std::string describe(const CuiChatRoomManager::Messages::RoomAvatarPair &p) { return nodeText(p.first) + "+" + avatarText(p.second); }
    inline std::string describe(const CuiChatRoomManager::Messages::RoomStringPair &p) { return nodeText(p.first) + "+" + narrow(p.second); }
    inline std::string describe(const CuiChatRoomManager::Messages::RoomAvatarPairPair &p)
    {
        return nodeText(p.first) + "+" + avatarText(p.second.first) + "+" + avatarText(p.second.second);
    }

    template <typename Tag>
    class Probe : public MessageDispatch::Transceiver<const typename Tag::Payload &, Tag>
    {
    public:
        Probe() { this->listenForAny(); }
        void receiveMessage(const typename Tag::Payload &payload) override { log.push_back(describe(payload)); }
        std::vector<std::string> log;
    };
}

#endif
