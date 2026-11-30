// CollisionProperty.cpp -- see CollisionProperty.h.
// x87 note: the original runs under PC_53 (here); expressions between two float stores are formed in extended precision (double), stored through f().
#include "CollisionProperty.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "BarrierObject.h"
#include "BaseExtent.h"
#include "BoxExtent.h"
#include "CellProperty.h"
#include "CollisionNotification.h"
#include "CollisionSphereTrees.h"
#include "CollisionUtils.h"
#include "CollisionUtilsWorld.h"
#include "CollisionWorld.h"
#include "CollisionWorldConfig.h"
#include "ComponentExtent.h"
#include "ConfigSharedCollision.h"
#include "Containment3d.h"
#include "CylinderExtent.h"
#include "DetailExtent.h"
#include "DoorObject.h"
#include "Extent.h"
#include "Fatal.h"
#include "Floor.h"
#include "FloorManager.h"
#include "Footprint.h"
#include "MeshExtent.h"
#include "MultiShape.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "PortalProperty.h"
#include "PortalPropertyTemplate.h"
#include "SetupSharedCollision.h"
#include "ShapeTests.h"
#include "SharedCreatureObjectTemplate.h"
#include "SharedObjectTemplate.h"
#include "SharedShipObjectTemplate.h"
#include "SimpleExtent.h"

#include <cmath>
#include <cstring>

namespace
{
    CollisionProperty *s_activeListHead = nullptr;
    CollisionProperty *s_idleListHead = nullptr;
    int s_extentUpdateCount = 0;                     // reported by CollisionWorld::update

    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    // GameObjectTypes::isTypeOf
    inline bool isTypeOf(unsigned type, unsigned base) { return type == base || (type & 0xffffff00u) == base; }

    const unsigned GOT_ship = 0x20000000u;
    const unsigned GOT_ship_component = 0x40000000u;

    // the object to cell transform: identity for a cell object, otherwise the object to parent transform composed with the parent's
    Transform getTransform_o2c(const Object *object)
    {
        if (!object)
            return Transform::identity;
        if (object->getCellProperty())
            return Transform::identity;
        const Transform &objectToParent = object->getTransform_o2p();
        const Transform parentToCell = getTransform_o2c(object->getAttachedTo());
        Transform objectToCell(Transform::identity);
        objectToCell.multiply(parentToCell, objectToParent);
        return objectToCell;
    }

    // a copy of the collision extent made only of simple extents (a sphere / cylinder / box / simple extent becomes a SimpleExtent around its shape
    // component and detail extents convert their children, a mesh extent is cloned); null for the other types
    BaseExtent *convertToSimpleExtent(const BaseExtent *source)
    {
        if (!source)
            return nullptr;
        switch (source->getType())
        {
        case ET_Sphere:
            return new SimpleExtent(MultiShape(static_cast<const Extent *>(source)->getSphere()));
        case ET_Cylinder:
            return new SimpleExtent(MultiShape(static_cast<const CylinderExtent *>(source)->getCylinder()));
        case ET_Box:
            return new SimpleExtent(MultiShape(static_cast<const BoxExtent *>(source)->getBoundingBox()));
        case ET_Detail:
        {
            const DetailExtent *detail = static_cast<const DetailExtent *>(source);
            DetailExtent *converted = new DetailExtent;
            for (int i = 0; i < detail->getExtentCount(); ++i)
                converted->attachExtent(convertToSimpleExtent(detail->getExtent(i)));
            return converted;
        }
        case ET_Component:
        {
            const ComponentExtent *component = static_cast<const ComponentExtent *>(source);
            ComponentExtent *converted = new ComponentExtent;
            for (int i = 0; i < component->getExtentCount(); ++i)
                converted->attachExtent(convertToSimpleExtent(component->getExtent(i)));
            return converted;
        }
        case ET_Mesh:
            return source->clone();
        case ET_Simple:
            return new SimpleExtent(static_cast<const SimpleExtent *>(source)->getShape());
        default:
            return nullptr;
        }
    }

