// RenderWorldCamera.cpp -- see RenderWorldCamera.h for the layout.
#include "RenderWorldCamera.h"
#include "CameraExternals.h"

#include "CellProperty.h"

#include <new>

// The compiler-generated member initialisation of the original: Camera, three zeroed array pointers, vtable,
// then CellProperty::addPortalCrossingNotification(this).
RenderWorldCamera::RenderWorldCamera() : Camera(), m_padding1f4(0), m_hideBegin(nullptr), m_hideEnd(nullptr), m_hideCapacity(nullptr)
{
    CellProperty::addPortalCrossingNotification(*this);
}

// Every watcher in the array is destroyed (virtual destructor call with flag 0), the array storage is
// released and Camera::~Camera runs.  The original frees small arrays (<= 0x80 bytes) to the STLport node allocator; the allocator
// is not observable.
RenderWorldCamera::~RenderWorldCamera()
{
    for (ObjectWatcher *w = m_hideBegin; w != m_hideEnd; ++w)
        w->~ObjectWatcher();
    ::operator delete(m_hideBegin);
}

// also reached through the GameCamera vtable thunk: hide every watched object that is still alive, then draw the scene.
void RenderWorldCamera::drawScene() const
{
    for (const ObjectWatcher *w = m_hideBegin; w != m_hideEnd; ++w)
    {
        Object *object = w->getPointer();                         // *(watcher + 4)
        if (object)
            CameraExternals::hooks().renderWorldHideObject(object);
    }
    CameraExternals::hooks().renderWorldDrawScene(const_cast<RenderWorldCamera *>(this));
}

// A watcher for the object is built on the stack; when the array is full it grows to size + max(size, 1) elements: the old
// elements are copy-constructed into the new storage, the new element is constructed after them, the old elements are
// destroyed and the old storage released.  A null object adds nothing.
void RenderWorldCamera::addObjectToHide(const Object *object)
{
    if (!object)
        return;

    ObjectWatcher temporary(const_cast<Object *>(object));
    if (m_hideEnd == m_hideCapacity)
    {
        const size_t size = static_cast<size_t>(m_hideEnd - m_hideBegin);
        const size_t capacity = size + (size != 0 ? size : 1);
        ObjectWatcher *storage = static_cast<ObjectWatcher *>(::operator new(capacity * sizeof(ObjectWatcher)));
        ObjectWatcher *end = storage;
        for (ObjectWatcher *w = m_hideBegin; w != m_hideEnd; ++w, ++end)
            new (end) ObjectWatcher(*w);
        new (end) ObjectWatcher(temporary);
        ++end;
        for (ObjectWatcher *w = m_hideBegin; w != m_hideEnd; ++w)
            w->~ObjectWatcher();
        ::operator delete(m_hideBegin);
        m_hideBegin = storage;
        m_hideEnd = end;
        m_hideCapacity = storage + capacity;
    }
    else
    {
        new (m_hideEnd) ObjectWatcher(temporary);
        ++m_hideEnd;
    }
}

// destroys every watcher and empties the array (the storage is kept).
void RenderWorldCamera::clearObjectsToHide()
{
    for (ObjectWatcher *w = m_hideBegin; w != m_hideEnd; ++w)
        w->~ObjectWatcher();
    m_hideEnd = m_hideBegin;
}

// The list becomes the object alone (a NULL object leaves it empty).
void RenderWorldCamera::setObjectToHide(const Object *object)
{
    clearObjectsToHide();
    if (object)
        addObjectToHide(object);
}
