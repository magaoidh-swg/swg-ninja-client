// AppearanceTemplate.h -- the shared, reference counted description of an Appearance (extents, hardpoints, floor name); loaded from "APPR" IFF.
//
#ifndef SWG_SHARED_OBJECT_APPEARANCETEMPLATE_H
#define SWG_SHARED_OBJECT_APPEARANCETEMPLATE_H

#include <cstdint>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Appearance;
class CrcLowerString;
class CrcString;
class DebugShapeRenderer;
class Extent;
class FloorMesh;
class Hardpoint;
class Iff;

class AppearanceTemplate
{
public:
    static void install();
    static AppearanceTemplate *create(const char *newName, Iff *iff);
    // last "AppearanceTemplate: <name>" text written by the constructor (static buffer, 0x208 bytes)
    static const char *getLastCreatedDebugText();

public:
    explicit AppearanceTemplate(const char *newName);
    virtual ~AppearanceTemplate();                                           // slot 0
    virtual Appearance *createAppearance() const;
    virtual void drawDebugShapes(DebugShapeRenderer *renderer) const;
    virtual void preloadAssets() const;
    virtual void preloadAssetsLight() const;
    virtual void garbageCollect() const;

    const CrcLowerString &getCrcName() const { return *m_crcName; }
    const char *getName() const;
    const Extent *getExtent() const { return m_extent; }
    void setExtent(const Extent *newExtent);
    const Extent *getCollisionExtent() const { return m_collisionExtent; }
    void setCollisionExtent(const Extent *newExtent);
    int getHardpointCount() const;
    int getHardpointIndex(const CrcString &hardpointName, bool optional = false) const;
    const Hardpoint &getHardpoint(int index) const;
    const char *getFloorName() const { return m_floorName; }
    int getReferenceCount() const { return m_referenceCount; }
    int incrementReference() const { return ++m_referenceCount; }            // null checked there
    int decrementReference() const { return --m_referenceCount; }

    void load(Iff &iff);

protected:
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void loadExtents(Iff &iff);
    void loadCollisionExtents(Iff &iff);
    void loadHardpoints(Iff &iff);
    bool loadFloors(Iff &iff);

private:
    struct PreloadManager;   // 4 bytes: the fetched floor mesh (ctor / release)
    typedef std::vector<Hardpoint *> HardpointList;

    AppearanceTemplate();
    AppearanceTemplate(const AppearanceTemplate &);
    AppearanceTemplate &operator=(const AppearanceTemplate &);

    mutable int m_referenceCount;          // +4
    CrcLowerString *const m_crcName;       // +8
    const Extent *m_extent;                // +0xc
    const Extent *m_collisionExtent;       // +0x10
    HardpointList *m_hardpoints;           // +0x14
    char *m_floorName;                     // +0x18
    mutable PreloadManager *m_preloadManager;   // +0x1c
};

SWG_ORIGINAL_LAYOUT(sizeof(AppearanceTemplate) == 0x20, "AppearanceTemplate is 0x20 bytes (allocation size)");

#endif
