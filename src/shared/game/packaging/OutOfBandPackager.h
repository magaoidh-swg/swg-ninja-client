// OutOfBandPackager.h -- packs/unpacks the "out of band" attachments of a chat/mail/system message into/out of a Unicode::String.
//
#ifndef SWG_SHARED_GAME_PACKAGING_OUTOFBANDPACKAGER_H
#define SWG_SHARED_GAME_PACKAGING_OUTOFBANDPACKAGER_H

#include "Archive.h"
#include "OutOfBandBase.h"
#include "StringId.h"
#include "Unicode.h"

#include <string>
#include <utility>
#include <vector>

class AuctionToken;
class ProsePackage;
class WaypointDataBase;

class OutOfBandPackager
{
public:
    typedef std::vector<OutOfBandBase *> OutOfBandBaseVector;
    typedef std::vector<std::pair<std::string, Unicode::String> > AttributeVector;

    enum OobTypes
    {
        OT_object,
        OT_prosePackage,
        OT_auctionToken,
        OT_objectAttributes,
        OT_waypointData,
        OT_stringId,
        OT_string,
        OT_numTypes
    };

    static void pack(const AttributeVector &attribs, int position, Unicode::String &targetOob);
    static void pack(const AuctionToken &token, int position, Unicode::String &targetOob);
    static void pack(const ProsePackage &pp, int position, Unicode::String &targetOob);
    static void pack(const WaypointDataBase &waypointData, int position, Unicode::String &targetOob);
    static void pack(const StringId &stringId, int position, Unicode::String &targetOob);
    static void pack(const std::string &str, int position, Unicode::String &targetOob);
    static void pack(const Archive::ByteStream &source, unsigned char typeId, int position, Unicode::String &target);

    static OutOfBandBaseVector unpack(const Unicode::String &source, OobTypes type = OT_numTypes, int count = -1);
    static OutOfBandBase *unpackOne(const Unicode::String &source, OobTypes type = OT_numTypes);

private:
    OutOfBandPackager();
    OutOfBandPackager(const OutOfBandPackager &);
    OutOfBandPackager &operator=(const OutOfBandPackager &);
};

#endif
