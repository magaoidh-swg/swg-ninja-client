#ifndef SWG_SHARED_THREAD_THREADHANDLE_H
#define SWG_SHARED_THREAD_THREADHANDLE_H

#include "Thread.h"

template <class T>
class TypedThreadHandle
{
public:
    TypedThreadHandle() : impl_(nullptr) {}
    explicit TypedThreadHandle(T *i) : impl_(i)
    {
        if (impl_)
        {
            impl_->ref();
            impl_->start();
        }
    }
    TypedThreadHandle(const TypedThreadHandle &o) : impl_(o.impl_)
    {
        if (impl_)
            impl_->ref();
    }
    TypedThreadHandle &operator=(const TypedThreadHandle &o)
    {
        T *other = o.impl_;
        if (impl_ != other)
        {
            if (other)
                other->ref();
            if (impl_)
                impl_->deref();
            impl_ = other;
        }
        return *this;
    }
    ~TypedThreadHandle()
    {
        if (impl_)
            impl_->deref();
        impl_ = nullptr;
    }

    explicit operator bool() const { return impl_ != nullptr; }
    bool operator!() const { return impl_ == nullptr; }
    void zero()
    {
        if (impl_)
            impl_->deref();
        impl_ = nullptr;
    }
    void waitZero()
    {
        if (impl_)
        {
            impl_->wait();
            impl_->deref();
        }
        impl_ = nullptr;
    }
    T *operator->() { return impl_; }
    T *getImpl() const { return impl_; }

private:
    T *impl_;
};

typedef TypedThreadHandle<Thread> ThreadHandle;

#endif
