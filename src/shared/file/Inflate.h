// Inflate.h -- zlib-stream decompressor (RFC 1950/1951), written from the RFC; no external dependency, so no zlib
// vendoring/licence is needed.
#ifndef SWG_FILE_INFLATE_H
#define SWG_FILE_INFLATE_H
#include <cstddef>
#include <cstdint>
#include <vector>

// Decompresses a zlib stream. expectedSize is used to pre-size the output (and is checked by callers).
// Returns false on malformed input. Adler-32 is verified.
bool zlibInflate(const uint8_t *src, size_t srcLen, std::vector<uint8_t> &out, size_t expectedSize = 0);
#endif
