// AuctionManagerClientData.cpp -- see AuctionManagerClientData.h.
#include "AuctionManagerClientData.h"

#include "Fatal.h"
#include "Random.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <vector>

// identities (Unicode::String is std::u16string); kept so the call sites read the same
Unicode::String toUnicodeString(const std::u16string &s) { return s; }
std::u16string toU16String(const Unicode::String &s) { return s; }

AuctionManagerClientData::AuctionManagerClientData() : hasDetails(false), receiptTime(0), header(), details(), locationId() {}

namespace
{
    // the statics of constructSimulationHeader: id counter (never incremented), name type flag, fake id (starts at 600000000)
    int s_simulationId = 0;
    bool s_simulationNameType = false;
    int64_t s_simulationFakeId = 600000000;
}

// a made-up header for the single player simulation (the random draws are the original's, in the original's order)
AuctionManagerClientData::Header AuctionManagerClientData::constructSimulationHeader()
{
    Header simulatedHeader;
    char buf[128];

    if (s_simulationNameType)
        std::snprintf(buf, sizeof(buf), "Item number %d", s_simulationId);
    else
        std::snprintf(buf, sizeof(buf), "%s", "@obj_n:unknown_object");   // the original also passes the (unused) id
    s_simulationNameType = !s_simulationNameType;

    simulatedHeader.itemName = toU16String(Unicode::narrowToWide(std::string(buf)));
    simulatedHeader.minBid = 0;
    simulatedHeader.highBid = static_cast<int16_t>(Random::random() % 9901 + 100);
    simulatedHeader.timer = Random::random() % 501;
    simulatedHeader.byte20 = (Random::random() % 2) != 0;

    std::string highBidderName;
    if (!simulatedHeader.byte20)
    {
        std::snprintf(buf, sizeof(buf), "highBidder_%d", Random::random() % 6);
        highBidderName = buf;
    }
    simulatedHeader.location = "tatooine.in.time.55";
    std::snprintf(buf, sizeof(buf), "theOwner_%d", Random::random() % 6);
    simulatedHeader.ownerName = buf;
    simulatedHeader.highBidderName = highBidderName;

    simulatedHeader.maxProxyBid = 666;
    simulatedHeader.myBid = 555;

    simulatedHeader.itemId = s_simulationFakeId++;
    return simulatedHeader;
}

void AuctionManagerClientData::simulateDetails(const NetworkId &id)
{
    Details simulatedDetails;
    simulatedDetails.itemId = id.getValue();
    simulatedDetails.userDescription = toU16String(Unicode::narrowToWide(std::string("this is the user description")));
    simulatedDetails.templateName = "object/creature/player/shared_wookiee_female.iff";
    setDetails(simulatedDetails);
}

void AuctionManagerClientData::constructLocalizedName(Unicode::String &str) const
{
    if (header.itemName.empty())
    {
        str.clear();
        return;
    }
    str = StringId::decodeString(toUnicodeString(header.itemName));
}

void AuctionManagerClientData::setDetails(const Details &newDetails)
{
    hasDetails = true;
    receiptTime = 0;
    details = newDetails;
}

// the location is "<planet>.<region>.<name>.<id>"; the id part names the market the auction is in
void AuctionManagerClientData::setHeader(const Header &newHeader)
{
    header = newHeader;

    std::vector<std::string> tokens;
    size_t endpos = 0;
    std::string token;
    while (endpos != std::string::npos && Unicode::getFirstToken(header.location, endpos, endpos, token, "."))
    {
        tokens.push_back(token);
        if (endpos != std::string::npos)
            ++endpos;
    }

    if (tokens.size() != 4)
    {
        locationId = NetworkId::cms_invalid;
        Warning("AuctionManagerClientData [%s] invalid location [%s]", NetworkId(header.itemId).getValueString().c_str(), header.location.c_str());
    }
    else
    {
        locationId = NetworkId(tokens[3]);
    }
}
