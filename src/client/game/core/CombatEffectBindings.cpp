// CombatEffectBindings.cpp -- see CombatEffectBindings.h.
#include "CombatEffectBindings.h"

#include "Audio.h"
#include "AudioObject.h"
#include "CellProperty.h"
#include "ClientDataFile.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectMessages.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientEventManager.h"
#include "ClientTemplateExternals.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CollisionProperty.h"
#include "CreatureBuildingExternals.h"
#include "CrcStrings.h"
#include "Floor.h"
#include "Footprint.h"
#include "GameAnimationMessageCallback.h"
#include "InteriorBindings.h"
#include "GameMessageEnvelope.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectAudioAdapter.h"
#include "PlaybackScript.h"
#include "PlaybackScriptManager.h"
#include "Receiver.h"
#include "SharedObjectTemplate.h"
#include "SharedTerrainSurfaceObjectTemplate.h"
#include "SkeletalAppearance2.h"
#include "SlottedContainer.h"
#include "TerrainObject.h"
#include "TransformAnimationResolver.h"

#include <map>
#include <string>

namespace
{
    bool s_installed = false;

    // the Listener (ClientEffectManager / ClientEventManager) -
    class EffectMessageListener : public MessageDispatch::Receiver
    {
    public:
        EffectMessageListener() : MessageDispatch::Receiver() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();

            if (message.isType("PlayClientEffectObjectMessage"))
            {
                const PlayClientEffectObjectMessage msg(ri);
                ClientEffectManager::handlePlayClientEffectObject(msg.getFile(), msg.getAux(), NetworkIdManager::getObjectById(NetworkId(msg.getObjectId())));
            }
            else if (message.isType("PlayClientEffectObjectTransformMessage"))
            {
                const PlayClientEffectObjectTransformMessage msg(ri);
                ClientEffectManager::handlePlayClientEffectObjectTransform(msg.getFile(), msg.getTransform(), NetworkIdManager::getObjectById(NetworkId(msg.getObjectId())));
            }
            else if (message.isType("PlayClientEffectLocMessage"))
            {
                const PlayClientEffectLocMessage msg(ri);
                const NetworkIdType cellId = msg.getCell();
                const bool cellIsWorld = cellId == CellProperty::getWorldCellProperty()->getOwner().getNetworkId().getValue();
                Object *const cellObject = cellIsWorld ? nullptr : NetworkIdManager::getObjectById(NetworkId(cellId));
                const NetworkVector location = msg.getLocation();
                ClientEffectManager::handlePlayClientEffectLoc(msg.getFile(), Vector(location.x, location.y, location.z), msg.getTerrainDelta(), cellIsWorld, cellObject);
            }
            else if (message.isType("PlayClientEventObjectMessage"))
            {
                const PlayClientEventObjectMessage msg(ri);
                ClientEventManager::handlePlayClientEventObject(msg.getFile(), msg.getAux(), NetworkIdManager::getObjectById(NetworkId(msg.getObjectId())));
            }
            else if (message.isType("PlayClientEventLocMessage"))
            {
                const PlayClientEventLocMessage msg(ri);
                const NetworkVector location = msg.getLocation();
                ClientEventManager::handlePlayClientEventLoc(msg.getFile(), msg.getAux(), Vector(location.x, location.y, location.z), msg.getTerrainDelta());
            }
        }

