// WorldSnapshotEngine.cpp -- the default WorldSnapshot::Engine: the real Object / ClientObject / ObjectTemplate / RenderWorld calls the original makes (see
// WorldSnapshot.h).
#include "WorldSnapshot.h"

#include "CellObject.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "Container.h"
#include "ContainedByProperty.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "PerformanceTimer.h"
#include "PortalPropertyTemplate.h"
#include "RenderWorld.h"
#include "SharedObjectTemplate.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    NetworkId networkIdFromInt(int id) { return NetworkId(static_cast<int64_t>(id)); }

    // ContainerInterface::isClientCachedOnly: an object is "client cached only" when it and everything inside it was made by the snapshot
    bool isClientCachedOnly(const Object &object)
    {
        const ClientObject *const clientObject = dynamic_cast<const ClientObject *>(&object);   // RTDynamicCast
        if (clientObject)
        {
            if (!clientObject->isClientCached())
                return false;
            const Container *const container = dynamic_cast<const Container *>(object.getContainerProperty());   // slotted, volume, cell or portal container
            if (container)
            {
                for (ContainerConstIterator iterator = container->begin(); iterator != container->end(); ++iterator)
                {
                    const NetworkId &id = (*iterator).getNetworkId();
                    const Object *const contained = NetworkIdManager::getObjectById(id);
                    if (!contained)
                        Warning("ContainerInterface::isClientCachedOnly: contained object %s of %s is not in the world", id.getValueString().c_str(),
                                object.getNetworkId().getValueString().c_str());
                    else if (!isClientCachedOnly(*contained))
                        return false;
                }
            }
        }
        return true;
    }

    class DefaultEngine : public WorldSnapshot::Engine
    {
    public:
        virtual Object *findObject(int networkIdInt) { return NetworkIdManager::getObjectById(networkIdFromInt(networkIdInt)); }
        virtual bool isInWorld(const Object *object) { return object->isInWorld(); }
        virtual void addToWorld(Object *object) { object->addToWorld(); }
        virtual void removeFromWorld(Object *object) { object->removeFromWorld(); }
        virtual void destroyObject(Object *object) { delete object; }
        virtual bool isClientCachedOnly(Object *object) { return ::isClientCachedOnly(*object); }

        virtual const ObjectTemplate *fetchTemplate(const char *objectTemplateName) { return ObjectTemplateList::fetch(objectTemplateName); }
        virtual uint32_t fetchTemplateTag(uint32_t crc)
        {
            const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(crc);
            if (!objectTemplate)
                return 0;
            const uint32_t tag = objectTemplate->getId();
            objectTemplate->releaseReference();
            return tag;
        }
        virtual bool lookUpTemplateName(uint32_t crc, std::string &name)
        {
            const ObjectTemplateList::ConstCharCrcString value = ObjectTemplateList::lookUp(crc);
            name = value.text;
            return !value.isEmpty();
        }
        virtual void preloadTemplate(const ObjectTemplate *objectTemplate)
        {
            if (const SharedObjectTemplate *const shared = objectTemplate->asSharedObjectTemplate())
                shared->preloadAssets();
        }
        virtual void releaseTemplate(const ObjectTemplate *objectTemplate) { objectTemplate->releaseReference(); }
        virtual const char *getPortalLayoutFileName(const ObjectTemplate *objectTemplate)
        {
            const SharedObjectTemplate *const shared = objectTemplate->asSharedObjectTemplate();
            return shared ? shared->getPortalLayoutFilename().c_str() : "";
        }
        virtual bool extractPortalLayoutCrc(const char *fileName, uint32_t &portalLayoutCrc) { return PortalPropertyTemplate::extractPortalLayoutCrc(fileName, portalLayoutCrc); }
        virtual Object *createObjectFromTemplate(const ObjectTemplate *objectTemplate) { return objectTemplate->createObject(); }

        virtual void setClientCached(Object *object)
        {
            if (ClientObject *const clientObject = object->asClientObject())
                clientObject->setClientCached();
        }
        virtual void setTransform(Object *object, const Transform &transform_p) { object->setTransform_o2p(transform_p); }
        virtual void setNetworkId(Object *object, int networkIdInt) { object->setNetworkId(networkIdFromInt(networkIdInt)); }
        virtual void createDefaultController(Object *object)
        {
            if (ClientObject *const clientObject = object->asClientObject())
                clientObject->createDefaultController();
        }
        virtual void addObjectNotifications(Object *object) { RenderWorld::addObjectNotifications(*object); }
        virtual void beginBaselines(Object *object)
        {
            if (ClientObject *const clientObject = object->asClientObject())
                clientObject->beginBaselines();
        }
        virtual void setContainedBy(Object *object, int containerIdInt)
        {
            if (ContainedByProperty *const containedBy = object->getContainedByProperty())
                containedBy->setContainedBy(networkIdFromInt(containerIdInt), true);
        }
        virtual bool hasPortalProperty(Object *object) { return object->getPortalProperty() != nullptr; }
        virtual bool setCellIfCellObject(Object *object, int cellIndex)
        {
            CellObject *const cellObject = dynamic_cast<CellObject *>(object);   // RTDynamicCast
            if (!cellObject)
                return false;
            cellObject->setCell(cellIndex);
            return true;
        }
        virtual void addPortalCrossingNotification(Object *object) { CellProperty::addPortalCrossingNotification(*object); }
        virtual void endBaselines(Object *object)
        {
            if (ClientObject *const clientObject = object->asClientObject())
                clientObject->endBaselines();
        }

        virtual const std::vector<const CellProperty *> &getVisibleCells() { return RenderWorld::getVisibleCells(); }
        virtual const CellProperty *getWorldCellProperty() { return CellProperty::getWorldCellProperty(); }
        virtual Object *getCellOwner(const CellProperty *cell) { return const_cast<Object *>(&cell->getOwner()); }
        virtual int getNetworkIdInt(const Object *object) { return static_cast<int>(object->getNetworkId().getValue()); }

        virtual bool getSinglePlayer() { return WorldSnapshot::getSinglePlayerSwitch(); }                 // Game::getSinglePlayer
        virtual bool getIgnorePobChanges() { return WorldSnapshot::getIgnorePobChangesSwitch(); }         // ConfigClientGame::getWorldSnapshotIgnorePobChanges
        virtual bool getPreloadWorldSnapshot() { return WorldSnapshot::getPreloadWorldSnapshotSwitch(); } // ConfigClientGame::getPreloadWorldSnapshot

        virtual int64_t getCounter()
        {
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            return now.QuadPart;
        }
        // (now - start) / frequency in an x87 register, compared with 1.0 by the caller
        virtual float getPreloadSplitTime(int64_t startCounter)
        {
            const int64_t now = getCounter();
            const int64_t frequency = PerformanceTimer::getFrequency();
            return frequency ? static_cast<float>(static_cast<double>(now - startCounter) / static_cast<double>(frequency)) : 0.0f;
        }
    };
}

WorldSnapshot::Engine &WorldSnapshot::getDefaultEngine()
{
    static DefaultEngine engine;
    return engine;
}
