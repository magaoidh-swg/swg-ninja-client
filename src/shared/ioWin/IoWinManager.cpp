// IoWinManager.cpp -- see IoWinManager.h for the retained retail quirks.
#include "IoWinManager.h"

#include "ExitChain.h"
#include "IoWin.h"
#include "IoWinOsHooks.h"
#include "MemoryBlockManager.h"

#include <cstring>

namespace
{
    // Per-joystick last values used to drop near-identical motion events (axes, sliders): 3 joysticks x 10.
    const int s_numJoysticks = 3;
    const int s_numJoystickAxes = 10;
    const int s_numJoystickSliders = 10;
    float s_lastJoystickAxis[3][10];
    float s_lastJoystickSlider[3][10];
    const float s_joystickAxisIdenticalThreshold = 0.1f;     // constant
    const float s_joystickSliderIdenticalThreshold = 0.1f;   // same constant
    const float s_defaultInactivityTimeSeconds = 900.0f;     // constant, loaded by the static initialiser

    bool s_discardIdenticalJoystickMotionEvents = false;
    IoWinManager::InactivityCallback s_inactivityCallback = nullptr;
    float s_inactivityExpireTime = s_defaultInactivityTimeSeconds;
    float s_inactivityTime = 0.0f;
    bool s_isInactive = true;

    void triggerInactive(bool inactive)
    {
        if (s_isInactive != inactive)
        {
            if (s_inactivityCallback)
                (*s_inactivityCallback)(inactive);
            s_isInactive = inactive;
        }
    }
}

bool                              IoWinManager::installed = false;
bool                              IoWinManager::discardInput = false;
IoWin                            *IoWinManager::top = nullptr;
IoWin                            *IoWinManager::captured = nullptr;
IoEvent                          *IoWinManager::firstEvent = nullptr;
IoEvent                          *IoWinManager::lastEvent = nullptr;
MemoryBlockManager               *IoWinManager::eventBlockManager = nullptr;
IoWinManager::IMEFunctionPointer  IoWinManager::imeFunction = nullptr;

// event types that count as user activity (reset the inactivity timer): 7..12 and 14..16.
bool IoWinManager::isActivityEvent(IoEventType eventType)
{
    switch (eventType)
    {
    case IOET_KeyDown:
    case IOET_KeyUp:
    case IOET_JoystickMove:
    case IOET_JoystickButtonDown:
    case IOET_JoystickButtonUp:
    case IOET_JoystickPovHat:
    case IOET_MouseMove:
    case IOET_MouseButtonDown:
    case IOET_MouseButtonUp:
        return true;
    default:
        return false;
    }
}

void IoWinManager::install()
{
    top = nullptr;
    captured = nullptr;
    ExitChain::add(IoWinManager::remove, "IoWinManager::remove", 0, false);
    eventBlockManager = new MemoryBlockManager("IoWinManager eventBlockManager", true, static_cast<int>(sizeof(IoEvent)), 0, 0, 0);
    installed = true;
    IoWinOsHooks::setQueueCharacterHookFunction(&IoWinManager::queueCharacter);
    IoWinOsHooks::setSetSystemMouseCursorPositionHookFunction(&IoWinManager::queueSetSystemMouseCursorPosition);
    std::memset(s_lastJoystickSlider, 0, sizeof(s_lastJoystickSlider));
    std::memset(s_lastJoystickAxis, 0, sizeof(s_lastJoystickAxis));
}

// ExitChain callback
void IoWinManager::remove()
{
    IoWinOsHooks::setQueueCharacterHookFunction(nullptr);
    IoWinOsHooks::setSetSystemMouseCursorPositionHookFunction(nullptr);
    installed = false;
    while (top)
    {
        IoEvent *event = newEvent(IOET_WindowKill, 0, 0, 0.0f);
        const IoResult result = top->processEvent(event);
        deleteEvent(event);
        if (isKill(result))
        {
            IoWin *currentTop = top;
            close(currentTop, false);
            delete currentTop;
        }
        else
            close(top, true);
    }
    if (eventBlockManager)
    {
        delete eventBlockManager;   // dtor + operator delete
        // the original leaves the pointer dangling (is not cleared); clearing it is unobservable
        eventBlockManager = nullptr;
    }
    registerInactivityCallback(nullptr, 0.0f);
}

