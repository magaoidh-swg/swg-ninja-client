// StructurePlacementCamera.h -- the overhead camera of the structure placement mode: it looks down at the player from 50 metres, is moved by the arrow keys or by the mouse
// at the edge of the screen (inside a 32 metre "glass wall" around the player), draws the footprint of the structure under the mouse over the terrain lots (green where it
// can be placed, red where it cannot, yellow for the illegal / water lots around it) and the wire frame of the structure itself, and keeps the location where the structure
// would be created.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_PLACEMENT_STRUCTUREPLACEMENTCAMERA_H
#define SWG_CLIENT_GAME_STRUCTURE_PLACEMENT_STRUCTUREPLACEMENTCAMERA_H

#include "GameCamera.h"
#include "LotType.h"
#include "Vector.h"
#include "Watcher.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Light;
class MessageQueue;
class Object;
class Shader;
class StructureFootprint;

#pragma pack(push, 4)
class StructurePlacementCamera : public GameCamera
{
public:
    enum Keys { K_up, K_down, K_left, K_right, K_COUNT };

    // the input messages the camera reacts to (the values of the ground input map; the same numbers FreeCamera reads)
    enum Message
    {
        MSG_left = 0x52,
        MSG_right = 0x53,
        MSG_down = 0x55,
        MSG_up = 0x7c
    };

    static const float c_glassWallRadius;       // 32 metres: how far the pivot may move away from the target
    static const float c_zoom;                  // 50 metres: the distance of the camera from the pivot

    StructurePlacementCamera();
    virtual ~StructurePlacementCamera();

    virtual float alter(float elapsedTime);
    virtual void setActive(bool active);

    void setMessageQueue(const MessageQueue *queue);
    void setTarget(const Object *target);
    void setMouseCoordinates(int x, int y);
    void setStructureFootprint(const StructureFootprint *footprint);
    void setStructureObject(Object *structureObject);
    void setRotation(RotationType rotationType);
    const Vector &getCreateLocation() const;

    // ---- state, for the placement window and the tests -------------------------------------------------------------------------------------------------------
    RotationType getRotation() const { return m_rotationType; }
    const Vector &getPivot() const { return m_pivot; }
    float getZoom() const { return m_zoom; }
    int getMouseX() const { return m_mouseX; }
    int getMouseY() const { return m_mouseY; }
    bool getKey(int key) const { return m_keys[key]; }
    const StructureFootprint *getStructureFootprint() const { return m_structureFootprint; }
    Object *getStructureObject() const { return m_structureObject; }
    const Object *getTarget() const { return m_target.getPointer(); }
    const Shader *getLotOccupiedShader() const { return m_lotOccupiedShader; }
    const Shader *getAllowedFootprintShader() const { return m_allowedFootprintShader; }
    const Shader *getDisallowedFootprintShader() const { return m_disallowedFootprintShader; }

    // the file statics (the DebugFlags of the class)
    static bool &renderLotManagerFlag();
    static bool &alwaysAllowStructurePlacementFlag();

    // The footprint cell -> lot mapping of drawScene for one rotation, as the machine code walks it: calls `visit(lotX, lotZ, footprintX, footprintZ)` once per footprint cell with
    // the lot the cell covers when the structure is placed on lot (x, z).  Public so that the placement can be tested without a renderer.
    template <typename Visitor>
    static void forEachFootprintLot(const StructureFootprint &footprint, int x, int z, RotationType rotation, Visitor visit);

protected:
    virtual void drawScene() const;

private:
    StructurePlacementCamera(const StructurePlacementCamera &);
    StructurePlacementCamera &operator=(const StructurePlacementCamera &);

    const MessageQueue *m_queue;                    // +0x248
    bool m_keys[K_COUNT];                           // +0x24c
    ConstWatcher<Object> m_target;                  // +0x250
    Vector m_pivot;                                 // +0x258
    float m_zoom;                                   // +0x264
    int m_mouseX;                                   // +0x268
    int m_mouseY;                                   // +0x26c
    const StructureFootprint *m_structureFootprint; // +0x270
    mutable Object *m_structureObject;              // +0x274
    mutable Vector m_createLocation;                // +0x278
    RotationType m_rotationType;                    // +0x284
    float m_lodThreshold;                           // +0x288
    float m_highLodThreshold;                       // +0x28c
    float m_fov;                                    // +0x290
    Light *m_light;                                 // +0x294
    const Shader *m_lotOccupiedShader;              // +0x298
    const Shader *m_allowedFootprintShader;         // +0x29c
    const Shader *m_disallowedFootprintShader;      // +0x2a0
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(StructurePlacementCamera) == 0x2a4, "StructurePlacementCamera is 0x2a4 bytes");

#include "StructureFootprint.h"

// the four cases of the switch.  The loops walk the lots row by row exactly as the machine code does (the order of the calls matters for the tests that record them).
template <typename Visitor>
void StructurePlacementCamera::forEachFootprintLot(const StructureFootprint &footprint, int x, int z, RotationType rotation, Visitor visit)
{
    const int width = footprint.getWidth();
    const int height = footprint.getHeight();
    const int pivotX = footprint.getPivotX();
    const int pivotZ = footprint.getPivotZ();

    switch (rotation)
    {
    case RT_0:
        {
            // rows j = 0 .. height-1 of the lots, footprint row sj = height-1-j; columns i = 0 .. width-1
            int sj = height - 1;
            for (int j = 0; j < height; ++j)
            {
                for (int i = 0; i < width; ++i)
                    visit((x - pivotX) + i, (z - pivotZ) + j, i, sj);
                --sj;
            }
        }
        break;

    case RT_90:
        {
            int sj = width - 1;
            for (int j = 0; j < width; ++j)
            {
                int si = height - 1;
                for (int i = 0; i < height; ++i)
                {
                    visit((x - pivotZ) + i, (z - (width - 1 - pivotX)) + j, sj, si);
                    --si;
                }
                --sj;
            }
        }
        break;

    case RT_180:
        {
            int sj = 0;
            for (int j = 0; j < height; ++j)
            {
                int si = width - 1;
                for (int i = 0; i < width; ++i)
                {
                    visit((x - (width - 1 - pivotX)) + i, (z - ((height - 1) - pivotZ)) + j, si, sj);
                    --si;
                }
                ++sj;
            }
        }
        break;

    case RT_270:
        {
            int sj = 0;
            for (int j = 0; j < width; ++j)
            {
                int si = 0;
                for (int i = 0; i < height; ++i)
                {
                    visit((x - ((height - 1) - pivotZ)) + i, (z - pivotX) + j, sj, si);
                    ++si;
                }
                ++sj;
            }
        }
        break;
    }
}

#endif