    // the distance from a point to the nearest part of an extent, keeping the minimum
    void getDistance(const Vector &point_p, const BaseExtent *extent, float &minDistance)
    {
        switch (extent->getType())
        {
        case ET_Simple:
        {
            const float distance = static_cast<float>(ShapeTests::distancePointShape(point_p, static_cast<const SimpleExtent *>(extent)->getShape()));
            if (static_cast<double>(distance) < static_cast<double>(minDistance))
                minDistance = distance;
            break;
        }
        case ET_Component:   // every child
        {
            const ComponentExtent *component = static_cast<const ComponentExtent *>(extent);
            for (int i = 0; i < component->getExtentCount(); ++i)
                getDistance(point_p, component->getExtent(i), minDistance);
            break;
        }
        case ET_Detail:   // the last (lowest detail) child only
        {
            const DetailExtent *detail = static_cast<const DetailExtent *>(extent);
            const int count = detail->getExtentCount();
            getDistance(point_p, detail->getExtent(count - 1), minDistance);
            break;
        }
        default:
            break;
        }
    }
}

// ---- the property list ----------------------------------------------------------------------------------------------------------------

// take the property out of whichever list it is on
void CollisionProperty::detachList()
{
    if (m_prev)
        m_prev->m_next = m_next;
    if (m_next)
        m_next->m_prev = m_prev;
    if (this == s_activeListHead)
        s_activeListHead = m_next;
    if (this == s_idleListHead)
        s_idleListHead = m_next;
    m_prev = nullptr;
    m_next = nullptr;
}

void CollisionProperty::attachList(CollisionProperty *&head)
{
    detachList();
    if (head)
        head->m_prev = this;
    m_prev = nullptr;
    m_next = head;
    head = this;
}

void CollisionProperty::updateIdle()
{
    ++m_idleCounter;
    if (m_idleCounter > 2)
    {
        if (m_footprint)
            storePosition();
        setIdle(true);
    }
}

// mobile properties live on the active or on the idle list
void CollisionProperty::setIdle(bool idle)
{
    if (!m_mobile)
    {
        m_idle = idle;
        return;
    }
    if (idle)
    {
        attachList(s_idleListHead);
        m_idle = true;
        return;
    }
    m_idleCounter = (m_idleCounter < 0) ? m_idleCounter : 0;   // min(counter, 0)
    attachList(s_activeListHead);
    m_idle = false;
}

CollisionProperty *CollisionProperty::getActiveHead() { return s_activeListHead; }
CollisionProperty *CollisionProperty::getIdleHead() { return s_idleListHead; }

// ---- construction -------------------------------------------------------------------------------------------------------------------

PropertyId CollisionProperty::getClassPropertyId() { return PropertyIds::collisionProperty; }

// the member initialisation shared by both constructors (are identical up to the template lookup)
CollisionProperty::CollisionProperty(Object &owner)
    : Property(getClassPropertyId(), owner), FootprintParent(), m_signature(kSignature), m_lastTransform_w(Transform::identity), m_lastTransform_p(Transform::identity),
      m_lastCellObject(), m_mobile(false), m_flora(false), m_player(false), m_mount(false), m_ship(false), m_playerControlled(false), m_collidable(true),
      m_serverSide(false), m_inCombat(false), m_inCollisionWorld(false), m_collisionFlags(), m_stepHeight(0.0f), m_defaultRadius(0.0f), m_offsetX(0.0f),
      m_offsetZ(0.0f), m_extentsDirty(true), m_extent_l(nullptr), m_extent_p(nullptr), m_sphere_l(Sphere::zero), m_sphere_w(Sphere::zero),
      m_scale(owner.getScale().x), m_spatialSubdivisionHandle(nullptr), m_floor(nullptr), m_footprint(nullptr), m_collisionLength(0.0f), m_collisionCenterZ(0.0f),
      m_idleCounter(3), m_next(nullptr), m_prev(nullptr), m_idle(false), m_disableCollisionWorldAddRemove(false), m_spatialDatabaseStorageType(0)
{
    const SharedObjectTemplate *objectTemplate = owner.getObjectTemplate() ? owner.getObjectTemplate()->asSharedObjectTemplate() : nullptr;
    construct(objectTemplate, true);
}