    private:
        typedef int64_t NetworkIdType;
    };

    EffectMessageListener *s_listener = nullptr;

    // ---- ClientEffectExternals ---------------------------------------------------------------------------------------------------------------------------------
    // the AudioCell of a cell: the world cell, else one record per cell whose owner building is the cell's portal property (as ObjectAudioAdapter::getParentCell does)
    const AudioCell *audioCellOf(const CellProperty *cell)
    {
        return ObjectAudio::cellFor(cell);                                                    // the one record per cell of the adapter (CellProperty +0x20)
    }

    void playSound(const char *name, const Vector &position_w, const CellProperty *cell)    // Audio::playSound(name, position, cell)
    {
        Audio::playSound(name, position_w, audioCellOf(cell));
    }

    void attachSound(const char *name, Object &object, const char *hardpointName)            // Audio::attachSound
    {
        Audio::attachSound(name, ObjectAudio::adapterFor(&object), hardpointName);
    }

    // the effect the object's client data file binds to an event name
    bool getEffectForEvent(const Object &object, const CrcString &eventType, std::string &effectName)
    {
        const SharedObjectTemplate *const objectTemplate = dynamic_cast<const SharedObjectTemplate *>(object.getObjectTemplate());
        const ClientDataFile *const clientData = objectTemplate ? dynamic_cast<const ClientDataFile *>(objectTemplate->getClientData()) : nullptr;
        if (!clientData)
            return false;
        effectName = clientData->getEffectForEvent(CrcLowerString(eventType.getString())).getString();
        return true;
    }

    // ---- ClientTemplateExternals -------------------------------------------------------------------------------------------------------------------------------
    const ClientEffectTemplate *fetchClientEffectTemplate(const CrcLowerString &name) { return ClientEffectTemplateList::fetch(name); }
    void releaseClientEffectTemplate(const ClientEffectTemplate *effectTemplate) { if (effectTemplate) effectTemplate->release(); }

    // ---- GameAnimationMessageCallback::Host --------------------------------------------------------------------------------------------------------------------
    void creatureAnimationMessage(Object &creature, const CrcString &messageName)
    {
        GameAnimationMessageCallback::animationMessageToClientEventCallback(&creature, messageName);
    }

    void animationMessageAdapter(void *context, const CrcLowerString &messageName, const TransformAnimationController *)
    {
        GameAnimationMessageCallback::animationMessageToClientEventCallback(static_cast<Object *>(context), messageName);
    }

    class AnimationMessageHost : public GameAnimationMessageCallback::Host
    {
    public:
        virtual bool playEvent(const CrcLowerString &eventName, Object *object, const CrcLowerString &hardpoint)
        {
            return ClientEventManager::playEvent(eventName, object, hardpoint);
        }
        virtual bool playEvent(const CrcLowerString &eventName, Object *objectToPlayOn, const Object *objectWithBinding, const CrcLowerString &hardpoint)
        {
            return ClientEventManager::playEvent(eventName, objectToPlayOn, objectWithBinding, hardpoint);
        }
        // the defender defense variable of the playback script the object is the attacker (actor 0) of
        virtual void getDefenderDisposition(Object &object, bool &flag1, bool &flag2, int &disposition)
        {
            flag1 = false;
            flag2 = false;
            const PlaybackScript *const script = PlaybackScriptManager::getPlaybackScriptForActorAtIndex(0, &object);
            if (!script)
                return;
            int value = 0;
            if (script->getIntVariable(TAG(D, D, F, S), value))
            {
                disposition = value;
                flag1 = true;
                flag2 = true;
            }
        }
        virtual bool hasSlottedContainer(Object &holder) { return ContainerInterface::getSlottedContainer(holder) != nullptr; }
        virtual Object *getObjectInSlot(Object &holder, const SlotId &slotId)
        {
            SlottedContainer *const container = ContainerInterface::getSlottedContainer(holder);
            if (!container)
                return nullptr;
            Container::ContainerErrorCode error = Container::CEC_Success;
            return CachedNetworkId(container->getObjectInSlot(slotId, error)).getObject();
        }
        virtual bool isInWorldCell(const Object &object) { return object.getParentCell() == CellProperty::getWorldCellProperty(); }
        // the footprint's solid contact -> the surface type of the template of the floor's owner
        virtual int getSolidContactSurfaceType(const Object &object)
        {
            const CollisionProperty *const collision = object.getCollisionProperty();
            const Footprint *const footprint = collision ? collision->getFootprint() : nullptr;
            if (!footprint || !footprint->isOnSolidFloor())
                return GameAnimationMessageCallback::SCS_noSolidContact;
            const FloorLocator *const contact = footprint->getSolidContact();
            if (!contact)
                return GameAnimationMessageCallback::SCS_noSolidContact;
            const Floor *const floor = contact->getFloor();
            const Object *const owner = floor ? floor->getOwner() : nullptr;
            const SharedObjectTemplate *const objectTemplate = owner ? dynamic_cast<const SharedObjectTemplate *>(owner->getObjectTemplate()) : nullptr;
            return objectTemplate ? objectTemplate->getSurfaceType() : static_cast<int>(GameAnimationMessageCallback::SCS_noSurfaceType);
        }
        virtual bool hasTerrain() { return TerrainObject::getConstInstance() != nullptr; }
        virtual bool isBelowWater(const Object &object)
        {
            const TerrainObject *const terrain = TerrainObject::getConstInstance();
            return terrain && terrain->isBelowWater(object.getTransform_o2w().getPosition_p());
        }
        virtual const char *getTerrainSurfaceType(const Object &object)
        {
            const TerrainObject *const terrain = TerrainObject::getConstInstance();
            if (!terrain)
                return nullptr;
            const SharedTerrainSurfaceObjectTemplate *const surface = dynamic_cast<const SharedTerrainSurfaceObjectTemplate *>(terrain->getSurfaceProperties(object.getTransform_o2w().getPosition_p()));
            return surface ? surface->getSurfaceType().c_str() : nullptr;
        }
        // the branch of an object outside the world cell: the environment block of (pob short name, cell name) -> getSurfaceType
        virtual const char *getInteriorSurfaceType(const Object &object) { return InteriorBindings::getInteriorSurfaceType(object); }
        virtual bool addAnimationCallback(Object &object)
        {
            SkeletalAppearance2 *const appearance = object.getAppearance() ? dynamic_cast<SkeletalAppearance2 *>(object.getAppearance()) : nullptr;
            if (!appearance)
                return false;
            appearance->getAnimationResolver().addAnimationCallback(&animationMessageAdapter, &object);
            return true;
        }
    };

    AnimationMessageHost s_animationHost;
}

