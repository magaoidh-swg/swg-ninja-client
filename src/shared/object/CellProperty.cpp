// CellProperty.cpp -- see CellProperty.h.
#include "CellProperty.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "Portal.h"
#include "PortalProperty.h"
#include "PortalPropertyTemplate.h"

#include <algorithm>
#include <cfloat>

namespace
{
    CellProperty *ms_worldCellProperty = nullptr;
    Object *ms_worldCellObject = nullptr;
    bool ms_portalTransitionsEnabled = true;
    CellProperty::CreateDpvsCellHookFunction ms_createDpvsCellHook = nullptr;
    CellProperty::DestroyDpvsCellHookFunction ms_destroyDpvsCellHook = nullptr;
    CellProperty::AddToRenderWorldHookFunction ms_addToRenderWorldHook = nullptr;
    CellProperty::PolyAppearanceFactory ms_portalBarrierFactory = nullptr;
    CellProperty::PolyAppearanceFactory ms_forceFieldFactory = nullptr;
    CellProperty::AccessAllowedHookFunction ms_accessAllowedHook = nullptr;
    CellProperty::TextureFetch ms_textureFetch = nullptr;
    CellProperty::TextureRelease ms_textureRelease = nullptr;
    CellProperty::DeleteVisibleCellProperty ms_deleteVisibleCellProperty = nullptr;

    // CellPropertyNamespace::Notification: an object that moves is put into the cell on the other side of every portal it crosses
    class PortalCrossingNotification : public ObjectNotification
    {
    public:
        PortalCrossingNotification() {}
        virtual ~PortalCrossingNotification() {}
        virtual int getPriority() const { return -100; }
        virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
        virtual bool positionAndRotationChanged(Object &object, bool, const Vector &oldPosition) const
        {
            return positionChanged(object, false, oldPosition);
        }
    };

    const PortalCrossingNotification ms_notification;
}

// Returns false (stop the other notifications) when the object was moved into another cell.
bool PortalCrossingNotification::positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const
{
    if (!ms_portalTransitionsEnabled || dueToParentChange)
        return true;

    // the object has to be attached to something that is a cell owner (or to nothing)
    Object *const attachedTo = object.getAttachedTo();
    if (attachedTo && !attachedTo->getCellProperty())
        return true;

    // the previous position in world space: inline l2p with the attached-to transform, Transform::identity without one.  The x87
    // sums the products in this order and rounds each coordinate once when it is stored
    const float(&m)[3][4] = (attachedTo ? attachedTo->getTransform_o2w() : Transform::identity).matrix;
    const double ox = oldPosition.x, oy = oldPosition.y, oz = oldPosition.z;
    const Vector oldWorld(static_cast<float>(((m[0][1] * oy + m[0][2] * oz) + m[0][0] * ox) + m[0][3]),
                          static_cast<float>(((m[1][1] * oy + m[1][0] * ox) + m[1][2] * oz) + m[1][3]),
                          static_cast<float>(((m[2][1] * oy + m[2][0] * ox) + m[2][2] * oz) + m[2][3]));
    const Vector newWorld = object.getTransform_o2w().getPosition_p();

    if (oldWorld.x == newWorld.x && oldWorld.y == newWorld.y && oldWorld.z == newWorld.z)
        return true;

    // both ends are raised by 0.1 so a walk along a floor does not graze the portal polygons
    Vector start(oldWorld.x, static_cast<float>(static_cast<double>(oldWorld.y) + 0.1f), oldWorld.z);
    const Vector end(newWorld.x, static_cast<float>(static_cast<double>(newWorld.y) + 0.1f), newWorld.z);

    CellProperty *cell = object.getParentCell();
    CellProperty *destination = nullptr;
    CellProperty *previous = nullptr;
    while (cell)
    {
        const Transform &cellToWorld = cell->getOwner().getTransform_o2w();
        const Vector startInCell = cellToWorld.rotateTranslate_p2l(start);
        const Vector endInCell = cellToWorld.rotateTranslate_p2l(end);
        float t = 0.0f;
        CellProperty *const next = cell->getDestinationCell(startInCell, endInCell, t, false);
        if (t == 1.0f || !next || next == cell || next == previous)
            break;

        // continue from the point where the segment crossed the portal (one rounding per coordinate, at the store)
        const double td = t;
        start = Vector(static_cast<float>((static_cast<double>(end.x) - start.x) * td + start.x), static_cast<float>((static_cast<double>(end.y) - start.y) * td + start.y),
                       static_cast<float>((static_cast<double>(end.z) - start.z) * td + start.z));
        destination = next;
        previous = cell;
        cell = next;
    }

    if (destination)
    {
        object.setParentCell(destination);   // vtable slot 13
        return false;
    }
    return true;
}

