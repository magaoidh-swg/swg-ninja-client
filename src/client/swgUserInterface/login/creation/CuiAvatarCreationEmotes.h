#ifndef SWG_CUI_AVATAR_CREATION_EMOTES_H
#define SWG_CUI_AVATAR_CREATION_EMOTES_H
#include <map>
#include <string>
class UIDataSource;
class UINamespace;
// Original. UI data controls the profession-selection emotes.
class CuiAvatarCreationEmotes
{
public:
    struct EmoteData
    {
        std::map<int, std::string> map;
        int percent = 100;
        int maximum = -1;
        mutable std::string lastEmote;
        void createProfessionEmotes(const std::map<std::string, int> &weights);
        bool findRandomEmote(std::string &result, bool skipLastResult = true) const;
    };
    static void install();
    static void remove();
    static void registerEmoteGroup(const std::string &group, bool reload);
    static bool findRandomEmote(const std::string &group, const std::string &profession, std::string &emote);
    // Controlled random source for original-code comparison; null restores Random.
    static void setRandomForTesting(int (*draw)());
};
#endif
