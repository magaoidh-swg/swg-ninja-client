// WorldMessageTypes.cpp -- see WorldMessageTypes.h.
#include "WorldMessageTypes.h"

#include "Quaternion.h"

#include <climits>
#include <cmath>
#include <cstring>

namespace
{
    // The original's float constants, given by their bit patterns so that this code cannot drift from them.
    float bitsToFloat(uint32_t u)
    {
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    }
    const double kPosScale = bitsToFloat(0x40831168u);
    const double kPosMax = 8000.0;
    const double kPosUnscale = bitsToFloat(0x3E7A01F4u);
    const double kQuatUnscale = bitsToFloat(0x3C010204u);
    const double kVelUnscale = bitsToFloat(0x3C800100u);
    const double kVelScale = bitsToFloat(0x427FFE00u);
    const double kVelMax = 512.0;
    const double kUnitVectorSum = 62.0;
    const double kUnitVectorZ = 63.0;
    const double k127 = 127.0;
    const float kPiOver2 = 1.5707964f;

    // __ftol: x87 FISTP in truncation mode to 64 bits. NaN / out-of-range give 0x8000000000000000.
    long long ftol(double d)
    {
        if (!(d > -9223372036854775808.0 && d < 9223372036854775808.0))
            return LLONG_MIN;
        return static_cast<long long>(d);
    }
    int16_t lo16(long long v) { return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint64_t>(v) & 0xFFFFu)); }
    int8_t lo8(long long v) { return static_cast<int8_t>(static_cast<uint8_t>(static_cast<uint64_t>(v) & 0xFFu)); }

    // The client's clamp sequence (FCOMP; "test ah,5"; ...): v < lo -> lo; else v <= hi or unordered -> v; else hi.
    // Same as the helper used for the rotation rates.
    double clampX87(double v, double lo, double hi)
    {
        if (v < lo)
            return lo;
        if (!(v > hi))
            return v;
        return hi;
    }

    int16_t packPos(float v) { return lo16(ftol(clampX87(static_cast<double>(v), -kPosMax, kPosMax) * kPosScale)); }
    int8_t packQuatComponent(float v) { return lo8(ftol(clampX87(static_cast<double>(v), -1.0, 1.0) * k127)); }
    float unpackPos(int16_t v) { return static_cast<float>(static_cast<double>(v) * kPosUnscale); }
}

// ---- PackedPosition ---------------------------------------------------------------------------------------------------
// set from a Vector; also the position half
void PackedPosition::set(const Vector &v)
{
    x = packPos(v.x);
    y = packPos(v.y);
    z = packPos(v.z);
}

// position half
Vector PackedPosition::get() const
{
    return Vector(unpackPos(x), unpackPos(y), unpackPos(z));
}

// AutoVariable<PackedPosition> pack / unpack
void put(Archive::ByteStream &target, const PackedPosition &v)
{
    Archive::put(target, v.x);
    Archive::put(target, v.y);
    Archive::put(target, v.z);
}
void get(Archive::ReadIterator &source, PackedPosition &v)
{
    Archive::get(source, v.x);
    Archive::get(source, v.y);
    Archive::get(source, v.z);
}

// ---- PackedTransform ----------------------------------------------------------------------------------------------------
// Quaternion(transform) -> 4 clamped bytes (w,x,y,z), then the translation (matrix[0][3], [1][3], [2][3])
void PackedTransform::set(const Transform &t)
{
    const Quaternion quat(t);
    q.w = packQuatComponent(quat.w);
    q.x = packQuatComponent(quat.x);
    q.y = packQuatComponent(quat.y);
    q.z = packQuatComponent(quat.z);
    p.x = packPos(t.matrix[0][3]);
    p.y = packPos(t.matrix[1][3]);
    p.z = packPos(t.matrix[2][3]);
}

// bytes * (1/127 as a float constant, multiplied in 53-bit precision), Quaternion(w,x,y,z), normalize
Quaternion PackedTransform::getQuaternion() const
{
    Quaternion quat(static_cast<float>(static_cast<double>(q.w) * kQuatUnscale), static_cast<float>(static_cast<double>(q.x) * kQuatUnscale),
                    static_cast<float>(static_cast<double>(q.y) * kQuatUnscale), static_cast<float>(static_cast<double>(q.z) * kQuatUnscale));
    quat.normalize();
    return quat;
}

