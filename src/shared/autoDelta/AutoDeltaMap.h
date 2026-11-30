// AutoDeltaMap.h -- AutoDeltaMap<K, V>: a std::map whose changes are recorded as commands and sent as deltas.
//
#ifndef SWG_SHARED_AUTODELTA_AUTODELTAMAP_H
#define SWG_SHARED_AUTODELTA_AUTODELTAMAP_H

#include "AutoDeltaByteStream.h"

#include <map>
#include <utility>
#include <vector>

namespace Archive
{
    template <class KeyType, typename ValueType, typename ObjectType = DefaultObjectType>
    class AutoDeltaMap : public AutoDeltaContainer
    {
    public:
        struct Command
        {
            enum Commands
            {
                ADD,
                ERASE,
                SET
            };
            unsigned char cmd = 0;
            KeyType key = KeyType();
            ValueType value = ValueType();
        };

        typedef std::map<KeyType, ValueType> MapType;
        typedef typename MapType::const_iterator const_iterator;

        AutoDeltaMap() : AutoDeltaContainer(), container(), baselineCommandCount(0), changes(), onEraseCallback(0), onInsertCallback(0), onSetCallback(0) {}
        AutoDeltaMap(const AutoDeltaMap &source)
            : AutoDeltaContainer(), container(source.container), baselineCommandCount(0), changes(), onEraseCallback(0), onInsertCallback(0), onSetCallback(0)
        {
        }
        ~AutoDeltaMap()
        {
            delete onEraseCallback;
            delete onInsertCallback;
            delete onSetCallback;
        }

        const_iterator begin() const { return container.begin(); }
        const_iterator end() const { return container.end(); }
        void clear()
        {
            while (begin() != end())
            {
                const_iterator i = begin();
                erase(i);
            }
        }
        void clearDelta() const { changes.clear(); }

        const_iterator erase(const KeyType &key)
        {
            typename std::map<KeyType, ValueType>::iterator f(container.find(key));
            if (f != container.end())
            {
                Command c;
                c.cmd = Command::ERASE;
                c.key = f->first;
                c.value = f->second;
                changes.push_back(c);
                ++baselineCommandCount;
                f = container.erase(f);
                touch();
                onErase(key, c.value);
            }
            return f;
        }
        const_iterator erase(const_iterator &i) { return erase(i->first); }

        bool empty() const { return container.empty(); }
        const_iterator find(const KeyType &key) const { return container.find(key); }
        const_iterator lower_bound(const KeyType &key) const { return container.lower_bound(key); }
        const MapType &getMap() const { return container; }
        size_t size() const { return container.size(); }
        bool isDirty() const { return !changes.empty(); }
        size_t getBaselineCommandCount() const { return baselineCommandCount; }

        std::pair<const_iterator, bool> insert(const KeyType &key, const ValueType &value)
        {
            typename std::map<KeyType, ValueType>::const_iterator i = container.find(key);
            if (i != container.end())
                return std::make_pair(i, false);
            Command c;
            c.cmd = Command::ADD;
            c.key = key;
            c.value = value;
            std::pair<typename std::map<KeyType, ValueType>::iterator, bool> result = container.insert(std::make_pair(key, value));
            touch();
            onInsert(key, value);
            changes.push_back(c);
            ++baselineCommandCount;
            return std::pair<const_iterator, bool>(result.first, result.second);
        }

        void set(const KeyType &key, const ValueType &value)
        {
            Command c;
            typename std::map<KeyType, ValueType>::iterator i = container.find(key);
            if (i == container.end())
            {
                c.cmd = Command::ADD;
                c.key = key;
                c.value = value;
                container[key] = value;
                touch();
                onInsert(key, value);
                changes.push_back(c);
                ++baselineCommandCount;
            }
            else if (i->second != value)
            {
                c.cmd = Command::SET;
                c.key = key;
                c.value = value;
                ValueType oldValue = i->second;
                i->second = value;
                touch();
                onSet(key, oldValue, value);
                changes.push_back(c);
                ++baselineCommandCount;
            }
        }

