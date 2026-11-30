// WorldObjectBindings.cpp -- see WorldObjectBindings.h.  Glue only.
#include "WorldObjectBindings.h"

#include "Appearance.h"
#include "AssetCustomizationManager.h"
#include "BaseExtent.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "CollisionCallbackManager.h"
#include "CollisionInfo.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "CustomizationManager.h"
#include "Fatal.h"
#include "ManufactureSchematicObject.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjectSocialInstall.h"
#include "ResourceContainerObject.h"
#include "ResourceIconManager.h"
#include "ResourceTypeManager.h"
#include "RotationDynamics.h"
#include "SharedImageDesignerManager.h"
#include "SlotCustomizationVariable.h"
#include "SlotRule.h"
#include "SlottedContainer.h"
#include "TerrainObject.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"

namespace
{
    // ---- CollisionCallbackManager -> CollisionWorld ---------------------------------------------------------------------------------------------------------
    // CollisionProperty::getQueryCapsule_w.  The original dereferences the property; an object without one fails the query closed here
    bool getQueryCapsule(const Object *object, CollisionCallbackManager::QueryCapsule &out)
    {
        const CollisionProperty *const collision = object ? object->getCollisionProperty() : nullptr;
        if (!collision)
            return false;
        const Capsule capsule = collision->getQueryCapsule_w();
        out.pointA = capsule.getPointA();
        out.pointB = capsule.getPointB();
        out.radius = capsule.getRadius();
        return true;
    }

    // CollisionProperty::updateExtents runs when the dirty byte (+0xac) of the hit object's property is set
    void updateExtentIfNeeded(const Object *object)
    {
        const CollisionProperty *const collision = object ? object->getCollisionProperty() : nullptr;
        if (collision && collision->getExtentsDirty())
            collision->updateExtents();
    }

    // BaseExtent::intersect on the local extent of the hit object's property
    bool intersectExtent(const Object *object, const Vector &begin_l, const Vector &end_l, Vector &normal_l, float &time)
    {
        const CollisionProperty *const collision = object ? object->getCollisionProperty() : nullptr;
        const BaseExtent *const extent = collision ? collision->getExtent_l() : nullptr;
        return extent && extent->intersect(begin_l, end_l, &normal_l, &time);
    }

    // TerrainObject::getConstInstance != NULL && TerrainObject::collide (the default CollideParameters)
    bool collideTerrain(const Vector &begin_w, const Vector &end_w, Vector &point_w, Vector &normal_w)
    {
        const TerrainObject *const terrain = TerrainObject::getInstance();
        if (!terrain)
            return false;
        CollisionInfo info;
        if (!terrain->collide(begin_w, end_w, &info))
            return false;
        point_w = info.m_point;
        normal_w = info.m_normal;
        return true;
    }

    // ---- SlotCustomizationVariable ----------------------------------------------------------------------------------------------------------------------------
    class SlottedContainerRuleView : public SlotRuleContainer
    {
    public:
        void setContainer(const SlottedContainer *container) { m_container = container; }
        virtual bool hasSlot(const SlotId &slotId) const { return m_container->hasSlot(slotId); }
        virtual bool isSlotEmpty(const SlotId &slotId, int &errorCode) const
        {
            Container::ContainerErrorCode error = Container::CEC_Success;
            const bool empty = m_container->isSlotEmpty(slotId, error);
            errorCode = static_cast<int>(error);
            return empty;
        }

    private:
        const SlottedContainer *m_container = nullptr;
    };

    // Object::getSlottedContainerProperty: the container property only when its id is the slotted container's
    const SlotRuleContainer *slottedContainerProvider(Object &object)
    {
        static SlottedContainerRuleView s_view;   // SlotRule::test never calls back into the provider
        const SlottedContainer *const container = static_cast<const SlottedContainer *>(object.getSlottedContainerProperty());
        if (!container)
            return nullptr;
        s_view.setContainer(container);
        return &s_view;
    }

