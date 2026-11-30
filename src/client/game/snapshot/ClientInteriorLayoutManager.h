// ClientInteriorLayoutManager.h -- puts the client only decoration of an interior layout file (.ilf, shared utility InteriorLayoutReaderWriter) into the cells of
// a building: lamps, furniture, clutter that the server never knows about.
//
//
// Per object (identical in both modes): ObjectTemplateList::createObject(template name of the layout entry), TangibleObject::addClientOnlyInteriorLayoutObject
// Object::setParentCell(cell) (vtable slot 13), CellProperty::setPortalTransitionsEnabled(false), the layout transform copied into the object and
// positionAndRotationChanged (vtable +0x58), setPortalTransitionsEnabled(true), RenderWorld::addObjectNotifications, endBaselines (slot 31), addToWorld (slot 2).
#ifndef SWG_CLIENT_GAME_SNAPSHOT_CLIENTINTERIORLAYOUTMANAGER_H
#define SWG_CLIENT_GAME_SNAPSHOT_CLIENTINTERIORLAYOUTMANAGER_H

#include <vector>

class CellProperty;
class ConfigFile;
class CrcString;
class InteriorLayoutReaderWriter;
class Object;
class TangibleObject;

class ClientInteriorLayoutManager
{
public:
    // ObjectTemplateList::createObject(CrcString) (fetch by the name of the crc string, createObject, release); null when the template does not load.  The
    // seam lets the tests create objects without asset files.
    typedef Object *(*CreateObjectFunction)(const CrcString &objectTemplateName);

    static void install(const ConfigFile *config, bool disableLazyInteriorLayoutCreation);
    static void remove();
    static void update();
    static void applyInteriorLayout(TangibleObject *tangibleObject, const InteriorLayoutReaderWriter *interiorLayout);

    static bool getDisableLazyInteriorLayoutCreation();
    static void setDisableLazyInteriorLayoutCreation(bool disable);                           // (tests: switches between the lazy and the eager mode)
    static CreateObjectFunction setCreateObjectFunction(CreateObjectFunction function);       // null restores; returns the previous one
    // RenderWorld::getVisibleCells, the cells the render world found visible in the last frame; the seam lets a program without a render world list its own
    typedef const std::vector<const CellProperty *> &(*VisibleCellsFunction)();
    static VisibleCellsFunction setVisibleCellsFunction(VisibleCellsFunction function);       // null restores RenderWorld::getVisibleCells; returns the previous one
    static CreateObjectFunction getDefaultCreateObjectFunction();
};

#endif