// ======================================================================
// statics
// ======================================================================

void CellProperty::setPortalTransitionsEnabled(bool enabled) { ms_portalTransitionsEnabled = enabled; }
void CellProperty::releaseWorldCellEnvironmentTexture()
{
    if (CellProperty *const worldCell = getWorldCellProperty())
        worldCell->setEnvironmentTexture(nullptr);
}

void CellProperty::setTextureHookFunctions(TextureFetch fetch, TextureRelease release) { ms_textureFetch = fetch; ms_textureRelease = release; }
void CellProperty::setDeleteVisibleCellProperty(DeleteVisibleCellProperty hook) { ms_deleteVisibleCellProperty = hook; }
void CellProperty::setAddToRenderWorldHook(AddToRenderWorldHookFunction hook) { ms_addToRenderWorldHook = hook; }
void CellProperty::setPortalBarrierFactory(PolyAppearanceFactory factory) { ms_portalBarrierFactory = factory; }
void CellProperty::setForceFieldFactory(PolyAppearanceFactory factory) { ms_forceFieldFactory = factory; }
void CellProperty::setAccessAllowedHookFunction(AccessAllowedHookFunction hook) { ms_accessAllowedHook = hook; }
void CellProperty::setCreateAndDestroyDpvsCellHookFunctions(CreateDpvsCellHookFunction create, DestroyDpvsCellHookFunction destroy)
{
    ms_createDpvsCellHook = create;
    ms_destroyDpvsCellHook = destroy;
}

void CellProperty::addToRenderWorld(Object &object)
{
    if (ms_addToRenderWorldHook)
        ms_addToRenderWorldHook(object);
}

Appearance *CellProperty::createPortalBarrier(const std::vector<Vector> &verts, const VectorArgb &color)
{
    return ms_portalBarrierFactory ? ms_portalBarrierFactory(verts, color) : nullptr;
}

Appearance *CellProperty::createForceField(const std::vector<Vector> &verts, const VectorArgb &color)
{
    return ms_forceFieldFactory ? ms_forceFieldFactory(verts, color) : nullptr;
}

CellProperty *CellProperty::getWorldCellProperty() { return ms_worldCellProperty; }
PropertyId CellProperty::getClassPropertyId() { return PropertyIds::cellProperty; }

void CellProperty::addPortalCrossingNotification(Object &object) { object.addNotification(ms_notification); }
void CellProperty::removePortalCrossingNotification(Object &object) { object.removeNotification(ms_notification); }

// the world cell is an otherwise empty object with a cell property of index 0 named "world"
void CellProperty::install()
{
    ms_worldCellObject = new Object();
    CellProperty *const cell = new CellProperty(*ms_worldCellObject);
    ms_worldCellProperty = cell;
    cell->m_cellIndex = 0;
    cell->m_cellName = "world";
    ms_worldCellObject->addProperty(*cell);
    ExitChain::add(&CellProperty::remove, "CellProperty::remove", 0, false);
    // DebugFlags::registerFlag("SharedObject", "renderPortals"): the flag is not registered with DebugFlags here
}

// exit chain: deleting the object deletes its properties, the world cell property with them
void CellProperty::remove()
{
    Object *const object = ms_worldCellObject;
    if (object)
        delete object;
    ms_worldCellObject = nullptr;
    ms_worldCellProperty = nullptr;
}

