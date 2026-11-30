// StructureVisualCommon.h -- the code the three structure outline objects (ClientPathObject, ClientBattlefieldMarkerOutlineObject,
// ClientStructureFootprintObject) share in the original as three copies of the same functions.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_STRUCTUREVISUALCOMMON_H
#define SWG_CLIENT_GAME_STRUCTURE_STRUCTUREVISUALCOMMON_H

#include "Vector.h"

#include <string>
#include <vector>

class Object;
class ObjectList;

struct StructureVisualSettings
{
    float color[4];        // VectorArgb (a, r, g, b)
    float width;           // ribbon width
    float heightOffset;    // meters above the terrain
    std::string nodeAppearance;
    std::string endAppearance;   // the path object only
};

namespace StructureVisual
{
    // the install functions: Iff::open(file, optional), enterForm(tag), enterChunk('0000'), the reads above, exitChunk, exitForm.  Returns whether the file
    // existed; the statics keep their previous values otherwise
    bool loadSettings(const char *fileName, const char *formTag, bool hasEndAppearance, StructureVisualSettings &settings);

    // new Object with the appearance `appearancePath`, optionally turned by `yaw` about its y axis, placed at `position`, given the render world notifications,
    // attached as a child of `owner` and listed in `list`
    Object *createNode(Object &owner, ObjectList &list, const std::string &appearancePath, const Vector &position, bool rotate, float yaw);

    // m_ribbonObject: new Object + RibbonAppearance(points, width, colour, flag), render world notifications, child of `owner`
    Object *createRibbonObject(Object &owner, const std::vector<Vector> &points, const StructureVisualSettings &settings, bool ribbonFlag);

    // the reset boundary function (see above)
    void followTerrain(Object &owner, Object *ribbonObject, float heightOffset);
}

#endif
