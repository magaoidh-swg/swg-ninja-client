// AuctionToken.h -- shared template name + customization data of an auction item (attached to commodities messages as an out-of-band token).
//
#ifndef SWG_SHARED_GAME_PACKAGING_AUCTIONTOKEN_H
#define SWG_SHARED_GAME_PACKAGING_AUCTIONTOKEN_H

#include <string>

class AuctionToken
{
public:
    AuctionToken() : sharedTemplateName(), customizationData() {}

    std::string sharedTemplateName;
    std::string customizationData;
};

#endif