// the same cell, cells of one building (or the world cell and any cell) where a portal of the one leads to the other
bool CellProperty::areAdjacent(const CellProperty *cellProperty1, const CellProperty *cellProperty2)
{
    if (!cellProperty1 || !cellProperty2)
        return false;
    if (cellProperty1 == cellProperty2)
        return true;

    const CellProperty *const world = getWorldCellProperty();
    if (cellProperty1 != world && cellProperty2 != world && cellProperty1->m_portalProperty != cellProperty2->m_portalProperty)
        return false;

    const PortalObjectList *const list1 = cellProperty1->m_portalObjectList;
    const PortalObjectList *const list2 = cellProperty2->m_portalObjectList;
    if (!list1 || !list2)
        return false;

    // search the portals of one cell for a neighbor in the other one: the world cell is always the one searched for, otherwise the shorter list is searched
    const CellProperty *searchedCell = cellProperty2;
    const PortalObjectList *searchList = list1;
    if (cellProperty1 == world || (cellProperty2 != world && list1->size() > list2->size()))
    {
        searchedCell = cellProperty1;
        searchList = list2;
    }

    for (size_t i = 0; i < searchList->size(); ++i)
    {
        const PortalList &portals = *(*searchList)[i].portalList;
        for (size_t j = 0; j < portals.size(); ++j)
        {
            const Portal *const neighbor = portals[j]->getNeighbor();
            if (neighbor && neighbor->getParentCell() == searchedCell)
                return true;
        }
    }
    return false;
}

float CellProperty::getMaximumValidCellSpaceCoordinate() { return 512.0f; }

// ======================================================================
// instance
// ======================================================================

CellProperty::CellProperty(Object &cellObject)
    : Container(getClassPropertyId(), cellObject), m_portalProperty(nullptr), m_cellIndex(-1), m_appearanceObject(nullptr), m_portalObjectList(new PortalObjectList),
      m_visible(false), m_floor(nullptr), m_cellName(nullptr), m_dpvsCell(nullptr), m_environmentTexture(nullptr), m_fogEnabled(false), m_fogColor(),
      m_fogDensity(0.0f), m_appliedInteriorLayout(false), m_preVisibilityTraversalRenderHookFunctionList(nullptr), m_enterRenderHookFunctionList(nullptr),
      m_preDrawRenderHookFunctionList(nullptr), m_exitRenderHookFunctionList(nullptr)
{
    if (ms_createDpvsCellHook)
        m_dpvsCell = ms_createDpvsCellHook(this);
}

CellProperty::~CellProperty()
{
    if (m_visible && ms_deleteVisibleCellProperty)
        ms_deleteVisibleCellProperty(this);

    if (m_environmentTexture)
    {
        if (ms_textureRelease)
            ms_textureRelease(m_environmentTexture);
        m_environmentTexture = nullptr;
    }

    // only the portals of the cell's own (first) portal object are owned here; the lists of attached portal objects belong to their detach
    if (m_portalObjectList && !m_portalObjectList->empty())
    {
        PortalList *const own = (*m_portalObjectList)[0].portalList;
        for (size_t i = 0; i < own->size(); ++i)
            delete (*own)[i];
        delete own;
    }
    m_portalProperty = nullptr;

    delete m_appearanceObject;
    m_appearanceObject = nullptr;
    delete m_portalObjectList;
    m_portalObjectList = nullptr;

    if (m_floor)
    {
        ObjectExternals::hooks().floorDestroy(m_floor);
        m_floor = nullptr;
    }
    m_cellName = nullptr;
    if (m_dpvsCell)
    {
        if (ms_destroyDpvsCellHook)
            ms_destroyDpvsCellHook(m_dpvsCell);
        m_dpvsCell = nullptr;
    }
    delete m_preVisibilityTraversalRenderHookFunctionList;
    delete m_enterRenderHookFunctionList;
    delete m_preDrawRenderHookFunctionList;
    delete m_exitRenderHookFunctionList;
}

// bind the cell to a cell of the building's portal layout
void CellProperty::initialize(const PortalProperty &portalProperty, int cellIndex, bool createAppearance)
{
    m_portalProperty = &portalProperty;
    const PortalPropertyTemplateCell &templateCell = portalProperty.getPortalPropertyTemplate().getCell(cellIndex);

    PortalObjectEntry entry;
    entry.portalProperty = &portalProperty;
    entry.portalList = templateCell.createPortalList(this, &getOwner());
    entry.attached = false;
    m_portalObjectList->push_back(entry);

    if (createAppearance)
    {
        m_appearanceObject = new Object();
        m_appearanceObject->setDebugName("Cell appearance object");
        m_appearanceObject->attachToObject_p(&getOwner(), true);
        // no check of the name (a cell without one gets the default appearance through AppearanceTemplateList::fetch) and no warning
        Appearance *const appearance = AppearanceTemplateList::createAppearance(templateCell.getAppearanceName());
        if (appearance)
            appearance->setShadowBlobAllowed();   // vtable slot 26
        m_appearanceObject->setAppearance(appearance);
        if (ms_addToRenderWorldHook)
            ms_addToRenderWorldHook(*m_appearanceObject);
    }

    const char *const appearanceName = templateCell.getAppearanceName();   // passed unchecked
    if (!templateCell.getFloorName())
        Warning("Cell %s has no floor", appearanceName);
    else
    {
        m_floor = ObjectExternals::hooks().floorCreate(templateCell.getFloorName(), &getOwner());
        if (!m_floor)
            Warning("Cell %s could not load floor %s", appearanceName, templateCell.getFloorName());
    }

    m_cellIndex = cellIndex;
    m_cellName = templateCell.getName();
}

