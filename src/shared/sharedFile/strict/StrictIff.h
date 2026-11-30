// StrictIff.h -- the one strict IFF reader of the project (the implementation behind CollisionIff, SkelIff and ApprIff).
//
//
//   * enterForm / enterChunk            required block: an absent or different one is a violation (the optional variants return false instead)
//   * exitForm / exitChunk              the form / chunk must be consumed completely (unless the policy says the strict test mode is off)
//   * readInt8 .. readFloat, readString every read is bounds checked against the chunk (truncated chunks are a violation)
//
// How a violation is reported is the CALLER's policy (StrictIff::Policy): sharedCollision keeps the retail Fatal(), the skeletal animation and appearance
// loaders throw their own exception types so a census can report every failing file instead of ending the process.  CollisionIff (src/shared/collision),
// SkelIff (src/client/skeletalAnimation) and ApprIff (src/client/appearance/empirical) are forwarding shims over these templates.
//
// The functions are templates over the Iff type: the project still has two Iff classes of the same name (the empirical reader src/shared/file, which
// the loaders use today, and the binary-bound one in src/shared/sharedFile) and both provide the members used here (enterForm(Tag), enterForm(),
// enterChunk, exitForm, exitChunk, atEndOfForm, isCurrentForm, getCurrentName, getChunkLengthLeft, read_*).  tests/sharedFileBound/strict_iff_test.cpp
// drives the bound Iff; the existing collision / skeletal / appearance censuses drive the empirical one.
#ifndef SWG_SHAREDFILE_STRICTIFF_H
#define SWG_SHAREDFILE_STRICTIFF_H

#include "Tag.h"

#include <cstdint>
#include <cstdlib>
#include <string>

namespace StrictIff
{
    // How a violated expectation is reported.
    struct Policy
    {
        void (*fail)(const std::string &message);   // throws or ends the process; it must not return
        bool (*strictConsumption)();                // exits verify complete consumption; nullptr = always (a test switch for the Fatal() users)
    };

    inline bool verifiesConsumption(const Policy &p) { return p.strictConsumption == nullptr || p.strictConsumption(); }

    // report and, should the policy return anyway, stop: a violation must never fall through
    inline void violation(const Policy &p, const std::string &message)
    {
        p.fail(message);
        std::abort();
    }

    // 4 characters of a tag ("0003"), '?' for non-printables (the isprint loop of every version Fatal in the original)
    inline std::string describe(Tag t)
    {
        std::string s(4, '?');
        for (int i = 0; i < 4; ++i)
        {
            const unsigned char c = static_cast<unsigned char>(t >> (24 - 8 * i));
            if (c >= 0x20 && c < 0x7f)
                s[static_cast<size_t>(i)] = static_cast<char>(c);
        }
        return s;
    }

    // the version digits of a version tag ("0005" -> 5); a violation when a character is not a digit
    inline int versionOf(Tag t, const Policy &p)
    {
        int v = 0;
        for (int i = 0; i < 4; ++i)
        {
            const char c = static_cast<char>(t >> (24 - 8 * i));
            if (c < '0' || c > '9')
                violation(p, "not a version tag: " + describe(t));
            v = v * 10 + (c - '0');
        }
        return v;
    }

    // what the next child is, for the messages
    template <class IffT>
    std::string describeNext(const IffT &iff)
    {
        if (iff.atEndOfForm())
            return "end of form";
        return describe(iff.getCurrentName()) + (iff.isCurrentForm() ? " (form)" : " (chunk)");
    }

    // ---- navigation ----------------------------------------------------------------------------------------------------------------

    // required FORM `name`
    template <class IffT>
    void enterForm(IffT &iff, Tag name, const Policy &p)
    {
        if (!iff.enterForm(name))
            violation(p, "expected FORM " + describe(name) + ", got " + describeNext(iff));
    }

    // FORM `name` if it is the next child (Iff::enterForm(name, true))
    template <class IffT>
    bool enterOptionalForm(IffT &iff, Tag name)
    {
        return iff.enterForm(name);
    }

