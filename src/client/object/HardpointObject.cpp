// see HardpointObject.h
// HardpointObject.cpp -- HardpointObject.
#include "HardpointObject.h"

#include "Appearance.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "Transform.h"

#include <cstring>
#include <new>

namespace
{
    MemoryBlockManager *s_memoryBlockManager = nullptr;
}

void *HardpointObject::operator new(size_t size)
{
    return s_memoryBlockManager ? s_memoryBlockManager->allocate(false) : ::operator new(size);
}

void HardpointObject::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
    else
        ::operator delete(pointer);
}

void HardpointObject::install()
{
    s_memoryBlockManager = new MemoryBlockManager("HardpointObject memoryBlockManager", true, static_cast<int>(sizeof(HardpointObject)), 0, 0, 0);
    ExitChain::add(remove, "HardpointObject::remove", 0, false);
}

void HardpointObject::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

HardpointObject::HardpointObject()
: Object(),
  m_hardpointName()
{
}

HardpointObject::HardpointObject(const CrcString &hardpointName)
: Object(),
  m_hardpointName(hardpointName)   // PersistentCrcString::PersistentCrcString(CrcString const &)
{
}

HardpointObject::~HardpointObject()
{
}

float HardpointObject::alter(float elapsedTime)
{
    snapToPosition();
    return Object::alter(elapsedTime);
}

void HardpointObject::snapToPosition()
{
    if (m_hardpointName.isEmpty())                  // vtable slot 1 (getString) != NULL, then first character != 0
        return;
    Object *const parent = getAttachedTo();         // +0x34
    if (!parent)
        return;
    Appearance *const parentAppearance = parent->getAppearance();   // +0x28
    if (!parentAppearance || !parentAppearance->isLoaded())
        return;

    Transform hardpointTransform(Transform::IF_none);
    if (!parentAppearance->findHardpoint(m_hardpointName, hardpointTransform))
        return;

    // !(memcmp of 12 dwords == 0)
    if (std::memcmp(&hardpointTransform, &getTransform_o2p(), sizeof(Transform)) != 0)
        setTransform_o2p(hardpointTransform);      // positionAndRotationChanged(false, old position) via vtable slot 22
}

void HardpointObject::setHardpointName(const CrcString &hardpointName)
{
    m_hardpointName.set(hardpointName);
}