void IoWinManager::processEvents(float elapsedTime)
{
    enqueueEvent(IOET_Update, 0, 0, elapsedTime);

    // detach the queued events behind a fresh Prepare event
    IoEvent *event = newEvent(IOET_Prepare, 0, 0, 0.0f);
    event->next = firstEvent;
    IoEvent *queue = event;
    firstEvent = nullptr;
    lastEvent = nullptr;

    if (!s_isInactive)
    {
        // fld time; fadd elapsed; fst time; fcomp expire -- the comparison uses the UNROUNDED x87 sum (53 bit), not the stored float
        const double sum = static_cast<double>(s_inactivityTime) + static_cast<double>(elapsedTime);
        s_inactivityTime = static_cast<float>(sum);
        if (static_cast<double>(s_inactivityExpireTime) <= sum)
            triggerInactive(true);
    }

    while (queue)
    {
        event = queue;
        queue = queue->next;
        event->next = nullptr;

        if (isActivityEvent(event->type))
        {
            triggerInactive(false);
            s_inactivityTime = 0.0f;
        }

        if (discardInput)
        {
            const IoEventType type = event->type;
            if (type == IOET_Character || type == IOET_KeyDown || type == IOET_KeyUp || type == IOET_JoystickMove ||
                type == IOET_JoystickButtonDown || type == IOET_JoystickButtonUp || type == IOET_JoystickPovHat ||
                type == IOET_JoystickSlider || type == IOET_MouseMove || type == IOET_MouseButtonDown ||
                type == IOET_MouseButtonUp || type == IOET_IMEComposition || type == IOET_IMEChangeCandidate ||
                type == IOET_IMECloseCandidate || type == IOET_IMEEndComposition)
            {
                deleteEvent(event);
                continue;
            }
        }

        if (event->type == IOET_KeyDown && imeFunction)
        {
            if (imeFunction(event->arg2))
                return;     // retail quirk: leaks the event and the rest of the queue, discardInput stays set
        }

        if (captured)
            captured->processEvent(event);   // result ignored in the retail build

        IoResult result = IOR_Pass;
        IoWin *next = nullptr;
        for (IoWin *w = top; w && isPass(result); w = next)
        {
            next = w->ioNext;
            result = w->processEvent(event);
            if (isKill(result))
            {
                close(w, false);
                delete w;
            }
        }
        deleteEvent(event);
    }
    discardInput = false;
}

void IoWinManager::draw()
{
    if (top)
        top->draw();
}

void IoWinManager::open(IoWin *window)
{
    if (!window)
        return;
    window->ioNext = top;
    top = window;
    IoEvent *event = newEvent(IOET_WindowOpen, 0, 0, 0.0f);
    const IoResult result = top->processEvent(event);
    deleteEvent(event);
    if (isKill(result))
    {
        close(top, false);
        // retail quirk (see header): `top` is re-read after the close, so the window underneath is deleted
        delete top;
    }
}

void IoWinManager::close(IoWin *window)
{
    close(window, true);
}

void IoWinManager::close(IoWin *window, bool allowDelete)
{
    if (!window)
        return;
    IoWin *back = nullptr;
    IoWin *front = top;
    for (; front && front != window; back = front, front = front->ioNext)
        ;
    if (front != window)
        return;   // not on the stack (DEBUG_FATAL in debug builds)
    if (back)
        back->ioNext = window->ioNext;
    else
        top = window->ioNext;

    IoEvent *event = newEvent(IOET_WindowClose, 0, 0, 0.0f);
    const IoResult result = window->processEvent(event);
    deleteEvent(event);
    if (allowDelete && isKill(result))
        delete window;
}

IoEvent *IoWinManager::newEvent(IoEventType eventType, int arg1, int arg2, float arg3)
{
    IoEvent *event = static_cast<IoEvent *>(eventBlockManager->allocate(false));
    event->type = eventType;
    event->arg1 = arg1;
    event->arg2 = arg2;
    event->next = nullptr;
    event->arg3 = arg3;
    return event;
}

void IoWinManager::deleteEvent(IoEvent *event)
{
    eventBlockManager->free(event);
}

// The window bounds arg3 -/+ 0.1f are x87 expressions (fld arg3; fsub/fadd 0.1f; fcomp last) compared without rounding to float.
void IoWinManager::enqueueEvent(IoEventType eventType, int arg1, int arg2, float arg3)
{
    const double value = static_cast<double>(arg3);
    if (eventType == IOET_JoystickMove)
    {
        if (arg1 >= 0 && arg1 < s_numJoysticks && arg2 >= 0 && arg2 < s_numJoystickAxes)
        {
            const double last = static_cast<double>(s_lastJoystickAxis[arg1][arg2]);
            if (s_discardIdenticalJoystickMotionEvents && value - static_cast<double>(s_joystickAxisIdenticalThreshold) < last &&
                last < value + static_cast<double>(s_joystickAxisIdenticalThreshold))
                return;
            s_lastJoystickAxis[arg1][arg2] = arg3;
        }
    }
    else if (eventType == IOET_JoystickSlider)
    {
        if (arg1 >= 0 && arg1 < s_numJoysticks && arg2 >= 0 && arg2 < s_numJoystickSliders)
        {
            const double last = static_cast<double>(s_lastJoystickSlider[arg1][arg2]);
            if (s_discardIdenticalJoystickMotionEvents && value - static_cast<double>(s_joystickSliderIdenticalThreshold) < last &&
                last < value + static_cast<double>(s_joystickSliderIdenticalThreshold))
                return;
            s_lastJoystickSlider[arg1][arg2] = arg3;
        }
    }

    IoEvent *event = newEvent(eventType, arg1, arg2, arg3);
    if (firstEvent)
        lastEvent->next = event;
    else
        firstEvent = event;
    lastEvent = event;
}

void IoWinManager::setDiscardIdenticalJoystickMotionEvents(bool b) { s_discardIdenticalJoystickMotionEvents = b; }
bool IoWinManager::isDiscardIdenticalJoystickMotionEvents() { return s_discardIdenticalJoystickMotionEvents; }

void IoWinManager::registerIMEFunction(IMEFunctionPointer function) { imeFunction = function; }

void IoWinManager::registerInactivityCallback(InactivityCallback callback, float timeInSeconds)
{
    if (s_inactivityCallback != callback)
    {
        if (0.0f < timeInSeconds)
            s_inactivityExpireTime = timeInSeconds;
        s_inactivityTime = 0.0f;
        s_inactivityCallback = callback;
    }
}

bool IoWinManager::isInactive() { return s_isInactive; }
