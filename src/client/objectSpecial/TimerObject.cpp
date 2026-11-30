// TimerObject.cpp -- see TimerObject.h.
#include "TimerObject.h"

#include "AlterResult.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
}

void TimerObject::install()
{
    s_memoryBlockManager = new MemoryBlockManager("TimerObject memoryBlockManager", true, memoryBlockElementSize<TimerObject>(0xb0), 0, 0, 0);
    ExitChain::add(&TimerObject::remove, "TimerObject::remove", 0, false);
}

void TimerObject::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool TimerObject::isInstalled() { return s_memoryBlockManager != nullptr; }

void *TimerObject::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("TimerObject::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void *TimerObject::operator new(size_t, void *place) { return place; }

void TimerObject::operator delete(void *pointer)
{
    if (pointer)
        s_memoryBlockManager->free(pointer);
}

void TimerObject::operator delete(void *, void *) {}

TimerObject::TimerObject(float expireTime, bool ignoreFirstAlter)
: Object(), m_ignoreFirstAlter(ignoreFirstAlter), m_expireTime(expireTime), m_time(0.0f)
{
}

TimerObject::~TimerObject() {}

float TimerObject::alter(float elapsedTime)
{
    // the first alter after construction only is skipped when asked for (alter again next frame: 0.0)
    if (m_ignoreFirstAlter)
    {
        m_ignoreFirstAlter = false;
        return 0.0f;
    }

    // Timer::updateZero inlined: the timer is reset to zero when it expires
    m_time = elapsedTime + m_time;
    if (m_expireTime <= m_time)
    {
        m_time = 0.0f;
        return AlterResult::cms_kill;
    }

    float result = 0.0f;
    AlterResult::incorporateAlterResult(result, Object::alter(elapsedTime));
    return result;
}
