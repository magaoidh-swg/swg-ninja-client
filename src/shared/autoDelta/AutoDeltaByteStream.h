// AutoDeltaByteStream.h -- Archive::AutoDeltaByteStream, AutoDeltaVariableBase, AutoDeltaVariable<T>, AutoDeltaContainer.
//
#ifndef SWG_SHARED_AUTODELTA_AUTODELTABYTESTREAM_H
#define SWG_SHARED_AUTODELTA_AUTODELTABYTESTREAM_H

#include "Archive.h"
#include "AutoByteStream.h"
#include "ByteStream.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace Archive
{
    class AutoDeltaVariableBase;

    class OnDirtyCallbackBase
    {
    public:
        OnDirtyCallbackBase();
        virtual ~OnDirtyCallbackBase() = 0;
        virtual void onDirty() = 0;

    private:
        OnDirtyCallbackBase(const OnDirtyCallbackBase &);
        OnDirtyCallbackBase &operator=(const OnDirtyCallbackBase &);
    };

    template <typename ObjectType>
    class OnDirtyCallback : public OnDirtyCallbackBase
    {
    public:
        OnDirtyCallback() : owner(0), callback(0) {}
        OnDirtyCallback(ObjectType &o, void (ObjectType::*onDirtyFn)()) : owner(&o), callback(onDirtyFn) {}
        virtual ~OnDirtyCallback() {}
        void set(ObjectType &o, void (ObjectType::*onDirtyFn)())
        {
            owner = &o;
            callback = onDirtyFn;
        }
        virtual void onDirty()
        {
            if (owner && callback)
                ((*owner).*callback)();
        }

    private:
        OnDirtyCallback(const OnDirtyCallback &);
        OnDirtyCallback &operator=(const OnDirtyCallback &);
        ObjectType *owner;
        void (ObjectType::*callback)();
    };

    class AutoDeltaByteStream : public AutoByteStream
    {
    public:
        AutoDeltaByteStream();
        virtual ~AutoDeltaByteStream();

        void addOnDirtyCallback(OnDirtyCallbackBase *newCallback);
        virtual void addVariable(AutoDeltaVariableBase &var);
        virtual unsigned int getItemCount() const;
        virtual void packDeltas(ByteStream &target) const;
        virtual void unpackDeltas(ReadIterator &source);
        virtual void clearDeltas() const;
        void removeOnDirtyCallback();

        // the number of registered variables (AutoByteStream::pack writes this many)
        size_t getVariableCount() const { return m_variables.size(); }

    protected:
        friend class AutoDeltaVariableBase;
        void addToDirtyList(AutoDeltaVariableBase *var);

    private:
        AutoDeltaByteStream(const AutoDeltaByteStream &);
        AutoDeltaByteStream &operator=(const AutoDeltaByteStream &);

        mutable std::set<AutoDeltaVariableBase *> dirtyList;   // variables that touched themselves since the last packDeltas / clearDeltas
        OnDirtyCallbackBase *onDirtyCallback;
        std::vector<AutoDeltaVariableBase *> m_variables;     // index -> variable (the base class keeps its list private)
    };

    class AutoDeltaVariableBase : public AutoVariableBase
    {
    public:
        AutoDeltaVariableBase();
        virtual ~AutoDeltaVariableBase() = 0;

        virtual void clearDelta() const = 0;
        unsigned short getIndex() const { return index; }
        virtual bool isDirty() const = 0;
        void touch();

        virtual void pack(ByteStream &target) const = 0;
        virtual void packDelta(ByteStream &target) const = 0;
        virtual void unpackDelta(ReadIterator &source) = 0;

    protected:
        friend class AutoDeltaByteStream;
        AutoDeltaByteStream *getOwner() { return owner; }
        void setIndex(unsigned short newIndex) { index = newIndex; }
        void setOwner(AutoDeltaByteStream *newOwner) { owner = newOwner; }

    private:
        unsigned short index;
        AutoDeltaByteStream *owner;
    };

    inline void AutoDeltaVariableBase::touch()
    {
        if (owner)
            owner->addToDirtyList(this);
    }

    template <typename ValueType>
    class AutoDeltaVariable : public AutoDeltaVariableBase
    {
    public:
        AutoDeltaVariable() : AutoDeltaVariableBase(), currentValue(ValueType()), lastValue(ValueType()) {}
        AutoDeltaVariable(const AutoDeltaVariable &source) : AutoDeltaVariableBase(), currentValue(source.currentValue), lastValue(source.currentValue) {}
        explicit AutoDeltaVariable(const ValueType &source) : AutoDeltaVariableBase(), currentValue(source), lastValue(source) {}
        ~AutoDeltaVariable() {}

        AutoDeltaVariable &operator=(const AutoDeltaVariable &rhs)
        {
            if (&rhs != this)
                set(rhs.currentValue);
            return *this;
        }
        AutoDeltaVariable &operator=(const ValueType &rhs)
        {
            if (rhs != currentValue)
                set(rhs);
            return *this;
        }

        void clearDelta() const { lastValue = currentValue; }
        const ValueType &get() const { return currentValue; }
        bool isDirty() const { return lastValue != currentValue; }
        void pack(ByteStream &target) const
        {
            using Archive::put;
            put(target, currentValue);
        }
        void packDelta(ByteStream &target) const
        {
            pack(target);
            clearDelta();
        }
        virtual void set(const ValueType &source)
        {
            if (currentValue != source)
            {
                currentValue = source;
                touch();
            }
        }
        virtual void unpack(ReadIterator &source)
        {
            using Archive::get;
            get(source, currentValue);
            clearDelta();
        }
        virtual void unpackDelta(ReadIterator &source)
        {
            using Archive::get;
            get(source, currentValue);
            touch();
        }

    private:
        ValueType currentValue;
        mutable ValueType lastValue;
    };

    struct DefaultObjectType
    {
    };

    // the operation codes shared by the container deltas of 2005 (the per-container Command enums below use their own values)
    class AutoDeltaContainer : public AutoDeltaVariableBase
    {
    public:
        AutoDeltaContainer() : AutoDeltaVariableBase() {}
        virtual ~AutoDeltaContainer() = 0;
        virtual size_t size() const = 0;
    };
    inline AutoDeltaContainer::~AutoDeltaContainer() {}
}

#endif
