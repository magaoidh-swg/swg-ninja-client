// AuctionManager.cpp -- see AuctionManager.h.
#include "AuctionManager.h"

#include "Fatal.h"
#include "UnicodeUtils.h"

#include <cstdlib>
#include <vector>

bool AuctionManager::separateLocation(const std::string &location, std::string &planet, std::string &region, std::string &name, NetworkId &id, int &x, int &z)
{
    const char *const whitespace = ".";
    size_t endpos = 0;
    std::string token;

    typedef std::vector<std::string> StringVector;
    static StringVector sv;                  // function-local static of the original
    sv.clear();

    std::string first;
    std::string vectorString;

    // the original takes the reverse-find result's base() against begin(): only a '#' (found at any index) splits the string
    const size_t hashPos = location.rfind('#');
    if (hashPos != std::string::npos)
    {
        first = location.substr(0, hashPos);
        vectorString = location.substr(hashPos + 1);
    }

    while (endpos != std::string::npos && Unicode::getFirstToken(first, endpos, endpos, token, whitespace))
    {
        sv.push_back(token);
        if (endpos != std::string::npos)
            ++endpos;
    }

    if (sv.size() != 4)
    {
        Warning("AuctionManagerClient invalid location [%s]", location.c_str());
        return false;
    }

    planet = sv[0];
    region = sv[1];
    name = sv[2];
    id = NetworkId(sv[3]);

    x = 0;
    z = 0;

    if (!vectorString.empty())
    {
        const size_t commaPos = vectorString.rfind(',');
        if (commaPos != std::string::npos)
        {
            x = std::atoi(vectorString.c_str());
            z = std::atoi(vectorString.c_str() + commaPos + 1);
        }
    }

    return true;
}
