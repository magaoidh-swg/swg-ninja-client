// ClientInteriorLayoutManager.cpp -- see ClientInteriorLayoutManager.h.
#include "ClientInteriorLayoutManager.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ConfigFile.h"
#include "CrcString.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "InteriorLayoutReaderWriter.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "PortalProperty.h"
#include "RenderWorld.h"
#include "TangibleObject.h"

namespace
{
    bool s_disableLazyInteriorLayoutCreation = false;
    bool s_logApplyInteriorLayoutCreates = false;
    bool s_installed = false;

    // the template is fetched by name, creates the object and is released again
    Object *defaultCreateObject(const CrcString &objectTemplateName)
    {
        const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(objectTemplateName.getString());
        if (!objectTemplate)
            return nullptr;
        Object *const object = objectTemplate->createObject();
        objectTemplate->releaseReference();
        return object;
    }

    ClientInteriorLayoutManager::CreateObjectFunction s_createObject = &defaultCreateObject;
    const std::vector<const CellProperty *> &defaultVisibleCells() { return RenderWorld::getVisibleCells(); }
    ClientInteriorLayoutManager::VisibleCellsFunction s_visibleCells = &defaultVisibleCells;

    // the per object sequence shared by update and applyInteriorLayout
    void createLayoutObjects(TangibleObject &tangibleObject, CellProperty &cell, const InteriorLayoutReaderWriter &layout, const CrcString &cellName)
    {
        const int numberOfObjects = layout.getNumberOfObjects(cellName);
        for (int i = 0; i < numberOfObjects; ++i)
        {
            const CrcString &objectTemplateName = layout.getObjectTemplateName(cellName, i);
            const Transform &transform_o2p = layout.getTransform_o2p(cellName, i);
            Object *const object = s_createObject(objectTemplateName);
            if (!object)
                continue;
            tangibleObject.addClientOnlyInteriorLayoutObject(object);
            object->setParentCell(&cell);
            CellProperty::setPortalTransitionsEnabled(false);
            object->setTransform_o2p(transform_o2p);                                         // copies the transform and notifies positionAndRotationChanged
            CellProperty::setPortalTransitionsEnabled(true);
            RenderWorld::addObjectNotifications(*object);
            if (ClientObject *const clientObject = object->asClientObject())
                clientObject->endBaselines();
            object->addToWorld();
        }
    }

    void removeAtExit() { ClientInteriorLayoutManager::remove(); }
}

void ClientInteriorLayoutManager::install(const ConfigFile *config, bool disableLazyInteriorLayoutCreation)
{
    s_disableLazyInteriorLayoutCreation =
        config ? config->getKeyBool("ClientGame/ClientInteriorLayoutManager", "disableLazyInteriorLayoutCreation", 0, disableLazyInteriorLayoutCreation) : disableLazyInteriorLayoutCreation;
    DebugFlags::registerFlag(s_logApplyInteriorLayoutCreates, "ClientGame/ClientInteriorLayoutManager", "logApplyInteriorLayoutCreates");
    s_installed = true;
    ExitChain::add(&removeAtExit, "ClientInteriorLayoutManagerNamespace::remove");
}

// the exit chain entry; the flag is unregistered
void ClientInteriorLayoutManager::remove()
{
    if (!s_installed)
        return;
    DebugFlags::unregisterFlag(s_logApplyInteriorLayoutCreates);
    s_installed = false;
}

bool ClientInteriorLayoutManager::getDisableLazyInteriorLayoutCreation() { return s_disableLazyInteriorLayoutCreation; }
void ClientInteriorLayoutManager::setDisableLazyInteriorLayoutCreation(bool disable) { s_disableLazyInteriorLayoutCreation = disable; }

ClientInteriorLayoutManager::CreateObjectFunction ClientInteriorLayoutManager::setCreateObjectFunction(CreateObjectFunction function)
{
    const CreateObjectFunction previous = s_createObject;
    s_createObject = function ? function : &defaultCreateObject;
    return previous;
}

ClientInteriorLayoutManager::CreateObjectFunction ClientInteriorLayoutManager::getDefaultCreateObjectFunction() { return &defaultCreateObject; }

ClientInteriorLayoutManager::VisibleCellsFunction ClientInteriorLayoutManager::setVisibleCellsFunction(VisibleCellsFunction function)
{
    const VisibleCellsFunction previous = s_visibleCells;
    s_visibleCells = function ? function : &defaultVisibleCells;
    return previous;
}

void ClientInteriorLayoutManager::update()
{
    if (s_disableLazyInteriorLayoutCreation)
        return;

    const std::vector<const CellProperty *> &visibleCells = s_visibleCells();                 // RenderWorld::getVisibleCells
    for (size_t index = 0; index < visibleCells.size(); ++index)
    {
        const CellProperty *const cellProperty = visibleCells[index];
        if (!cellProperty || cellProperty == CellProperty::getWorldCellProperty())
            continue;
        // the cell has to be in the world, and its layout is applied only once
        if (!cellProperty->getOwner().isInWorld() || cellProperty->getAppliedInteriorLayout())
            continue;
        cellProperty->setAppliedInteriorLayout();

        const PortalProperty *const portalProperty = cellProperty->getPortalProperty();
        if (!portalProperty)
            continue;
        const Object &owner = portalProperty->getOwner();
        const ClientObject *const clientObject = owner.asClientObject();
        const TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;
        if (!tangible)
            continue;
        const InteriorLayoutReaderWriter *const layout = static_cast<const InteriorLayoutReaderWriter *>(tangible->getInteriorLayout());
        if (!layout)
            continue;

        const TemporaryCrcString cellName(cellProperty->getCellName(), true);
        createLayoutObjects(const_cast<TangibleObject &>(*tangible), const_cast<CellProperty &>(*cellProperty), *layout, cellName);
    }
}

void ClientInteriorLayoutManager::applyInteriorLayout(TangibleObject *tangibleObject, const InteriorLayoutReaderWriter *interiorLayout)
{
    if (!s_disableLazyInteriorLayoutCreation || !tangibleObject || !interiorLayout)
        return;
    if (interiorLayout->getNumberOfObjects() == 0)
        return;
    PortalProperty *const portalProperty = static_cast<PortalProperty *>(tangibleObject->getPortalProperty());
    if (!portalProperty)
        return;

    for (int i = 0; i < interiorLayout->getNumberOfCellNames(); ++i)
    {
        const CrcString &cellName = interiorLayout->getCellName(i);
        CellProperty *const cell = portalProperty->getCell(cellName.getString());
        if (cell)
            createLayoutObjects(*tangibleObject, *cell, *interiorLayout, cellName);
    }
}
