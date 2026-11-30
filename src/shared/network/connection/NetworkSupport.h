// NetworkSupport.h -- the small services sharedNetwork needs from neighbouring libraries, kept behind one header.
//
#ifndef SWG_NETWORK_CONNECTION_NETWORKSUPPORT_H
#define SWG_NETWORK_CONNECTION_NETWORKSUPPORT_H

#include <mutex>
#include <string>

namespace SharedNetworkSupport
{
    // sharedSynchronization::RecursiveMutex (a Win32 CRITICAL_SECTION in the original).
    class RecursiveMutex
    {
    public:
        void enter() { m_mutex.lock(); }
        void leave() { m_mutex.unlock(); }
    private:
        std::recursive_mutex m_mutex;
    };

    // sharedSynchronization::Guard
    class Guard
    {
    public:
        explicit Guard(RecursiveMutex &mutex) : m_mutex(mutex) { m_mutex.enter(); }
        ~Guard() { m_mutex.leave(); }
    private:
        Guard(const Guard &);
        Guard &operator=(const Guard &);
        RecursiveMutex &m_mutex;
    };

    // LOG(channel, (fmt, ...)).  The sink receives the channel and the formatted text; the default sink writes
    // "[channel] text" through Log::write.  Tests install their own sink to capture what the original would log.
    typedef void (*LogSink)(const char *channel, const char *text);
    void setLogSink(LogSink sink);                      // nullptr restores the default
    void logf(const std::string &channel, const char *format, ...);

    // UNIMPLEMENTED(what): logs once per distinct text on the channel "UNIMPLEMENTED" (work the reconstruction has not done).  Nothing in this
    // library calls it at present.
    void unimplementedOnce(const char *what);

    // sharedLog's LogManager::update (called first thing in NetworkHandler::dispatch): this library does not call the log manager directly, so
    // this is a hook that does nothing unless a test or the host installs one.
    typedef void (*LogManagerUpdateHook)();
    void setLogManagerUpdateHook(LogManagerUpdateHook hook);
    void logManagerUpdate();

    // `static const T x = ConfigSharedNetwork::getX();` function-local statics of the original: evaluated on first use and then cached for the
    // life of the process.  This wrapper keeps exactly that behaviour but can be reset so tests can run several configurations in one process.
    class LazyConfigValueBase
    {
    public:
        LazyConfigValueBase();
        virtual ~LazyConfigValueBase();
        virtual void reset() = 0;
        static void resetAll();
    private:
        LazyConfigValueBase(const LazyConfigValueBase &);
        LazyConfigValueBase &operator=(const LazyConfigValueBase &);
    };

    template <class T>
    class LazyConfigValue : public LazyConfigValueBase
    {
    public:
        typedef T (*Getter)();
        explicit LazyConfigValue(Getter getter) : m_getter(getter), m_initialized(false), m_value() {}
        T get()
        {
            if (!m_initialized)
            {
                m_value = m_getter();
                m_initialized = true;
            }
            return m_value;
        }
        virtual void reset() { m_initialized = false; }
    private:
        Getter m_getter;
        bool m_initialized;
        T m_value;
    };

    // DebugFlags::registerFlag / unregisterFlag.  The flags are only toggled by tools, so a flat registry suffices.
    void registerDebugFlag(bool *flag, const char *section, const char *name);
    void unregisterDebugFlag(bool *flag);
    bool *findDebugFlag(const char *section, const char *name);   // test / tooling access
}

#endif
