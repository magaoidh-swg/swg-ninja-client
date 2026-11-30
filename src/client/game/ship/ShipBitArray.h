// ShipBitArray.h -- the sharedFoundation BitArray as ShipObject::m_targetableSlotBitfield uses it (AutoDeltaVariableCallback<BitArray>, vtable).
//
#ifndef SWG_CLIENT_GAME_SHIP_SHIPBITARRAY_H
#define SWG_CLIENT_GAME_SHIP_SHIPBITARRAY_H

#include "CreatureArchive.h"
#include "PlayerArchive.h"

#include <algorithm>

struct ShipBitArray : public PlayerByteBitArray
{
    ShipBitArray() : PlayerByteBitArray() { grow(0x1f); }
    explicit ShipBitArray(int bits) : PlayerByteBitArray() { grow(bits); }

    void grow(int bits)
    {
        if (bits < 1)
        {
            if (bits == 0)
            {
                allocatedBytes = 0;
                bytes.clear();
            }
            return;
        }
        allocatedBytes = static_cast<uint32_t>(bits);
        const size_t newBytes = static_cast<size_t>(bits >> 3) + 1;
        if (bytes.size() < newBytes)
            bytes.resize(newBytes, 0);
    }

    bool testBit(int bit) const
    {
        if (bit < 0)
            return false;
        if (bytes.size() <= static_cast<size_t>(bit >> 3))
            return false;
        return (bytes[static_cast<size_t>(bit >> 3)] & (1 << (bit & 7))) != 0;
    }

    void setBit(int bit)
    {
        if (bit < 0)
            return;
        if (bytes.empty() || static_cast<int>(allocatedBytes) < bit)
            grow((std::max)(bit, 1));
        if (!bytes.empty())
            bytes[static_cast<size_t>(bit >> 3)] = static_cast<uint8_t>(bytes[static_cast<size_t>(bit >> 3)] | (1 << (bit & 7)));
    }

    void clearBit(int bit)
    {
        if (bit < 0 || static_cast<size_t>(bit >> 3) >= bytes.size() || bytes.empty())
            return;
        bytes[static_cast<size_t>(bit >> 3)] = static_cast<uint8_t>(bytes[static_cast<size_t>(bit >> 3)] & ~(1 << (bit & 7)));
    }

    bool operator==(const ShipBitArray &rhs) const
    {
        if (this == &rhs)
            return true;
        const size_t used = bytes.size();
        if (used < 1 || used != rhs.bytes.size())
        {
            const size_t most = (std::max)(bytes.size(), rhs.bytes.size());
            const int bits = static_cast<int>(most << 3);
            for (int i = 0; i < bits; ++i)
                if (rhs.testBit(i) != testBit(i))
                    return false;
            return true;
        }
        for (size_t i = 0; i < used; ++i)
            if (bytes[i] != rhs.bytes[i])
                return false;
        return true;
    }
    bool operator!=(const ShipBitArray &rhs) const { return !(*this == rhs); }
};

inline void put(Archive::ByteStream &target, const ShipBitArray &source) { put(target, static_cast<const PlayerByteBitArray &>(source)); }
inline void get(Archive::ReadIterator &source, ShipBitArray &target) { get(source, static_cast<PlayerByteBitArray &>(target)); }

#endif