// translation from the three int16, then Quaternion::getTransformPreserveTranslation
Transform PackedTransform::get() const
{
    Transform ret(Transform::IF_none);
    const Vector pos = p.get();
    ret.matrix[0][3] = pos.x;
    ret.matrix[1][3] = pos.y;
    ret.matrix[2][3] = pos.z;
    getQuaternion().getTransformPreserveTranslation(&ret);
    return ret;
}

// AutoVariable<PackedTransform> pack / unpack: 4 x int8 then 3 x int16
void put(Archive::ByteStream &target, const PackedTransform &v)
{
    Archive::put(target, v.q.w);
    Archive::put(target, v.q.x);
    Archive::put(target, v.q.y);
    Archive::put(target, v.q.z);
    Archive::put(target, v.p.x);
    Archive::put(target, v.p.y);
    Archive::put(target, v.p.z);
}
void get(Archive::ReadIterator &source, PackedTransform &v)
{
    Archive::get(source, v.q.w);
    Archive::get(source, v.q.x);
    Archive::get(source, v.q.y);
    Archive::get(source, v.q.z);
    Archive::get(source, v.p.x);
    Archive::get(source, v.p.y);
    Archive::get(source, v.p.z);
}

// ---- PackedVelocity -------------------------------------------------------------------------------------------------------
void PackedVelocity::set(const Vector &v)
{
    const double dx = v.x, dy = v.y, dz = v.z;
    const double mag = std::sqrt((dz * dz + dy * dy) + dx * dx); // FMUL/FADDP/FSQRT in 53-bit precision, never rounded to float
    speed = lo16(ftol(clampX87(mag, -kVelMax, kVelMax) * kVelScale));

    // zero magnitude (FCOM equal) selects Vector::unitZ; NaN falls into the division
    float ux, uy, uz;
    if (mag == 0.0)
    {
        ux = 0.0f;
        uy = 0.0f;
        uz = 1.0f;
    }
    else
    {
        const double inv = 1.0 / mag;
        ux = static_cast<float>(inv * dx);
        uy = static_cast<float>(inv * dy);
        uz = static_cast<float>(inv * dz);
    }

    // PackedUnitVector::set
    uint16_t value = 0;
    if (ux < 0.0f)
    {
        ux = -ux;
        value = 0x8000;
    }
    if (uy < 0.0f)
    {
        uy = -uy;
        value = static_cast<uint16_t>(value | 0x4000);
    }
    if (uz < 0.0f)
    {
        uz = -uz;
        value = static_cast<uint16_t>(value | 0x2000);
    }
    const double sum = (static_cast<double>(uz) + static_cast<double>(uy)) + static_cast<double>(ux);
    const double w = kUnitVectorSum / sum;
    const uint32_t a = static_cast<uint32_t>(static_cast<uint64_t>(ftol(w * static_cast<double>(ux))) & 0xFFFFu); // the original keeps the low 16 bits
    const uint32_t b = static_cast<uint32_t>(static_cast<uint64_t>(ftol(w * static_cast<double>(uy))) & 0xFFFFFFFFu);
    value = static_cast<uint16_t>(value | static_cast<uint16_t>((a << 6) | b));
    direction = value;
}

