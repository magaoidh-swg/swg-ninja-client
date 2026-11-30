#include "PlayerCreationManagerClient.h"
#include "ConfigFile.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "ObjectTemplateList.h"
#include "PlayerCreationManager.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "Fatal.h"
#include <vector>

namespace { bool s_loadoutsEnabled = true; }

// installs the shared manager only if it is not already installed.
// The loadout flag is ConfigClientGame, initialized.
void PlayerCreationManagerClient::install(const ConfigFile &config)
{
    s_loadoutsEnabled = config.getKeyBool("ClientGame", "characterCreationLoadoutsEnabled", 0, true);
    if (!PlayerCreationManager::isInstalled()) PlayerCreationManager::install(true);
}

// collect first because the final creature alter can process containment.
// Keep items in non-player-manipulable slots (hair, inventory, datapad, etc.).
void PlayerCreationManagerClient::stripEquipment(CreatureObject &creature)
{
    Container *const container = ContainerInterface::getContainer(creature);
    if (!container) return;
    std::vector<Object *> removed;
    removed.reserve(static_cast<size_t>(container->getNumberOfItems()));
    for (ContainerIterator i = container->begin(); i != container->end(); ++i)
    {
        Object *const object = (*i).getObject();
        if (!object) continue;
        const SlottedContainmentProperty *const containment = ContainerInterface::getSlottedContainmentProperty(*object);
        if (!containment) continue;
        const int arrangement = containment->getCurrentArrangement();
        bool manipulable = true;
        for (int slot = 0; slot < containment->getNumberOfSlots(arrangement); ++slot)
            if (!ContainerInterface::canPlayerManipulateSlot(containment->getSlotId(arrangement, slot)))
            {
                manipulable = false;
                break;
            }
        if (!manipulable) continue;
        Container::ContainerErrorCode error = Container::CEC_Success;
        if (!container->remove(*object, error)) Warning("Unable to remove object");
        removed.push_back(object);
        if (object->alter(1.0f) != 0.0f) object->conclude();
    }
    if (creature.alter(1.0f) != 0.0f) creature.conclude();
    for (Object *object : removed) delete object;
}

// defaults must succeed before mutating the creature. The original
// snapshots the skill set, so callbacks cannot invalidate its removal traversal.
bool PlayerCreationManagerClient::setupPlayer(CreatureObject &creature, const std::string &profession)
{
    const char *const name = creature.getObjectTemplateName();
    if (!name) return false;
    PlayerCreationManager::AttribVector attributes;
    const PlayerCreationManager::SkillVector *skills = nullptr;
    const PlayerCreationManager::EqVector *equipment = nullptr;
    if (!PlayerCreationManager::getDefaults(name, profession, attributes, skills, equipment))
    {
        Warning("PlayerCreationManagerClient error loading defaults for %s profession %s", name, profession.c_str());
        return false;
    }
    const auto oldSkills = creature.getSkills().get();
    for (const SkillObject *skill : oldSkills) if (skill) creature.removeSkill(skill);
    if (skills) for (const std::string &skillName : *skills)
    {
        const SkillObject *const skill = SkillManager::getInstance().getSkill(skillName);
        if (skill) creature.addSkill(skill);
        else Warning("PlayerCreationManagerClient Bad skill %s for profession %s", skillName.c_str(), profession.c_str());
    }
    for (size_t i = 0; i < attributes.size(); ++i)
    {
        // The original reads only the low signed 16 bits of each attribute.
        const int value = static_cast<short>(attributes[i]);
        creature.setAttributes(static_cast<int>(i), value, value, 0);
    }
    stripEquipment(creature);
    if (s_loadoutsEnabled && equipment) for (const PlayerCreationManager::EqInfo &eq : *equipment)
    {
        ClientObject *const item = dynamic_cast<ClientObject *>(ObjectTemplateList::createObject(eq.sharedTemplateName));
        if (!item)
        {
            Warning("Invalid equipment template [%s]", eq.sharedTemplateName.c_str());
            continue;
        }
        item->endBaselines();
        SlottedContainer *const container = ContainerInterface::getSlottedContainer(creature);
        if (!container)
        {
            Warning("PlayerCreationManagerClient player has no slotted container for %s", profession.c_str());
            continue;
        }
        int arrangement = eq.arrangement;
        Container::ContainerErrorCode error = Container::CEC_Success;
        if (!container->getFirstUnoccupiedArrangement(*item, arrangement, error) ||
            !ContainerInterface::transferItemToSlottedContainer(creature, *item, arrangement))
        {
            Warning("Unable to equip item [%s] for profession %s", item->getObjectTemplateName(), profession.c_str());
            delete item;
        }
    }
    return true;
}
bool PlayerCreationManagerClient::getLoadoutsEnabled() { return s_loadoutsEnabled; }
