// PlayerArchive.h -- the value types of the PlayerObject AutoDelta packages that no other library provides, with their Archive::put / Archive::get overloads.
//
#ifndef SWG_CLIENT_GAME_OBJECT_PLAYERARCHIVE_H
#define SWG_CLIENT_GAME_OBJECT_PLAYERARCHIVE_H

#include "Archive.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <vector>

struct PlayerBitSet128
{
    uint32_t dwords[4];

    PlayerBitSet128() { dwords[0] = dwords[1] = dwords[2] = dwords[3] = 0; }
    bool test(unsigned bit) const { return bit < 128 && (dwords[bit >> 5] & (1u << (bit & 31))) != 0; }
    void set(unsigned bit, bool value = true)
    {
        if (bit >= 128)
            return;
        if (value)
            dwords[bit >> 5] |= 1u << (bit & 31);
        else
            dwords[bit >> 5] &= ~(1u << (bit & 31));
    }
    bool operator==(const PlayerBitSet128 &rhs) const
    {
        return dwords[0] == rhs.dwords[0] && dwords[1] == rhs.dwords[1] && dwords[2] == rhs.dwords[2] && dwords[3] == rhs.dwords[3];
    }
    bool operator!=(const PlayerBitSet128 &rhs) const { return !(*this == rhs); }
};

inline void put(Archive::ByteStream &target, const PlayerBitSet128 &source)
{
    Archive::put(target, static_cast<uint32_t>(4));
    for (int i = 0; i < 4; ++i)
        Archive::put(target, source.dwords[i]);
}

inline void get(Archive::ReadIterator &source, PlayerBitSet128 &target)
{
    uint32_t count = 0;
    Archive::get(source, count);
    PlayerBitSet128 result;
    for (uint32_t i = 0; i < count; ++i)
    {
        uint32_t dword = 0;
        Archive::get(source, dword);
        for (unsigned bit = 0; bit < 32; ++bit)
            if ((dword & (1u << bit)) != 0)
                result.set(i * 32 + bit);   // bits at 128 and above are dropped
    }
    target = result;
}

struct PlayerByteBitArray
{
    uint32_t allocatedBytes;   // +0xc
    std::vector<uint8_t> bytes;   // +4 / +8 (the in-use bytes)

    PlayerByteBitArray() : allocatedBytes(0), bytes() {}
    bool test(unsigned bit) const { return (bit >> 3) < bytes.size() && (bytes[bit >> 3] & (1u << (bit & 7))) != 0; }
    // the bits set among the in-use bytes (bytes.size * 8 bits, each one through test)
    int getSetBitCount() const
    {
        int count = 0;
        for (size_t bit = 0; bit < bytes.size() * 8; ++bit)
            if (test(static_cast<unsigned>(bit)))
                ++count;
        return count;
    }
    bool operator==(const PlayerByteBitArray &rhs) const { return allocatedBytes == rhs.allocatedBytes && bytes == rhs.bytes; }
    bool operator!=(const PlayerByteBitArray &rhs) const { return !(*this == rhs); }
};

inline void put(Archive::ByteStream &target, const PlayerByteBitArray &source)
{
    Archive::put(target, static_cast<uint32_t>(source.bytes.size()));
    Archive::put(target, source.allocatedBytes);
    for (size_t i = 0; i < source.bytes.size(); ++i)
        Archive::put(target, source.bytes[i]);
}

inline void get(Archive::ReadIterator &source, PlayerByteBitArray &target)
{
    uint32_t inUse = 0, allocated = 0;
    Archive::get(source, inUse);
    Archive::get(source, allocated);
    if (inUse > source.getSize())
        throw Archive::ReadException("Archive::get(PlayerByteBitArray) - length exceeds stream");
    target.bytes.assign(inUse, 0);
    target.allocatedBytes = allocated;
    for (uint32_t i = 0; i < inUse; ++i)
        Archive::get(source, target.bytes[i]);
}

struct PlayerQuestData
{
    NetworkId questGiver;   // +0
    uint8_t flags;          // +8
    uint16_t stepsA;        // +10
    uint16_t stepsB;        // +0xc
    uint32_t order;         // +0x10

    PlayerQuestData() : questGiver(), flags(0), stepsA(0), stepsB(0), order(0) {}
    bool operator==(const PlayerQuestData &rhs) const
    {
        return questGiver == rhs.questGiver && flags == rhs.flags && stepsA == rhs.stepsA && stepsB == rhs.stepsB && order == rhs.order;
    }
    bool operator!=(const PlayerQuestData &rhs) const { return !(*this == rhs); }
};

inline void put(Archive::ByteStream &target, const PlayerQuestData &source)
{
    put(target, source.questGiver);
    Archive::put(target, source.stepsA);
    Archive::put(target, source.stepsB);
    Archive::put(target, source.flags);
    Archive::put(target, source.order);
}

inline void get(Archive::ReadIterator &source, PlayerQuestData &target)
{
    get(source, target.questGiver);
    Archive::get(source, target.stepsA);
    Archive::get(source, target.stepsB);
    Archive::get(source, target.flags);
    Archive::get(source, target.order);
}

struct PlayerWaypoint
{
    uint32_t field0;        // shared data +0
    float x, y, z;          // location +8 / +0xc / +0x10
    NetworkId cell;         // location +0x18
    uint32_t planetCrc;     // location +0x20
    Unicode::String name;   // +0x28
    NetworkId objectId;     // +0x40
    uint8_t color;          // +0x34
    uint8_t active;         // +0x35

    PlayerWaypoint() : field0(0), x(0.0f), y(0.0f), z(0.0f), cell(), planetCrc(0), name(), objectId(), color(0), active(0) {}
    bool operator==(const PlayerWaypoint &rhs) const
    {
        return field0 == rhs.field0 && x == rhs.x && y == rhs.y && z == rhs.z && cell == rhs.cell && planetCrc == rhs.planetCrc && name == rhs.name && objectId == rhs.objectId &&
               color == rhs.color && active == rhs.active;
    }
    bool operator!=(const PlayerWaypoint &rhs) const { return !(*this == rhs); }
};

inline void put(Archive::ByteStream &target, const PlayerWaypoint &source)
{
    Archive::put(target, source.field0);
    Archive::put(target, source.x);
    Archive::put(target, source.y);
    Archive::put(target, source.z);
    put(target, source.cell);
    Archive::put(target, source.planetCrc);
    Archive::put(target, source.name);
    put(target, source.objectId);
    Archive::put(target, source.color);
    Archive::put(target, source.active);
}

inline void get(Archive::ReadIterator &source, PlayerWaypoint &target)
{
    PlayerWaypoint result;
    Archive::get(source, result.field0);
    Archive::get(source, result.x);
    Archive::get(source, result.y);
    Archive::get(source, result.z);
    get(source, result.cell);
    Archive::get(source, result.planetCrc);
    Archive::get(source, result.name);
    get(source, result.objectId);
    Archive::get(source, result.color);
    Archive::get(source, result.active);
    // a waypoint without an object id is the shared default waypoint in the original: the other fields that were read are dropped
    target = result.objectId.isValid() ? result : PlayerWaypoint();
}

#endif
