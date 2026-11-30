// GameAnimationMessageCallback.cpp -- see GameAnimationMessageCallback.h.
#include "GameAnimationMessageCallback.h"

#include "DebugFlags.h"
#include "InstallTimer.h"
#include "SlotIdManager.h"

#include <cstring>
#include <string>

namespace
{
    const char *const cms_eventMessageNamePrefix = "event_";
    const size_t cms_eventMessageNamePrefixLength = 6;
    const char *const cms_hardpointEventMessageNamePrefix = "hpevent_";
    const size_t cms_hardpointEventMessageNamePrefixLength = 8;
    const char *const cms_footstepEventName = "footstep";
    const char *const cms_swingMessageNamePrefix = "swing_";
    const size_t cms_swingMessageNamePrefixLength = 6;
    const char *const cms_unarmedSwingMessageNamePrefix = "uswing_";
    const size_t cms_unarmedSwingMessageNamePrefixLength = 7;
    const char *const cms_hitMessageNamePrefix = "hit_";
    const size_t cms_hitMessageNamePrefixLength = 4;
    const char *const cms_unarmedHitMessageNamePrefix = "uhit_";
    const size_t cms_unarmedHitMessageNamePrefixLength = 5;
    const char *const cms_waterNameSuffix = "water";
    const char *const cms_otherNameSuffix = "other";
    const char *const cms_metalNameSuffix = "metal";
    const char *const cms_stoneNameSuffix = "stone";
    const char *const cms_woodNameSuffix = "wood";

    // DefenderDefense values that count as a hit: DD_hit = 1, DD_block = 2, DD_redirect = 4
    bool isHitDisposition(int const disposition)
    {
        return disposition == 1 || disposition == 2 || disposition == 4;
    }

    bool s_logAnimationEvents = false;
    SlotId s_defaultWeaponSlotId;
    SlotId s_holdRightSlotId;
    GameAnimationMessageCallback::Host *s_host = nullptr;
    bool s_flagRegistered = false;

    // the "footstep" or "footstep_<surface>" event name of the "event_footstep" / "hpevent_*_footstep" branches (the original builds it in a 127 char stack buffer)
    std::string makeFootstepName(Object *const object)
    {
        std::string name(cms_footstepEventName);
        char const *const surfaceType = GameAnimationMessageCallback::getSurfaceType(object);
        if (surfaceType)
        {
            name += "_";
            name += surfaceType;
        }
        return name;
    }
}

void GameAnimationMessageCallback::setHost(Host *host) { s_host = host; }
GameAnimationMessageCallback::Host *GameAnimationMessageCallback::getHost() { return s_host; }

void GameAnimationMessageCallback::install()
{
    InstallTimer const installTimer("GameAnimationMessageCallback::install");

    DebugFlags::registerFlag(s_logAnimationEvents, "ClientGame/Character", "logAnimationEvents");
    s_flagRegistered = true;
    s_defaultWeaponSlotId = SlotIdManager::findSlotId(std::string("default_weapon"));
    s_holdRightSlotId = SlotIdManager::findSlotId(std::string("hold_r"));
}

void GameAnimationMessageCallback::addCallback(Object &object)
{
    if (s_host)
        s_host->addAnimationCallback(object);
}

const char *GameAnimationMessageCallback::getSurfaceType(Object const *const object)
{
    if (!s_host || !object)
        return nullptr;

    if (!s_host->isInWorldCell(*object))
        return s_host->getInteriorSurfaceType(*object);

    int const solid = s_host->getSolidContactSurfaceType(*object);
    if (solid != SCS_noSolidContact)
    {
        switch (solid)
        {
        case 0:
            return cms_otherNameSuffix;
        case 1:
            return cms_metalNameSuffix;
        case 2:
            return cms_stoneNameSuffix;
        case 3:
            return cms_woodNameSuffix;
        default:
            break;
        }
        return nullptr;
    }

    if (s_host->hasTerrain())
    {
        if (s_host->isBelowWater(*object))
            return cms_waterNameSuffix;
        return s_host->getTerrainSurfaceType(*object);
    }

    return nullptr;
}

bool GameAnimationMessageCallback::getEmbeddedNameWithTrail(const char *const sourceBuffer, char *const destBuffer, size_t const bufferLength, const char *&endEmbeddedName)
{
    endEmbeddedName = std::strrchr(sourceBuffer, '_');
    if (!endEmbeddedName)
        return false;

    std::strncpy(destBuffer, sourceBuffer, bufferLength - 1);
    destBuffer[bufferLength - 1] = '\0';

    size_t const embeddedNameLength = static_cast<size_t>(endEmbeddedName - sourceBuffer);
    if (embeddedNameLength < bufferLength)
        destBuffer[embeddedNameLength] = '\0';
    return true;
}

Object *GameAnimationMessageCallback::getDefaultWeaponObject(Object *const holder)
{
    return holder;
}

Object *GameAnimationMessageCallback::getWeaponObject(Object *const holder)
{
    if (!holder || !s_host)
        return nullptr;

    // no slotted container -> null (not the default weapon)
    if (!s_host->hasSlottedContainer(*holder))
        return nullptr;

    Object *const holdRightObject = s_host->getObjectInSlot(*holder, s_holdRightSlotId);
    if (holdRightObject)
        return holdRightObject;
    return getDefaultWeaponObject(holder);
}

