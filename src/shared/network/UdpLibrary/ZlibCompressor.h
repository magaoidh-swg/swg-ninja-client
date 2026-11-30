// ZlibCompressor.h -- the compressor behind the UdpLibrary "user supplied" encrypt pass (packet compression).
//
#ifndef SWG_NETWORK_ZLIBCOMPRESSOR_H
#define SWG_NETWORK_ZLIBCOMPRESSOR_H

#include <cstddef>
#include <cstdint>

namespace ZlibCompressor
{
    // Returns compressed size, or -1 if it would not fit in destLen (mirrors semantics).
    int compress(const uint8_t *src, int srcLen, uint8_t *dest, int destLen);
    // Returns expanded size, or -1 on malformed input / output larger than destLen (mirrors).
    int expand(const uint8_t *src, int srcLen, uint8_t *dest, int destLen);
}

#endif
