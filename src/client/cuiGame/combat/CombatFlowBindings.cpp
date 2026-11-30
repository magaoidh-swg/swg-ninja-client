// CombatFlowBindings.cpp -- see CombatFlowBindings.h.
#include "CombatFlowBindings.h"

#include "Audio.h"
#include "ClientObject.h"
#include "Command.h"
#include "CombatPlaybackExternals.h"
#include "CreatureBuildingExternals.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "NetworkId.h"
#include "ObjControllerMessages.h"
#include "ObjectAudioAdapter.h"
#include "PlayerCommandQueueHost.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "UnicodeUtils.h"

namespace
{
    bool s_installed = false;

    // what install() replaced
    CombatPlaybackExternals::Hooks s_previousPlaybackHooks = {};
    PlayerCommandQueueHost::UiHooks s_previousQueueUiHooks = {};
    void (*s_previousSendPostureMessage)(const StringId &) = nullptr;
    void (*s_previousDetachSounds)(Object &, float) = nullptr;

    CreatureObject *creatureOf(const Object &object)
    {
        ClientObject *const clientObject = const_cast<Object &>(object).asClientObject();
        return clientObject ? clientObject->asCreatureObject() : nullptr;
    }

    // ClientCombatPlaybackManager::handleCombatAction
    bool getCreatureTimedFlag(const Object &object)                                            // the caller passes a creature
    {
        const CreatureObject *const creature = creatureOf(object);
        return creature && creature->getTimedFlag();
    }
    void startCreatureTimedFlag(Object &object)
    {
        if (CreatureObject *const creature = creatureOf(object))
            creature->setTimedFlag(true);
    }
    void setCreatureControllerTarget(CreatureController &controller, Object &target)          // controller, target, true
    {
        controller.setLookAtOverride(&target, true);
    }

    // ---- ClientCommandQueue's user interface (PlayerCommandQueueHost::UiHooks) -------------------------------------------------------------------------------
    void queueSendSystemMessage(const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); }

    Unicode::String queueLocalizeProse(const StringId &id, const Unicode::String &actor, const Unicode::String &target, const Unicode::String &other)
    {
        Unicode::String result;
        CuiStringVariablesManager::process(id, actor, target, other, result);
        return result;
    }

    // ProsePackage(false) with the string id and target.stringId, then ProsePackageManagerClient::appendTranslation into an empty string
    Unicode::String queueLocalizeProseTargetStringId(const StringId &id, const StringId &target)
    {
        ProsePackage pp(false);
        pp.stringId = id;
        pp.target.stringId = target;
        Unicode::String result;
        ProsePackageManagerClient::appendTranslation(pp, result);
        return result;
    }

    Unicode::String queueLocomotionText(int locomotion) { return CombatFlowBindings::getLocomotionStringId(locomotion).localize(); }
    Unicode::String queueStateText(int state) { return CombatFlowBindings::getStateStringId(state).localize(); }

    // CreatureObject::setVisualPosture
    void creaturePostureMessage(const StringId &message) { CuiSystemMessageManager::sendFakeSystemMessage(message.localize(), false); }

    // Audio::detachSound(object, fade): only scans the playing sounds for the ones whose object is this one and stops them; it creates nothing.
    // The sounds of an object are attached to its AudioObject adapter, so an object that never got one has no sound to stop (no adapter is made here any more).
    void creatureDetachSounds(Object &object, float fadeOutTime)
    {
        if (const AudioObject *const audioObject = ObjectAudio::findAdapter(&object))
            Audio::detachSound(*audioObject, fadeOutTime);
    }
}

// the table, built once: StringId("locomotion_n", Unicode::toLower(name)) for 0 <= index < 22, else the empty StringId
StringId CombatFlowBindings::getLocomotionStringId(int locomotion)
{
    if (locomotion >= 0 && locomotion < 22)
        if (const char *const name = CommandNames::getLocomotionName(locomotion))
            return StringId("locomotion_n", Unicode::toLower(std::string(name)));
    return StringId();
}

// the table, built once: StringId("state_n", Unicode::toLower(name)) for 0 <= index < 34, else the empty StringId
StringId CombatFlowBindings::getStateStringId(int state)
{
    if (state >= 0 && state < 34)
        if (const char *const name = CommandNames::getStateName(state))
            return StringId("state_n", Unicode::toLower(std::string(name)));
    return StringId();
}

void CombatFlowBindings::install(const ConfigFile *config)
{
    if (s_installed)
        return;
    s_installed = true;

    CreatureBuildingExternals::Hooks &creature = CreatureBuildingExternals::hooks();
    s_previousSendPostureMessage = creature.sendPostureMessage;
    s_previousDetachSounds = creature.detachSounds;
    creature.sendPostureMessage = &creaturePostureMessage;
    creature.detachSounds = &creatureDetachSounds;

    CombatPlaybackExternals::Hooks &playback = CombatPlaybackExternals::hooks();
    s_previousPlaybackHooks = playback;
    playback.getCreatureTimedFlag = &getCreatureTimedFlag;
    playback.startCreatureTimedFlag = &startCreatureTimedFlag;
    playback.setCreatureControllerTarget = &setCreatureControllerTarget;
    if (config)
        CombatPlaybackExternals::readConfig(*config);                                          // ConfigClientGame::install ([ClientGame])

    PlayerCommandQueueHost::UiHooks &queue = PlayerCommandQueueHost::uiHooks();
    s_previousQueueUiHooks = queue;
    queue.sendSystemMessage = &queueSendSystemMessage;
    queue.localizeProse = &queueLocalizeProse;
    queue.localizeProseTargetStringId = &queueLocalizeProseTargetStringId;
    queue.getLocomotionText = &queueLocomotionText;
    queue.getStateText = &queueStateText;
}

void CombatFlowBindings::remove()
{
    if (!s_installed)
        return;
    s_installed = false;

    CreatureBuildingExternals::Hooks &creature = CreatureBuildingExternals::hooks();
    if (creature.sendPostureMessage == &creaturePostureMessage)
        creature.sendPostureMessage = s_previousSendPostureMessage;
    if (creature.detachSounds == &creatureDetachSounds)
        creature.detachSounds = s_previousDetachSounds;

    CombatPlaybackExternals::Hooks &playback = CombatPlaybackExternals::hooks();
    playback.getCreatureTimedFlag = s_previousPlaybackHooks.getCreatureTimedFlag;
    playback.startCreatureTimedFlag = s_previousPlaybackHooks.startCreatureTimedFlag;
    playback.setCreatureControllerTarget = s_previousPlaybackHooks.setCreatureControllerTarget;

    PlayerCommandQueueHost::UiHooks &queue = PlayerCommandQueueHost::uiHooks();
    queue.sendSystemMessage = s_previousQueueUiHooks.sendSystemMessage;
    queue.localizeProse = s_previousQueueUiHooks.localizeProse;
    queue.localizeProseTargetStringId = s_previousQueueUiHooks.localizeProseTargetStringId;
    queue.getLocomotionText = s_previousQueueUiHooks.getLocomotionText;
    queue.getStateText = s_previousQueueUiHooks.getStateText;
}

bool CombatFlowBindings::isInstalled() { return s_installed; }