    // ---- ClientObjectExternals --------------------------------------------------------------------------------------------------------------------------------
    // a new RotationDynamics(object, {x, y, z}), then setState(true); the caller installs it with Object::setDynamics
    Dynamics *createRotatingDynamics(Object &owner, float x, float y, float z)
    {
        RotationDynamics *const dynamics = new RotationDynamics(&owner, Vector(x, y, z));
        dynamics->setState(true);
        return dynamics;
    }

    // the icon of a resource container, applied after the validity checks of ResourceContainerObject::alter
    void resourceContainerApplyIcon(ClientObject &container, const NetworkId &resourceType)
    {
        const Texture *texture = nullptr;
        if (resourceType == NetworkId::cms_invalid)
        {
            texture = TextureList::fetch("texture/ui_res_default.dds");
            if (!texture)
                return;
        }
        else
        {
            if (const ResourceContainerObject *const resource = dynamic_cast<const ResourceContainerObject *>(&container))
                ResourceTypeManager::setTypeInfo(resource->getResourceType(), resource->getResourceName(), resource->getParentName());
            texture = static_cast<const Texture *>(ResourceIconManager::fetchTextureForType(resourceType));
            if (!texture)
            {
                Warning("ResourceContainerObject No texture available for [%s]", resourceType.getValueString().c_str());
                return;
            }
        }
        if (Appearance *const appearance = container.getAppearance())
            appearance->setTexture(0x52455030, *texture);   // vtable slot 25, tag 'RES0'
        texture->release();
    }

    // ---- SetupSharedGame ------------------------------------------------------------------------------------------------------------------------------------
    void installAssetCustomizationManager() { AssetCustomizationManager::install("customization/asset_customization_manager.iff"); }
}

void WorldObjectBindings::bindCollisionCallbackManager()
{
    CollisionCallbackManager::CollisionWorldHooks hooks;
    hooks.registerCanTestCollisionDetectionOnObjectThisFrame = &CollisionWorld::registerCanTestCollisionDetectionOnObjectThisFrame;
    hooks.registerNoCollisionDetectionThisFrame = &CollisionWorld::registerNoCollisionDetectionThisFrame;
    hooks.registerDoCollisionDetectionOnHit = &CollisionWorld::registerDoCollisionDetectionOnHit;
    hooks.registerDoCollisionWithTerrain = &CollisionWorld::registerDoCollisionWithTerrain;
    CollisionCallbackManager::setCollisionWorldHooks(&hooks);

    CollisionCallbackManager::ObjectCollisionAccess access;
    access.getQueryCapsule_w = &getQueryCapsule;
    access.updateExtentIfNeeded = &updateExtentIfNeeded;
    access.intersectExtent_l = &intersectExtent;
    access.collideTerrain = &collideTerrain;
    CollisionCallbackManager::setObjectCollisionAccess(&access);
}

void WorldObjectBindings::bindSlotCustomizationContainer()
{
    SlotCustomizationVariable::setContainerProvider(&slottedContainerProvider);
}

void WorldObjectBindings::bindObjectFactories()
{
    ObjectSocialInstall::installObjectSocial();                                                                // Group, Guild, Mission
    ManufactureSchematicObject::registerWithObjectFactory();
}

void WorldObjectBindings::bindRotatingDynamics()
{
    ClientObjectExternals::hooks().createRotatingDynamics = &createRotatingDynamics;
}

void WorldObjectBindings::bindResourceContainerIcon()
{
    ClientObjectExternals::hooks().resourceContainerApplyIcon = &resourceContainerApplyIcon;
}

void WorldObjectBindings::bindAll()
{
    bindCollisionCallbackManager();
    bindSlotCustomizationContainer();
    bindObjectFactories();
    bindRotatingDynamics();
    bindResourceContainerIcon();
}

void WorldObjectBindings::bindSharedGameCustomization(SetupSharedGame::Data &data)
{
    data.setCustomizationInstallFunctions(&CustomizationManager::install, &SharedImageDesignerManager::install, &installAssetCustomizationManager);
}