void GameAnimationMessageCallback::animationMessageToClientEventCallback(Object *const context, const CrcString &animationMessageName)
{
    if (!s_host || !context)
        return;

    Object *const object = context;
    const char *const cMessageName = animationMessageName.getString();
    size_t const messageNameLength = std::strlen(cMessageName);

    CrcLowerString const &emptyHardpoint = CrcLowerString::getEmpty();

    if (messageNameLength > cms_eventMessageNamePrefixLength && std::strncmp(cMessageName, cms_eventMessageNamePrefix, cms_eventMessageNamePrefixLength) == 0)
    {
        // event_<eventName>
        if (_stricmp(cms_footstepEventName, cMessageName + cms_eventMessageNamePrefixLength) == 0)
            s_host->playEvent(CrcLowerString(makeFootstepName(object).c_str()), object, emptyHardpoint);
        else
            s_host->playEvent(CrcLowerString(cMessageName + cms_eventMessageNamePrefixLength), object, emptyHardpoint);
        return;
    }

    if (messageNameLength > cms_hardpointEventMessageNamePrefixLength && std::strncmp(cMessageName, cms_hardpointEventMessageNamePrefix, cms_hardpointEventMessageNamePrefixLength) == 0)
    {
        // hpevent_<hardpointName>_<eventName>
        char hardpointName[0x104];
        const char *endHardpointName = nullptr;
        if (!getEmbeddedNameWithTrail(cMessageName + cms_hardpointEventMessageNamePrefixLength, hardpointName, sizeof(hardpointName), endHardpointName))
            return;

        CrcLowerString const hardpoint(hardpointName);
        if (_stricmp(cms_footstepEventName, endHardpointName + 1) == 0)
            s_host->playEvent(CrcLowerString(makeFootstepName(object).c_str()), object, hardpoint);
        else
            s_host->playEvent(CrcLowerString(endHardpointName + 1), object, hardpoint);
        return;
    }

    char hardpointName[128];
    Object *weapon = nullptr;
    bool swing = false;

    if (messageNameLength > cms_swingMessageNamePrefixLength && std::strncmp(cMessageName, cms_swingMessageNamePrefix, cms_swingMessageNamePrefixLength) == 0)
    {
        std::strncpy(hardpointName, cMessageName + cms_swingMessageNamePrefixLength, sizeof(hardpointName) - 1);
        hardpointName[sizeof(hardpointName) - 1] = '\0';
        weapon = getWeaponObject(object);
        swing = true;
    }
    else if (messageNameLength > cms_unarmedSwingMessageNamePrefixLength && std::strncmp(cMessageName, cms_unarmedSwingMessageNamePrefix, cms_unarmedSwingMessageNamePrefixLength) == 0)
    {
        std::strncpy(hardpointName, cMessageName + cms_unarmedSwingMessageNamePrefixLength, sizeof(hardpointName) - 1);
        hardpointName[sizeof(hardpointName) - 1] = '\0';
        weapon = getDefaultWeaponObject(object);
        swing = true;
    }
    else if (messageNameLength > cms_hitMessageNamePrefixLength && std::strncmp(cMessageName, cms_hitMessageNamePrefix, cms_hitMessageNamePrefixLength) == 0)
    {
        bool flag1 = false;
        bool flag2 = false;
        int disposition = 0;
        s_host->getDefenderDisposition(*object, flag1, flag2, disposition);
        if (!flag1 || !flag2 || !isHitDisposition(disposition))
            return;

        std::strncpy(hardpointName, cMessageName + cms_hitMessageNamePrefixLength, sizeof(hardpointName) - 1);
        hardpointName[sizeof(hardpointName) - 1] = '\0';
        weapon = getWeaponObject(object);
    }
    else if (messageNameLength > cms_unarmedHitMessageNamePrefixLength && std::strncmp(cMessageName, cms_unarmedHitMessageNamePrefix, cms_unarmedHitMessageNamePrefixLength) == 0)
    {
        bool flag1 = false;
        bool flag2 = false;
        int disposition = 0;
        s_host->getDefenderDisposition(*object, flag1, flag2, disposition);
        if (!isHitDisposition(disposition))
            return;

        std::strncpy(hardpointName, cMessageName + cms_unarmedHitMessageNamePrefixLength, sizeof(hardpointName) - 1);
        hardpointName[sizeof(hardpointName) - 1] = '\0';
        weapon = getDefaultWeaponObject(object);
    }
    else
        return;

    if (!weapon)
        return;

    // the CrcLowerString names of the two events are the static objects ("swing") and ("hit"), ConstCharCrcLowerStrings as in the original
    // as CrcLowerStrings their text lived in MemoryBlockManager storage, which their atexit
    // destructors freed after the exit chain had removed the managers (the same fault as ClientDataFile's footstep name in the Debug walk replay)
    static const ConstCharCrcLowerString swingEventName("swing");
    static const ConstCharCrcLowerString hitEventName("hit");
    s_host->playEvent(swing ? swingEventName : hitEventName, object, weapon, CrcLowerString(hardpointName));
}

bool GameAnimationMessageCallback::getLogAnimationEvents() { return s_logAnimationEvents; }
const SlotId &GameAnimationMessageCallback::getDefaultWeaponSlotId() { return s_defaultWeaponSlotId; }
const SlotId &GameAnimationMessageCallback::getHoldRightSlotId() { return s_holdRightSlotId; }

void GameAnimationMessageCallback::resetForTest()
{
    if (s_flagRegistered)
    {
        DebugFlags::unregisterFlag(s_logAnimationEvents);
        s_flagRegistered = false;
    }
    s_logAnimationEvents = false;
    s_defaultWeaponSlotId = SlotId();
    s_holdRightSlotId = SlotId();
    s_host = nullptr;
}
