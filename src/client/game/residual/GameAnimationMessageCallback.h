// GameAnimationMessageCallback.h -- clientGame GameAnimationMessageCallback: turns animation messages of a creature's skeletal animation
// ("event_*", "hpevent_*", "swing_*", "uswing_*", "hit_*", "uhit_*") into ClientEventManager events.
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_GAMEANIMATIONMESSAGECALLBACK_H
#define SWG_CLIENT_GAME_RESIDUAL_GAMEANIMATIONMESSAGECALLBACK_H

#include "CrcStrings.h"
#include "SlotId.h"

#include <cstddef>

class Object;

class GameAnimationMessageCallback
{
public:
    // Returned by Host::getSolidContactSurfaceType
    enum { SCS_noSolidContact = -2, SCS_noSurfaceType = -1 };    // 0..3 = other, metal, stone, wood

    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool playEvent(const CrcLowerString &eventName, Object *object, const CrcLowerString &hardpoint) = 0;      // ClientEventManager
        virtual bool playEvent(const CrcLowerString &eventName, Object *objectToPlayOn, const Object *objectWithBinding, const CrcLowerString &hardpoint) = 0;
        // the playback script of the object (actor index 0) and its int variable; false/false when there is none
        virtual void getDefenderDisposition(Object &object, bool &flag1, bool &flag2, int &disposition) = 0;
        virtual bool hasSlottedContainer(Object &holder) = 0;                            // ContainerInterface::getSlottedContainer(holder) != 0
        virtual Object *getObjectInSlot(Object &holder, const SlotId &slotId) = 0;      // getSlottedContainer(holder)->getObjectInSlot; only called when hasSlottedContainer
        // queries
        virtual bool isInWorldCell(const Object &object) = 0;                            // object->getParentCell() == CellProperty::getWorldCellProperty()
        virtual int getSolidContactSurfaceType(const Object &object) = 0;                // SCS_* or the surface type of the object under the footprint's solid contact
        virtual bool hasTerrain() = 0;                                                   // TerrainObject::getInstance() != 0
        virtual bool isBelowWater(const Object &object) = 0;                             // terrain->isBelowWater(position)
        virtual const char *getTerrainSurfaceType(const Object &object) = 0;            // terrain->getSurfaceProperties(position)->getSurfaceType().c_str(), null when none
        virtual const char *getInteriorSurfaceType(const Object &object) = 0;            // InteriorEnvironmentBlockManager::getEnvironmentBlock(pob, cell)->getSurfaceType()
        // object->getAppearance is a SkeletalAppearance2: add the callback to its animation resolver and return true
        virtual bool addAnimationCallback(Object &object) = 0;
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static void addCallback(Object &object);
    static void animationMessageToClientEventCallback(Object *context, const CrcString &animationMessageName);

    // pieces exposed for the tests
    static const char *getSurfaceType(Object const *object);
    static bool getEmbeddedNameWithTrail(const char *sourceBuffer, char *destBuffer, size_t bufferLength, const char *&endEmbeddedName);
    static Object *getDefaultWeaponObject(Object *holder);
    static Object *getWeaponObject(Object *holder);

    static bool getLogAnimationEvents();
    static const SlotId &getDefaultWeaponSlotId();
    static const SlotId &getHoldRightSlotId();
    static void resetForTest();
};

#endif
