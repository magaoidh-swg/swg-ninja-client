// Callback.h / CallbackReceiver -- reference-counted change-notification list.
#ifndef SWG_UTILITY_SERVICES_CALLBACK_H
#define SWG_UTILITY_SERVICES_CALLBACK_H

#include <cstddef>
#include <vector>

class MemoryBlockManager;

class CallbackReceiver
{
public:
    virtual void performCallback() = 0;   // vtable slot 0 (calls (**vtable)(receiver))

protected:
    CallbackReceiver() {}
    virtual ~CallbackReceiver() {}
};

class Callback
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static MemoryBlockManager *getMemoryBlockManager();

    static void *operator new(size_t size);
    static void *operator new(size_t size, void *where);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *where);

    Callback();

    void attachReceiver(CallbackReceiver &receiver);
    void detachReceiver(CallbackReceiver &receiver);
    void performCallback();

    void fetch();
    void release();

    int  getReferenceCount() const { return m_referenceCount; }
    int  getNumberOfReceivers() const { return static_cast<int>(m_receivers.size()); }

private:
    ~Callback();
    Callback(const Callback &);
    Callback &operator=(const Callback &);

    int                              m_referenceCount;     // +0
    std::vector<CallbackReceiver *>  m_receivers;          // +4
    bool                             m_inPerformCallback;  // +0x10
};

#if (defined(_M_IX86) || defined(__i386__)) && (!defined(_ITERATOR_DEBUG_LEVEL) || _ITERATOR_DEBUG_LEVEL == 0)
// MSVC (2015+) std::vector is three pointers, the same footprint as the STLport vector of the original.  (Debug builds add the
// iterator-debugging proxy pointer to every container, so the layout check only applies without it.)
static_assert(sizeof(Callback) == 0x14, "Callback is 0x14 bytes (MemoryBlockManager element size)");
#endif

#endif
