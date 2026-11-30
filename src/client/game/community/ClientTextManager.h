// ClientTextManager.h -- the player's chat text colours: coloured words, coloured sentences and the colours of the game text types (combat, tell, ...),
// the colour-code insertion into chat lines and the per-account "chat_colors.iff" file.
//
//
// The file stores, per list, a count and (text, colour code) pairs (words, sentences, game text, in this order) in form CCLR / chunk 0000; the TextType
// enumeration is the older one below (26 types); the default colours are loaded inside install() (there is no resetColoredGameText); getColorCode(TextType)
// falls back to the white code silently; the profile file is "profiles/<login id>/chat_colors.iff".
//
// Seams (the Host): Game::getPlayerPath.  The file goes through the real Iff / DataTable (sharedFile / sharedUtility); the profanity filter is
// TextManager::filterText (sharedGame packaging).
#ifndef SWG_CLIENT_GAME_COMMUNITY_CLIENTTEXTMANAGER_H
#define SWG_CLIENT_GAME_COMMUNITY_CLIENTTEXTMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <vector>

class PackedRgb;

class ClientTextManager
{
public:
    typedef std::vector<Unicode::String> UnicodeStringList;

    // The text types, numbered as the retail install passes them to getDefaultTextColorFromDataTable
    enum TextType
    {
        TT_combatGeneric = 0,
        TT_combatOutOfRange = 1,
        TT_combatPostureChange = 2,
        TT_combatYouHitOther = 3,
        TT_combatYouMissOther = 4,
        TT_combatOtherHitYou = 5,
        TT_combatOtherMissYou = 6,
        TT_combatOtherHitOther = 7,
        TT_combatOtherMissOther = 8,
        TT_spatial = 9,
        TT_tell = 10,
        TT_systemMessage = 11,
        TT_matchMaking = 12,
        TT_guild = 13,
        TT_emote = 14,
        TT_chatChannel = 15,
        TT_chatChannelGroup = 16,
        TT_social = 17,
        TT_onlineStatus = 18,
        TT_who_player_name = 19,
        TT_who_guild = 20,
        TT_who_species = 21,
        TT_who_title = 22,
        TT_who_region = 23,
        TT_who_planet = 24,
        TT_who_tags = 25,
        TT_count = 26
    };

    class Host
    {
    public:
        virtual ~Host() {}
        // Game::getPlayerPath: the login id, cluster name, character name and id of the logged in player; false when there is none
        virtual bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) = 0;
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static void remove();
    static bool isInstalled();

    static void loadUserSettings();
    static void saveUserSettings();

    static Unicode::String colorAndFilterText(const Unicode::String &text, TextType textType, bool profanityFiltered);
    static Unicode::String colorText(const Unicode::String &text, TextType textType);

    static Unicode::String getColorCode(TextType textType);
    static Unicode::String getColorCode(const PackedRgb &packedRgb);
    static bool setColoredWord(const Unicode::String &text, const PackedRgb &packedRgb);
    static bool setColoredSentence(const Unicode::String &text, const PackedRgb &packedRgb);
    static bool setColoredGameText(const Unicode::String &text, const PackedRgb &packedRgb);
    static void removeColoredWord(const Unicode::String &text);
    static void removeColoredSentence(const Unicode::String &text);

    static void getColoredWords(UnicodeStringList &coloredWords);
    static void getColoredSentences(UnicodeStringList &coloredSentences);
    static void getColoredGameText(UnicodeStringList &coloredGameText);

    static const Unicode::String &getResetTagCode();

    // test support
    static void resetForTest();
    static bool isDataChangedForTest();
    static std::string getFileNameForTest();                                                                  // sets the player name
    static const Unicode::String &getPlayerNameForTest();

private:
    ClientTextManager();
};

#endif
