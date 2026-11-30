// UdpMisc.cpp -- see UdpMisc.h.
#include "UdpMisc.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace
{
    // Reflected CRC-32 table (poly 0xEDB88320). The client carries this exact table (first entries
    // 00000000 77073096 EE0E612C 990951BA, same as engine3's protodetail::crcTable).
    struct ReflectedTable
    {
        uint32_t t[256];
        ReflectedTable()
        {
            for (uint32_t i = 0; i < 256; ++i)
            {
                uint32_t c = i;
                for (int k = 0; k < 8; ++k)
                    c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
                t[i] = c;
            }
        }
    };
    const ReflectedTable &table()
    {
        static const ReflectedTable instance;
        return instance;
    }

    uint32_t s_random = 0x13572468u;

    // state (wrap counter) and (last tick)
    uint32_t s_clockHigh = 0;
    uint32_t s_clockLastTick = 0;
    UdpMisc::ClockSourceFn s_clockSource = nullptr;
}

uint32_t UdpMisc::Crc32(const void *data, size_t length, uint32_t seed)
{
    const uint32_t *t = table().t;
    uint32_t crc = 0xFFFFFFFFu;
    // seed bytes, least significant first
    for (int i = 0; i < 4; ++i)
        crc = t[(crc ^ (seed >> (8 * i))) & 0xFF] ^ (crc >> 8);
    const uint8_t *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < length; ++i)
        crc = t[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

size_t UdpMisc::PutVariableValue(void *buffer, uint32_t value)
{
    uint8_t *p = static_cast<uint8_t *>(buffer);
    if (value < 0xFE)
    {
        p[0] = (uint8_t)value;
        return 1;
    }
    if (value < 0xFFFF)
    {
        p[0] = 0xFF;
        PutValue16(p + 1, (uint16_t)value);
        return 3;
    }
    p[0] = 0xFF;
    p[1] = 0xFF;
    p[2] = 0xFF;
    PutValue32(p + 3, value);
    return 7;
}

size_t UdpMisc::GetVariableValue(const void *buffer, uint32_t *value)
{
    const uint8_t *p = static_cast<const uint8_t *>(buffer);
    if (p[0] == 0xFF)
    {
        if (p[1] == 0xFF && p[2] == 0xFF)
        {
            *value = GetValue32(p + 3);
            return 7;
        }
        *value = GetValue16(p + 1);
        return 3;
    }
    *value = p[0];
    return 1;
}

size_t UdpMisc::GetVariableValueChecked(const void *buffer, size_t available, uint32_t *value)
{
    const uint8_t *p = static_cast<const uint8_t *>(buffer);
    if (available < 1)
        return 0;
    if (p[0] != 0xFF)
    {
        *value = p[0];
        return 1;
    }
    if (available < 3)
        return 0;
    if (p[1] == 0xFF && p[2] == 0xFF)
    {
        if (available < 7)
            return 0;
        *value = GetValue32(p + 3);
        return 7;
    }
    *value = GetValue16(p + 1);
    return 3;
}

int64_t UdpMisc::Clock()
{
    if (s_clockSource)
        return s_clockSource();
    const uint32_t tick = GetTickCount();
    if (tick < s_clockLastTick)
        ++s_clockHigh;
    s_clockLastTick = tick;
    return (int64_t)(((uint64_t)s_clockHigh << 32) | tick);
}

void UdpMisc::SetClockSource(ClockSourceFn fn)
{
    s_clockSource = fn;
}

int32_t UdpMisc::RandomStep(int32_t *seed)
{
    // idiv by 0x1F31D, then the multiplications by 16807 and 2836 expanded by the compiler.
    const int32_t s = *seed;
    const int32_t hi = s / 127773;
    const int32_t lo = s % 127773;
    int32_t r = (int32_t)((uint32_t)lo * 16807u - (uint32_t)hi * 2836u + 0x7Bu);
    if (r <= 0)
        r = (int32_t)((uint32_t)r + 0x7FFFFFFFu);
    *seed = r;
    return r;
}

int UdpMisc::SyncStampShortDeltaTime(uint16_t stamp1, uint16_t stamp2)
{
    const uint16_t d = (uint16_t)(stamp1 - stamp2);
    return d > 0x7FFF ? 0xFFFF - d : d;
}

int UdpMisc::SyncStampLongDeltaTime(uint32_t stamp1, uint32_t stamp2)
{
    const uint32_t d = stamp1 - stamp2;
    return d > 0x7FFFFFFFu ? (int)(0xFFFFFFFFu - d) : (int)d;
}

uint32_t UdpMisc::Random()
{
    // xorshift32
    uint32_t x = s_random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_random = x;
    return x;
}

void UdpMisc::SeedRandom(uint32_t seed)
{
    s_random = seed ? seed : 0x13572468u;
}