// a persisted content item is put into the cell without portal crossing checks and keeps its transform
int CellProperty::depersistContents(const Object &itemConst)
{
    Object &item = const_cast<Object &>(itemConst);
    setPortalTransitionsEnabled(false);
    const Transform savedTransform = item.m_objectToParent;
    item.setParentCell(this);
    const Vector oldPosition(item.m_objectToParent.getPosition_p());
    item.m_objectToParent = savedTransform;
    item.positionAndRotationChanged(false, oldPosition);
    setPortalTransitionsEnabled(true);
    return Container::depersistContents(item);
}

bool CellProperty::internalItemRemoved(const Object &item)
{
    if (ms_createDpvsCellHook)
        return Container::internalItemRemoved(item);
    if (Container::internalItemRemoved(item))
    {
        if (const_cast<Object &>(item).getAttachedTo())
            const_cast<Object &>(item).detachFromObjectKeepCell();   // vtable slot 14
        return true;
    }
    return false;
}

// only objects with the same authority as the cell's owner may enter
bool CellProperty::mayAdd(const Object &item, ContainerErrorCode &error) const
{
    const bool same = getOwner().isAuthoritative() == item.isAuthoritative();
    error = same ? CEC_Success : CEC_NoPermission;
    return same;
}

bool CellProperty::remove(Object &item, ContainerErrorCode &error)
{
    if (Container::remove(item, error))
    {
        item.Object::setParentCell(getWorldCellProperty());   // a direct call, not the virtual
        return true;
    }
    return false;
}

bool CellProperty::remove(ContainerIterator &pos, ContainerErrorCode &error)
{
    Object *const object = (*pos).getObject();
    const bool removed = Container::remove(pos, error);
    if (removed && object)
        object->detachFromObjectKeepCell();   // vtable slot 14
    return removed;
}

bool CellProperty::isWorldCell() const { return this == ms_worldCellProperty; }
bool CellProperty::isContentItemExposedWith(const Object &) const { return true; }
int CellProperty::getTypeId() const { return 0x43454c50; }
void CellProperty::removeFromWorld()
{
    Container::removeFromWorld();
    m_appliedInteriorLayout = false;   // mov byte ptr [esi + 0x50], 0 (the interior layout flag; the visible flag at +0x30 is untouched)
}

// the first portal (closest along the segment, in cell space) that the segment enters from its front side; the cell behind it
CellProperty *CellProperty::getDestinationCell(const Vector &startPosition, const Vector &endPosition, float &t, bool passableOnly) const
{
    t = FLT_MAX;
    CellProperty *result = nullptr;
    for (size_t e = 0; e < m_portalObjectList->size(); ++e)
    {
        const PortalObjectEntry &entry = (*m_portalObjectList)[e];
        // the segment is tested in the space of the object that owns the portal property (the building)
        const Object &portalOwner = entry.portalProperty->getOwner();
        const PortalList &portals = *entry.portalList;
        for (size_t p = 0; p < portals.size(); ++p)
        {
            Portal *const portal = portals[p];
            if (passableOnly && !portal->isPassable())
                continue;

            float hitT = FLT_MAX;
            Vector start = startPosition;
            Vector end = endPosition;
            if (entry.attached)
            {
                const Transform &portalOwnerToWorld = portalOwner.getTransform_o2w();
                start = portalOwnerToWorld.rotateTranslate_p2l(getOwner().getTransform_o2w().rotateTranslate_l2p(startPosition));
                // the end point is moved into the space of the portal object by inline code: the differences stay in registers, only the three
                // results are stored as floats
                const Vector endWorld = getOwner().getTransform_o2w().rotateTranslate_l2p(endPosition);
                const float(&m)[3][4] = portalOwnerToWorld.matrix;
                const double dx = static_cast<double>(endWorld.x) - m[0][3];
                const double dy = static_cast<double>(endWorld.y) - m[1][3];
                const double dz = static_cast<double>(endWorld.z) - m[2][3];
                end = Vector(static_cast<float>((dz * m[2][0] + dy * m[1][0]) + dx * m[0][0]), static_cast<float>((dz * m[2][1] + dy * m[1][1]) + dx * m[0][1]),
                             static_cast<float>((dz * m[2][2] + dy * m[1][2]) + dx * m[0][2]));
            }
            // fcomp / test ah,0x41 / jp: a later portal hit at the same t replaces the earlier one (<=, not <)
            if (portal->testPenetration(start, end, hitT) && hitT <= t)
            {
                t = hitT;
                result = portal->getNeighbor() ? portal->getNeighbor()->getParentCell() : nullptr;
            }
        }
    }
    return result;
}

