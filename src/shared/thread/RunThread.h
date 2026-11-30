// RunThread.h -- runThread / runNamedThread for plain functions.
#ifndef SWG_SHARED_THREAD_RUNTHREAD_H
#define SWG_SHARED_THREAD_RUNTHREAD_H

#include "ThreadHandle.h"

typedef TypedThreadHandle<FuncPtrThreadZero> FuncPtrThreadZeroHandle;

FuncPtrThreadZeroHandle runThread(FuncPtrThreadZero::Function function);
FuncPtrThreadZeroHandle runNamedThread(const std::string &name, FuncPtrThreadZero::Function function);

#endif