CollisionProperty::CollisionProperty(Object &owner, SharedObjectTemplate const *objectTemplate)
    : Property(getClassPropertyId(), owner), FootprintParent(), m_signature(kSignature), m_lastTransform_w(Transform::identity), m_lastTransform_p(Transform::identity),
      m_lastCellObject(), m_mobile(false), m_flora(false), m_player(false), m_mount(false), m_ship(false), m_playerControlled(false), m_collidable(true),
      m_serverSide(false), m_inCombat(false), m_inCollisionWorld(false), m_collisionFlags(), m_stepHeight(0.0f), m_defaultRadius(0.0f), m_offsetX(0.0f),
      m_offsetZ(0.0f), m_extentsDirty(true), m_extent_l(nullptr), m_extent_p(nullptr), m_sphere_l(Sphere::zero), m_sphere_w(Sphere::zero),
      m_scale(owner.getScale().x), m_spatialSubdivisionHandle(nullptr), m_floor(nullptr), m_footprint(nullptr), m_collisionLength(0.0f), m_collisionCenterZ(0.0f),
      m_idleCounter(3), m_next(nullptr), m_prev(nullptr), m_idle(false), m_disableCollisionWorldAddRemove(false), m_spatialDatabaseStorageType(0)
{
    construct(objectTemplate, true);
}

// the common tail of the constructors: the notification, the template, the floor and the "lair" check
void CollisionProperty::construct(SharedObjectTemplate const *objectTemplate, bool)
{
    getOwner().addNotification(CollisionNotification::getInstance());
    initFromTemplate(objectTemplate);
    initFloor();
    if (objectTemplate)
    {
        const char *name = objectTemplate->getName();
        if (name && std::strstr(name, "lair") != nullptr)
            m_collidable = false;
    }
}

void CollisionProperty::initFromTemplate(SharedObjectTemplate const *objectTemplate)
{
    if (!objectTemplate)
    {
        m_collisionFlags = CollisionFlagSet();   // the defaults
        m_spatialDatabaseStorageType = ST_Static;
        return;
    }

    m_collisionFlags.initialize(*objectTemplate);

    const SharedCreatureObjectTemplate *creatureTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(objectTemplate);
    if (creatureTemplate)
    {
        m_mobile = true;
        m_spatialDatabaseStorageType = ST_Dynamic;
        if (std::strstr(objectTemplate->getName(), "player") != nullptr)
            m_playerControlled = true;
        m_stepHeight = creatureTemplate->getStepHeight();
        m_defaultRadius = creatureTemplate->getCollisionRadius();
        m_offsetX = creatureTemplate->getCollisionOffsetX();
        m_offsetZ = creatureTemplate->getCollisionOffsetZ();
        m_collisionLength = creatureTemplate->getCollisionLength();
        const float swimHeight = creatureTemplate->getSwimHeight();
        m_footprint = new Footprint(getOwner().getPosition_p(), getCollisionRadius(), this, swimHeight);
        m_collisionCenterZ = f(d(m_collisionLength) * 0.5 + m_offsetZ);
        return;
    }

    const unsigned gameObjectType = static_cast<unsigned>(objectTemplate->getGameObjectType());
    if (isTypeOf(gameObjectType, GOT_ship))
    {
        setShip(true);
        const SharedShipObjectTemplate *shipTemplate = dynamic_cast<const SharedShipObjectTemplate *>(objectTemplate);
        if (shipTemplate)
        {
            m_mobile = true;
            if (shipTemplate->getPlayerControlled())
                m_playerControlled = true;
        }
        // ships have no radius in the template; they get one meter until the extents are known
        m_stepHeight = 0.0f;
        m_defaultRadius = 1.0f;
        m_offsetX = 0.0f;
        m_offsetZ = 0.0f;
        m_collisionLength = 0.0f;
        m_collisionCenterZ = 0.0f;
        // GOT_ship_station, GOT_ship_capital, GOT_ship_transport, GOT_ship_mining_asteroid_static
        if (isTypeOf(gameObjectType, 0x20000003u) || isTypeOf(gameObjectType, 0x20000002u) || isTypeOf(gameObjectType, 0x20000004u) ||
            isTypeOf(gameObjectType, 0x20000005u))
        {
            m_spatialDatabaseStorageType = ST_Static;
            return;
        }
        m_spatialDatabaseStorageType = ST_Dynamic;
        return;
    }
    if (isTypeOf(gameObjectType, GOT_ship_component))
    {
        m_spatialDatabaseStorageType = ST_Dynamic;
        return;
    }
    m_spatialDatabaseStorageType = ST_Static;
}

