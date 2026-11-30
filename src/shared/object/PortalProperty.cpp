// PortalProperty.cpp -- see PortalProperty.h.
#include "PortalProperty.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "CellProperty.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "Portal.h"
#include "PortalPropertyTemplate.h"
#include "PortalPropertyTemplateList.h"

#include <cfloat>
#include <cmath>
#include <cstring>

namespace
{
    PortalProperty::CreateCellObjectHookFunction ms_createCellObject = nullptr;
    PortalProperty::CellObjectCreatedHookFunction ms_cellObjectCreated = nullptr;

    // the pre-CU client calls the factory unconditionally; without one nothing can be created
    Object *createCellObject(int cellIndex)
    {
        if (!ms_createCellObject)
        {
            ObjectExternals::unimplemented("PortalProperty cell object factory is not installed: no cell objects are created");
            return nullptr;
        }
        return ms_createCellObject(cellIndex);
    }
}

void PortalProperty::setCreateCellObjectHookFunctions(CreateCellObjectHookFunction create, CellObjectCreatedHookFunction created)
{
    ms_createCellObject = create;
    ms_cellObjectCreated = created;
    Portal::loadDoorStyleTable();   // datatables/appearance/door_style.iff
}

PropertyId PortalProperty::getClassPropertyId() { return PropertyIds::portalProperty; }

PortalProperty::PortalProperty(Object &owner, const char *pobName)
    : Container(getClassPropertyId(), owner), m_template(nullptr), m_cellList(new std::vector<CellProperty *>), m_pendingObjects(nullptr),
      m_passablePortalToParentCell(false)
{
    const PersistentCrcString name(pobName, true);
    m_template = PortalPropertyTemplateList::fetch(name);
    m_cellList->assign(static_cast<size_t>(m_template->getNumberOfCells()), static_cast<CellProperty *>(nullptr));
}

PortalProperty::~PortalProperty()
{
    delete m_cellList;
    m_cellList = nullptr;
    delete m_pendingObjects;
    m_pendingObjects = nullptr;
    if (m_template)
    {
        m_template->release();
        m_template = nullptr;
    }
}

// the first time the building exists its cell objects are created and initialized (the exterior cell 0 is the parent cell)
void PortalProperty::initializeFirstTimeObject()
{
    const int numberOfCells = m_template->getNumberOfCells();
    for (int i = 1; i < numberOfCells; ++i)
    {
        Object *const cellObject = createCellObject(i);
        if (!cellObject)
            return;
        ContainerErrorCode error = CEC_Success;
        addToContents(*cellObject, error);
        setCell(i, *cellObject, false);
        if (ms_cellObjectCreated)
            ms_cellObjectCreated(cellObject);
    }
}

void PortalProperty::createAndAddCellObjects()
{
    const int numberOfCells = m_template->getNumberOfCells();
    for (int i = 1; i < numberOfCells; ++i)
    {
        Object *const cellObject = createCellObject(i);
        if (!cellObject)
            return;
        ContainerErrorCode error = CEC_Success;
        addToContents(*cellObject, error);
        if (ms_cellObjectCreated)
            ms_cellObjectCreated(cellObject);
    }
}

// joins the two portals of every doorway (the exterior portals are created here, the interior ones belong to the cells), then attaches the
// exterior portals to the cell the building stands in
void PortalProperty::addToWorld()
{
    CellProperty *const parentCell = getOwner().getParentCell();
    std::vector<Portal *> *const exteriorPortals = m_template->getCell(0).createPortalList(parentCell, &getOwner());

    const PortalPropertyTemplate::PortalOwnersList &owners = m_template->getPortalOwnersList();
    for (size_t i = 0; i < owners.size(); ++i)
    {
        Portal *portals[2] = { nullptr, nullptr };
        for (int side = 0; side < 2; ++side)
        {
            const PortalPropertyTemplate::PortalOwners::Owner &owner = owners[i].owners[side];
            if (owner.cell == 0)
            {
                portals[side] = (*exteriorPortals)[static_cast<size_t>(owner.portal)];
                if (portals[side]->isPassable())
                    m_passablePortalToParentCell = true;
            }
            else if (owner.cell > 0)
                portals[side] = (*m_cellList)[static_cast<size_t>(owner.cell)]->getPortal(owner.portal);
        }
        if (portals[0] && portals[1])
        {
            portals[0]->setNeighbor(portals[1]);
            portals[1]->setNeighbor(portals[0]);
        }
    }

    parentCell->attach(*this, exteriorPortals);
    Container::addToWorld();
}

