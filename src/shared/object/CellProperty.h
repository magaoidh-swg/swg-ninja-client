// CellProperty.h -- the container property of a cell: one room of a building, or the outdoor "world" cell.  It holds the objects in
// the room, the portals that lead out of it, the room's environment (texture, fog) and the render hooks of the room, and it answers
// which cell a movement ends in.
//
#ifndef SWG_SHARED_OBJECT_CELLPROPERTY_H
#define SWG_SHARED_OBJECT_CELLPROPERTY_H

#include "Colors.h"
#include "Container.h"
#include "Sphere.h"
#include "Vector.h"

#include <cstdint>
#include <vector>

class Appearance;
class Extent;
class Object;
class Portal;
class PortalProperty;
class Texture;
namespace DPVS
{
    class Cell;
}

class CellProperty : public Container
{
public:
    using PortalList = std::vector<Portal *>;
    using RenderHookFunction = void (*)();
    using AddToRenderWorldHookFunction = void (*)(Object &);
    using PolyAppearanceFactory = Appearance *(*)(const std::vector<Vector> &, const VectorArgb &);
    using CreateDpvsCellHookFunction = DPVS::Cell *(*)(CellProperty *);
    using DestroyDpvsCellHookFunction = void (*)(DPVS::Cell *);
    using TextureFetch = void (*)(const Texture *);
    using TextureRelease = void (*)(const Texture *);
    using DeleteVisibleCellProperty = void (*)(const CellProperty *);
    using AccessAllowedHookFunction = bool (*)(const CellProperty &);

    // one entry of the portal object list (12 bytes): the building's portal property, its portals into this cell, attached flag
    struct PortalObjectEntry
    {
        const PortalProperty *portalProperty;
        PortalList *portalList;
        bool attached;
    };

    // ------------------------------------------------------------------
    // module

    static void install();
    static void remove();
    static PropertyId getClassPropertyId();
    static CellProperty *getWorldCellProperty();
    static float getMaximumValidCellSpaceCoordinate();
    static bool areAdjacent(const CellProperty *first, const CellProperty *second);

    static void setPortalTransitionsEnabled(bool enabled);
    static void addPortalCrossingNotification(Object &mover);
    static void removePortalCrossingNotification(Object &mover);

    // hooks the client installs
    static void setCreateAndDestroyDpvsCellHookFunctions(CreateDpvsCellHookFunction onCreate, DestroyDpvsCellHookFunction onDestroy);
    static void setTextureHookFunctions(TextureFetch onFetch, TextureRelease onRelease);
    // the TextureList cleanup callback SetupClientGraphics::install registers: the world cell lets go of its environment texture
    // (setEnvironmentTexture(NULL), when -- the world cell property -- exists)
    static void releaseWorldCellEnvironmentTexture();
    static void setDeleteVisibleCellProperty(DeleteVisibleCellProperty callback);
    static void setAddToRenderWorldHook(AddToRenderWorldHookFunction callback);
    static void setPortalBarrierFactory(PolyAppearanceFactory makeBarrier);
    static void setForceFieldFactory(PolyAppearanceFactory makeField);
    static void setAccessAllowedHookFunction(AccessAllowedHookFunction callback);
    static void addToRenderWorld(Object &object);
    static Appearance *createPortalBarrier(const std::vector<Vector> &outline, const VectorArgb &tint);
    static Appearance *createForceField(const std::vector<Vector> &outline, const VectorArgb &tint);

    // ------------------------------------------------------------------
    // the property

    explicit CellProperty(Object &owner);
    CellProperty() = delete;
    CellProperty(const CellProperty &) = delete;
    CellProperty &operator=(const CellProperty &) = delete;
    ~CellProperty() override;

    // Container overrides (vtable slot 6 always says "exposed")
    bool isContentItemExposedWith(const Object &content) const override;
    int depersistContents(const Object &content) override;
    bool internalItemRemoved(const Object &content) override;
    bool mayAdd(const Object &content, ContainerErrorCode &why) const override;
    bool remove(Object &content, ContainerErrorCode &why) override;
    bool remove(ContainerIterator &where, ContainerErrorCode &why) override;
    void removeFromWorld() override;
    int getTypeId() const;

    bool isWorldCell() const;
    const PortalProperty *getPortalProperty() const { return m_portalProperty; }
    const char *getCellName() const { return m_cellName; }
    int getCellIndex() const { return m_cellIndex; }
    Object *getAppearanceObject() { return m_appearanceObject; }
    const Object *getAppearanceObject() const { return m_appearanceObject; }

