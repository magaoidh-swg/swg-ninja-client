// ScheduleData.cpp -- see ScheduleData.h.
#include "ScheduleData.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
}

void ScheduleData::install()
{
    s_memoryBlockManager = new MemoryBlockManager("ScheduleData memoryBlockManager", true, memoryBlockElementSize<ScheduleData>(0x28), 0, 0, 0);
    ExitChain::add(&ScheduleData::remove, "ScheduleData::remove", 0, false);
}

void ScheduleData::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool ScheduleData::isInstalled()
{
    return s_memoryBlockManager != nullptr;
}

void *ScheduleData::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("ScheduleData::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void *ScheduleData::operator new(size_t, void *place)
{
    return place;
}

void ScheduleData::operator delete(void *pointer)
{
    if (pointer)
        s_memoryBlockManager->free(pointer);
}

void ScheduleData::operator delete(void *, void *) {}

ScheduleData::ScheduleData(uint64_t initialMostRecentAlterTime)
: m_mostRecentAlterTime(initialMostRecentAlterTime),
  m_nextAlterNextFrame(nullptr),
  m_previousAlterNextFrame(nullptr),
  m_nextAlterNow(nullptr),
  m_previousAlterNow(nullptr),
  m_nextConclude(nullptr),
  m_previousConclude(nullptr),
  m_scheduleTimeMapIterator(nullptr),
  m_alterSchedulePhase(0)
{
}
