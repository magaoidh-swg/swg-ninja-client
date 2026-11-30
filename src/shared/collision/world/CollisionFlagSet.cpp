// CollisionFlagSet.cpp -- see CollisionFlagSet.h.
#include "CollisionFlagSet.h"

#include "SharedObjectTemplate.h"

CollisionFlagSet::CollisionFlagSet()
    : m_materialFlags(0), m_materialPassFlags(0), m_materialBlockFlags(0), m_actionFlags(0), m_actionPassFlags(0), m_actionBlockFlags(0)
{
}

CollisionFlagSet::CollisionFlagSet(unsigned materialFlags, unsigned materialPassFlags, unsigned materialBlockFlags,
                                   unsigned actionFlags, unsigned actionPassFlags, unsigned actionBlockFlags)
    : m_materialFlags(materialFlags), m_materialPassFlags(materialPassFlags), m_materialBlockFlags(materialBlockFlags),
      m_actionFlags(actionFlags), m_actionPassFlags(actionPassFlags), m_actionBlockFlags(actionBlockFlags)
{
}

// the template getters in the order of the recovered layout
void CollisionFlagSet::initialize(const SharedObjectTemplate &objectTemplate)
{
    m_materialFlags = static_cast<unsigned>(objectTemplate.getCollisionMaterialFlags());
    m_materialPassFlags = static_cast<unsigned>(objectTemplate.getCollisionMaterialPassFlags());
    m_materialBlockFlags = static_cast<unsigned>(objectTemplate.getCollisionMaterialBlockFlags());
    m_actionFlags = static_cast<unsigned>(objectTemplate.getCollisionActionFlags());
    m_actionPassFlags = static_cast<unsigned>(objectTemplate.getCollisionActionPassFlags());
    m_actionBlockFlags = static_cast<unsigned>(objectTemplate.getCollisionActionBlockFlags());
}

bool CollisionFlagSet::passesMaterial(const CollisionFlagSet &other) const
{
    if ((m_materialFlags & other.m_materialBlockFlags) != 0 && (other.m_materialFlags & m_materialPassFlags) == 0)
        return false;
    return true;
}

// the field at +0xc of the third argument is the actor's action mask; the tests mix this set's pass mask with the other set's material mask exactly as the original does
bool CollisionFlagSet::passesAction(unsigned char action, const CollisionFlagSet &other, const CollisionFlagSet &actor) const
{
    const unsigned bit = 1u << (action & 0x1f);
    if ((actor.m_actionFlags & bit) != 0 && ((other.m_actionBlockFlags & bit) == 0 || (other.m_materialFlags & m_actionPassFlags) != 0))
        return true;
    return false;
}

bool CollisionFlagSet::hasAction(unsigned char action, const CollisionFlagSet &flags)
{
    return (flags.m_actionFlags & (1u << (action & 0x1f))) != 0;
}