// buildings and static objects get their exterior floor from the appearance, or the portal layout when the appearance has none
void CollisionProperty::initFloor()
{
    if (m_mobile)
        return;
    if (m_floor)
        return;
    Appearance *appearance = getOwner().getAppearance();
    const char *floorName = appearance ? appearance->getFloorName() : nullptr;
    if (!floorName)
    {
        PortalProperty *portalProperty = static_cast<PortalProperty *>(getOwner().getPortalProperty());
        if (!portalProperty)
            return;
        floorName = portalProperty->getExteriorFloorName();
        if (!floorName)
            return;
    }
    m_floor = FloorManager::createFloor(floorName, &getOwner(), appearance, true);
    if (!m_floor)
        Warning("Could not load exterior floor %s", floorName);
    if (appearance)
        appearance->setShadowBlobAllowed();
}

CollisionProperty::~CollisionProperty()
{
    if (m_spatialSubdivisionHandle)
    {
        WarningStrictFatal("CollisionProperty::~CollisionProperty - Deleting a collision property that's still referenced by the collision sphere tree\n");
        typedef SphereTreeNode<CollisionProperty *, CollisionSphereAccessor>::NodeHandle Handle;
        static_cast<Handle *>(m_spatialSubdivisionHandle)->removeObject();
        m_spatialSubdivisionHandle = nullptr;
    }
    if (CollisionWorld::isUpdating())
        Fatal("CollisionProperty::~CollisionProperty - Trying to destroy a collision property while the collision world is updating. This is baaaad\n");
    getOwner().removeNotification(CollisionNotification::getInstance());
    m_signature = 0xdeadbeefu;
    detachList();
    delete m_extent_l;
    m_extent_l = nullptr;
    delete m_extent_p;
    m_extent_p = nullptr;
    delete m_floor;
    m_floor = nullptr;
    delete m_footprint;
    m_footprint = nullptr;
}

// ---- the collision world ------------------------------------------------------------------------------------------------------------

void CollisionProperty::addToCollisionWorld()
{
    m_inCollisionWorld = true;
    setIdle(false);
    m_idleCounter = -10;   // 0xfffffff6: a freshly added object is not flagged idle for a short while
    storePosition();
    m_extentsDirty = true;
    if (m_footprint)
        m_footprint->addToWorld();
}

void CollisionProperty::removeFromCollisionWorld()
{
    detachList();
    if (m_footprint)
        m_footprint->detach();
    m_inCollisionWorld = false;
}

bool CollisionProperty::isInCollisionWorld() const { return m_inCollisionWorld; }

void CollisionProperty::setDisableCollisionWorldAddRemove(bool disable)
{
    if (m_spatialSubdivisionHandle && disable)
        Fatal("CollisionProperty::setDisableCollisionWorldAddRemove - Can't disable add/remove for an object already in a collision sphere tree\n");
    m_disableCollisionWorldAddRemove = disable;
}

bool CollisionProperty::getDisableCollisionWorldAddRemove() const { return m_disableCollisionWorldAddRemove; }

SpatialSubdivisionHandle *CollisionProperty::getSpatialSubdivisionHandle() { return m_spatialSubdivisionHandle; }

void CollisionProperty::setSpatialSubdivisionHandle(SpatialSubdivisionHandle *newHandle)
{
    if (m_disableCollisionWorldAddRemove && newHandle)
        Fatal("CollisionProperty::setSpatialSubdivisionHandle - Can't add a CollisionProperty flagged for disabled add/remove to a sphere tree\n");
    m_spatialSubdivisionHandle = newHandle;
}

// ---- transforms and cells -----------------------------------------------------------------------------------------------------------

Transform const &CollisionProperty::getTransform_o2p() const { return Property::getOwner().getTransform_o2p(); }

Transform CollisionProperty::getTransform_o2c() const { return ::getTransform_o2c(&Property::getOwner()); }

CellProperty *CollisionProperty::getCell() { return Property::getOwner().getParentCell(); }
CellProperty const *CollisionProperty::getCell() const { return Property::getOwner().getParentCell(); }

// the translation of the world transform of last frame
Vector CollisionProperty::getLastPos_w() const { return getLastTransform_w().getPosition_p(); }

Vector CollisionProperty::getLastPos_p() const { return getLastTransform_p().getPosition_p(); }

Transform const &CollisionProperty::getLastTransform_w() const { return m_lastTransform_w; }

// the cell relative transform when the last frame was in a cell, else the world one
Transform const &CollisionProperty::getLastTransform_p() const { return m_lastCellObject.getPointer() ? m_lastTransform_p : m_lastTransform_w; }

