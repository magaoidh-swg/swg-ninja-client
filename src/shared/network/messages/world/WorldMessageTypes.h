// WorldMessageTypes.h -- wire value types shared by the "world / space / misc" game messages.
#ifndef SWG_NETWORKMESSAGES_WORLD_WORLDMESSAGETYPES_H
#define SWG_NETWORKMESSAGES_WORLD_WORLDMESSAGETYPES_H

#include "GameMessageTypes.h"
#include "Quaternion.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include <string>

// ---- the "Packed*" helpers of sharedUtility (compact ship-space values) ------------------------------------------------
// The compress paths are x87 code in the client: float inputs are widened, multiplied in 53-bit precision (control word
// 0x27F) by a float constant and converted with __ftol (truncation); the clamp is the ordered/unordered compare sequence
// "x < lo ? lo : (x <= hi || unordered ? x : hi)". The code here replays exactly that with double arithmetic.

// Three int16 values; set() stores clamp(+-8000) * 4.0958748 for each coordinate.
struct PackedPosition
{
    int16_t x = 0, y = 0, z = 0;
    PackedPosition() = default;
    explicit PackedPosition(const Vector &v) { set(v); }
    void set(const Vector &v);
    Vector get() const; // scales each coordinate back by 8000/32767
};
void put(Archive::ByteStream &target, const PackedPosition &v);
void get(Archive::ReadIterator &source, PackedPosition &v);

// 4 x int8 (w,x,y,z of the Quaternion, w first -- the Quaternion member order) + PackedPosition.
struct PackedQuaternion
{
    int8_t w = 127, x = 0, y = 0, z = 0;
};
struct PackedTransform
{
    PackedQuaternion q;
    PackedPosition p;
    PackedTransform() = default;
    explicit PackedTransform(const Transform &t) { set(t); }
    void set(const Transform &t);
    Transform get() const;
    Quaternion getQuaternion() const; // multiplies by the float 1/127, then Quaternion::normalize
};
void put(Archive::ByteStream &target, const PackedTransform &v);
void get(Archive::ReadIterator &source, PackedTransform &v);

// int16 speed + uint16 PackedUnitVector (sign bits 15/14/13, x:6 bits at <<6, y:6 bits).
struct PackedVelocity
{
    int16_t speed = 0;
    uint16_t direction = 0;
    PackedVelocity() = default;
    explicit PackedVelocity(const Vector &v) { set(v); }
    void set(const Vector &v);
    Vector get() const;
};
void put(Archive::ByteStream &target, const PackedVelocity &v);
void get(Archive::ReadIterator &source, PackedVelocity &v);

// int8 rate: clamp(+-pi/2) * (127 / (pi/2)).  ShipUpdateTransformMessage packs its rotation rates this way.
struct PackedRotationRate
{
    int8_t value = 0;
    void set(float rate);
    float get() const;
};

// NebulaLightningData (CreateNebulaLightningMessage member; pack, unpack)
struct NebulaLightningData
{
    uint16_t lightningId = 0;
    int32_t nebulaId = 0;
    uint32_t syncStampStart = 0;
    uint32_t syncStampEnd = 0;
    NetworkVector endpoint0;
    NetworkVector endpoint1;
};
void put(Archive::ByteStream &target, const NebulaLightningData &v);
void get(Archive::ReadIterator &source, NebulaLightningData &v);

// StringId on the wire (AutoVariable vtable, pack)
struct StringIdWire
{
    std::string table;
    uint32_t textIndex = 0; // written as given, but ignored by the unpack (always 0 on the wire in captures/Core3)
    std::string text;
};
void put(Archive::ByteStream &target, const StringIdWire &v);
void get(Archive::ReadIterator &source, StringIdWire &v);

// AIPathInfo node: u32 + u8 (element of AutoArray, pack, unpack)
struct AIPathNode
{
    uint32_t nodeId = 0;
    uint8_t flag = 0;
};
void put(Archive::ByteStream &target, const AIPathNode &v);
void get(Archive::ReadIterator &source, AIPathNode &v);

// AutoArray<bool>: u32 count + one byte per element. std::vector<bool> has no usable proxies for the generic
// AutoArray, so the elements are carried as uint8_t 0/1.
struct BoolByte
{
    uint8_t v = 0;
};
void put(Archive::ByteStream &target, const BoolByte &v);
void get(Archive::ReadIterator &source, BoolByte &v);

// Conversion between the wire transform (NetTransform: quaternion x,y,z,w + position) and the math Transform.
NetTransform toNetTransform(const Transform &t);
Transform fromNetTransform(const NetTransform &t);

// AutoVariable<Transform>: the original object keeps the 3x4 matrix and converts to / from the wire quaternion + position
// while packing / unpacking. Wrapping the math Transform keeps that behaviour (a round trip through the
// matrix is not bit-exact for the quaternion) without defining put/get for Transform itself.
struct WireTransform
{
    Transform transform;
    WireTransform() : transform() {}
    explicit WireTransform(const Transform &t) : transform(t) {}
};
void put(Archive::ByteStream &target, const WireTransform &v);
void get(Archive::ReadIterator &source, WireTransform &v);

#endif
