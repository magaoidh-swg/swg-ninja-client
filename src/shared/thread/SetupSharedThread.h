// SetupSharedThread.h -- sharedThread start-up: install, remove.
#ifndef SWG_SHARED_THREAD_SETUPSHAREDTHREAD_H
#define SWG_SHARED_THREAD_SETUPSHAREDTHREAD_H

class SetupSharedThread
{
public:
    static void install();   // PerThreadData::install; Thread::install
    static void remove();    // PerThreadData::remove
};

#endif
