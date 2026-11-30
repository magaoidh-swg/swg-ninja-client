// TimerObject.h -- an Object that kills itself after a fixed time.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_TIMEROBJECT_H
#define SWG_CLIENT_OBJECTSPECIAL_TIMEROBJECT_H

#include "Object.h"

class TimerObject : public Object
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    explicit TimerObject(float expireTime, bool ignoreFirstAlter = false);
    virtual ~TimerObject();

    virtual float alter(float elapsedTime);

    float getTime() const { return m_time; }
    float getExpireTime() const { return m_expireTime; }

private:
    TimerObject();
    TimerObject(const TimerObject &);
    TimerObject &operator=(const TimerObject &);

    bool  m_ignoreFirstAlter;   // +0xa0
    float m_expireTime;         // +0xa4
    float m_time;               // +0xa8
};

#if defined(_M_IX86)
static_assert(sizeof(TimerObject) == 0xac, "TimerObject: Object + bool + 2 floats (the allocator element size is 0xb0)");
#endif

#endif
