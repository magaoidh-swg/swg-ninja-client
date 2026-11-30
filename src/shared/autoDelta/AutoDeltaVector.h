// AutoDeltaVector.h -- AutoDeltaVector<T>: a std::vector whose changes are recorded as commands and sent as deltas.
//
#ifndef SWG_SHARED_AUTODELTA_AUTODELTAVECTOR_H
#define SWG_SHARED_AUTODELTA_AUTODELTAVECTOR_H

#include "AutoDeltaByteStream.h"

#include <cassert>
#include <iterator>
#include <utility>
#include <vector>

namespace Archive
{
    template <typename ValueType, typename ObjectType = DefaultObjectType>
    class AutoDeltaVector : public AutoDeltaContainer
    {
        typedef typename std::vector<ValueType>::size_type size_type;

    public:
        typedef typename std::vector<ValueType>::const_iterator const_iterator;
        typedef typename std::vector<ValueType>::const_reverse_iterator const_reverse_iterator;
        typedef std::vector<ValueType> VectorType;

        struct Command
        {
            enum
            {
                ERASE,
                INSERT,
                SET,
                SETALL,
                CLEAR
            };
            unsigned char cmd = 0;
            unsigned short index = 0;
            ValueType value = ValueType();
        };

        AutoDeltaVector() : AutoDeltaContainer(), v(), baselineCommandCount(0), commands(), onChangedCallback(0), onEraseCallback(0), onInsertCallback(0), onSetCallback(0) {}
        explicit AutoDeltaVector(size_t initialSize)
            : AutoDeltaContainer(), v(initialSize), baselineCommandCount(0), commands(), onChangedCallback(0), onEraseCallback(0), onInsertCallback(0), onSetCallback(0)
        {
        }
        ~AutoDeltaVector()
        {
            delete onChangedCallback;
            delete onEraseCallback;
            delete onInsertCallback;
            delete onSetCallback;
        }

        const ValueType &back() const { return v.back(); }
        const_iterator begin() const { return v.begin(); }
        const_iterator end() const { return v.end(); }
        const_reverse_iterator rbegin() const { return v.rbegin(); }
        const_reverse_iterator rend() const { return v.rend(); }
        void clearDelta() const { commands.clear(); }
        int find(const ValueType &item) const
        {
            int count = 0;
            for (typename std::vector<ValueType>::const_iterator i = v.begin(); i != v.end(); ++i, ++count)
                if (item == *i)
                    return count;
            return -1;
        }
        const ValueType &front() const
        {
            assert(!v.empty());
            return v.front();
        }
        const VectorType &get() const { return v; }
        const ValueType &get(const unsigned int element) const
        {
            assert(v.size() > element);
            return v[element];
        }
        bool isDirty() const { return commands.size() > 0; }
        size_t size() const { return v.size(); }
        bool empty() const { return v.empty(); }
        const ValueType &operator[](const unsigned int element) const { return get(element); }
        size_t getBaselineCommandCount() const { return baselineCommandCount; }

