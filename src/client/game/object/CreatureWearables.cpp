// CreatureWearables.cpp -- the visual side of the equipment of a CreatureObject: which appearance a worn object uses for the species / gender of the wearer, the wear /
// attach / detach of contained objects on the skeletal appearance, the default underwear objects, the animation environment variables the appearance is driven by and
// the creation of the worn objects of other creatures from the wearable list.
//
#include "Fatal.h"
#include "CreatureObject.h"

#include "AppearanceManager.h"
#include "AppearanceTemplate.h"
#include "ClientGameAppearanceEvents.h"
#include "ClientObjectExternals.h"
#include "CreatureBuildingExternals.h"
#include "CreatureController.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "SharedCreatureObjectTemplate.h"
#include "SkeletalAppearance2.h"
#include "Skeleton.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "TangibleCustomization.h"
#include "TransformAnimationController.h"
#include "TransformAnimationResolver.h"
#include "AnimationEnvironment.h"
#include "AppearanceTemplateList.h"

#include <cstdio>
#include <cstring>

namespace
{
    using ObjectExternals::unimplemented;

    CreatureBuildingExternals::Hooks &cbHooks() { return CreatureBuildingExternals::hooks(); }
    ClientObjectExternals::Hooks &coHooks() { return ClientObjectExternals::hooks(); }

    SkeletalAppearance2 *skeletalAppearanceOf(Object &object)
    {
        Appearance *const appearance = object.getAppearance();
        return appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : 0;
    }

    // the "blocked" tag of the appearance table (the string at copied): a cell with this text means the object cannot be worn by that species
    const char *const s_blockTag = "x";

    // attach a non skeletal object (a weapon, a backpack mesh ...) to the first hardpoint of its arrangement that the container's skeleton has
    void attachObject(SkeletalAppearance2 &containerAppearance, ClientObject &containedObject, int arrangementIndex)
    {
        Property *const baseProperty = containedObject.getProperty(SlottedContainmentProperty::getClassPropertyId());
        SlottedContainmentProperty *const property = static_cast<SlottedContainmentProperty *>(baseProperty);
        if (!property || arrangementIndex < 0 || arrangementIndex >= property->getNumberOfArrangements())
            return;
        const SkeletalAppearance2 &constAppearance = containerAppearance;
        const Skeleton &skeleton = constAppearance.getSkeleton(containerAppearance.getSkeletonLodCount() - 1);   // the lowest detail skeleton
        const int slotCount = property->getNumberOfSlots(arrangementIndex);
        for (int slotIndex = 0; slotIndex < slotCount; ++slotIndex)
        {
            const SlotId slotId = property->getSlotId(arrangementIndex, slotIndex);
            if (!SlotIdManager::isSlotAppearanceRelated(slotId))
                continue;
            const PersistentCrcString hardpointName(SlotIdManager::getSlotHardpointName(slotId).getString(), false);
            if (hardpointName.isEmpty())
                continue;
            int transformIndex = -1;
            bool found = false;
            skeleton.findTransformIndex(hardpointName, &transformIndex, &found);
            if (found)
            {
                containerAppearance.attach(&containedObject, hardpointName);
                return;
            }
        }
    }

    // the wearable's "/shared_owner" customization directory is linked to the wearer's "/shared_owner/" directory
    void attachWearableToOwnerCustomizationData(SkeletalAppearance2 &containerAppearance, SkeletalAppearance2 &wearableAppearance)
    {
        CustomizationData *const ownerData = containerAppearance.fetchCustomizationData();
        if (!ownerData)
            return;
        CustomizationData *const wearableData = wearableAppearance.fetchCustomizationData();
        if (!wearableData)
        {
            ownerData->release();
            return;
        }
        (void)wearableData->mountRemoteCustomizationData(*ownerData, "/shared_owner/", "/shared_owner");
        wearableData->release();
        ownerData->release();
    }

    void detachWearableFromOwnerCustomizationData(SkeletalAppearance2 &containerAppearance, SkeletalAppearance2 &wearableAppearance)
    {
        CustomizationData *const ownerData = containerAppearance.fetchCustomizationData();
        if (!ownerData)
            return;
        CustomizationData *const wearableData = wearableAppearance.fetchCustomizationData();
        if (!wearableData)
        {
            ownerData->release();
            return;
        }
        (void)wearableData->dismountRemoteCustomizationData("/shared_owner");
        wearableData->release();
        ownerData->release();
    }

