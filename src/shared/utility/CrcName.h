// CrcName.h -- the "one-file adapter" for CrcString / PersistentCrcString / TemporaryCrcString.
//
// Interim contract: name keys stay std::string + uint32_t in this class.  Since
// the shared-foundation-core merge, normalize/crc delegate to the sharedFoundation CrcString (swg_shared_foundation_core);
// replacing the class itself with PersistentCrcString is still open (this file is the only place to change).
//
#ifndef SWG_SHARED_UTILITY_CRCNAME_H
#define SWG_SHARED_UTILITY_CRCNAME_H

#include "CrcString.h"   // sharedFoundation (src/shared/foundation)
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>

class CrcName
{
public:
    CrcName() : crc_(CrcString::rawCrc("")) {}
    explicit CrcName(const char *s, bool applyNormalize = true) { set(s, applyNormalize); }
    explicit CrcName(const std::string &s, bool applyNormalize = true) { set(s.c_str(), applyNormalize); }

    void set(const char *s, bool applyNormalize = true)
    {
        str_ = applyNormalize ? normalize(s) : std::string(s);
        crc_ = CrcString::rawCrc(str_.c_str());
    }

    const char *getString() const { return str_.c_str(); }
    uint32_t getCrc() const { return crc_; }

    static std::string normalize(const char *in)
    {
        std::vector<char> out(std::strlen(in) + 1);   // the normalized form is never longer than the input
        CrcString::normalize(out.data(), in);
        return std::string(out.data());
    }

    bool operator<(const CrcName &r) const
    {
        if (crc_ < r.crc_) return true;
        if (crc_ > r.crc_) return false;
        return std::strcmp(getString(), r.getString()) < 0;
    }
    bool operator==(const CrcName &r) const { return crc_ == r.crc_ && std::strcmp(getString(), r.getString()) == 0; }
    bool operator!=(const CrcName &r) const { return !(*this == r); }

private:
    std::string str_;
    uint32_t crc_;
};

#endif