CellProperty *CollisionProperty::getLastCell()
{
    Object *cellObject = m_lastCellObject.getPointer();
    return cellObject ? cellObject->getCellProperty() : CellProperty::getWorldCellProperty();
}

CellProperty const *CollisionProperty::getLastCell() const
{
    Object *cellObject = m_lastCellObject.getPointer();
    return cellObject ? cellObject->getCellProperty() : CellProperty::getWorldCellProperty();
}

// the world transform is the cell relative one carried into the world cell
void CollisionProperty::setLastPos(CellProperty *cell, Transform const &transform_p)
{
    if (!cell)
    {
        m_lastCellObject = static_cast<Object *>(nullptr);
        m_lastTransform_p = transform_p;
        m_lastTransform_w = transform_p;
        return;
    }
    m_lastCellObject = &cell->getOwner();
    m_lastTransform_p = transform_p;
    m_lastTransform_w = CollisionUtils::transformToCell(cell, transform_p, CellProperty::getWorldCellProperty());
}

void CollisionProperty::storePosition() { setLastPos(getCell(), getTransform_o2p()); }

// ---- extents --------------------------------------------------------------------------------------------------------------------------

void CollisionProperty::attachSourceExtent(BaseExtent *newSourceExtent) const
{
    if (m_extent_l != newSourceExtent)
    {
        delete m_extent_l;
        m_extent_l = newSourceExtent;
        delete m_extent_p;
        m_extent_p = nullptr;
        m_extentsDirty = true;
    }
}

BaseExtent const *CollisionProperty::getExtent_l() const
{
    if (m_extentsDirty)
        updateExtents();
    return m_extent_l;
}

BaseExtent const *CollisionProperty::getExtent_p() const
{
    if (m_extentsDirty)
        updateExtents();
    return m_extent_p;
}

Sphere const &CollisionProperty::getBoundingSphere_l() const
{
    if (m_extentsDirty)
        updateExtents();
    return m_sphere_l;
}

Sphere const &CollisionProperty::getBoundingSphere_w() const
{
    if (m_extentsDirty)
        updateExtents();
    return m_sphere_w;
}