Vector PackedVelocity::get() const
{
    double x = static_cast<double>((direction >> 6) & 0x3F);
    double y = static_cast<double>(direction & 0x3F);
    double z = (kUnitVectorZ - x) - y;
    if (direction & 0x8000) x = -x;
    if (direction & 0x4000) y = -y;
    if (direction & 0x2000) z = -z;
    Vector dir(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    dir.normalize();
    const double s = static_cast<double>(speed) * kVelUnscale;
    return Vector(static_cast<float>(static_cast<double>(dir.x) * s), static_cast<float>(static_cast<double>(dir.y) * s),
                  static_cast<float>(static_cast<double>(dir.z) * s));
}

// AutoVariable<PackedVelocity> pack / unpack
void put(Archive::ByteStream &target, const PackedVelocity &v)
{
    Archive::put(target, v.speed);
    Archive::put(target, v.direction);
}
void get(Archive::ReadIterator &source, PackedVelocity &v)
{
    Archive::get(source, v.speed);
    Archive::get(source, v.direction);
}

// ---- PackedRotationRate ----------------------------------------------------------------------------------------------------
// ShipUpdateTransformMessage ctor (helper clamp): (127 / pi_over_2) * clamp(rate, -pi_over_2, pi_over_2), truncated
void PackedRotationRate::set(float rate)
{
    const double c = clampX87(static_cast<double>(rate), -static_cast<double>(kPiOver2), static_cast<double>(kPiOver2));
    value = lo8(ftol(c * (k127 / static_cast<double>(kPiOver2))));
}

// pi_over_2 * (1/127) * (int8), computed in 53-bit precision
float PackedRotationRate::get() const
{
    return static_cast<float>((static_cast<double>(kPiOver2) * kQuatUnscale) * static_cast<double>(value));
}

// ---- NebulaLightningData ---------------------------------------------------------------------------------------------------
// AutoVariable pack / unpack
void put(Archive::ByteStream &target, const NebulaLightningData &v)
{
    Archive::put(target, v.lightningId);
    Archive::put(target, v.nebulaId);
    Archive::put(target, v.syncStampStart);
    Archive::put(target, v.syncStampEnd);
    put(target, v.endpoint0);
    put(target, v.endpoint1);
}
void get(Archive::ReadIterator &source, NebulaLightningData &v)
{
    Archive::get(source, v.lightningId);
    Archive::get(source, v.nebulaId);
    Archive::get(source, v.syncStampStart);
    Archive::get(source, v.syncStampEnd);
    get(source, v.endpoint0);
    get(source, v.endpoint1);
}

// ---- StringId ------------------------------------------------------------------------------------------------------------------
// pack: table string, u32 at +0x18, key string; unpack uses the same order
void put(Archive::ByteStream &target, const StringIdWire &v)
{
    Archive::put(target, v.table);
    Archive::put(target, v.textIndex);
    Archive::put(target, v.text);
}
// unpack: table string, a u32 that is read and DISCARDED, text string; the resulting StringId object has textIndex 0
void get(Archive::ReadIterator &source, StringIdWire &v)
{
    uint32_t discarded = 0;
    Archive::get(source, v.table);
    Archive::get(source, discarded);
    Archive::get(source, v.text);
    v.textIndex = 0;
}

// ---- AIPathNode / BoolByte ------------------------------------------------------------------------------------------------------
// pack / unpack
void put(Archive::ByteStream &target, const AIPathNode &v)
{
    Archive::put(target, v.nodeId);
    Archive::put(target, v.flag);
}
void get(Archive::ReadIterator &source, AIPathNode &v)
{
    Archive::get(source, v.nodeId);
    Archive::get(source, v.flag);
}
void put(Archive::ByteStream &target, const BoolByte &v) { Archive::put(target, v.v); }
void get(Archive::ReadIterator &source, BoolByte &v) { Archive::get(source, v.v); }

// Transform <-> wire form (AutoVariable<Transform> pack / unpack)
NetTransform toNetTransform(const Transform &t)
{
    const Quaternion q(t);
    NetTransform n;
    n.rotation.x = q.x;
    n.rotation.y = q.y;
    n.rotation.z = q.z;
    n.rotation.w = q.w;
    n.position.x = t.matrix[0][3];
    n.position.y = t.matrix[1][3];
    n.position.z = t.matrix[2][3];
    return n;
}

Transform fromNetTransform(const NetTransform &n)
{
    // any NaN component (_isnan) -> identity quaternion; Quaternion::getTransform zeroes the translation
    // the position is then written element by element
    Quaternion q(n.rotation.w, n.rotation.x, n.rotation.y, n.rotation.z);
    if (std::isnan(n.rotation.w) || std::isnan(n.rotation.x) || std::isnan(n.rotation.y) || std::isnan(n.rotation.z))
        q = Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
    Transform t(Transform::IF_none);
    q.getTransform(&t);
    t.matrix[0][3] = n.position.x;
    t.matrix[1][3] = n.position.y;
    t.matrix[2][3] = n.position.z;
    return t;
}

void put(Archive::ByteStream &target, const WireTransform &v) { put(target, toNetTransform(v.transform)); }
void get(Archive::ReadIterator &source, WireTransform &v)
{
    NetTransform n;
    get(source, n);
    v.transform = fromNetTransform(n);
}
