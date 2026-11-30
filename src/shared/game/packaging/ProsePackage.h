// ProsePackage.h -- a StringId plus up to three participants and two numeric digits, the payload of "prose" chat/system messages.
//
#ifndef SWG_SHARED_GAME_PACKAGING_PROSEPACKAGE_H
#define SWG_SHARED_GAME_PACKAGING_PROSEPACKAGE_H

#include "ProsePackageParticipant.h"
#include "StringId.h"

class ProsePackage
{
public:
    typedef ProsePackageParticipant Participant;

    StringId    stringId;
    Participant actor;
    Participant target;
    Participant other;
    int         digitInteger;
    float       digitFloat;
    bool        complexGrammar;

    explicit ProsePackage(bool _complexGrammar = false);

    bool isValid() const { return !stringId.isInvalid(); }
    bool operator==(const ProsePackage &rhs) const
    {
        return stringId == rhs.stringId && actor == rhs.actor && target == rhs.target && other == rhs.other && digitInteger == rhs.digitInteger &&
               digitFloat == rhs.digitFloat && complexGrammar == rhs.complexGrammar;
    }
};

#endif
