// AutoDeltaSet.h -- AutoDeltaSet<T>: a std::set whose changes are recorded as commands and sent as deltas.
//
#ifndef SWG_SHARED_AUTODELTA_AUTODELTASET_H
#define SWG_SHARED_AUTODELTA_AUTODELTASET_H

#include "AutoDeltaByteStream.h"

#include <set>
#include <utility>
#include <vector>

namespace Archive
{
    template <typename ValueType, typename ObjectType = DefaultObjectType>
    class AutoDeltaSet : public AutoDeltaContainer
    {
    public:
        typedef std::set<ValueType> SetType;
        typedef typename SetType::size_type size_type;
        typedef typename SetType::const_iterator const_iterator;
        typedef typename SetType::const_reverse_iterator const_reverse_iterator;

        struct Command
        {
            enum
            {
                ERASE,
                INSERT,
                CLEAR
            };
            unsigned char cmd = 0;
            ValueType value = ValueType();
        };

        AutoDeltaSet() : AutoDeltaContainer(), m_set(), m_baselineCommandCount(0), m_commands(), m_onChangedCallback(0), m_onEraseCallback(0), m_onInsertCallback(0) {}
        ~AutoDeltaSet()
        {
            delete m_onChangedCallback;
            delete m_onEraseCallback;
            delete m_onInsertCallback;
        }

        const_iterator begin() const { return m_set.begin(); }
        const_iterator end() const { return m_set.end(); }
        const_reverse_iterator rbegin() const { return m_set.rbegin(); }
        const_reverse_iterator rend() const { return m_set.rend(); }
        void clearDelta() const { m_commands.clear(); }
        bool isDirty() const { return m_commands.size() > 0; }
        SetType const &get() const { return m_set; }
        size_t size() const { return m_set.size(); }
        bool empty() const { return m_set.empty(); }
        bool contains(ValueType const &t) const { return m_set.find(t) != m_set.end(); }
        const_iterator find(ValueType const &t) const { return m_set.find(t); }
        size_t getBaselineCommandCount() const { return m_baselineCommandCount; }

