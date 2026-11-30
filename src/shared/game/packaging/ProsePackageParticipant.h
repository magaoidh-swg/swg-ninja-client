// ProsePackageParticipant.h -- one actor/target/other of a ProsePackage (an object id and/or a string id and/or a literal string).
//
#ifndef SWG_SHARED_GAME_PACKAGING_PROSEPACKAGEPARTICIPANT_H
#define SWG_SHARED_GAME_PACKAGING_PROSEPACKAGEPARTICIPANT_H

#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

class ProsePackageParticipant
{
public:
    NetworkId       id;
    StringId        stringId;
    Unicode::String str;

    ProsePackageParticipant() : id(), stringId(), str() {}

    bool isValid() const { return id.isValid() || !stringId.isInvalid() || !str.empty(); }
    bool operator==(const ProsePackageParticipant &rhs) const { return id == rhs.id && stringId == rhs.stringId && str == rhs.str; }
};

#endif
