// ProsePackageManagerClient.cpp -- see ProsePackageManagerClient.h for the behaviour notes.
#include "ProsePackageManagerClient.h"

#include "Fatal.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "ProsePackage.h"

#include <cstdio>
#include <cstdlib>

namespace
{
    ProsePackageManagerClient::Host *s_host = nullptr;

    ProsePackageManagerClient::Host &host()
    {
        if (!s_host)
        {
            std::fputs("ProsePackageManagerClient: no Host installed (ProsePackageManagerClient::setHost)\n", stderr);
            std::abort();
        }
        return *s_host;
    }

    // a participant's display name: its string, else its localized StringId (when valid), else empty
    void fillName(const ProsePackageParticipant &participant, Unicode::String &name)
    {
        if (!participant.str.empty())
            name = participant.str;
        else if (participant.stringId.isValid())
            name = participant.stringId.localize();
    }
}

void ProsePackageManagerClient::setHost(Host *h) { s_host = h; }
ProsePackageManagerClient::Host *ProsePackageManagerClient::getHost() { return s_host; }

bool ProsePackageManagerClient::appendTranslation(const ProsePackage &pp, Unicode::String &result)
{
    CuiStringVariablesData variables;
    variables.source = host().getObjectById(pp.actor.id);
    variables.target = host().getObjectById(pp.target.id);
    variables.other = host().getObjectById(pp.other.id);

    fillName(pp.actor, variables.sourceName);
    fillName(pp.target, variables.targetName);
    fillName(pp.other, variables.otherName);

    variables.digit_i = pp.digitInteger;
    variables.digit_f = pp.digitFloat;

    Unicode::String raw;
    if (pp.complexGrammar)
    {
        // NB: the original declares a second "raw" here (the outer one stays empty)
        Unicode::String grammarRaw;
        if (!host().getRawMessage(pp.stringId, variables.source, variables.target, grammarRaw))
        {
            Warning("ProsePackageManagerClient unable to find appropriate string");
            return false;
        }
    }
    else
    {
        raw = pp.stringId.localize();
    }

    const Unicode::String localResult = host().process(raw, variables);
    result += localResult;
    return true;
}

int ProsePackageManagerClient::appendAllProsePackages(const Unicode::String &oob, Unicode::String &result, int positionStart, int positionEnd)
{
    int count = 0;
    typedef OutOfBand<ProsePackage> OutOfBandProsePackage;

    const OutOfBandPackager::OutOfBandBaseVector oobv = OutOfBandPackager::unpack(oob, OutOfBandPackager::OT_prosePackage, -1);

    for (OutOfBandPackager::OutOfBandBaseVector::const_iterator it = oobv.begin(); it != oobv.end(); ++it)
    {
        OutOfBandBase *const oobBase = *it;
        const int pos = oobBase->getPosition();
        const ProsePackage *const pp = static_cast<const OutOfBandProsePackage *>(oobBase)->getObject();

        // skip this entry when it is not in the desired range
        if (positionStart < positionEnd && (pos < positionStart || pos >= positionEnd))
        {
        }
        else
        {
            if (!result.empty())
                result.append(1, static_cast<Unicode::unicode_char_t>('\n'));

            appendTranslation(*pp, result);
            ++count;
        }

        delete pp;
        delete oobBase;
    }

    return count;
}
