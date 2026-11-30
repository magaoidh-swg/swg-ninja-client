// StructureVisualCommon.cpp -- see StructureVisualCommon.h.
#include "StructureVisualCommon.h"

#include "Appearance.h"
#include "Iff.h"
#include "IffSource.h"
#include "Object.h"
#include "ObjectList.h"
#include "StructureVisualExternals.h"

namespace
{
    Tag tagOf(const char *s) { return TAG_STR(s); }
}

bool StructureVisual::loadSettings(const char *const fileName, const char *const formTag, const bool hasEndAppearance, StructureVisualSettings &settings)
{
    Iff iff;
    if (!IffSource::open(fileName, iff, true))
        return false;

    iff.enterForm(tagOf(formTag));
    iff.enterChunk(tagOf("0000"));
    // read_floatVectorArgb: four floats
    for (int i = 0; i < 4; ++i)
        settings.color[i] = iff.read_float();
    settings.width = iff.read_float();
    settings.heightOffset = iff.read_float();
    settings.nodeAppearance = iff.read_string();   // into a 256 byte buffer, then PersistentCrcString::set
    if (hasEndAppearance)
        settings.endAppearance = iff.read_string();
    iff.exitChunk();
    iff.exitForm();
    return true;
}

Object *StructureVisual::createNode(Object &owner, ObjectList &list, const std::string &appearancePath, const Vector &position, const bool rotate, const float yaw)
{
    Object *const node = new Object;                                          // operator new 0xa0
    node->setAppearance(StructureVisualExternals::hooks().createAppearance(appearancePath.c_str()));
    if (rotate && yaw != 0.0f)
        node->yaw_o(yaw);                                                      // rotation counter (reorthonormalize at 0xff), rotationChanged
    node->setPosition_p(position);                                             // the translation is stored, then positionChanged(false, oldPosition)
    StructureVisualExternals::hooks().renderWorldAddObjectNotifications(*node);
    owner.addChildObject_p(node);
    list.addObject(node);
    return node;
}

Object *StructureVisual::createRibbonObject(Object &owner, const std::vector<Vector> &points, const StructureVisualSettings &settings, const bool ribbonFlag)
{
    Object *const ribbonObject = new Object;
    ribbonObject->setAppearance(StructureVisualExternals::hooks().createRibbonAppearance(points, settings.width, settings.color, ribbonFlag));
    StructureVisualExternals::hooks().renderWorldAddObjectNotifications(*ribbonObject);
    owner.addChildObject_p(ribbonObject);
    return ribbonObject;
}

void StructureVisual::followTerrain(Object &owner, Object *const ribbonObject, const float heightOffset)
{
    StructureVisualExternals::Hooks &hooks = StructureVisualExternals::hooks();
    if (!hooks.terrainIsAvailable() || !ribbonObject || !ribbonObject->getAppearance())
        return;   // the release code dereferences the terrain object without a test

    Appearance &ribbon = *ribbonObject->getAppearance();
    std::vector<Vector> points;
    hooks.getRibbonPoints(ribbon, points);   // copied into a local vector

    for (size_t i = 0; i < points.size(); ++i)
    {
        Object *const node = owner.getChildObject(static_cast<int>(i));

        Vector world = owner.getTransform_o2w().rotateTranslate_l2p(points[i]);
        float height = world.y;
        hooks.terrainGetHeight(world, height);                                      // terrain, &world, &world.y
        world.y = height;
        const Vector local = owner.getTransform_o2w().rotateTranslate_p2l(world);

        if (node)
            node->setPosition_p(local);   // stores the translation, vtable slot 20 positionChanged(false, oldPosition)

        // the ribbon point rises by the height offset: point = local + unitY * offset
        const float ox = Vector::unitY.x * heightOffset, oy = Vector::unitY.y * heightOffset, oz = Vector::unitY.z * heightOffset;
        points[i] = Vector(local.x + ox, local.y + oy, local.z + oz);
    }
    hooks.setRibbonPoints(ribbon, points);
}