void PortalProperty::removeFromWorld()
{
    Container::removeFromWorld();
    getOwner().getParentCell()->detach(*this);
}

bool PortalProperty::isContentItemObservedWith(const Object &) const { return true; }
bool PortalProperty::isContentItemExposedWith(const Object &) const { return true; }
bool PortalProperty::canContentsBeObservedWith() const { return true; }

bool PortalProperty::mayAdd(const Object &, ContainerErrorCode &error) const
{
    error = CEC_Success;
    return true;
}

bool PortalProperty::remove(Object &item, ContainerErrorCode &error) { return Container::remove(item, error); }
bool PortalProperty::remove(ContainerIterator &pos, ContainerErrorCode &error) { return Container::remove(pos, error); }
int PortalProperty::getTypeId() const { return 0x50525450; }

// the exterior appearance of the building
void PortalProperty::createAppearance()
{
    Appearance *const appearance = AppearanceTemplateList::createAppearance(m_template->getExteriorAppearanceName());
    if (appearance)
        appearance->setShadowBlobAllowed();   // vtable slot 26
    getOwner().setAppearance(appearance);
}

const char *PortalProperty::getExteriorFloorName() const { return m_template->getExteriorFloorName(); }
int PortalProperty::getNumberOfCells() const { return m_template->getNumberOfCells(); }
const std::vector<const char *> &PortalProperty::getCellNames() const { return m_template->getCellNames(); }

CellProperty *PortalProperty::getCell(const char *cellName)
{
    const int numberOfCells = getNumberOfCells();
    for (int i = 1; i < numberOfCells; ++i)
    {
        const char *const name = m_template->getCell(i).getName();
        if (name && std::strcmp(cellName, name) == 0)
            return (*m_cellList)[static_cast<size_t>(i)];
    }
    return nullptr;
}

const CellProperty *PortalProperty::getCell(const char *cellName) const { return const_cast<PortalProperty *>(this)->getCell(cellName); }
const char *PortalProperty::getCellName(int cellIndex) const { return m_template->getCell(cellIndex).getName(); }
Transform PortalProperty::getEjectionLocationTransform() const { return m_template->getEjectionLocationTransform(); }

void PortalProperty::setCell(int cellIndex, Object &cellObject, bool createAppearance)
{
    if ((*m_cellList)[static_cast<size_t>(cellIndex)])
        Warning("CellProblem for portal %s cell index %d already loaded", getOwner().getNetworkId().getValueString().c_str(), cellIndex);

    cellObject.attachToObject_p(&getOwner(), false);
    CellProperty *const cell = cellObject.getCellProperty();
    (*m_cellList)[static_cast<size_t>(cellIndex)] = cell;
    cell->initialize(*this, cellIndex, createAppearance);
}

void PortalProperty::queueObjectForCellFixup(Object &object)
{
    if (!m_pendingObjects)
        m_pendingObjects = new std::vector<ObjectData>;
    ObjectData data;
    data.object = &object;
    data.transform = object.getTransform_o2p();
    m_pendingObjects->push_back(data);
}

