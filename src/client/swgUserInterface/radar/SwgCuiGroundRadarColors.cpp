// SwgCuiGroundRadarColors.cpp -- see SwgCuiGroundRadarColors.h.
#include "SwgCuiGroundRadarColors.h"

#include "ClientObject.h"
#include "Colors.h"
#include "CreatureObject.h"
#include "Game.h"
#include "GroupObject.h"
#include "Object.h"
#include "TangibleObject.h"
#include "UIString.h"
#include "X87Precision.h"

#include <vector>

namespace
{
    const uint32_t kCreatureObjectType = 0x53434f54;               // 'SCOT', the tag test
    const int kGameObjectTypeCorpse = 1;                           // SharedObjectTemplate::GOT_corpse
    const int kGameObjectTypeMiningAsteroidStatic = 0x20000005;
    const int kGameObjectTypeMiningAsteroidDynamic = 0x20000006;
    const uint32_t kPvpFlagWillBeDeclared = 0x40;                  // test al, 0x40
    const uint32_t kPvpFlagWasDeclared = 0x80;                     // the sign test
    const uint32_t kPvpFlagCanAttackYou = 0x02;                    // the `& 2` tests
}

// The one implementation of the type walk (GameColorBinding::findTypeForObject uses it too; the two bodies
// were the same walk for a TangibleObject).  The original takes a TangibleObject (it calls the pvp flag virtual +0xa0 unconditionally); this owner also
// accepts any Object for the name overlay host, which counts a non-tangible object as flagless and factionless.
CuiGameColorManager::Type SwgCuiGroundRadarColors::findTypeForObject(const Object &object, bool ignoreTarget)
{
    typedef CuiGameColorManager Colors;
    const CreatureObject *const player = Game::getPlayerCreature();
    if (!player || player == &object)
        return Colors::T_default;

    const NetworkId &id = object.getNetworkId();                                       // object + 0x20
    if (!ignoreTarget && id != NetworkId::cms_invalid)
    {
        if (player->getLookAtTarget().getNetworkId() == id)                            // player + 0x598
            return Colors::T_target;
        const std::vector<NetworkId> &defenders = player->getDefenders();             // player + 0x2fc: the first defender, the invalid id when there is none
        const NetworkId first = defenders.empty() ? NetworkId::cms_invalid : defenders.front();
        if (first == id)
            return Colors::T_combatTarget;
    }

    // the pvp flags are TangibleObject's virtual (slot 40); every other object counts as flagless
    const ClientObject *const client = object.asClientObject();
    const TangibleObject *const tangible = client ? client->asTangibleObject() : nullptr;
    const uint32_t flags = tangible ? tangible->getPvpFlags() : 0u;
    Colors::NameBlinkManager &blink = Colors::getNameBlinkManager();
    if ((flags & kPvpFlagWillBeDeclared) != 0)
    {
        blink.registerObjectToBlink(id);
        if (blink.shouldObjectNameBlink(id))
            return Colors::T_willBeDeclared;
    }
    if ((flags & kPvpFlagWasDeclared) != 0)
    {
        blink.registerObjectToBlink(id);
        if (blink.shouldObjectNameBlink(id))
            return Colors::T_wasDeclared;
    }

    const int gameObjectType = client ? client->getGameObjectType() : 0;
    if (gameObjectType == kGameObjectTypeCorpse)
        return Colors::T_corpse;

    // a member of the player's group: group (2), leader (3)
    if (const GroupObject *const group = dynamic_cast<const GroupObject *>(player->getGroup().getObject()))
    {
        if (id != NetworkId::cms_invalid)
        {
            bool isLeader = false;
            if (group->findMember(id, isLeader))
                return isLeader ? Colors::T_groupLeader : Colors::T_group;
        }
    }

    const CreatureObject *creature = nullptr;
    if (object.getObjectType() == kCreatureObjectType)
    {
        creature = dynamic_cast<const CreatureObject *>(&object);
        if (creature && creature->isDead())
            return Colors::T_corpse;
    }
    if (gameObjectType == kGameObjectTypeMiningAsteroidStatic)
        return Colors::T_miningAsteroidStatic;
    if (gameObjectType == kGameObjectTypeMiningAsteroidDynamic)
        return Colors::T_miningAsteroidDynamic;

    if (tangible)
    {
        if (tangible->isEnemyFlagSet())
            return Colors::T_canAttackYou;
        if (tangible->isAttackable())
        {
            if (!tangible->isPlayerOrAttackerFlagged())
            {
                if ((flags & kPvpFlagCanAttackYou) != 0 && ((tangible->getCondition() >> 6 & 1) != 0 || tangible->getPvpFaction() != 0))   // +0x38c, slot 41
                    return Colors::T_canAttackYou;
                return Colors::T_attackable;
            }
            if ((flags & kPvpFlagCanAttackYou) != 0)
                return Colors::T_canAttackYou;
        }
        if (tangible->isSameNonZeroFaction(*player))
            return tangible->isPlayerOrAttackerFlagged() ? Colors::T_faction : Colors::T_factionNpc;
    }
    if (creature)
        return tangible && tangible->isPlayerOrAttackerFlagged() ? Colors::T_player : Colors::T_npc;
    return Colors::T_default;
}

UIColor SwgCuiGroundRadarColors::convertColor(const VectorArgb &color)
{
    const X87::Rounder r;
    UIColor out;
    out.r = static_cast<unsigned char>(UIFtol(r(static_cast<double>(color.r) * 255.0)));
    out.g = static_cast<unsigned char>(UIFtol(r(static_cast<double>(color.g) * 255.0)));
    out.b = static_cast<unsigned char>(UIFtol(r(static_cast<double>(color.b) * 255.0)));
    out.a = static_cast<unsigned char>(UIFtol(r(static_cast<double>(color.a) * 255.0)));
    return out;
}
