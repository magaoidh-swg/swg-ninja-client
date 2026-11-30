// SwgCuiCharacterMessages.cpp -- see SwgCuiCharacterMessages.h.
#include "SwgCuiCharacterMessages.h"

#include "Transceiver.h"

namespace
{
    // the process wide transceivers (static objects of the original)
    template <class T> T &once() { static T *const t = new T; return *t; }

    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiCharacterMessages::ExperienceChanged> ExperienceChangedTransceiver;
    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiCharacterMessages::JediStateChanged> JediStateChangedTransceiver;
    typedef MessageDispatch::Transceiver<const PlayerObject &, SwgCuiCharacterMessages::CommandsChanged> CommandsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const NetworkId &, SwgCuiCharacterMessages::ShowStatMigration> ShowStatMigrationTransceiver;
    typedef MessageDispatch::Transceiver<const SwgCuiCharacterMessages::BiographyPayload &, SwgCuiCharacterMessages::BiographyRetrieved> BiographyRetrievedTransceiver;
}

void SwgCuiCharacterMessages::emitExperienceChanged(const PlayerObject &player) { once<ExperienceChangedTransceiver>().emitMessage(player); }
void SwgCuiCharacterMessages::emitJediStateChanged(const PlayerObject &player) { once<JediStateChangedTransceiver>().emitMessage(player); }
void SwgCuiCharacterMessages::emitCommandsChanged(const PlayerObject &player) { once<CommandsChangedTransceiver>().emitMessage(player); }
void SwgCuiCharacterMessages::emitBiographyRetrieved(const BiographyPayload &payload) { once<BiographyRetrievedTransceiver>().emitMessage(payload); }
namespace
{
    void (*s_showStatMigrationHandler)(const NetworkId &) = nullptr;
}

void SwgCuiCharacterMessages::emitShowStatMigration(const NetworkId &player)
{
    once<ShowStatMigrationTransceiver>().emitMessage(player);
    if (s_showStatMigrationHandler)
        s_showStatMigrationHandler(player);
}

void SwgCuiCharacterMessages::connectShowStatMigration(void (*handler)(const NetworkId &)) { s_showStatMigrationHandler = handler; }
