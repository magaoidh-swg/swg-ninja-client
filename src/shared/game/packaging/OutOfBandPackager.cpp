// OutOfBandPackager.cpp -- see OutOfBandPackager.h.
#include "OutOfBandPackager.h"

#include "AuctionToken.h"
#include "AuctionTokenArchive.h"
#include "OutOfBand.h"
#include "ProsePackage.h"
#include "ProsePackageArchive.h"
#include "StringIdArchive.h"
#include "Archive.h"
#include "Unicode.h"
#include "UtilityDiag.h"
#include "WaypointData.h"
#include "WaypointDataArchive.h"

#include <cstring>
#include <memory>

namespace
{
    // body: u32 count, then per element std::string (Archive framing) + Unicode::String
    void putAttributes(Archive::ByteStream &bs, const OutOfBandPackager::AttributeVector &attribs)
    {
        const int count = static_cast<int>(attribs.size());
        Archive::put(bs, count);
        for (int i = 0; i < count; ++i)
        {
            Archive::put(bs, attribs[static_cast<size_t>(i)].first);
            Archive::put(bs, attribs[static_cast<size_t>(i)].second);
        }
    }

    // case 3: u32 count, then per element std::string + Unicode::String
    void getAttributes(Archive::ReadIterator &ri, OutOfBandPackager::AttributeVector &out)
    {
        int count = 0;
        Archive::get(ri, count);
        for (int i = 0; i < count; ++i)
        {
            std::pair<std::string, Unicode::String> element;
            Archive::get(ri, element.first);
            Archive::get(ri, element.second);
            out.push_back(element);
        }
    }

    template <typename Payload>
    void keepOrDrop(std::unique_ptr<Payload> payload, unsigned char typeId, int position, OutOfBandPackager::OobTypes type, OutOfBandPackager::OutOfBandBaseVector &result)
    {
        if (type != OutOfBandPackager::OT_numTypes && type != typeId)
            return;                                                                             // decoded and discarded
        result.push_back(new OutOfBand<Payload>(static_cast<char>(typeId), position, payload.release()));
    }
}

void OutOfBandPackager::pack(const Archive::ByteStream &source, unsigned char typeId, int position, Unicode::String &target)
{
    Archive::ByteStream package;
    Archive::put(package, typeId);
    Archive::put(package, position);
    package.put(source.getBuffer(), source.getSize());

    // pad out the buffer to fit perfectly in a unicode string
    const int skipRemainder = static_cast<int>(package.getSize() % sizeof(Unicode::unicode_char_t));
    for (int i = 0; i < skipRemainder; ++i)
        Archive::put(package, static_cast<unsigned char>(0));

    const size_t unitCount = package.getSize() / sizeof(Unicode::unicode_char_t);

    // note the size of the skip remainder padding so the unpacking function can advance over it
    target.append(1, static_cast<Unicode::unicode_char_t>(static_cast<unsigned short>(skipRemainder)));
    for (size_t i = 0; i < unitCount; ++i)
    {
        Unicode::unicode_char_t unit;
        std::memcpy(&unit, package.getBuffer() + i * sizeof(unit), sizeof(unit));
        target.push_back(unit);
    }
}

void OutOfBandPackager::pack(const AttributeVector &attribs, int position, Unicode::String &targetOob)
{
    Archive::ByteStream bs;
    putAttributes(bs, attribs);
    pack(bs, OT_objectAttributes, position, targetOob);
}

void OutOfBandPackager::pack(const AuctionToken &token, int position, Unicode::String &targetOob)
{
    Archive::ByteStream bs;
    Archive::put(bs, token);
    pack(bs, OT_auctionToken, position, targetOob);
}

void OutOfBandPackager::pack(const ProsePackage &pp, int position, Unicode::String &targetOob)
{
    Archive::ByteStream bs;
    Archive::put(bs, pp);
    pack(bs, OT_prosePackage, position, targetOob);
}

void OutOfBandPackager::pack(const WaypointDataBase &waypointData, int position, Unicode::String &targetOob)
{
    Archive::ByteStream bs;
    Archive::put(bs, waypointData);
    pack(bs, OT_waypointData, position, targetOob);
}

void OutOfBandPackager::pack(const StringId &stringId, int position, Unicode::String &targetOob)
{
    Archive::ByteStream bs;
    Archive::put(bs, stringId);
    pack(bs, OT_stringId, position, targetOob);
}

void OutOfBandPackager::pack(const std::string &str, int position, Unicode::String &targetOob)
{
    Archive::ByteStream bs;
    Archive::put(bs, str);
    pack(bs, OT_string, position, targetOob);
}

OutOfBandPackager::OutOfBandBaseVector OutOfBandPackager::unpack(const Unicode::String &source, OobTypes type, int count)
{
    OutOfBandBaseVector result;
    if (source.empty())
        return result;

    const unsigned char *const buf = reinterpret_cast<const unsigned char *>(source.data());
    const size_t buflen = source.size() * sizeof(Unicode::unicode_char_t);

    Archive::ByteStream bs(buf, buflen);
    Archive::ReadIterator ri(bs);

    unsigned char typeId = 0;
    int position = 0;
    int numUnpacked = 0;

    try
    {
        while (ri.getSize())
        {
            if (count > 0 && numUnpacked >= count)
                break;

            unsigned short skipRemainder = 0;
            Archive::get(ri, skipRemainder);
            Archive::get(ri, typeId);
            Archive::get(ri, position);

            switch (typeId)
            {
            case OT_prosePackage:
            {
                std::unique_ptr<ProsePackage> pp(new ProsePackage);
                Archive::get(ri, *pp);
                keepOrDrop(std::move(pp), typeId, position, type, result);
            }
            break;

            case OT_auctionToken:
            {
                std::unique_ptr<AuctionToken> token(new AuctionToken);
                Archive::get(ri, *token);
                keepOrDrop(std::move(token), typeId, position, type, result);
            }
            break;

            case OT_objectAttributes:
            {
                std::unique_ptr<AttributeVector> av(new AttributeVector);
                getAttributes(ri, *av);
                keepOrDrop(std::move(av), typeId, position, type, result);
            }
            break;

            case OT_waypointData:
            {
                std::unique_ptr<WaypointDataBase> waypointData(new WaypointDataBase);
                Archive::get(ri, *waypointData);
                keepOrDrop(std::move(waypointData), typeId, position, type, result);
            }
            break;

            case OT_string:
            {
                std::unique_ptr<std::string> str(new std::string);
                Archive::get(ri, *str);
                keepOrDrop(std::move(str), typeId, position, type, result);
            }
            break;

            case OT_object:
                break;                                                  // the original has no decoder for objects (case 0 falls out of the switch)

            default:                                                    // includes OT_stringId (5): no decoder, the payload is not consumed
                UtilityDiag::warning("OutOfBandPackager recieved unknown type [%d]", static_cast<int>(typeId));     // string
                break;
            }

            ++numUnpacked;

            // advance over padding space
            if (skipRemainder)
                ri.advance(skipRemainder);
        }
    }
    catch (const Archive::ReadException &readException)                       // Catch@01236CCB
    {
        UtilityDiag::warning("Archive read error (%s) unpacking OOB type [%d] at position [%d]", readException.what(), static_cast<int>(typeId), position);   // string
    }

    return result;
}

OutOfBandBase *OutOfBandPackager::unpackOne(const Unicode::String &source, OobTypes type)
{
    const OutOfBandBaseVector v = unpack(source, type, 1);
    if (v.empty())
        return nullptr;
    return v.front();
}
