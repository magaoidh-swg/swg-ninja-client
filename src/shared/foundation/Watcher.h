// Watcher.h -- auto-nulling object watchers.
#ifndef SWG_FOUNDATION_WATCHER_H
#define SWG_FOUNDATION_WATCHER_H

#include <vector>

class BaseWatcher
{
public:
    BaseWatcher() : m_target(nullptr) {}
    virtual ~BaseWatcher() {}
    void *getTargetRaw() const { return m_target; }

    // the list nulls this directly (original: `*(watcher+4) = 0`)
    void clearTarget() { m_target = nullptr; }
protected:
    void *m_target;
private:
    BaseWatcher(const BaseWatcher &);
    BaseWatcher &operator=(const BaseWatcher &);
};

class WatchedByList
{
public:
    static void install();
    static void remove();      // frees the vector pool
    static int  getPooledVectorCount();

    WatchedByList();
    ~WatchedByList();

    void add(BaseWatcher &watcher);
    void remove(BaseWatcher &watcher);
    void clear();                         // null every watcher, keep the vector
    int  getCount() const;
    BaseWatcher *getWatcherForTesting(int index) const;   // list order inspection (diagnostics / differential tests)

private:
    WatchedByList(const WatchedByList &);
    WatchedByList &operator=(const WatchedByList &);

    typedef std::vector<BaseWatcher *> List;
    List *m_list;
};

// T must provide: WatchedByList &getWatchedByList() const  (Object::getWatchedByList at Object+0x84 in the original).
template <class T>
class Watcher : public BaseWatcher
{
public:
    Watcher() {}
    explicit Watcher(T *target) { reset(target); }
    Watcher(const Watcher &rhs) : BaseWatcher() { reset(rhs.getPointer()); }
    virtual ~Watcher() { reset(nullptr); }

    Watcher &operator=(const Watcher &rhs) { reset(rhs.getPointer()); return *this; }
    Watcher &operator=(T *target) { reset(target); return *this; }

    T *getPointer() const { return static_cast<T *>(m_target); }
    T *operator->() const { return getPointer(); }
    T &operator*() const { return *getPointer(); }
    bool operator==(const Watcher &rhs) const { return m_target == rhs.m_target; }
    bool operator!=(const Watcher &rhs) const { return m_target != rhs.m_target; }

private:
    void reset(T *target)
    {
        if (m_target == target)
            return;
        if (m_target)
            static_cast<T *>(m_target)->getWatchedByList().remove(*this);
        m_target = target;
        if (m_target)
            target->getWatchedByList().add(*this);
    }
};

template <class T>
class ConstWatcher : public BaseWatcher
{
public:
    ConstWatcher() {}
    explicit ConstWatcher(const T *target) { reset(target); }
    ConstWatcher(const ConstWatcher &rhs) : BaseWatcher() { reset(rhs.getPointer()); }
    virtual ~ConstWatcher() { reset(nullptr); }

    ConstWatcher &operator=(const ConstWatcher &rhs) { reset(rhs.getPointer()); return *this; }
    ConstWatcher &operator=(const T *target) { reset(target); return *this; }

    const T *getPointer() const { return static_cast<const T *>(m_target); }
    const T *operator->() const { return getPointer(); }
    const T &operator*() const { return *getPointer(); }

private:
    void reset(const T *target)
    {
        if (m_target == target)
            return;
        if (m_target)
            static_cast<const T *>(m_target)->getWatchedByList().remove(*this);
        m_target = const_cast<T *>(target);
        if (m_target)
            target->getWatchedByList().add(*this);
    }
};

#endif
