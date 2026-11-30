// CuiSocialsParser.h -- the "/socials" command parser node (one sub command per social) and the emoticon table (":)" -> a social).
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUISOCIALSPARSER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUISOCIALSPARSER_H

#include "CommandParser.h"
#include "CuiOverlayHost.h"

#include <cstdint>
#include <string>
#include <vector>

class CuiSocialsParser : public CommandParser
{
public:
    CuiSocialsParser();
    virtual ~CuiSocialsParser();

    static void install();                       // loads the emoticon table
    static void remove();

    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);

    // when the first token of `str` is an emoticon the social runs on the second token (the target); true when it did
    static bool preparseEmoticons(const Unicode::String &str, Unicode::String &result);
    // process the social of a named type on `actor` at once (single player / tests)
    static void performSocialClient(CuiOverlay::ObjectHandle actor, const Unicode::String &targetName, const std::string &socialName, Unicode::String &result);
    // the player does the social on the named target (or the look-at target)
    static void performSocial(const Unicode::String &targetName, uint32_t socialId, Unicode::String &result);
    // the id of the object named (self / me / this, the abbreviation of a nearby name, or the look-at target for an empty name), 0 when none
    static int64_t findTarget(CuiOverlay::ObjectHandle actor, const Unicode::String &targetName, Unicode::String &result);

    // helpers of the emoticon table
    static void findCasingPermutations(const Unicode::String &str, size_t start, std::vector<Unicode::String> &sv);
    static bool isAlphabeticOnly(const Unicode::String &str);
    // test access to the emoticon map
    static size_t getEmoticonCount();
    static uint32_t findEmoticon(const Unicode::String &emoticon);      // 0: unknown
    static bool isInstalled();

private:
    CuiSocialsParser(const CuiSocialsParser &);
    CuiSocialsParser &operator=(const CuiSocialsParser &);
};

#endif
