// Crc.h -- SOE name CRC.
#ifndef SWG_FOUNDATION_CRC_H
#define SWG_FOUNDATION_CRC_H

#include <cstdint>
#include <cstddef>
#include <string>

class Crc
{
public:
    static const uint32_t crcInit = 0xFFFFFFFFu;
    static uint32_t calculate(const void *data, size_t length, uint32_t init = crcInit);
    static uint32_t calculate(const char *nullTerminated);
    // lower-cases ASCII, then calculate(). Backslash handling is NOT applied (unverified).
    static uint32_t normalizeAndCalculate(const char *nullTerminated);
    static std::string normalize(const std::string &s);
};

#endif
