// AutoDeltaVariableCallback.h -- AutoDeltaVariable<T> that tells a Callback object when its value really changed.
//
#ifndef SWG_SHARED_AUTODELTA_AUTODELTAVARIABLECALLBACK_H
#define SWG_SHARED_AUTODELTA_AUTODELTAVARIABLECALLBACK_H

#include "AutoDeltaByteStream.h"

namespace Archive
{
    template <class ValueType, class Callback, class SourceObjectType>
    class AutoDeltaVariableCallback : public AutoDeltaVariable<ValueType>
    {
    public:
        AutoDeltaVariableCallback() : AutoDeltaVariable<ValueType>(), callback(), sourceObject(0) {}
        AutoDeltaVariableCallback(const AutoDeltaVariableCallback &source) : AutoDeltaVariable<ValueType>(source), callback(), sourceObject(0) {}
        explicit AutoDeltaVariableCallback(const ValueType &source) : AutoDeltaVariable<ValueType>(source), callback(), sourceObject(0) {}
        ~AutoDeltaVariableCallback() {}

        AutoDeltaVariableCallback &operator=(const AutoDeltaVariableCallback &rhs)
        {
            if (&rhs != this)
                set(rhs.get());
            return *this;
        }
        AutoDeltaVariableCallback &operator=(const ValueType &rhs)
        {
            if (rhs != this->get())
                set(rhs);
            return *this;
        }

        virtual void set(const ValueType &source)
        {
            ValueType const tmp = this->get();
            AutoDeltaVariable<ValueType>::set(source);
            if (sourceObject != 0 && tmp != source)
                callback.modified(*sourceObject, tmp, source, true);
        }
        void setSourceObject(SourceObjectType *source) { sourceObject = source; }

        virtual void unpack(ReadIterator &source)
        {
            ValueType const before = this->get();
            AutoDeltaVariable<ValueType>::unpack(source);
            if (sourceObject)
            {
                ValueType const &after = this->get();
                if (before != after)
                    callback.modified(*sourceObject, before, after, false);
            }
        }
        virtual void unpackDelta(ReadIterator &source)
        {
            ValueType const before = this->get();
            AutoDeltaVariable<ValueType>::unpackDelta(source);
            if (sourceObject)
            {
                ValueType const &after = this->get();
                if (before != after)
                    callback.modified(*sourceObject, before, after, false);
            }
        }

    private:
        Callback callback;
        SourceObjectType *sourceObject;
    };
}

#endif
