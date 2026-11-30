// CreatureMount.cpp -- the mount, seat and rider transitions of CreatureObject.  See CreatureObject.h.
//
#include "CreatureObject.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AnimationEnvironment.h"
#include "AnimationHeldItemMapper.h"
#include "AnimationStateNameId.h"
#include "CellProperty.h"
#include "ClientObjectExternals.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "ContainedByProperty.h"
#include "CreatureController.h"
#include "CreatureMountExternals.h"
#include "CrcStrings.h"
#include "CustomizationData.h"
#include "Fatal.h"
#include "Footprint.h"
#include "GameObjectTypes.h"
#include "LookAtTransformModifier.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "PlayerObject.h"
#include "RemoteCreatureController.h"
#include "SharedObjectTemplate.h"
#include "SharedWeaponObjectTemplate.h"
#include "ShipSlotIdManager.h"
#include "SkeletalAppearance2.h"
#include "SkeletalAppearanceTemplate.h"
#include "SlotId.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "TangibleCustomization.h"
#include "TargetPitchTransformModifier.h"
#include "Transform.h"
#include "Vector.h"
#include "WearableAppearanceMap.h"
#include "ZeroTranslationTransformModifier.h"

#include <cstring>

namespace
{
    CreatureMountExternals::Hooks &mountHooks() { return CreatureMountExternals::hooks(); }
    ClientObjectExternals::Hooks &coHooks() { return ClientObjectExternals::hooks(); }

    // the CrcString constants of the static initialisers (function-local statics: the original builds them before main)
    const CrcString &playerHardpointName() { static const ConstCharCrcString s("player"); return s; }
    const CrcString &astromechHardpointName() { static const ConstCharCrcString s("astromech"); return s; }
    const CrcString &spine3Name() { static const ConstCharCrcString s("spine3"); return s; }
    const CrcString &neckName() { static const ConstCharCrcString s("neck"); return s; }
    const CrcString &headName() { static const ConstCharCrcString s("head"); return s; }
    const CrcString &rootName() { static const ConstCharCrcString s("root"); return s; }
    const CrcString &spine1Name() { static const ConstCharCrcString s("spine1"); return s; }
    const CrcString &allBSkeletonName() { static const ConstCharCrcLowerString s("appearance/skeleton/all_b.skt"); return s; }
    const CrcString &ithorianSkeletonName() { static const ConstCharCrcLowerString s("appearance/skeleton/ithorian.skt"); return s; }

    SkeletalAppearance2 *skeletalOf(Object &object)
    {
        Appearance *const appearance = object.getAppearance();
        return appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : 0;   // vtable +0x78
    }

    // the object that contains `object` (NULL when it is in the world)
    Object *containedByObject(const Object &object)
    {
        const ContainedByProperty *const property = object.getContainedByProperty();
        return property ? property->getContainedBy() : 0;
    }

    // the container as a ClientObject
    ClientObject *containedByClientObject(const Object &object)
    {
        Object *const container = containedByObject(object);
        return container ? container->asClientObject() : 0;
    }

    // the ship that contains the object (the object itself when it is a ship): walks up the containment chain asking each object for asShipObject
    Object *containingShip(Object *object)
    {
        while (object)
        {
            ClientObject *const clientObject = object->asClientObject();
            if (clientObject && clientObject->asShipObject())
                return object;
            object = containedByObject(*object);
        }
        return 0;
    }

    // the "rider_pose" variable of the animation environment: a pose from the saddle tables is copied with its crc (CrcString vtable +0xc
    // set(string, crc), likewise) ...
    void setRiderPose(Object &creature, const CrcString &pose)
    {
        if (SkeletalAppearance2 *const skeletal = skeletalOf(creature))
            skeletal->getAnimationEnvironment().getString(AnimationEnvironmentNames::riderPose()).set(pose.getString(), pose.getCrc());
    }
    // and cleared with the empty string, no normalisation (vtable +0x10, set)
    void clearRiderPose(Object &creature)
    {
        if (SkeletalAppearance2 *const skeletal = skeletalOf(creature))
            skeletal->getAnimationEnvironment().getString(AnimationEnvironmentNames::riderPose()).set("", false);
    }

    // on the current scene when this creature is the local player
    void cameraIfPlayer(CreatureObject &creature, int camera)
    {
        if (coHooks().getPlayer() == &creature)
            mountHooks().setGroundSceneCamera(camera);
    }