        void pack(ByteStream &target) const
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(v.size()));
            put(target, static_cast<uint32_t>(baselineCommandCount));
            for (typename std::vector<ValueType>::const_iterator i = v.begin(); i != v.end(); ++i)
                put(target, *i);
        }

        void packDelta(ByteStream &target) const
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(commands.size()));
            put(target, static_cast<uint32_t>(baselineCommandCount));
            for (typename std::vector<Command>::iterator i = commands.begin(); i != commands.end(); ++i)
            {
                const Command &c = *i;
                put(target, c.cmd);
                switch (c.cmd)
                {
                case Command::ERASE:
                    put(target, c.index);
                    break;
                case Command::INSERT:
                case Command::SET:
                    put(target, c.index);
                    put(target, c.value);
                    break;
                case Command::SETALL:
                    put(target, c.index);   // element count; the values follow in the next commands
                    for (unsigned int j = 0; j < c.index; ++j)
                    {
                        ++i;
                        put(target, i->value);
                    }
                    break;
                case Command::CLEAR:
                    break;
                }
            }
            clearDelta();
        }

        void reserve(size_type n) { v.reserve(n); }
        void resize(size_type n, ValueType x = ValueType())
        {
            const size_type current = v.size();
            if (current < n)
            {
                v.resize(n);
                for (size_t i = current; i < n; ++i)
                    set(static_cast<unsigned int>(i), x);
            }
            else if (current > n)
            {
                for (size_t i = current - 1; i >= n; --i)
                {
                    erase(static_cast<unsigned int>(i));
                    if (i == 0)
                        break;
                }
            }
        }

        virtual void clear()
        {
            if (!empty())
            {
                Command c;
                c.cmd = Command::CLEAR;
                commands.push_back(c);
                ++baselineCommandCount;
                for (unsigned int i = 0; i < v.size(); ++i)
                    onErase(i, v[i]);
                v.clear();
                touch();
                onChanged();
            }
        }

        virtual void erase(const unsigned int element)
        {
            if (element < size())
            {
                Command c;
                c.cmd = Command::ERASE;
                c.index = static_cast<unsigned short>(element);
                commands.push_back(c);
                ++baselineCommandCount;
                typename std::vector<ValueType>::iterator i = v.begin();
                std::advance(i, element);
                ValueType old = *i;
                v.erase(i);
                touch();
                onErase(element, old);
                onChanged();
            }
        }

        virtual void pop_back()
        {
            if (v.size() > 0)
                AutoDeltaVector::erase(static_cast<unsigned int>(v.size() - 1));
        }

        virtual void push_back(const ValueType &t) { AutoDeltaVector::insert(static_cast<unsigned int>(v.size()), t); }

        virtual void insert(const unsigned int before, const ValueType &newValue)
        {
            Command c;
            c.cmd = Command::INSERT;
            c.index = static_cast<unsigned short>(before);
            c.value = newValue;
            commands.push_back(c);
            ++baselineCommandCount;
            if (v.size() < before)
                v.resize(before);
            typename std::vector<ValueType>::iterator i = v.begin();
            std::advance(i, before);
            v.insert(i, newValue);
            touch();
            onInsert(before, newValue);
            onChanged();
        }

        virtual void set(const unsigned int element, const ValueType &newValue)
        {
            if (element < v.size() && v[element] == newValue)
                return;
            Command c;
            c.cmd = Command::SET;
            c.index = static_cast<unsigned short>(element);
            c.value = newValue;
            commands.push_back(c);
            ++baselineCommandCount;
            if (element >= v.size())
                v.resize(element + 1);
            ValueType old = v[element];
            v[element] = newValue;
            touch();
            onSet(element, old, newValue);
            onChanged();
        }

        virtual void set(const VectorType &newValue)
        {
            Command c;
            c.cmd = Command::SETALL;
            c.index = static_cast<unsigned short>(newValue.size());
            commands.push_back(c);
            ++baselineCommandCount;
            v = newValue;
            for (unsigned int i = 0; i < newValue.size(); ++i)
            {
                c.cmd = Command::SET;
                c.index = static_cast<unsigned short>(i);
                c.value = v[i];
                commands.push_back(c);
                ++baselineCommandCount;
            }
            touch();
            onChanged();
        }

        virtual void unpack(ReadIterator &source)
        {
            using Archive::get;
            v.clear();
            clearDelta();
            uint32_t commandCount = 0, bcc = 0;
            get(source, commandCount);
            get(source, bcc);
            baselineCommandCount = bcc;
            for (uint32_t i = 0; i < commandCount; ++i)
            {
                ValueType value = ValueType();
                get(source, value);
                v.push_back(value);
            }
            onChanged();
        }

        virtual void unpackDelta(ReadIterator &source)
        {
            using Archive::get;
            uint32_t commandCount = 0, targetBaselineCommandCount = 0;
            get(source, commandCount);
            get(source, targetBaselineCommandCount);
            uint32_t skipCount = commandCount + static_cast<uint32_t>(baselineCommandCount) - targetBaselineCommandCount;
            if (skipCount > commandCount)
                skipCount = commandCount;

            Command c;
            uint32_t i;
            for (i = 0; i < skipCount; ++i)
            {
                get(source, c.cmd);
                if (c.cmd != Command::CLEAR)
                    get(source, c.index);
                if (c.cmd == Command::SETALL)
                {
                    for (unsigned int j = 0; j < c.index; ++j)
                    {
                        ++i;
                        get(source, c.value);
                    }
                }
                else if (c.cmd != Command::ERASE && c.cmd != Command::CLEAR)
                    get(source, c.value);
            }
            for (; i < commandCount; ++i)
            {
                get(source, c.cmd);
                switch (c.cmd)
                {
                case Command::ERASE:
                    get(source, c.index);
                    AutoDeltaVector::erase(c.index);
                    break;
                case Command::INSERT:
                    get(source, c.index);
                    get(source, c.value);
                    AutoDeltaVector::insert(c.index, c.value);
                    break;
                case Command::SET:
                    get(source, c.index);
                    get(source, c.value);
                    AutoDeltaVector::set(c.index, c.value);
                    break;
                case Command::SETALL:
                {
                    get(source, c.index);   // element count
                    VectorType tempVec;
                    tempVec.reserve(c.index);
                    ValueType value = ValueType();
                    for (unsigned int j = 0; j < c.index; ++j)
                    {
                        ++i;
                        get(source, value);
                        tempVec.push_back(value);
                    }
                    AutoDeltaVector::set(tempVec);
                    break;
                }
                case Command::CLEAR:
                    AutoDeltaVector::clear();
                    break;
                default:
                    break;
                }
            }
        }

        static void pack(ByteStream &target, const std::vector<ValueType> &data)
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(data.size()));
            put(target, static_cast<uint32_t>(0));   // baselineCommandCount
            for (typename std::vector<ValueType>::const_iterator i = data.begin(); i != data.end(); ++i)
                put(target, *i);
        }
        static void unpack(ReadIterator &source, std::vector<Command> &data)
        {
            using Archive::get;
            uint32_t commandCount = 0, bcc = 0;
            Command c;
            get(source, commandCount);
            get(source, bcc);
            for (uint32_t i = 0; i < commandCount; ++i)
            {
                get(source, c.value);
                c.index = static_cast<unsigned short>(i);
                c.cmd = Command::INSERT;
                data.push_back(c);
            }
        }

        void setOnChanged(ObjectType *owner, void (ObjectType::*cb)())
        {
            delete onChangedCallback;
            onChangedCallback = new std::pair<ObjectType *, void (ObjectType::*)()>(owner, cb);
        }
        void setOnErase(ObjectType *owner, void (ObjectType::*cb)(const unsigned int, const ValueType &))
        {
            delete onEraseCallback;
            onEraseCallback = new std::pair<ObjectType *, void (ObjectType::*)(const unsigned int, const ValueType &)>(owner, cb);
        }
        void setOnInsert(ObjectType *owner, void (ObjectType::*cb)(const unsigned int, const ValueType &))
        {
            delete onInsertCallback;
            onInsertCallback = new std::pair<ObjectType *, void (ObjectType::*)(const unsigned int, const ValueType &)>(owner, cb);
        }
        void setOnSet(ObjectType *owner, void (ObjectType::*cb)(const unsigned int, const ValueType &, const ValueType &))
        {
            delete onSetCallback;
            onSetCallback = new std::pair<ObjectType *, void (ObjectType::*)(const unsigned int, const ValueType &, const ValueType &)>(owner, cb);
        }

    private:
        AutoDeltaVector(const AutoDeltaVector &);
        AutoDeltaVector &operator=(const AutoDeltaVector &);

        void onChanged()
        {
            if (onChangedCallback && onChangedCallback->first)
                (onChangedCallback->first->*(onChangedCallback->second))();
        }
        void onErase(const unsigned int element, const ValueType &oldValue)
        {
            if (onEraseCallback && onEraseCallback->first)
                (onEraseCallback->first->*(onEraseCallback->second))(element, oldValue);
        }
        void onInsert(const unsigned int element, const ValueType &newValue)
        {
            if (onInsertCallback && onInsertCallback->first)
                (onInsertCallback->first->*(onInsertCallback->second))(element, newValue);
        }
        void onSet(const unsigned int element, const ValueType &oldValue, const ValueType &newValue)
        {
            if (onSetCallback && onSetCallback->first)
                (onSetCallback->first->*(onSetCallback->second))(element, oldValue, newValue);
        }

        std::vector<ValueType> v;
        size_t baselineCommandCount;
        mutable std::vector<Command> commands;
        std::pair<ObjectType *, void (ObjectType::*)()> *onChangedCallback;
        std::pair<ObjectType *, void (ObjectType::*)(const unsigned int, const ValueType &)> *onEraseCallback;
        std::pair<ObjectType *, void (ObjectType::*)(const unsigned int, const ValueType &)> *onInsertCallback;
        std::pair<ObjectType *, void (ObjectType::*)(const unsigned int, const ValueType &, const ValueType &)> *onSetCallback;
    };
}

#endif