    // the next child must be a FORM whose type is a four digit version tag; returns the version
    template <class IffT>
    int enterVersionForm(IffT &iff, const Policy &p)
    {
        if (iff.atEndOfForm() || !iff.isCurrentForm())
            violation(p, "expected a version FORM, got " + describeNext(iff));
        const int version = versionOf(iff.getCurrentName(), p);
        iff.enterForm();
        return version;
    }

    // children left in the form are unread data (would skip them silently)
    template <class IffT>
    void exitForm(IffT &iff, const Policy &p)
    {
        if (verifiesConsumption(p) && !iff.atEndOfForm())
            violation(p, "unconsumed child " + describeNext(iff) + " at end of FORM");
        iff.exitForm();
    }

    // required chunk `name`
    template <class IffT>
    void enterChunk(IffT &iff, Tag name, const Policy &p)
    {
        if (!iff.enterChunk(name))
            violation(p, "expected chunk " + describe(name) + ", got " + describeNext(iff));
    }

    template <class IffT>
    bool enterOptionalChunk(IffT &iff, Tag name)
    {
        return iff.enterChunk(name);
    }

    // bytes left in the chunk are unread data (would skip them silently)
    template <class IffT>
    void exitChunk(IffT &iff, const Policy &p)
    {
        if (verifiesConsumption(p) && iff.getChunkLengthLeft() != 0)
            violation(p, std::to_string(static_cast<long long>(iff.getChunkLengthLeft())) + " unconsumed bytes at end of chunk");
        iff.exitChunk();
    }

    // skip the next child (Iff::goForward)
    template <class IffT>
    void goForward(IffT &iff)
    {
        if (iff.isCurrentForm())
        {
            iff.enterForm();
            iff.exitForm();
        }
        else
        {
            iff.enterChunk();
            iff.exitChunk();
        }
    }

    // bounds checked reads (the original read_misc reads past the end of the chunk)

    template <class IffT>
    void requireBytes(const IffT &iff, long long count, const Policy &p)
    {
        const long long left = static_cast<long long>(iff.getChunkLengthLeft());
        if (left < count)
            violation(p, "truncated chunk: " + std::to_string(count) + " bytes wanted, " + std::to_string(left) + " left");
    }

    template <class IffT> int8_t   readInt8(IffT &iff, const Policy &p)   { requireBytes(iff, 1, p); return iff.read_int8(); }
    template <class IffT> uint8_t  readUint8(IffT &iff, const Policy &p)  { requireBytes(iff, 1, p); return iff.read_uint8(); }
    template <class IffT> int16_t  readInt16(IffT &iff, const Policy &p)  { requireBytes(iff, 2, p); return iff.read_int16(); }
    template <class IffT> uint16_t readUint16(IffT &iff, const Policy &p) { requireBytes(iff, 2, p); return iff.read_uint16(); }
    template <class IffT> int32_t  readInt32(IffT &iff, const Policy &p)  { requireBytes(iff, 4, p); return iff.read_int32(); }
    template <class IffT> uint32_t readUint32(IffT &iff, const Policy &p) { requireBytes(iff, 4, p); return iff.read_uint32(); }
    template <class IffT> float    readFloat(IffT &iff, const Policy &p)  { requireBytes(iff, 4, p); return iff.read_float(); }

    // a tag stored in chunk data (little endian: the bytes "NIAM" are the Tag MAIN)
    template <class IffT> Tag readTag(IffT &iff, const Policy &p) { return readUint32(iff, p); }

    // `count` floats (Iff::read_floatVector: 3, read_floatTransform: 12, read_floatQuaternion: 4)
    template <class IffT>
    void readFloats(IffT &iff, float *out, int count, const Policy &p)
    {
        requireBytes(iff, 4LL * count, p);
        for (int i = 0; i < count; ++i)
            out[i] = iff.read_float();
    }

    // NUL terminated string; `lenient`: the string may run to the end of the chunk without a terminator
    template <class IffT>
    std::string readString(IffT &iff, const Policy &p, bool lenient = false)
    {
        std::string s;
        for (;;)
        {
            if (lenient && iff.getChunkLengthLeft() == 0)
                break;
            const char c = static_cast<char>(readUint8(iff, p));
            if (!c)
                break;
            s += c;
        }
        return s;
    }
}

#endif
