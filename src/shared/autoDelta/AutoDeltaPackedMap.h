// AutoDeltaPackedMap.h -- AutoDeltaPackedMap<K, V>: an AutoDeltaMap whose DELTA is simply the whole map.
//
#ifndef SWG_SHARED_AUTODELTA_AUTODELTAPACKEDMAP_H
#define SWG_SHARED_AUTODELTA_AUTODELTAPACKEDMAP_H

#include "AutoDeltaMap.h"

namespace Archive
{
    template <class KeyType, typename ValueType, typename ObjectType = DefaultObjectType>
    class AutoDeltaPackedMap : public AutoDeltaMap<KeyType, ValueType, ObjectType>
    {
    public:
        AutoDeltaPackedMap() : AutoDeltaMap<KeyType, ValueType, ObjectType>(), onChangedCallback(0) {}
        AutoDeltaPackedMap(const AutoDeltaPackedMap &source) : AutoDeltaMap<KeyType, ValueType, ObjectType>(source), onChangedCallback(0) {}
        ~AutoDeltaPackedMap() { delete onChangedCallback; }

        virtual void packDelta(ByteStream &target) const { AutoDeltaMap<KeyType, ValueType, ObjectType>::pack(target); }
        virtual void unpackDelta(ReadIterator &source)
        {
            AutoDeltaMap<KeyType, ValueType, ObjectType>::unpack(source);
            onChanged();
        }

        void setOnChanged(ObjectType *owner, void (ObjectType::*cb)())
        {
            delete onChangedCallback;
            onChangedCallback = new std::pair<ObjectType *, void (ObjectType::*)()>(owner, cb);
        }

    private:
        AutoDeltaPackedMap &operator=(const AutoDeltaPackedMap &);

        void onChanged()
        {
            if (onChangedCallback && onChangedCallback->first)
                (onChangedCallback->first->*(onChangedCallback->second))();
        }

        std::pair<ObjectType *, void (ObjectType::*)()> *onChangedCallback;
    };
}

#endif