// the cell behind the portal with the given index of the portal object (the building) the object stands for
CellProperty *CellProperty::getDestinationCell(const Object *object, int portalId) const
{
    if (portalId < 0 || !object)
        return nullptr;
    for (size_t e = 0; e < m_portalObjectList->size(); ++e)
    {
        const PortalObjectEntry &entry = (*m_portalObjectList)[e];
        const bool match = (this == getWorldCellProperty()) ? (&entry.portalProperty->getOwner() == object) : (entry.portalProperty == m_portalProperty);
        if (match)
        {
            if (static_cast<int>(entry.portalList->size()) <= portalId)
                return nullptr;
            const Portal *const neighbor = (*entry.portalList)[static_cast<size_t>(portalId)]->getNeighbor();
            return neighbor ? neighbor->getParentCell() : nullptr;
        }
    }
    return nullptr;
}

// every cell that the sphere (cell space) touches through a portal; true when it touches any portal
bool CellProperty::getDestinationCells(const Sphere &sphere, std::vector<CellProperty *> &outCells) const
{
    bool touched = false;
    for (size_t e = 0; e < m_portalObjectList->size(); ++e)
    {
        const PortalObjectEntry &entry = (*m_portalObjectList)[e];
        const Object &portalOwner = entry.portalProperty->getOwner();
        Vector center = sphere.getCenter();
        if (entry.attached)
            center = portalOwner.getTransform_o2w().rotateTranslate_p2l(getOwner().getTransform_o2w().rotateTranslate_l2p(sphere.getCenter()));
        const Sphere local(center, sphere.getRadius());

        const PortalList &portals = *entry.portalList;
        for (size_t p = 0; p < portals.size(); ++p)
        {
            Portal *const portal = portals[p];
            if (!portal->testOverlap(local))
                continue;
            touched = true;
            Portal *const neighbor = portal->getNeighbor();
            if (!neighbor)
            {
                Warning("CellProperty::getDestinationCells - Cell %s has a portal without a neighbor\n", getOwner().getNetworkId().getValueString().c_str());
                continue;
            }
            if (neighbor->getParentCell())
                outCells.push_back(neighbor->getParentCell());
        }
    }
    return touched;
}

bool CellProperty::isAdjacentTo(const CellProperty *cell) const
{
    if (this == cell)
        return true;
    if (!cell)
        return false;
    for (size_t e = 0; e < m_portalObjectList->size(); ++e)
    {
        const PortalList &portals = *(*m_portalObjectList)[e].portalList;
        for (size_t p = 0; p < portals.size(); ++p)
        {
            const Portal *const neighbor = portals[p]->getNeighbor();
            if ((neighbor ? neighbor->getParentCell() : nullptr) == cell)
                return true;
        }
    }
    return false;
}

void CellProperty::attach(const PortalProperty &portalProperty, PortalList *portalList)
{
    PortalObjectEntry entry;
    entry.portalProperty = &portalProperty;
    entry.portalList = portalList;
    entry.attached = true;
    m_portalObjectList->push_back(entry);
}

void CellProperty::detach(const PortalProperty &portalProperty)
{
    for (PortalObjectList::iterator i = m_portalObjectList->begin(); i != m_portalObjectList->end(); ++i)
    {
        if (i->portalProperty == &portalProperty)
        {
            for (size_t p = 0; p < i->portalList->size(); ++p)
                delete (*i->portalList)[p];
            delete i->portalList;
            m_portalObjectList->erase(i);
            return;
        }
    }
}