        void pack(ByteStream &target) const
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(m_set.size()));
            put(target, static_cast<uint32_t>(m_baselineCommandCount));
            for (typename SetType::const_iterator i = m_set.begin(); i != m_set.end(); ++i)
                put(target, *i);
        }

        void packDelta(ByteStream &target) const
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(m_commands.size()));
            put(target, static_cast<uint32_t>(m_baselineCommandCount));
            for (typename std::vector<Command>::iterator i = m_commands.begin(); i != m_commands.end(); ++i)
            {
                Command const &c = *i;
                put(target, c.cmd);
                switch (c.cmd)
                {
                case Command::ERASE:
                case Command::INSERT:
                    put(target, c.value);
                    break;
                case Command::CLEAR:
                    break;
                }
            }
            clearDelta();
        }

        virtual void clear()
        {
            if (!empty())
            {
                Command c;
                c.cmd = Command::CLEAR;
                m_commands.push_back(c);
                ++m_baselineCommandCount;
                for (typename SetType::iterator i = m_set.begin(); i != m_set.end(); ++i)
                    onErase(*i);
                m_set.clear();
                touch();
                onChanged();
            }
        }

        virtual const_iterator erase(ValueType const &value)
        {
            const_iterator i(find(value));
            return erase(i);
        }

        virtual const_iterator erase(const_iterator &i)
        {
            if (i != m_set.end())
            {
                Command c;
                c.cmd = Command::ERASE;
                c.value = *i;
                m_commands.push_back(c);
                ++m_baselineCommandCount;
                i = m_set.erase(i);
                touch();
                onErase(c.value);
                onChanged();
            }
            return i;
        }

        virtual void insert(ValueType const &value)
        {
            if (m_set.insert(value).second)
            {
                Command c;
                c.cmd = Command::INSERT;
                c.value = value;
                m_commands.push_back(c);
                ++m_baselineCommandCount;
                touch();
                onInsert(value);
                onChanged();
            }
        }

        virtual void unpack(ReadIterator &source)
        {
            using Archive::get;
            m_set.clear();
            clearDelta();
            uint32_t commandCount = 0, bcc = 0;
            get(source, commandCount);
            get(source, bcc);
            m_baselineCommandCount = bcc;
            for (uint32_t i = 0; i < commandCount; ++i)
            {
                ValueType value = ValueType();
                get(source, value);
                m_set.insert(value);
            }
            onChanged();
        }

        virtual void unpackDelta(ReadIterator &source)
        {
            using Archive::get;
            uint32_t commandCount = 0, targetBaselineCommandCount = 0;
            get(source, commandCount);
            get(source, targetBaselineCommandCount);
            uint32_t skipCount;
            if (commandCount + static_cast<uint32_t>(m_baselineCommandCount) > targetBaselineCommandCount)
                skipCount = commandCount + static_cast<uint32_t>(m_baselineCommandCount) - targetBaselineCommandCount;
            else
                skipCount = 0;
            if (skipCount > commandCount)
                skipCount = commandCount;

            Command c;
            uint32_t i = 0;
            for (; i < skipCount; ++i)
            {
                get(source, c.cmd);
                if (c.cmd != Command::CLEAR)
                    get(source, c.value);
            }
            for (; i < commandCount; ++i)
            {
                get(source, c.cmd);
                switch (c.cmd)
                {
                case Command::ERASE:
                    get(source, c.value);
                    AutoDeltaSet::erase(c.value);
                    break;
                case Command::INSERT:
                    get(source, c.value);
                    AutoDeltaSet::insert(c.value);
                    break;
                case Command::CLEAR:
                    AutoDeltaSet::clear();
                    break;
                default:
                    break;
                }
            }
            if (m_baselineCommandCount < targetBaselineCommandCount)
                m_baselineCommandCount = targetBaselineCommandCount;
        }

        static void pack(ByteStream &target, std::set<ValueType> const &data)
        {
            using Archive::put;
            put(target, static_cast<uint32_t>(data.size()));
            put(target, static_cast<uint32_t>(0));   // baselineCommandCount
            for (typename std::set<ValueType>::const_iterator i = data.begin(); i != data.end(); ++i)
                put(target, *i);
        }

        void setOnChanged(ObjectType *owner, void (ObjectType::*cb)())
        {
            delete m_onChangedCallback;
            m_onChangedCallback = new std::pair<ObjectType *, void (ObjectType::*)()>(owner, cb);
        }
        void setOnErase(ObjectType *owner, void (ObjectType::*cb)(ValueType const &))
        {
            delete m_onEraseCallback;
            m_onEraseCallback = new std::pair<ObjectType *, void (ObjectType::*)(ValueType const &)>(owner, cb);
        }
        void setOnInsert(ObjectType *owner, void (ObjectType::*cb)(ValueType const &))
        {
            delete m_onInsertCallback;
            m_onInsertCallback = new std::pair<ObjectType *, void (ObjectType::*)(ValueType const &)>(owner, cb);
        }

    private:
        AutoDeltaSet(AutoDeltaSet const &);
        AutoDeltaSet &operator=(AutoDeltaSet const &);

        void onChanged()
        {
            if (m_onChangedCallback && m_onChangedCallback->first)
                (m_onChangedCallback->first->*(m_onChangedCallback->second))();
        }
        void onErase(ValueType const &value)
        {
            if (m_onEraseCallback && m_onEraseCallback->first)
                (m_onEraseCallback->first->*(m_onEraseCallback->second))(value);
        }
        void onInsert(ValueType const &value)
        {
            if (m_onInsertCallback && m_onInsertCallback->first)
                (m_onInsertCallback->first->*(m_onInsertCallback->second))(value);
        }

        SetType m_set;
        size_t m_baselineCommandCount;
        mutable std::vector<Command> m_commands;
        std::pair<ObjectType *, void (ObjectType::*)()> *m_onChangedCallback;
        std::pair<ObjectType *, void (ObjectType::*)(ValueType const &)> *m_onEraseCallback;
        std::pair<ObjectType *, void (ObjectType::*)(ValueType const &)> *m_onInsertCallback;
    };
}

#endif