        virtual void pack(ByteStream &target) const
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(container.size()));
            put(target, static_cast<uint32_t>(baselineCommandCount));
            for (typename std::map<KeyType, ValueType>::const_iterator i = container.begin(); i != container.end(); ++i)
            {
                const unsigned char cmd = Command::ADD;
                put(target, cmd);
                put(target, i->first);
                put(target, i->second);
            }
        }

        virtual void packDelta(ByteStream &target) const
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(changes.size()));
            put(target, static_cast<uint32_t>(baselineCommandCount));
            for (typename std::vector<Command>::iterator i = changes.begin(); i != changes.end(); ++i)
            {
                const Command &c = *i;
                put(target, c.cmd);
                put(target, c.key);
                put(target, c.value);
            }
            clearDelta();
        }

        virtual void unpack(ReadIterator &source)
        {
            using Archive::get;
            container.clear();
            clearDelta();
            uint32_t commandCount = 0, bcc = 0;
            get(source, commandCount);
            get(source, bcc);
            baselineCommandCount = bcc;
            Command c;
            for (uint32_t i = 0; i < commandCount; ++i)
            {
                get(source, c.cmd);
                get(source, c.key);
                get(source, c.value);
                container[c.key] = c.value;
                onInsert(c.key, c.value);
            }
        }

        virtual void unpackDelta(ReadIterator &source)
        {
            using Archive::get;
            Command c;
            uint32_t commandCount = 0, targetBaselineCommandCount = 0;
            get(source, commandCount);
            get(source, targetBaselineCommandCount);
            uint32_t skipCount;
            if (commandCount + static_cast<uint32_t>(baselineCommandCount) > targetBaselineCommandCount)
                skipCount = commandCount + static_cast<uint32_t>(baselineCommandCount) - targetBaselineCommandCount;
            else
                skipCount = 0;
            if (skipCount > commandCount)
                skipCount = commandCount;

            uint32_t i;
            for (i = 0; i < skipCount; ++i)
            {
                get(source, c.cmd);
                get(source, c.key);
                get(source, c.value);
            }
            for (; i < commandCount; ++i)
            {
                get(source, c.cmd);
                switch (c.cmd)
                {
                case Command::ADD:
                case Command::SET:
                    get(source, c.key);
                    get(source, c.value);
                    AutoDeltaMap::set(c.key, c.value);
                    break;
                case Command::ERASE:
                    get(source, c.key);
                    get(source, c.value);
                    AutoDeltaMap::erase(c.key);
                    break;
                default:
                    break;
                }
            }
            if (baselineCommandCount < targetBaselineCommandCount)
                baselineCommandCount = targetBaselineCommandCount;
        }

        void setOnErase(ObjectType *owner, void (ObjectType::*cb)(const KeyType &, const ValueType &))
        {
            delete onEraseCallback;
            onEraseCallback = new std::pair<ObjectType *, void (ObjectType::*)(const KeyType &, const ValueType &)>(owner, cb);
        }
        void setOnInsert(ObjectType *owner, void (ObjectType::*cb)(const KeyType &, const ValueType &))
        {
            delete onInsertCallback;
            onInsertCallback = new std::pair<ObjectType *, void (ObjectType::*)(const KeyType &, const ValueType &)>(owner, cb);
        }
        void setOnSet(ObjectType *owner, void (ObjectType::*cb)(const KeyType &, const ValueType &, const ValueType &))
        {
            delete onSetCallback;
            onSetCallback = new std::pair<ObjectType *, void (ObjectType::*)(const KeyType &, const ValueType &, const ValueType &)>(owner, cb);
        }

    private:
        AutoDeltaMap &operator=(const AutoDeltaMap &);

        void onSet(const KeyType &key, const ValueType &oldValue, const ValueType &newValue)
        {
            if (onSetCallback && onSetCallback->first)
                (onSetCallback->first->*(onSetCallback->second))(key, oldValue, newValue);
        }
        void onErase(const KeyType &key, const ValueType &value)
        {
            if (onEraseCallback && onEraseCallback->first)
                (onEraseCallback->first->*(onEraseCallback->second))(key, value);
        }
        void onInsert(const KeyType &key, const ValueType &value)
        {
            if (onInsertCallback && onInsertCallback->first)
                (onInsertCallback->first->*(onInsertCallback->second))(key, value);
        }

        MapType container;
        size_t baselineCommandCount;
        mutable std::vector<Command> changes;
        std::pair<ObjectType *, void (ObjectType::*)(const KeyType &, const ValueType &)> *onEraseCallback;
        std::pair<ObjectType *, void (ObjectType::*)(const KeyType &, const ValueType &)> *onInsertCallback;
        std::pair<ObjectType *, void (ObjectType::*)(const KeyType &, const ValueType &, const ValueType &)> *onSetCallback;
    };
}

#endif