// the world sphere carried back by the movement of last frame to its old place, one meter fatter, swept by the movement.  The x87 code keeps the
// unrounded square root for the reciprocal.
Capsule CollisionProperty::getQueryCapsule_w() const
{
    const Sphere &sphere_w = getBoundingSphere_w();
    const Vector center = sphere_w.getCenter();
    const float radius = sphere_w.getRadius();
    const Transform &o2w = Property::getOwner().getTransform_o2w();
    const Vector position(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
    const Vector lastPosition = getLastPos_w();
    const Vector delta(f(d(position.x) - lastPosition.x), f(d(position.y) - lastPosition.y), f(d(position.z) - lastPosition.z));
    const Vector pointA(f(d(center.x) - delta.x), f(d(center.y) - delta.y), f(d(center.z) - delta.z));
    const float queryRadius = f(d(radius) + 1.0);
    if (d(radius) + 1.0 < 0.0)
        WarningStrictFatal("Sphere has negative radius!");
    const Vector pointB(f(d(pointA.x) + delta.x), f(d(pointA.y) + delta.y), f(d(pointA.z) + delta.z));
    // (z * z + y * y) + x * x
    const double lengthSquared = (static_cast<double>(delta.z) * delta.z + static_cast<double>(delta.y) * delta.y) + static_cast<double>(delta.x) * delta.x;
    const double length = std::sqrt(lengthSquared);
    Vector normal(Vector::zero);
    if (0.0 < length)
    {
        const double reciprocal = 1.0 / length;
        normal = Vector(f(delta.x * reciprocal), f(delta.y * reciprocal), f(delta.z * reciprocal));
    }
    return Capsule(pointA, pointB, queryRadius, normal, f(length));
}

// mounts have fixed radius and height
float CollisionProperty::getCollisionRadius() const { return m_mount ? 0.5f : m_defaultRadius; }
float CollisionProperty::getCollisionHeight() const { return m_mount ? 1.0f : m_stepHeight; }

void CollisionProperty::cellChanged()
{
    m_extentsDirty = true;
    if (m_footprint)
        m_footprint->cellChanged();
}

void CollisionProperty::updateExtents() const
{
    ++s_extentUpdateCount;
    const Object &owner = Property::getOwner();

    // the scale changes without a callback, notice it here and rebuild the extents
    const float newScale = owner.getScale().x;
    if (m_scale != newScale)
    {
        delete m_extent_l;
        m_extent_l = nullptr;
        delete m_extent_p;
        m_extent_p = nullptr;
        m_scale = newScale;
    }

    if (!m_extent_l)
    {
        const Appearance *appearance = owner.getAppearance();
        if (appearance)
        {
            const AppearanceTemplate *appearanceTemplate = appearance->getAppearanceTemplate();
            if (appearanceTemplate)
            {
                BaseExtent *source = convertToSimpleExtent(appearanceTemplate->getCollisionExtent());
                if (source)
                {
                    BaseExtent *scaled = source->clone();
                    scaled->transform(source, Transform::identity, m_scale);
                    attachSourceExtent(scaled);
                    delete source;
                }
            }
        }
        if (!m_extent_l)
        {
            const PortalProperty *portalProperty = static_cast<const PortalProperty *>(owner.getPortalProperty());
            if (portalProperty)
            {
                BaseExtent *source = convertToSimpleExtent(portalProperty->getPortalPropertyTemplate().getCell(0).getCollisionExtent());
                if (source)
                {
                    BaseExtent *scaled = source->clone();
                    scaled->transform(source, Transform::identity, m_scale);
                    attachSourceExtent(scaled);
                    delete source;
                }
            }
            if (!m_extent_l && m_mobile)
            {
                // a creature without extents is a sphere on top of its feet
                const double radius = getCollisionRadius();
                const double height = getCollisionHeight();
                const float centerY = f(radius + height);
                const float scale = m_scale;
                const Vector center(f(d(scale) * m_offsetX), f(d(scale) * centerY), f(d(m_offsetZ) * scale));
                const float scaledRadius = f(d(getCollisionRadius()) * m_scale);
                if (scaledRadius < 0.0f)
                    WarningStrictFatal("Sphere has negative radius!");
                attachSourceExtent(new SimpleExtent(MultiShape(Sphere(center, scaledRadius))));
                if (m_footprint)
                    m_footprint->setRadius(scaledRadius);
            }
        }
        // outside the "no extent yet" fallbacks, so a ship whose extent comes from its appearance (the usual case) takes its radius as well
        if (m_ship && m_extent_l)
            const_cast<CollisionProperty *>(this)->m_defaultRadius = m_extent_l->getRadius();   // ships take their radius from the extent
    }

    if (!m_extent_p && m_extent_l)
        m_extent_p = m_extent_l->clone();

    if (m_extent_p && m_extent_l)
    {
        Transform t = getTransform_o2c();
        if (m_mobile && !m_ship)
        {
            // mobiles keep only the position of the cell transform
            const Vector position = t.getPosition_p();
            t = Transform::identity;
            t.move_p(position);
        }
        m_extent_p->transform(m_extent_l, t, 1.0f);
    }

    if (m_floor)
        m_floor->updateExtent();

    // the local sphere
    if (m_extent_l && m_floor)
        m_sphere_l = Containment3d::EncloseSphere(m_extent_l->getBoundingSphere(), m_floor->getBoundingSphere_l());
    else if (m_extent_l)
        m_sphere_l = m_extent_l->getBoundingSphere();
    else if (m_floor)
        m_sphere_l = m_floor->getBoundingSphere_l();
    else
    {
        const Appearance *appearance = owner.getAppearance();
        const Sphere *appearanceSphere = appearance ? appearance->getSphere() : nullptr;
        m_sphere_l = appearanceSphere ? *appearanceSphere : Sphere::zero;   // the original reads through the pointer without a test
    }

    // the world sphere
    if (m_extent_p && m_floor)
    {
        const Sphere extentSphere_w = CollisionUtils::transformToWorld(getCell(), m_extent_p->getBoundingSphere());
        m_sphere_w = Containment3d::EncloseSphere(extentSphere_w, m_floor->getBoundingSphere_w());
    }
    else if (m_floor)
        m_sphere_w = m_floor->getBoundingSphere_w();
    else if (m_extent_p)
        m_sphere_w = CollisionUtils::transformToWorld(getCell(), m_extent_p->getBoundingSphere());
    else
        m_sphere_w = owner.rotateTranslate_o2w(m_sphere_l);

    m_extentsDirty = false;
}

// the distance from a world point to the nearest extent surface within maxDistance
bool CollisionProperty::getDistance(Vector const &point_w, float maxDistance, float &outDistance) const
{
    const Sphere &sphere = getBoundingSphere_w();
    const double sphereDistance = ShapeTests::distancePointSphere(point_w, sphere);
    if (!(sphereDistance < static_cast<double>(maxDistance)))
        return false;
    const Vector point_p = CollisionUtils::transformFromWorld(point_w, getCell());
    float distance = maxDistance;
    ::getDistance(point_p, getExtent_p(), distance);
    if (static_cast<double>(distance) < static_cast<double>(maxDistance))
    {
        outDistance = distance;
        return true;
    }
    return false;
}

// ---- flags ----------------------------------------------------------------------------------------------------------------------------

// a mount changes the radii and invalidates the extents
void CollisionProperty::setMount(bool mount)
{
    if (m_mount != mount)
    {
        m_mount = mount;
        if (m_footprint)
            m_footprint->updateContactRadii();
        delete m_extent_l;
        m_extent_l = nullptr;
        delete m_extent_p;
        m_extent_p = nullptr;
        m_extentsDirty = true;
    }
}

void CollisionProperty::setShip(bool ship) { m_ship = ship; }

void CollisionProperty::setServerSide(bool serverSide) { m_serverSide = serverSide; }
bool CollisionProperty::isServerSide() const { return m_serverSide; }

Object &CollisionProperty::getOwner() { return Property::getOwner(); }

// ---- the interaction virtuals ---------------------------------------------------------------------------------------------------------

bool CollisionProperty::canCollideWith(CollisionProperty const *otherCollision) const
{
    if (!otherCollision)
        return false;
    if (!m_collidable)
        return false;
    if (!otherCollision->m_collidable)
        return false;

    if (!otherCollision->m_mobile)
    {
        // doors are always triggered (the only dynamic_cast is to DoorObject, type descriptor; the BarrierObject test and the
        const bool isDoor = dynamic_cast<const DoorObject *>(&otherCollision->Property::getOwner()) != nullptr;
        if (isDoor)
            return true;

        const CellProperty *thisCell = Property::getOwner().getParentCell();
        const CellProperty *otherCell = otherCollision->Property::getOwner().getParentCell();
        if (thisCell && !thisCell->isAdjacentTo(otherCell))
            return false;
        if (otherCell && otherCell != CellProperty::getWorldCellProperty())
        {
            const PortalProperty *otherPortalProperty = static_cast<const PortalProperty *>(otherCell->getPortalProperty());
            if (otherPortalProperty)
            {
                typedef bool (*IsPlayerHouseHook)(const Object *);
                IsPlayerHouseHook hook = reinterpret_cast<IsPlayerHouseHook>(SetupSharedCollision::getIsPlayerHouseHook());
                if (hook && hook(&otherPortalProperty->Property::getOwner()))
                    return false;   // inside a player house nothing static collides
            }
        }
    }

    // the checks of the original run on both bytes: only players, only when both are in combat
    if (m_mobile && otherCollision->m_mobile)
    {
        if (m_player)
        {
            if (otherCollision->m_playerControlled)
                return m_inCombat && otherCollision->m_inCombat;
            return true;
        }
        return true;
    }
    return true;
}

// with the template flags in use the action block mask decides, else a collidable property blocks everything
bool CollisionProperty::blocksInteraction(unsigned interactionMask) const
{
    if (CollisionWorldConfig::getUseTemplateCollisionFlags())
        return m_collisionFlags.blocksAction(interactionMask);
    return m_collidable;
}

// mobiles always block movement
bool CollisionProperty::blocksMovement(unsigned materialMask) const
{
    if (m_mobile)
        return true;
    if (CollisionWorldConfig::getUseTemplateCollisionFlags())
        return m_collisionFlags.blocksMaterial(materialMask);
    return m_collidable;
}

void CollisionProperty::objectWarped()
{
    setIdle(false);
    storePosition();
    if (m_footprint)
        m_footprint->addToWorld();   // the tail call jumps, a thunk to Footprint::addToWorld
}

void CollisionProperty::hit(CollisionProperty *)
{
    if (m_mobile)
        setIdle(false);
}

void CollisionProperty::hitBy(CollisionProperty *)
{
    if (m_mobile)
        setIdle(false);
}

int CollisionProperty::elevatorMove(int nFloors, Transform &outTransform)
{
    if (m_footprint)
        return m_footprint->elevatorMove(nFloors, outTransform);
    return 0;
}
