// UdpMisc.h -- SOE UdpLibrary helper primitives (client side of the "SOE session protocol").
//
#ifndef SWG_NETWORK_UDPMISC_H
#define SWG_NETWORK_UDPMISC_H

#include <cstddef>
#include <cstdint>

namespace UdpMisc
{
    uint32_t Crc32(const void *data, size_t length, uint32_t seed);

    // returns bytes written (1, 3 or 7). buffer must have room for 7 bytes.
    size_t PutVariableValue(void *buffer, uint32_t value);
    // returns bytes consumed (1, 3 or 7). Caller must guarantee available bytes (use the checked variant).
    size_t GetVariableValue(const void *buffer, uint32_t *value);
    // Bounds-checked variant used by this code; returns 0 if the encoding runs past `available`.
    size_t GetVariableValueChecked(const void *buffer, size_t available, uint32_t *value);

    inline void PutValue16(uint8_t *p, uint16_t v)
    {
        p[0] = (uint8_t)(v >> 8);
        p[1] = (uint8_t)v;
    }
    inline void PutValue32(uint8_t *p, uint32_t v)
    {
        p[0] = (uint8_t)(v >> 24);
        p[1] = (uint8_t)(v >> 16);
        p[2] = (uint8_t)(v >> 8);
        p[3] = (uint8_t)v;
    }
    inline void PutValue64(uint8_t *p, uint64_t v)
    {
        PutValue32(p, (uint32_t)(v >> 32));
        PutValue32(p + 4, (uint32_t)v);
    }
    inline uint16_t GetValue16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
    inline uint32_t GetValue32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
    inline uint64_t GetValue64(const uint8_t *p) { return ((uint64_t)GetValue32(p) << 32) | GetValue32(p + 4); }

    // Millisecond clock: GetTickCount() plus a wrap counter in the high dword.
    int64_t Clock();
    // Test hook: replaces the clock source (nullptr restores GetTickCount). The differential tests inject the same
    // deterministic clock into this code and into the original machine code.
    typedef int64_t (*ClockSourceFn)();
    void SetClockSource(ClockSourceFn fn);
    // Elapsed ms between two clock stamps (ClockDiff, inlined all over the original): the 64-bit
    // difference is clamped to 2,000,000,000 (0x77359400) when positive and larger; a NEGATIVE difference is not clamped
    // and comes back as its low dword reinterpreted as int (so "now < start" yields a negative value, as in the original).
    inline int ClockElapsed(int64_t start, int64_t now)
    {
        const int64_t d = now - start;
        if (d >= 0 && d > 2000000000)
            return 2000000000;
        return (int)(uint32_t)(uint64_t)d;
    }

    // one step of the library's seeded PRNG (see above). Returns the NEW state (the original returns it in eax
    // SetupEncryptModel stores the low byte of it).
    int32_t RandomStep(int32_t *seed);
    int SyncStampShortDeltaTime(uint16_t stamp1, uint16_t stamp2);
    int SyncStampLongDeltaTime(uint32_t stamp1, uint32_t stamp2);

    // Deterministic PRNG for test-only loss simulation and connect codes (not from the binary).
    uint32_t Random();
    void SeedRandom(uint32_t seed);
}

#endif