    // CollisionWorld::removeObject + CollisionProperty::setDisableCollisionWorldAddRemove(true): the rider / seated creature does not collide
    void leaveCollisionWorld(Object &creature)
    {
        CollisionWorld::removeObject(&creature);
        if (CollisionProperty *const collision = creature.getCollisionProperty())
            collision->setDisableCollisionWorldAddRemove(true);
    }

    // setDisableCollisionWorldAddRemove(false), storePosition, CollisionWorld::addObject, Footprint::stopFloatingAndUpdateHeights
    void rejoinCollisionWorld(Object &creature)
    {
        CollisionProperty *const collision = creature.getCollisionProperty();
        if (collision)
        {
            collision->setDisableCollisionWorldAddRemove(false);
            collision->storePosition();
        }
        CollisionWorld::addObject(&creature);
        if (collision)
            if (Footprint *const footprint = collision->getFootprint())
                footprint->stopFloatingAndUpdateHeights();
    }

    // the cross product of with the formula of the assembly (all float operations)
    Vector crossUnitY(const Vector &k)
    {
        const Vector y = Vector::unitY;
        Vector out;
        out.x = y.y * k.z - y.z * k.y;
        out.y = y.z * k.x - y.x * k.z;
        out.z = y.x * k.y - y.y * k.x;
        return out;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// seat type

// the seat type of a container slot
int CreatureObject::getSeatTypeForSlot(const SlotId &slot)
{
    if (slot == ShipSlotIdManager::getPobShipPilotSlotId() || slot == ShipSlotIdManager::getShipPilotSlotId())
        return 1;
    if (slot == ShipSlotIdManager::getShipDroidSlotId())
        return 2;
    if (slot == ShipSlotIdManager::getPobShipOperationsSlotId() || slot == ShipSlotIdManager::getShipOperationsSlotId())
        return 3;
    const int gunner = ShipSlotIdManager::getGunnerSlotWeaponIndex(slot);
    return gunner != -1 ? gunner + 4 : 0;
}

// the seat type from the slots of the current arrangement that the container has
void CreatureObject::updateSeatType()
{
    Object *const container = containedByObject(*this);
    SlottedContainer *const slotted = container ? static_cast<SlottedContainer *>(container->getSlottedContainerProperty()) : 0;
    SlottedContainmentProperty *const containment = static_cast<SlottedContainmentProperty *>(getProperty(SlottedContainmentProperty::getClassPropertyId()));
    if (slotted && containment)
    {
        const int arrangement = containment->getCurrentArrangement();
        if (arrangement != -1)
        {
            const SlottedContainmentProperty::SlotArrangement &slots = containment->getSlotArrangement(arrangement);
            for (SlottedContainmentProperty::SlotArrangement::const_iterator i = slots.begin(); i != slots.end(); ++i)
            {
                const int seat = getSeatTypeForSlot(*i);
                if (seat != 0 && slotted->hasSlot(*i))
                {
                    m_seatType = seat;
                    return;
                }
            }
        }
    }
    m_seatType = 0;
}

// the ship of a creature in the pilot seat
Object *CreatureObject::getPilotedShip() const
{
    if (m_seatType != 1)
        return 0;
    return containingShip(const_cast<CreatureObject *>(this));
}

// the show mesh flag of the skeletal appearance
bool CreatureObject::computeShowMesh() const
{
    if (mountHooks().isSpaceScene() && !containedByObject(*this))
    {
        if (!ClientObject::isFakeNetworkId(getNetworkId()) && getNetworkId() != NetworkId::cms_invalid)
            return PlayerObject::getHasAdminCommand();
    }
    const int seat = m_seatType;
    if (seat != 0 && seat != 2)
    {
        if (seat == 1 || seat == 3)
        {
            if (ClientObject *const container = containedByClientObject(*this))                                   // vtable +0x40
                if (!container->asShipObject())                                                                   // vtable +0x74
                    return true;
        }
        return false;
    }
    return true;
}

void CreatureObject::applyShowMesh()
{
    const bool show = computeShowMesh();
    if (SkeletalAppearance2 *const skeletal = skeletalOf(*this))
        skeletal->setShowMesh(show);                                                                              // *(skeletal + 0x64)
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the held item and the transform modifiers

// the item of the right (or else the left) hold slot, mapped to an animation state of the controller
void CreatureObject::updateHeldItem()
{
    m_heldItemWatcherValid = false;
    m_heldItemWatcher = static_cast<Object *>(0);
    CreatureController *const controller = dynamic_cast<CreatureController *>(getController());
    if (!controller)
        return;
    SlottedContainer *const container = static_cast<SlottedContainer *>(getSlottedContainerProperty());
    if (!container)
        return;

    Object *item = 0;
    const SlotId &holdRight = SlotIdManager::findSlotId(std::string("hold_r"));
    const SlotId &holdLeft = SlotIdManager::findSlotId(std::string("hp_hold_l"));
    const SlotId *slot = 0;
    if (container->hasSlot(holdRight))
        slot = &holdRight;
    else if (container->hasSlot(holdLeft))
        slot = &holdLeft;
    if (slot)
    {
        Container::ContainerErrorCode error = Container::CEC_Success;
        CachedNetworkId held(container->getObjectInSlot(*slot, error));
        if (error == Container::CEC_Success)
            item = held.getObject();
    }

    const char *appearanceName = 0;
    if (item && item->getAppearance() && item->getAppearance()->getAppearanceTemplate())
        appearanceName = item->getAppearance()->getAppearanceTemplate()->getName();
    if (appearanceName)
    {
        AnimationStateNameId id;
        if (AnimationHeldItemMapper::mapHeldItem(std::string(appearanceName), id))
        {
            controller->setHeldItemState(&id);
            m_heldItemWatcher = item;
            m_heldItemWatcherValid = true;
            return;
        }
    }
    controller->setHeldItemState(0);
}

// the transform modifiers of the skeletal appearance
void CreatureObject::updateTransformModifiers()
{
    SkeletalAppearance2 *const skeletal = skeletalOf(*this);
    if (!skeletal)
        return;
    skeletal->clearAllTransformModifiers();

    // a held ranged weapon pitches the spine towards the target
    if (m_heldItemWatcherValid && m_heldItemWatcher.getPointer())
    {
        const SharedWeaponObjectTemplate *const weaponTemplate = dynamic_cast<const SharedWeaponObjectTemplate *>(m_heldItemWatcher.getPointer()->getObjectTemplate());
        if (weaponTemplate && weaponTemplate->getAttackType() == 1)
            skeletal->addTransformModifierTakeOwnership(spine3Name(), new TargetPitchTransformModifier());
    }

    // the humanoid skeletons turn neck and head towards the look at target (the head follows the neck: slave of the master pair)
    const SkeletalAppearanceTemplate *const skeletalTemplate = dynamic_cast<const SkeletalAppearanceTemplate *>(skeletal->getAppearanceTemplate());
    if (skeletalTemplate)
    {
        const int count = skeletalTemplate->getSkeletonTemplateCount();
        for (int i = 0; i < count; ++i)
        {
            const CrcString &name = skeletalTemplate->getSkeletonTemplateName(skeletalTemplate->getSkeletonTemplateInfo(i));
            if (name == allBSkeletonName() || name == ithorianSkeletonName())
            {
                LookAtTransformModifier *const neck = new LookAtTransformModifier();
                LookAtTransformModifier *const head = new LookAtTransformModifier();
                head->setMaster(neck);                                                                            // puVar7[1] = puVar5
                skeletal->addTransformModifierTakeOwnership(neckName(), neck);
                skeletal->addTransformModifierTakeOwnership(headName(), head);
                break;
            }
        }
    }

    if (m_hasMount || m_seatType != 0)
    {
        skeletal->addTransformModifierTakeOwnership(rootName(), new ZeroTranslationTransformModifier());
        if (CreatureObject *const mount = getMountedCreature())
        {
            if (!GameObjectTypes::isTypeOf(mount->getGameObjectType(), 0x10000))                                  // creature mounts align the rider's spine to the terrain
            {
                if (TransformModifier *const modifier = mountHooks().createRiderSpineTransformModifier(Vector::unitY))
                    skeletal->addTransformModifierTakeOwnership(spine1Name(), modifier);
            }
        }
    }
}

// slot 39: the held item, the transform modifiers and the local customization variables
void CreatureObject::doPostContainerChangeProcessing()
{
    updateHeldItem();
    updateTransformModifiers();
    if (CustomizationData *const data = TangibleCustomization::fetchCustomizationData(*this))
    {
        data->alterLocalVariables();
        data->release();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// mounts

// this mount carries a rider now
void CreatureObject::mountStateSet()
{
    if (SkeletalAppearance2 *const skeletal = skeletalOf(*this))
        skeletal->getAnimationEnvironment().getString(AnimationEnvironmentNames::mountedCreature()).set("1", false);
}

// this mount carries no rider
void CreatureObject::mountStateCleared()
{
    m_isPlayerMount = false;
    if (SkeletalAppearance2 *const skeletal = skeletalOf(*this))
        skeletal->getAnimationEnvironment().getString(AnimationEnvironmentNames::mountedCreature()).set("0", false);
}

// the creature became mountable
void CreatureObject::becomeMountable()
{
    if (!GameObjectTypes::isTypeOf(getGameObjectType(), 0x10000))                                                  // vehicles are not dressed
        mountHooks().addDressingToMount(*this);
    mountHooks().addRiderSaddleToMount(*this);
}

// the saddle of a mount is scaled by 1 / scale factor so that the rider does not grow with the mount
void CreatureObject::scaleRiderSaddle()
{
    if ((getCondition() & 0x1000) == 0)
        return;
    Object *const saddle = mountHooks().getSaddleObject(*this);
    const float scale = m_scaleFactor.get();                                                                      // +0x734
    if (saddle && 0.0f < scale)
    {
        const float inverse = 1.0f / scale;
        saddle->setScale(Vector(inverse, inverse, inverse));
    }
}

// this creature sits on its mount now
void CreatureObject::riderMounted()
{
    if (getAttachedTo())
        detachFromObjectKeepCell();                                                                               // vtable +0x38
    CreatureObject *const mount = getMountedCreature();
    if (!mount)
        return;

    const bool isPlayer = coHooks().getPlayer() == this;
    if (isPlayer)
    {
        // the mount jumps to the position of the player (the position of the mount is replaced and positionChanged runs)
        Vector position = getTransform_o2w().getPosition_p();
        if (Object *const mountParent = mount->getAttachedTo())
            position = mountParent->getTransform_o2w().rotateTranslate_p2l(position);
        mount->setPosition_p(position);
    }

    Object *const saddle = mountHooks().getSaddleObject(*mount);
    Object *const hardpoint = mountHooks().createHardpointObject(playerHardpointName());
    if (!hardpoint)
        return;                                                                                                   // (the original's operator new does not fail; the hook logged)
    hardpoint->attachToObject_p(saddle ? saddle : mount, true);
    attachToObject_p(hardpoint, true);

    leaveCollisionWorld(*this);
    resetRotateTranslate_o2p();                                                                                   // ends with a call of vtable +0x58
    if (const CrcString *const pose = mountHooks().getRiderPoseNameForMount(*mount, 1, 1))
        setRiderPose(*this, *pose);
    mountHooks().sitOnSaddle(*this);
    if (isPlayer)
        if (CollisionProperty *const mountCollision = mount->getCollisionProperty())
            mountCollision->setPlayer(true);                                                                      // *(collision + 0x7a) = 1
}

// this creature left its mount (oldContainer is the network id of the mount)
void CreatureObject::riderDismounted(const NetworkId &oldContainer)
{
    Object *const hardpoint = getAttachedTo();
    detachFromObjectKeepCell();                                                                                   // vtable +0x38
    if (hardpoint && mountHooks().isHardpointObject(*hardpoint))
        delete hardpoint;                                                                                         // the temporary "player" hardpoint object (vtable +0 with delete flag 1)

    CreatureObject *mount = 0;
    if (Object *const oldObject = NetworkIdManager::getObjectById(oldContainer))
        if (ClientObject *const oldClientObject = oldObject->asClientObject())
            mount = oldClientObject->asCreatureObject();
    if (mount)
    {
        CellProperty::setPortalTransitionsEnabled(false);
        setTransform_o2p(mount->getTransform_o2c());                                                              // the 12 dword copy + vtable +0x58
        CellProperty::setPortalTransitionsEnabled(true);
    }

    // upright again: the heading of the world transform is kept
    const Vector k = getTransform_o2w().getLocalFrameK_p();                                                       // +8 / +0x18 / +0x28
    setTransformIJK_o2p(crossUnitY(k), Vector::unitY, k);                                                         // ends with a call of vtable +0x54(0)

    if (CreatureController *const controller = dynamic_cast<CreatureController *>(getController()))
        controller->setAnimationPosture(m_visualPosture.get(), true, false);
    mountHooks().standFromSaddle(*this);
    rejoinCollisionWorld(*this);
    clearRiderPose(*this);

    if (coHooks().getPlayer() == this)
    {
        if (mount)
            if (CollisionProperty *const mountCollision = mount->getCollisionProperty())
                mountCollision->setPlayer(false);                                                                 // *(collision + 0x7a) = 0
    }
    else if (RemoteCreatureController *const remote = dynamic_cast<RemoteCreatureController *>(getController()))
        remote->teleport(getTransform_o2w());
}

// a rider whose mount is no longer its container (UpdateContainmentMessage)
void CreatureObject::riderDismountedByContainmentUpdate(const NetworkId &oldMountId)
{
    if (!m_hasMount)
        return;
    m_hasMount = false;
    riderDismounted(oldMountId);
    if (Object *const oldObject = NetworkIdManager::getObjectById(oldMountId))
        if (ClientObject *const oldClientObject = oldObject->asClientObject())
            if (CreatureObject *const mount = oldClientObject->asCreatureObject())
                mount->mountStateCleared();
}

// GroundScene::receiveMessage, UpdateContainmentMessage: called with the creature the message is about BEFORE ClientObject::updateContainment
void CreatureObject::handleContainmentUpdate(const NetworkId &newContainer)
{
    if (m_hasMount)
    {
        CreatureObject *const mount = getMountedCreature();
        const NetworkId mountId = mount ? mount->getNetworkId() : NetworkId::cms_invalid;
        if (newContainer != mountId)
            riderDismountedByContainmentUpdate(mountId);
    }
    else if (m_seatType != 0)
    {
        Object *const container = containedByObject(*this);
        if (container && newContainer != container->getNetworkId() && getAttachedTo())
            detachFromObjectKeepCell();                                                                           // vtable +0x38
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// ship seats

// the seat appearance block: the creature takes the "player" hardpoint of the appearance of its seat and the rider pose of the seat
void CreatureObject::enterShipSeatAppearance(Object &seatContainer)
{
    Appearance *const ownAppearance = getAppearance();
    if (!ownAppearance)
    {
        Warning("CreatureObject pilot appearance is null");
        return;
    }
    SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(ownAppearance->asSkeletalAppearance2());
    if (!skeletal)
    {
        Warning("CreatureObject pilot appearance is not skeletal");
        return;
    }
    const ObjectTemplate *const seatTemplate = seatContainer.getObjectTemplate();                                  // +0x10
    Appearance *const seatAppearance = seatContainer.getAppearance();
    if (!seatAppearance)
    {
        Warning("CreatureObject seat appearance is null");
        return;
    }
    Transform hardpoint = Transform::identity;
    if (!seatAppearance->findHardpoint(playerHardpointName(), hardpoint))                                          // vtable +0x38
        Warning("CreatureObject seat appearance does not have the player hardpoint [%s]", playerHardpointName().getString());
    setTransform_o2p(hardpoint);                                                                                  // the 12 dword copy + vtable +0x58

    const SharedObjectTemplate *const sharedSeatTemplate = dynamic_cast<const SharedObjectTemplate *>(seatTemplate);
    const std::string appearanceName = sharedSeatTemplate ? sharedSeatTemplate->getAppearanceFilename() : std::string();
    const TemporaryCrcString crc(appearanceName.c_str(), true);
    if (const CrcString *const pose = mountHooks().getRiderPoseForSaddleAppearance(crc, 1))
        skeletal->getAnimationEnvironment().getString(AnimationEnvironmentNames::riderPose()).set(pose->getString(), pose->getCrc());   // vtable +0xc
    else
        Warning("CreatureObject riderPose not found for ship seat [%s]", crc.getString());
}

// the creature entered the pilot seat of a ship
void CreatureObject::enterShipPilotSeat()
{
    if (getAttachedTo())
        detachFromObjectKeepCell();
    Object *const ship = getPilotedShip();
    if (!ship)
        return;
    ClientObject *const seatContainer = containedByClientObject(*this);
    if (!seatContainer)
        return;
    leaveCollisionWorld(*this);
    attachToObject_p(seatContainer, true);
    resetRotateTranslate_o2p();
    if (ship != seatContainer)
        enterShipSeatAppearance(*seatContainer);
    mountHooks().sitOnSaddle(*this);
    cameraIfPlayer(*this, 0);
    mountHooks().shipPilotMounted(*ship, *this);
}

// the creature entered the droid seat of a ship
void CreatureObject::enterShipDroidSeat()
{
    if (getAttachedTo())
        detachFromObjectKeepCell();
    Object *const ship = containingShip(this);
    if (!ship)
        return;
    Object *const hardpoint = mountHooks().createHardpointObject(astromechHardpointName());
    if (!hardpoint)
        return;
    hardpoint->attachToObject_p(ship, true);
    attachToObject_p(hardpoint, true);
    leaveCollisionWorld(*this);
    resetRotateTranslate_o2p();
    mountHooks().sitOnSaddle(*this);
}

// the creature entered the operations seat of a ship
void CreatureObject::enterShipOperationsSeat()
{
    if (getAttachedTo())
        detachFromObjectKeepCell();
    ClientObject *const seatContainer = containedByClientObject(*this);
    if (!seatContainer)
        return;
    leaveCollisionWorld(*this);
    attachToObject_p(seatContainer, true);
    resetRotateTranslate_o2p();
    enterShipSeatAppearance(*seatContainer);
    mountHooks().sitOnSaddle(*this);
    cameraIfPlayer(*this, 0);
}

// the creature entered gunner seat `weaponIndex` of a ship
void CreatureObject::enterShipGunnerSeat(int weaponIndex)
{
    Object *const ship = containingShip(this);
    if (getAttachedTo())
        detachFromObjectKeepCell();
    if (!ship)
        return;
    attachToObject_p(ship, true);
    leaveCollisionWorld(*this);
    resetRotateTranslate_o2p();
    cameraIfPlayer(*this, 1);
    mountHooks().shipGunnerMounted(*ship, *this, weaponIndex);
}

// the common prefix: detach, adopt the cell of the old container's parent, and take the transform of the old container
// a container that is no ship puts the creature one meter behind it: only
void CreatureObject::leaveShipSeatCommon(Object &oldContainerObject, bool keepIdentityRotation)
{
    if (getAttachedTo())
        detachFromObjectKeepCell();
    if (Object *const oldParent = oldContainerObject.getAttachedTo())                                             // piVar1[0xd]
        setParentCell(oldParent->getCellProperty());                                                              // vtable +0x34
    CellProperty::setPortalTransitionsEnabled(false);
    Transform transform = oldContainerObject.getTransform_o2c();
    if (keepIdentityRotation)
    {
        ClientObject *const oldClientObject = oldContainerObject.asClientObject();
        if (!oldClientObject || !oldClientObject->asShipObject())                                                 // vtable +0x78
        {
            const Vector behind = transform.rotate_l2p(Vector(0.0f, 0.0f, -1.0f));
            transform.matrix[0][3] = transform.matrix[0][3] + behind.x;
            transform.matrix[1][3] = transform.matrix[1][3] + behind.y;
            transform.matrix[2][3] = transform.matrix[2][3] + behind.z;
        }
    }
    setTransform_o2p(transform);                                                                                  // the 12 dword copy + vtable +0x58
    CellProperty::setPortalTransitionsEnabled(true);
    if (keepIdentityRotation)
    {
        resetRotate_o2p();                                                                                        // identity rotation, translation kept; +0x40 = 0; vtable +0x54(0)
        mountHooks().standFromSaddle(*this);
    }
    rejoinCollisionWorld(*this);
    if (keepIdentityRotation)
        clearRiderPose(*this);
}

// the creature left the pilot seat of a ship
void CreatureObject::leaveShipPilotSeat(const NetworkId &oldContainer)
{
    Object *const oldObject = NetworkIdManager::getObjectById(oldContainer);
    if (!oldObject)
        return;
    Object *const ship = containingShip(oldObject);
    leaveShipSeatCommon(*oldObject, true);
    cameraIfPlayer(*this, 2);
    if (ship)
        mountHooks().shipPilotDismounted(*ship);
}

// the creature left the operations seat of a ship
void CreatureObject::leaveShipOperationsSeat(const NetworkId &oldContainer)
{
    Object *const oldObject = NetworkIdManager::getObjectById(oldContainer);
    if (!oldObject)
        return;
    leaveShipSeatCommon(*oldObject, true);
    cameraIfPlayer(*this, 2);
}

// the creature left gunner seat `weaponIndex` of a ship
void CreatureObject::leaveShipGunnerSeat(const NetworkId &oldContainer, int weaponIndex)
{
    Object *const oldObject = NetworkIdManager::getObjectById(oldContainer);
    if (!oldObject)
        return;
    Object *const ship = containingShip(oldObject);
    leaveShipSeatCommon(*oldObject, false);
    cameraIfPlayer(*this, 2);
    if (ship)
        mountHooks().shipGunnerDismounted(*ship, *this, weaponIndex);
}
