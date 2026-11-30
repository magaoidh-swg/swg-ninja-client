// AppearanceSummary.h -- canonical one-line summary of a parsed appearance asset, byte-identical to the Python reference
// canon. Used by tests/appearance for the C++ <-> Python cross-check and by the appearance_dump tool.
#ifndef SWG_APPEARANCE_APPEARANCESUMMARY_H
#define SWG_APPEARANCE_APPEARANCESUMMARY_H

#include "AppearanceCommon.h"

namespace swg_empirical {

// ext is the lower-case extension including the dot: .apt .msh .lod .cmp .sht .eft .dds .psh .vsh
// Throws AppearanceError if the file does not parse (strict, full consumption).
std::string canonicalSummary(const std::string &ext, const std::vector<uint8_t> &bytes);

} // namespace swg_empirical

#endif
