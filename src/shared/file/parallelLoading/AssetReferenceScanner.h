// AssetReferenceScanner.h -- finds the file names an IFF file refers to, for reading them ahead (improvement; no original counterpart).
//
// The loaders of the client are not thread safe, so the read-ahead does not parse the formats.  It only looks for the strings an object template, an
// appearance, a mesh or a shader template carries for the files it loads next (NUL terminated ASCII paths such as "appearance/mesh/foo.msh",
// "shader/foo.sht", "texture/foo.dds").  A name found here is only a guess: it is read ahead if the archives have it, and when nobody opens it the bytes
// are dropped again.  What the game reads is never decided here.
#ifndef SWG_FILE_PARALLELLOADING_ASSETREFERENCESCANNER_H
#define SWG_FILE_PARALLELLOADING_ASSETREFERENCESCANNER_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace AssetReferenceScanner
{
    // true for an IFF file ("FORM" first)
    bool isIff(const uint8_t *data, size_t length);
    // appends the referenced names (lower case, '/' separated) in the order they appear, at most `maximumNames`; only the first `maximumBytes` are scanned
    void scan(const uint8_t *data, size_t length, std::vector<std::string> &names, size_t maximumNames = 256, size_t maximumBytes = 1u << 20);
}

#endif