    // the column of datatables/appearance/appearance_table.iff of a species: human male 1, female 2, rodian 3 / 4 ...
    int speciesColumn(int species)
    {
        switch (species)
        {
        case 1: return 3;
        case 2: return 0xb;
        case 3: return 5;
        case 4: return 7;
        case 5: return 0xf;
        case 6: return 9;
        case 7: return 0xd;
        case 0x21: return 0x11;
        case 0x31: return 0x13;
        default: return 1;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// may `object` be worn by this creature, and which appearance does it get for the creature's species / gender?  Returns false when the object has no appearance
// or the table blocks it for the species; `appearancePath` (when not NULL) receives the appearance template name to use (cleared when the answer is false).
bool CreatureObject::isAppearanceWearable(const Object &object, std::string *appearancePath) const
{
    bool result = true;         // local_11
    bool clearPath = false;     // local_13
    bool useCurrentPath = false;   // local_12
    const int gender = getGender();

    if (!object.getAppearance())
    {
        clearPath = true;
        result = false;
    }
    else if (gender != 0 && gender != 1)
        useCurrentPath = true;   // neither male nor female
    else
    {
        int column = speciesColumn(getSpecies());
        if (gender == 1)
            ++column;
        const char *const templateNameText = object.getObjectTemplateName();
        const std::string templateName(templateNameText ? templateNameText : "");
        if (templateName.empty())
            useCurrentPath = true;
        else
        {
            // the file name between the last '/' and the last '.' of the template name
            const std::string::size_type slash = templateName.rfind('/');
            const std::string::size_type dot = templateName.rfind('.');
            std::string fileName;
            if (slash == std::string::npos)
                fileName = templateName.substr(0, dot);
            else if (dot == std::string::npos)
                fileName = templateName.substr(slash + 1);
            else
                fileName = templateName.substr(slash + 1, dot - slash - 1);

            if (!AppearanceManager::isAppearanceManaged(fileName))
                useCurrentPath = true;
            else
            {
                std::string destination;
                (void)AppearanceManager::getAppearanceName(destination, fileName, column);
                if (destination == s_blockTag)
                {
                    clearPath = true;
                    result = false;
                }
                else if (destination.empty())
                {
                    // default: the human male / female appearance (columns 1 / 2)
                    if (appearancePath)
                        (void)AppearanceManager::getAppearanceName(*appearancePath, fileName, gender == 0 ? 1 : 2);
                    if (appearancePath)
                        return result;   // nothing to add: the path was written above (the bookkeeping flags are all clear)
                }
                else if (appearancePath)
                {
                    *appearancePath = destination;
                    return result;
                }
            }
        }
    }

    if (appearancePath)
    {
        if (!clearPath)
        {
            if (useCurrentPath)
            {
                const Appearance *const appearance = object.getAppearance();
                const AppearanceTemplate *const appearanceTemplate = appearance ? appearance->getAppearanceTemplate() : 0;
                *appearancePath = (appearanceTemplate && appearanceTemplate->getName()) ? appearanceTemplate->getName() : "";
            }
        }
        else
            appearancePath->clear();
    }
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the default clothing

// creatures that wear nothing of their own and have no wearables in their client data get the default underwear objects: the bottom for everybody, the top
// for female / other
void CreatureObject::updateDefaultClothing()
{
    if (const ClientDataFile *const clientData = getClientData())
        if (cbHooks().clientDataHasWearables(*clientData))
            return;

    static const std::vector<std::string> topSlots = {"chest1", "chest2"};
    static const std::vector<std::string> bottomSlots = {"pants1", "pants2"};
    const char *const topTemplate = "object/tangible/wearables/underwear/shared_underwear_top.iff";
    const char *const bottomTemplate = "object/tangible/wearables/underwear/shared_underwear_bottom.iff";

    if (getGender() != 0)
        updateDefaultClothingItem(m_defaultClothingTop, topSlots, topTemplate);          // +0x3fc
    updateDefaultClothingItem(m_defaultClothingBottom, bottomSlots, bottomTemplate);     // +0x400
}

void CreatureObject::updateDefaultClothingItem(Object *&item, const std::vector<std::string> &slotNames, const char *templateName)
{
    if (m_alternateTemplate)   // +0x9a0
        return;
    const int gender = getGender();
    if (gender != 0 && gender != 1)
        return;

    switch (getSpecies())      // every playable species but the wookiee
    {
    case 0: case 1: case 2: case 3: case 5: case 6: case 7: case 0x21: case 0x31:
        break;
    default:
        return;
    }

    // only creatures of a player template (the shared template name contains "player")
    const char *const creatureTemplateName = getObjectTemplateName();
    if (!creatureTemplateName || !std::strstr(creatureTemplateName, "player"))
        return;

    for (std::vector<std::string>::const_iterator slot = slotNames.begin(); slot != slotNames.end(); ++slot)
    {
        if (getObjectInSlot(slot->c_str()))   // something real is worn in that slot -> the default object goes away
        {
            if (!item)
                return;
            if (SkeletalAppearance2 *const appearance = skeletalAppearanceOf(*this))
                appearance->stopWearing(item);
            delete item;                            // vtable slot 0 with delete flag 1
            item = 0;
            return;
        }
    }

    if (item)
        return;

    item = ObjectTemplate::createObject(templateName);
    if (!item)
        return;

    CustomizationData *const itemData = TangibleCustomization::fetchCustomizationData(*item);
    if (!itemData)
        return;

    CustomizationData *const ownerData = TangibleCustomization::fetchCustomizationData(*this);
    if (ownerData)
        (void)itemData->mountRemoteCustomizationData(*ownerData, "/shared_owner/", "/shared_owner");

    std::string appearancePath;
    if (isAppearanceWearable(*item, &appearancePath))
        if (Appearance *const appearance = AppearanceTemplateList::createAppearance(appearancePath.c_str()))
            item->setAppearance(appearance);

    itemData->release();
    if (ownerData)
        ownerData->release();
    if (SkeletalAppearance2 *const appearance = skeletalAppearanceOf(*this))
        appearance->wear(item);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// wear / unwear

// the wear / attach part of CreatureObject::addedToContainer
void CreatureObject::attachContainedObject(ClientObject &containedObject, int arrangement)
{
    TangibleObject::addedToContainer(containedObject, arrangement);

    if (!containedObject.asCreatureObject())   // vtable +0x60: a creature in the container (a mount ...) is not worn
    {
        if (SkeletalAppearance2 *const appearance = skeletalAppearanceOf(*this))
        {
            Appearance *const containedAppearance = containedObject.getAppearance();
            SkeletalAppearance2 *const containedSkeletal = containedAppearance ? static_cast<SkeletalAppearance2 *>(containedAppearance->asSkeletalAppearance2()) : 0;
            if (!containedSkeletal)
                attachObject(*appearance, containedObject, arrangement);
            else
            {
                attachWearableToOwnerCustomizationData(*appearance, *containedSkeletal);
                appearance->wear(&containedObject);
            }
            if (containedAppearance)
            {
                containedAppearance->onEvent(ClientGameAppearanceEvents::getOnEquippedEventId());
                const CreatureController *const controller = dynamic_cast<const CreatureController *>(getController());
                if (controller && controller->areVisualsInCombat())
                    containedAppearance->onEvent(ClientGameAppearanceEvents::getOnEquippedEnteredCombatEventId());
            }
        }
    }
    doPostContainerChangeProcessing();   // vtable +0x9c
}

void CreatureObject::detachContainedObject(ClientObject &containedObject)
{
    if (!containedObject.asCreatureObject())
    {
        if (SkeletalAppearance2 *const appearance = skeletalAppearanceOf(*this))
        {
            Appearance *const containedAppearance = containedObject.getAppearance();
            SkeletalAppearance2 *const containedSkeletal = containedAppearance ? static_cast<SkeletalAppearance2 *>(containedAppearance->asSkeletalAppearance2()) : 0;
            if (!containedSkeletal)
                appearance->detach(&containedObject);
            else
            {
                appearance->stopWearing(&containedObject);
                detachWearableFromOwnerCustomizationData(*appearance, *containedSkeletal);
            }
            if (containedAppearance)
                containedAppearance->onEvent(ClientGameAppearanceEvents::getOnUnequippedEventId());
        }
    }
    TangibleObject::removedFromContainer(containedObject);
    doPostContainerChangeProcessing();                       // vtable +0x9c
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the animation environment

// the mood of the skeletal appearance's animation environment
void CreatureObject::setAnimationEnvironmentMood(const std::string &mood)
{
    SkeletalAppearance2 *const appearance = skeletalAppearanceOf(*this);
    if (!appearance)
        return;
    static const ConstCharCrcLowerString moodName("mood");
    appearance->getAnimationEnvironment().getString(moodName) = CrcLowerString(mood.c_str());
}

// the callback of the animating skill data: the "skill" variable of the animation environment
void CreatureObject::animatingSkillDataChanged(const std::string &skill)
{
    SkeletalAppearance2 *const appearance = skeletalAppearanceOf(*this);
    if (!appearance)
        return;
    appearance->getAnimationEnvironment().getString(AnimationEnvironmentNames::skill()).set(skill.c_str(), true);
}

namespace
{
    // the animation message callback of the creature (client events "event_" / "hpevent_" / "swing_" / "uswing_" / "hit_" / "uhit_" ...); the body is
    // GameAnimationMessageCallback::animationMessageToClientEventCallback of the residual library, bound through CreatureBuildingExternals::animationMessage
    void animationMessageCallback(void *context, const CrcLowerString &messageName, const TransformAnimationController *)
    {
        if (context)
            cbHooks().animationMessage(*static_cast<CreatureObject *>(context), messageName);
    }
}

void CreatureObject::registerAnimationMessageCallback()
{
    if (SkeletalAppearance2 *const appearance = skeletalAppearanceOf(*this))
        appearance->getAnimationResolver().addAnimationCallback(&animationMessageCallback, this);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the template of the creature

const SharedCreatureObjectTemplate *CreatureObject::getEffectiveCreatureTemplate() const
{
    if (m_alternateTemplate)
        return m_alternateTemplate;
    return dynamic_cast<const SharedCreatureObjectTemplate *>(getObjectTemplate());
}

int CreatureObject::getGender() const
{
    const SharedCreatureObjectTemplate *const creatureTemplate = getEffectiveCreatureTemplate();
    return creatureTemplate ? creatureTemplate->getGender() : 2;
}

int CreatureObject::getSpecies() const
{
    const SharedCreatureObjectTemplate *const creatureTemplate = getEffectiveCreatureTemplate();
    return creatureTemplate ? creatureTemplate->getSpecies() : 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the worn objects of other creatures

// the part of that creates the worn objects of the wearable list: SceneCreateObjectByCrc(crc) -> setNetworkId -> setAppearanceData -> endBaselines -> add to the
// slotted container with the arrangement of the entry.  Returns false when the crc is not in the template table (the original leaves endBaselines then)
bool CreatureObject::createWearableDataObjects()
{
    const std::vector<WearableEntry> entries = m_wearableData.get();
    for (std::vector<WearableEntry>::const_iterator i = entries.begin(); i != entries.end(); ++i)
        if (!createWearableObject(*i))
            return false;
    return true;
}

// one wearable list entry: the object of the template crc gets the network id and the appearance data of the entry, finishes its baselines and is put into the slot
// arrangement of the entry
bool CreatureObject::createWearableObject(const WearableEntry &entry)
{
    SlottedContainer *const container = static_cast<SlottedContainer *>(getSlottedContainerProperty());
    const ObjectTemplateList::ConstCharCrcString name = ObjectTemplateList::lookUp(entry.objectTemplate);
    if (name.isEmpty())
    {
        Warning("SceneCreateObjectByCrc crc %08x was not found in object template list", entry.objectTemplate);
        return false;
    }
    Object *const object = ObjectTemplate::createObject(name.text.c_str());
    if (!object)
        return true;
    object->setNetworkId(entry.networkId);
    ClientObject *const clientObject = object->asClientObject();
    if (TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : 0)
        tangible->setAppearanceData(entry.appearanceData);
    if (clientObject)
        clientObject->endBaselines();                                         // vtable +0x7c
    if (container)
    {
        Container::ContainerErrorCode error = Container::CEC_Success;
        (void)container->add(*object, entry.arrangement, error);
    }
    return true;
}

// an entry left the wearable list -> its object leaves the equipment and is destroyed (not for the local player, whose equipment is sent as objects)
void CreatureObject::wearableDataErased(const unsigned int, const WearableEntry &entry)
{
    if (this == coHooks().getPlayer())
        return;
    SlottedContainer *const container = static_cast<SlottedContainer *>(getSlottedContainerProperty());
    Object *const object = NetworkIdManager::getObjectById(entry.networkId);
    if (!object)
        return;
    Container::ContainerErrorCode error = Container::CEC_Success;
    if (container)
        (void)container->remove(*object, error);   // vtable slot 11 (+0x2c)
    delete object;                                 // vtable slot 0 with delete flag 1
}

// an entry joined the wearable list -> the object is created and worn like the entries of the baseline
void CreatureObject::wearableDataInserted(const unsigned int, const WearableEntry &entry)
{
    if (this == coHooks().getPlayer())
        return;
    (void)createWearableObject(entry);
}