void CombatEffectBindings::installMessageListener()
{
    if (s_listener)
        return;
    s_listener = new EffectMessageListener;
    s_listener->connectToMessage("PlayClientEffectObjectMessage");
    s_listener->connectToMessage("PlayClientEffectObjectTransformMessage");
    s_listener->connectToMessage("PlayClientEffectLocMessage");
    s_listener->connectToMessage("PlayClientEventObjectMessage");
    s_listener->connectToMessage("PlayClientEventLocMessage");
}

void CombatEffectBindings::installSeams()
{
    ClientEffectExternals::Hooks &fx = ClientEffectExternals::hooks();
    fx.playSound = &playSound;
    fx.attachSound = &attachSound;
    fx.getEffectForEvent = &getEffectForEvent;

    ClientTemplateExternals::Hooks &templates = ClientTemplateExternals::hooks();
    templates.fetchClientEffectTemplate = &fetchClientEffectTemplate;
    templates.releaseClientEffectTemplate = &releaseClientEffectTemplate;

    GameAnimationMessageCallback::setHost(&s_animationHost);
    static bool s_callbackInstalled = false;
    if (!s_callbackInstalled)
    {
        s_callbackInstalled = true;
        GameAnimationMessageCallback::install();
    }
    CreatureBuildingExternals::hooks().animationMessage = &creatureAnimationMessage;
}

void CombatEffectBindings::install()
{
    if (s_installed)
        return;
    s_installed = true;
    installMessageListener();
    installSeams();
}

void CombatEffectBindings::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    delete s_listener;
    s_listener = nullptr;
}

bool CombatEffectBindings::isInstalled() { return s_installed; }

MessageDispatch::Receiver *CombatEffectBindings::getReceiver() { return s_listener; }
