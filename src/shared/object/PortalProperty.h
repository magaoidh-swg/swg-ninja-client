// PortalProperty.h -- the container property of a building (a "portal object"): the cells of its interior, the portals between them and the
// objects that still have to be put into a cell after the layout of the building changed.
//
#ifndef SWG_SHARED_OBJECT_PORTALPROPERTY_H
#define SWG_SHARED_OBJECT_PORTALPROPERTY_H

#include "Container.h"
#include "Transform.h"
#include "Vector.h"

#include <vector>

class CellProperty;
class Object;
class PortalPropertyTemplate;

class PortalProperty : public Container
{
public:
    typedef Object *(*CreateCellObjectHookFunction)(int cellIndex);       // a new (client) cell object for the cell index
    typedef void (*CellObjectCreatedHookFunction)(Object *cellObject);

    static void setCreateCellObjectHookFunctions(CreateCellObjectHookFunction create, CellObjectCreatedHookFunction created);
    static PropertyId getClassPropertyId();

    PortalProperty(Object &owner, const char *pobName);
    virtual ~PortalProperty();

    virtual void initializeFirstTimeObject();
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual bool isContentItemObservedWith(const Object &item) const;
    virtual bool isContentItemExposedWith(const Object &item) const;
    virtual bool canContentsBeObservedWith() const;
    virtual bool mayAdd(const Object &item, ContainerErrorCode &error) const;
    virtual bool remove(Object &item, ContainerErrorCode &error);
    virtual bool remove(ContainerIterator &pos, ContainerErrorCode &error);
    int getTypeId() const;

    const PortalPropertyTemplate &getPortalPropertyTemplate() const { return *m_template; }
    void createAppearance();
    const char *getExteriorFloorName() const;
    int getNumberOfCells() const;
    CellProperty *getCell(int cellIndex) { return (*m_cellList)[static_cast<size_t>(cellIndex)]; }
    const CellProperty *getCell(int cellIndex) const { return (*m_cellList)[static_cast<size_t>(cellIndex)]; }
    const std::vector<const char *> &getCellNames() const;
    CellProperty *getCell(const char *cellName);              // cells 1..n-1, exact name match
    const CellProperty *getCell(const char *cellName) const;
    const char *getCellName(int cellIndex) const;
    bool getPassablePortalToParentCell() const { return m_passablePortalToParentCell; }
    Transform getEjectionLocationTransform() const;

    // creates a cell object for every cell 1..n-1 and adds it to this container, without initializing the cell (the client does that later)
    void createAndAddCellObjects();
    // remembers an object (and its transform) that is put into a cell by fixupCells
    void queueObjectForCellFixup(Object &object);
    // when the layout CRC differs from portalLayoutCrc (or is 0) and fix is set, creates the missing cell objects, takes every object out of the
    // cells and puts it into the cell its position falls in (findContainingCell); objects that fit no cell are appended to failedObjects.  Returns whether
    // the cells were rebuilt.
    bool fixupCells(unsigned portalLayoutCrc, std::vector<Object *> &failedObjects, bool fix);
    // puts the object into the cell that contains the position of the transform; false when no cell contains it
    bool findContainingCell(Object &object, const Transform &transform);
    // the nearest floor point to position over all cell objects; the cell object that owns it
    bool findContainingCellObject(const Vector &position, Vector &outPosition, Object *&outCellObject) const;

    void setCell(int cellIndex, Object &cellObject, bool createAppearance);

private:
    struct ObjectData
    {
        Object *object;
        Transform transform;
    };

    PortalProperty();
    PortalProperty(const PortalProperty &);
    PortalProperty &operator=(const PortalProperty &);

    const PortalPropertyTemplate *m_template;       // +0x20
    std::vector<CellProperty *> *m_cellList;        // +0x24
    std::vector<ObjectData> *m_pendingObjects;      // +0x28
    bool m_passablePortalToParentCell;              // +0x2c
};

#endif