bool PortalProperty::fixupCells(unsigned portalLayoutCrc, std::vector<Object *> &failedObjects, bool fix)
{
    bool changed = false;
    const unsigned crc = static_cast<unsigned>(m_template->getCrc());
    if (fix && (crc == 0 || portalLayoutCrc != crc))
    {
        changed = true;
        const size_t numberOfCells = m_cellList->size();
        for (size_t i = 1; i < numberOfCells; ++i)
        {
            if (!(*m_cellList)[i])
            {
                Object *const cellObject = createCellObject(static_cast<int>(i));
                if (!cellObject)
                    continue;
                ContainerErrorCode error = CEC_Success;
                addToContents(*cellObject, error);
                setCell(static_cast<int>(i), *cellObject, false);
                if (ms_cellObjectCreated)
                    ms_cellObjectCreated(cellObject);
            }
        }

        // everything that is in a cell is taken out and put back into the cell its position falls in
        for (size_t i = 1; i < numberOfCells; ++i)
        {
            CellProperty *const cell = (*m_cellList)[i];
            if (!cell)
                continue;
            for (ContainerIterator it = cell->begin(); it != cell->end(); ++it)
            {
                Object *const object = (*it).getObject();
                if (object)
                {
                    queueObjectForCellFixup(*object);
                    ContainerErrorCode error = CEC_Success;
                    cell->remove(it, error);
                }
            }
        }
    }

    if (m_pendingObjects)
    {
        for (size_t i = 0; i < m_pendingObjects->size(); ++i)
        {
            const ObjectData &data = (*m_pendingObjects)[i];
            if (!findContainingCell(*data.object, data.transform))
                failedObjects.push_back(data.object);
        }
        delete m_pendingObjects;
        m_pendingObjects = nullptr;
    }
    return changed;
}

bool PortalProperty::findContainingCellObject(const Vector &position, Vector &outPosition, Object *&outCellObject) const
{
    const Object &building = getOwner();
    Vector bestPoint(0.0f, 0.0f, 0.0f);
    int bestIndex = -1;
    float bestDistance = FLT_MAX;

    for (int i = 0; i < building.getNumberOfChildObjects(); ++i)
    {
        const Object *const child = building.getChildObject(i);
        if (!child)
            continue;
        const CellProperty *const cell = child->getCellProperty();
        if (!cell)
            continue;
        void *const floor = const_cast<CellProperty *>(cell)->getFloor();
        if (!floor)
            continue;

        Vector point;
        if (ObjectExternals::hooks().floorDropTest(floor, position, point))
        {
            // the differences and the sum stay in registers ((x * x + y * y) + z * z), the best distance is a float
            const double dx = static_cast<double>(point.x) - position.x;
            const double dy = static_cast<double>(point.y) - position.y;
            const double dz = static_cast<double>(point.z) - position.z;
            const double distance = std::sqrt((dx * dx + dy * dy) + dz * dz);
            if (distance < static_cast<double>(bestDistance))
            {
                bestPoint = point;
                bestIndex = i;
                bestDistance = static_cast<float>(distance);
            }
        }
    }

    if (bestIndex == -1)
        return false;

    outPosition.x = bestPoint.x;
    outPosition.z = bestPoint.z;
    outPosition.y = (position.y <= bestPoint.y) ? bestPoint.y : position.y;
    outCellObject = const_cast<Object &>(building).getChildObject(bestIndex);
    return true;
}

bool PortalProperty::findContainingCell(Object &object, const Transform &transform)
{
    Vector position = transform.getPosition_p();
    Vector newPosition(0.0f, 0.0f, 0.0f);
    Object *cellObject = nullptr;
    if (!findContainingCellObject(position, newPosition, cellObject))
        return false;

    CellProperty *const cell = cellObject->getCellProperty();
    if (!cell)
    {
        WarningStrictFatal("findContainingCell returned object %s, which that lacks a cellProperty.\n", cellObject->getNetworkId().getValueString().c_str());
        return false;
    }

    cell->addObject_w(object);
    const Vector oldPosition = object.m_objectToParent.getPosition_p();
    Transform newTransform = transform;
    newTransform.setPosition_p(newPosition);
    object.m_objectToParent = newTransform;
    object.positionAndRotationChanged(false, oldPosition);
    if (!object.isInWorld())
        object.addToWorld();
    object.pobFixupComplete();
    return true;
}
