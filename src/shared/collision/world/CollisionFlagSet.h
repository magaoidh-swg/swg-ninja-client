// CollisionFlagSet.h -- the six collision masks a SharedObjectTemplate gives an object: which materials it is made of, which materials and which
// actions it lets pass and which it blocks.  Embedded in CollisionProperty at +0x84.
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONFLAGSET_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONFLAGSET_H
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SharedObjectTemplate;

class CollisionFlagSet
{
public:
    CollisionFlagSet();
    CollisionFlagSet(unsigned materialFlags, unsigned materialPassFlags, unsigned materialBlockFlags,
                     unsigned actionFlags, unsigned actionPassFlags, unsigned actionBlockFlags);
    void initialize(const SharedObjectTemplate &objectTemplate);

    // false when this object's materials hit a material the other object blocks and the other object's materials are not let through by this one
    bool passesMaterial(const CollisionFlagSet &other) const;
    // member of the second flag set, `action` is a bit index
    bool passesAction(unsigned char action, const CollisionFlagSet &other, const CollisionFlagSet &actor) const;
    static bool hasAction(unsigned char action, const CollisionFlagSet &flags);
    bool blocksAction(unsigned actionMask) const { return (m_actionBlockFlags & actionMask) != 0; }
    bool blocksMaterial(unsigned materialMask) const { return (m_materialBlockFlags & materialMask) != 0; }
    bool hasMaterial(unsigned materialMask) const { return (m_materialFlags & materialMask) != 0; }

    unsigned getMaterialFlags() const { return m_materialFlags; }
    unsigned getMaterialPassFlags() const { return m_materialPassFlags; }
    unsigned getMaterialBlockFlags() const { return m_materialBlockFlags; }
    unsigned getActionFlags() const { return m_actionFlags; }
    unsigned getActionPassFlags() const { return m_actionPassFlags; }
    unsigned getActionBlockFlags() const { return m_actionBlockFlags; }

private:
    unsigned m_materialFlags;
    unsigned m_materialPassFlags;
    unsigned m_materialBlockFlags;
    unsigned m_actionFlags;
    unsigned m_actionPassFlags;
    unsigned m_actionBlockFlags;
};

SWG_ORIGINAL_LAYOUT(sizeof(CollisionFlagSet) == 0x18, "CollisionFlagSet is six words");

#endif