// the object enters this cell (the world cell has no container)
void CellProperty::addObject_w(Object &object)
{
    object.Object::setParentCell(this);   // a direct call, not the virtual
    if (!isWorldCell())
    {
        ContainerErrorCode error = CEC_Success;
        addToContents(object, error);
    }
}

// the extent comes from the cell of the building's template
const Extent *CellProperty::getCollisionExtent() const
{
    if (!m_portalProperty)
        return nullptr;
    return m_portalProperty->getPortalPropertyTemplate().getCell(m_cellIndex).getCollisionExtent();
}

void CellProperty::addHookFunction(RenderHookFunctionList *&list, RenderHookFunction f)
{
    if (!list)
        list = new RenderHookFunctionList;
    list->push_back(f);
}

void CellProperty::removeHookFunction(RenderHookFunctionList *const &list, RenderHookFunction f)
{
    RenderHookFunctionList::iterator i = std::find(list->begin(), list->end(), f);
    if (i != list->end())
        list->erase(i);
}

void CellProperty::callRenderHookFunctions(RenderHookFunctionList *const &list)
{
    if (list)
        for (size_t i = 0; i < list->size(); ++i)
            (*list)[i]();
}

void CellProperty::addPreVisibilityTraversalRenderHookFunction(RenderHookFunction f) const { addHookFunction(m_preVisibilityTraversalRenderHookFunctionList, f); }
void CellProperty::removePreVisibilityTraversalRenderHookFunction(RenderHookFunction f) const { removeHookFunction(m_preVisibilityTraversalRenderHookFunctionList, f); }
void CellProperty::callPreVisibilityTraversalRenderHookFunctions() const { callRenderHookFunctions(m_preVisibilityTraversalRenderHookFunctionList); }
void CellProperty::addEnterRenderHookFunction(RenderHookFunction f) const { addHookFunction(m_enterRenderHookFunctionList, f); }
void CellProperty::removeEnterRenderHookFunction(RenderHookFunction f) const { removeHookFunction(m_enterRenderHookFunctionList, f); }
void CellProperty::callEnterRenderHookFunctions() const { callRenderHookFunctions(m_enterRenderHookFunctionList); }
void CellProperty::addPreDrawRenderHookFunction(RenderHookFunction f) const { addHookFunction(m_preDrawRenderHookFunctionList, f); }
void CellProperty::removePreDrawRenderHookFunction(RenderHookFunction f) const { removeHookFunction(m_preDrawRenderHookFunctionList, f); }
void CellProperty::callPreDrawRenderHookFunctions() const { callRenderHookFunctions(m_preDrawRenderHookFunctionList); }
void CellProperty::addExitRenderHookFunction(RenderHookFunction f) const { addHookFunction(m_exitRenderHookFunctionList, f); }
void CellProperty::removeExitRenderHookFunction(RenderHookFunction f) const { removeHookFunction(m_exitRenderHookFunctionList, f); }
void CellProperty::callExitRenderHookFunctions() const { callRenderHookFunctions(m_exitRenderHookFunctionList); }

// the portal with the given index of the first portal object (NULL without a portal object list)
Portal *CellProperty::getPortal(int portalIndex)
{
    if (m_portalObjectList && !m_portalObjectList->empty() && (*m_portalObjectList)[0].portalList)
        return (*(*m_portalObjectList)[0].portalList)[static_cast<size_t>(portalIndex)];
    return nullptr;
}

int CellProperty::getNumberOfPortalObjects() const { return static_cast<int>(m_portalObjectList->size()); }
const CellProperty::PortalObjectEntry &CellProperty::getPortalObject(int index) const { return (*m_portalObjectList)[static_cast<size_t>(index)]; }

bool CellProperty::getAccessAllowed() const { return ms_accessAllowedHook ? ms_accessAllowedHook(*this) : true; }

void CellProperty::setEnvironmentTexture(const Texture *texture)
{
    if (texture && ms_textureFetch)
        ms_textureFetch(texture);
    if (m_environmentTexture && ms_textureRelease)
        ms_textureRelease(m_environmentTexture);
    m_environmentTexture = texture;
}
