// CombatEffectBindings.h -- the production bindings of the client effect system and the combat visuals:
//   * the network Listener of ClientEffectManager (PlayClientEffectObjectMessage / PlayClientEffectObjectTransformMessage / PlayClientEffectLocMessage) and of
//     ClientEventManager (PlayClientEventObjectMessage / PlayClientEventLocMessage), connected to the GameNetwork message dispatch.  The original creates the
//     listeners inside the two install functions; the effect library here does not link the network libraries, so they are made
//     here, right after the installs.
//   * the ClientEffectExternals seams that need game classes: Audio::playSound / attachSound (through the Object -> AudioObject adapter) and
//     ClientDataFile::getEffectForEvent
//   * ClientTemplateExternals: ClientEffectTemplateList::fetch / ClientEffectTemplate::release for the weapon effect templates of
//     ClientWeaponObjectTemplate::postLoad
//   * GameAnimationMessageCallback: the Host (ClientEventManager, the defender disposition of the playback script, the slotted container weapon lookup, the surface type
//     queries) and CreatureBuildingExternals::animationMessage (the callback the creature registers with its animation resolver).
// SetupClientGame::install calls CombatEffectBindings::install() after ClientEventManager::install.
#ifndef SWG_CLIENT_GAME_CORE_COMBATEFFECTBINDINGS_H
#define SWG_CLIENT_GAME_CORE_COMBATEFFECTBINDINGS_H

namespace MessageDispatch { class Receiver; }

namespace CombatEffectBindings
{
    void install();                 // installMessageListener + installSeams; idempotent
    void installMessageListener();  // the Listener of the six messages only (tests)
    void installSeams();            // the hooks only (tests)
    void remove();
    bool isInstalled();

    // the Listener of the six client effect / event messages (test support: tests deliver messages to it directly)
    MessageDispatch::Receiver *getReceiver();
}

#endif
