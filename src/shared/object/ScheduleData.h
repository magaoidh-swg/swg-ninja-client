// ScheduleData.h -- the per-object block the AlterScheduler hangs off Object+0x98.  Only the data block itself is reconstructed here (the
// scheduler algorithms are not part of the sharedObject core package).
//
#ifndef SWG_SHARED_OBJECT_SCHEDULEDATA_H
#define SWG_SHARED_OBJECT_SCHEDULEDATA_H

#include <cstddef>
#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MemoryBlockManager;
class Object;

class ScheduleData
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    explicit ScheduleData(uint64_t initialMostRecentAlterTime);

    uint64_t m_mostRecentAlterTime;       // +0x00
    Object *m_nextAlterNextFrame;         // +0x08
    Object *m_previousAlterNextFrame;     // +0x0c
    Object *m_nextAlterNow;               // +0x10
    Object *m_previousAlterNow;           // +0x14
    Object *m_nextConclude;               // +0x18
    Object *m_previousConclude;           // +0x1c
    void *m_scheduleTimeMapIterator;      // +0x20
    int m_alterSchedulePhase;             // +0x24
};

SWG_ORIGINAL_LAYOUT(sizeof(ScheduleData) == 0x28, "ScheduleData is 0x28 bytes (block manager element size)");

#endif