    // movement through portals: segment, object + portal id, every cell a sphere touches, adjacency
    CellProperty *getDestinationCell(const Vector &from, const Vector &to, float &fraction, bool passableOnly = false) const;
    CellProperty *getDestinationCell(const Object *mover, int portalId) const;
    bool getDestinationCells(const Sphere &bounds, std::vector<CellProperty *> &cells) const;
    bool isAdjacentTo(const CellProperty *other) const;

    void addObject_w(Object &object);
    void *getFloor() { return m_floor; }
    const void *getFloor() const { return m_floor; }
    const Extent *getCollisionExtent() const;

    // the four render hook lists (add / remove / call per list)
    void addPreVisibilityTraversalRenderHookFunction(RenderHookFunction hook) const;
    void removePreVisibilityTraversalRenderHookFunction(RenderHookFunction hook) const;
    void callPreVisibilityTraversalRenderHookFunctions() const;
    void addEnterRenderHookFunction(RenderHookFunction hook) const;
    void removeEnterRenderHookFunction(RenderHookFunction hook) const;
    void callEnterRenderHookFunctions() const;
    void addPreDrawRenderHookFunction(RenderHookFunction hook) const;
    void removePreDrawRenderHookFunction(RenderHookFunction hook) const;
    void callPreDrawRenderHookFunctions() const;
    void addExitRenderHookFunction(RenderHookFunction hook) const;
    void removeExitRenderHookFunction(RenderHookFunction hook) const;
    void callExitRenderHookFunctions() const;

    // portals and access
    int getNumberOfPortalObjects() const;
    const PortalObjectEntry &getPortalObject(int index) const;
    bool getAccessAllowed() const;
    DPVS::Cell *getDpvsCell() const { return m_dpvsCell; }

    // environment (texture; fog and interior layout)
    void setEnvironmentTexture(const Texture *texture);
    const Texture *getEnvironmentTexture() const { return m_environmentTexture; }
    void setVisible(bool seen) const { m_visible = seen; }
    bool wasVisible() const { return m_visible; }
    bool isFogEnabled() const { return m_fogEnabled; }
    void setFogEnabled(bool on) { m_fogEnabled = on; }
    const PackedArgb &getFogColor() const { return m_fogColor; }
    void setFogColor(const PackedArgb &color) { m_fogColor = color; }
    float getFogDensity() const { return m_fogDensity; }
    void setFogDensity(float density) { m_fogDensity = density; }
    bool getAppliedInteriorLayout() const { return m_appliedInteriorLayout; }
    void setAppliedInteriorLayout() const { m_appliedInteriorLayout = true; }

    // used by PortalProperty / RenderWorld: initialize, attach, detach, portal of the first
    // portal object
    void initialize(const PortalProperty &building, int cellIndex, bool createAppearance);
    void attach(const PortalProperty &building, PortalList *portals);
    void detach(const PortalProperty &building);
    Portal *getPortal(int portalIndex);

private:
    friend class RenderWorld;               // RenderWorld::install / remove set the world cell's DPVS cell
    friend struct CellPropertyTestAccess;   // tests only: gives a cell a floor without a PortalProperty (Release layout offsets)

    using PortalObjectList = std::vector<PortalObjectEntry>;
    using RenderHookFunctionList = std::vector<RenderHookFunction>;

    // add, remove, call (the list is created on first use)
    static void addHookFunction(RenderHookFunctionList *&hooks, RenderHookFunction hook);
    static void removeHookFunction(RenderHookFunctionList *const &hooks, RenderHookFunction hook);
    static void callRenderHookFunctions(RenderHookFunctionList *const &hooks);

    const PortalProperty *m_portalProperty = nullptr;   // +0x20
    int m_cellIndex = -1;                               // +0x24 (0 for the world cell)
    mutable Object *m_appearanceObject = nullptr;       // +0x28
    PortalObjectList *m_portalObjectList = nullptr;     // +0x2c
    mutable bool m_visible = false;                     // +0x30
    void *m_floor = nullptr;                            // +0x34
    const char *m_cellName = nullptr;                   // +0x38
    DPVS::Cell *m_dpvsCell = nullptr;                   // +0x3c
    const Texture *m_environmentTexture = nullptr;      // +0x40
    bool m_fogEnabled = false;                          // +0x44
    PackedArgb m_fogColor;                              // +0x48
    float m_fogDensity = 0.0f;                          // +0x4c
    mutable bool m_appliedInteriorLayout = false;       // +0x50
    // +0x54 .. +0x60
    mutable RenderHookFunctionList *m_preVisibilityTraversalRenderHookFunctionList = nullptr;
    mutable RenderHookFunctionList *m_enterRenderHookFunctionList = nullptr;
    mutable RenderHookFunctionList *m_preDrawRenderHookFunctionList = nullptr;
    mutable RenderHookFunctionList *m_exitRenderHookFunctionList = nullptr;
};

#endif
