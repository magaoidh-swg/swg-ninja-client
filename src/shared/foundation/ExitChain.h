// ExitChain.h -- ordered shutdown callbacks, plus the fataling flag.
#ifndef SWG_FOUNDATION_EXITCHAIN_H
#define SWG_FOUNDATION_EXITCHAIN_H

class ExitChain
{
public:
    typedef void (*Function)();

    static void add(Function function, const char *debugName, int priority = 0, bool always = false);
    static void remove(Function function);
    static void run();
    static void quit();    // thunk -> run
    static void fatal();
    static bool isRunning();
    static bool isFataling();
};

#endif
