// MatchMakingId.h -- the 128 bit match making profile of a player (looking for group, helper, role play, ...) and the percentage by which two profiles match.
//
#ifndef SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGID_H
#define SWG_CLIENT_GAME_COMMUNITY_MATCHMAKINGID_H

#include <cstdint>
#include <string>
#include <vector>

class MatchMakingId
{
public:
    // Please do not change the numbers on these items, the data is saved in the database
    enum Bit
    {
        B_lookingForGroup = 0,
        B_helper = 1,
        B_rolePlay = 2,
        B_faction = 3,
        B_species = 4,
        B_title = 5,
        B_friend = 6,
        B_awayFromKeyBoard = 7,
        B_linkDead = 8,
        B_displayingFactionRank = 9,
        B_displayLocationInSearchResults = 10,
        B_outOfCharacter = 11,
        B_searchableByCtsSourceGalaxy = 12,
        B_lookingForWork = 13,

        B_maxLoadedBits = 126,   // the bits that count for a match
        B_anonymous = 127
    };

    typedef std::vector<int> IntVector;

    MatchMakingId();

    void setBit(Bit bit);
    void setBits(const IntVector &ints);
    void toggleBit(Bit bit);
    void resetBit(Bit bit);
    void reset();
    bool isBitSet(Bit bit) const;
    int getSetBitCount() const;
    int getBitCount() const;
    IntVector getInts() const;
    float getMatchPercent(const MatchMakingId &id) const;               // the result of getMatchRatio stored to a float
    double getMatchRatio(const MatchMakingId &id) const;                // the unrounded result, at the x87 precision control
    std::string getDebugIntString() const;

    void unPackBitString(const std::string &value);
    void packBitString(std::string &value) const;
    void unPackIntString(const std::string &value);
    void packIntString(std::string &value) const;

    bool operator==(const MatchMakingId &rhs) const;
    bool operator!=(const MatchMakingId &rhs) const;
    MatchMakingId &operator=(const MatchMakingId &rhs);

private:
    uint32_t m_words[4];
};

#endif
