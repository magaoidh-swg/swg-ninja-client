// unit_species_input.cpp -- Species and InputActivityManager known-answer tests.
//
// The known answers are the values of the original.
#include "ResidualTest.h"

#include "ClientLoginMessages.h"
#include "ExitChain.h"
#include "InputActivityManager.h"
#include "IoWinManager.h"
#include "LocalMachineOptionManager.h"
#include "Species.h"

#include <string>
#include <vector>

void testSpecies()
{
    std::printf("-- Species\n");
    Species::resetForTest();
    CHK(!Species::isInstalled(), "not installed before the first use");

    StringId const &human = Species::getStringId(0);
    CHK(Species::isInstalled(), "getStringId installs on first use");
    CHK(human.getTable() == "species" && human.getText() == "human", "id 0 -> (species, human)");
    CHK(Species::getNumberOfSpecies() == 227, "227 species");

    // the names are lower cased (Unicode::toLower)
    CHK(Species::getStringId(3).getText() == "moncalamari", "monCalamari is lower cased");
    CHK(Species::getStringId(13).getText() == "bomarrmonk", "bomarrMonk is lower cased");
    CHK(Species::getStringId(225).getText() == "maulprobedroid", "id 225 is the maul probe droid");
    CHK(Species::getStringId(224).getText() == "ev9d9", "id 224 is ev9d9");
    CHK(Species::getStringId(226).getText() == "atst", "id 226 is atst");
    CHK(Species::getStringId(227).getText() == "atat", "id 227 (the last one) is atat");

    // unknown ids: StringId::cms_invalid
    CHK(&Species::getStringId(59) == &StringId::cms_invalid, "id 59 is not a species");
    CHK(&Species::getStringId(-1) == &StringId::cms_invalid, "negative id");
    CHK(&Species::getStringId(228) == &StringId::cms_invalid, "id 228");
    CHK(Species::getStringId(59).isInvalid(), "invalid StringId");

    std::string name;
    CHK(Species::getName(4, name) && name == "wookiee", "id -> name map");
    CHK(!Species::getName(59, name), "no name for id 59");

    // the stored references are stable
    CHK(&Species::getStringId(5) == &Species::getStringId(5), "stable reference");

    // an unknown species has an empty localized name (and the entry is created)
    CHK(Species::getLocalizedName(59).empty(), "unknown species -> empty text");
    CHK(&Species::getLocalizedName(59) == &Species::getLocalizedName(59), "cached");
}

namespace
{
    struct FakeHost : InputActivityManager::Host
    {
        bool connected;
        std::vector<GenericValueTypeMessage<bool> > dummy;
        std::vector<std::pair<uint32_t, bool> > sent;     // (message type, reliable)
        std::vector<int> payloads;

        FakeHost() : connected(false) {}
        bool hasConnectionServerConnection() override { return connected; }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override
        {
            sent.push_back(std::make_pair(message.getType(), reliable));
            Archive::ByteStream bytes = message.pack();
            payloads.push_back(bytes.getSize() == 0 ? -1 : static_cast<int>(bytes.getBuffer()[bytes.getSize() - 1]));
        }
    };
}

void testInputActivityManager()
{
    std::printf("-- InputActivityManager\n");
    InputActivityManager::resetForTest();
    IoWinManager::registerInactivityCallback(nullptr, 0.0f);

    CHK(!InputActivityManager::isInstalled(), "not installed");
    CHK(InputActivityManager::getInactiveMinutes() == 15.0f, "default 15 minutes");

    FakeHost host;
    InputActivityManager::setHost(&host);

    // setInactive without a connection server connection: nothing sent, false
    CHK(!InputActivityManager::setInactive(true), "no connection -> false");
    CHK(host.sent.empty(), "nothing sent without a connection");

    host.connected = true;
    CHK(InputActivityManager::setInactive(true), "connected -> true");
    CHK(host.sent.size() == 1 && host.sent[0].second, "sent once, reliably");
    CHK(host.sent[0].first == GameNetworkMessage::calculateType("ClientInactivityMessage"), "message type is the CRC of ClientInactivityMessage");
    CHK(host.payloads[0] == 1, "payload true");
    CHK(InputActivityManager::setInactive(false), "false is reported too");
    CHK(host.sent.size() == 2 && host.payloads[1] == 0, "payload false");

    // install: registers the IoWinManager inactivity callback with 15 * 60 = 900 seconds
    host.sent.clear();
    host.payloads.clear();
    CurrentUserOptionManager::install();      // InputActivityManager::install registers an option, which needs the manager (fatal otherwise)
    IoWinManager::install();
    InputActivityManager::install();
    CHK(InputActivityManager::isInstalled(), "installed");

    // the IoWinManager starts inactive; the first activity event reports "active" (payload 0) through the callback
    IoWinManager::queueKeyDown(0, 30);
    IoWinManager::processEvents(0.0f);
    CHK(host.sent.size() == 1 && host.payloads[0] == 0, "first activity reports inactive == false");
    IoWinManager::processEvents(899.0f);
    CHK(host.sent.size() == 1, "899 seconds are not enough");
    IoWinManager::processEvents(1.5f);
    CHK(host.sent.size() == 2 && host.payloads[1] == 1, "900 seconds without input reports inactive == true");
    CHK(host.sent[1].second, "reliable");

    // the exit chain entry removes the callback again: later activity is not reported
    InputActivityManager::remove();
    CHK(!InputActivityManager::isInstalled(), "remove clears the installed flag");
    host.sent.clear();
    IoWinManager::queueKeyDown(0, 31);
    IoWinManager::processEvents(0.0f);
    CHK(host.sent.empty(), "no callback after remove");
    IoWinManager::remove();
    CurrentUserOptionManager::remove();
    InputActivityManager::resetForTest();
}
