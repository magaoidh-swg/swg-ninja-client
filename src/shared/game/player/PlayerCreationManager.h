// PlayerCreationManager.h -- starting profession data of the character creation: per profession the skills and the equipment (per player template), plus the racial /
// profession attribute modifiers and the racial attribute limits.
//
#ifndef SWG_SHARED_GAME_PLAYER_PLAYERCREATIONMANAGER_H
#define SWG_SHARED_GAME_PLAYER_PLAYERCREATIONMANAGER_H

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

class PlayerCreationManager
{
public:
    static void install(bool useServerTemplate);
    static void remove();
    static bool isInstalled();

    struct EqInfo                                                 // sizeof 0x1c
    {
        int32_t arrangement;                                      // +0x00
        std::string sharedTemplateName;                           // +0x04
        std::string serverTemplateName;                           // +0x10

        EqInfo(int32_t i, const std::string &a, const std::string &b);
    };

    typedef std::vector<std::string> SkillVector;
    typedef std::vector<EqInfo> EqVector;
    typedef std::vector<std::string> StringVector;
    typedef std::vector<int> AttribVector;

    static const int cms_numberOfAttributes = 9;

    static void clear();
    static void init();

    static void getProfessionVector(StringVector &sv, const std::string &categoryName);
    static bool getRacialModifiers(const std::string &sharedTemplateName, std::vector<int> &modifiers);
    static bool getProfessionModifiers(const std::string &profession, std::vector<int> &modifiers);
    static bool getRacialMinMaxes(const std::string &sharedTemplateName, std::vector<std::pair<int, int> > &minMaxes);
    static bool getRacialTotal(const std::string &sharedTemplateName, int &total);

    // protected in the binary's class (used by PlayerCreationManagerClient)
    static bool getDefaults(const std::string &sharedTemplateName, const std::string &profession, AttribVector &attribs, const SkillVector *&skills, const EqVector *&eq);
    static void getAttribsForRaceProfession(const std::string &sharedTemplateName, const std::string &profession, AttribVector &attribs);

    // test support
    static int getProfessionCount();
    static bool getUseServerTemplates();
    static bool sanityCheckPath(std::string &path);              // backslash -> slash, true when anything was replaced

private:
    static bool initializeProfMap(const std::string &filename);
    static void loadRacialModifiers();
    static void loadProfessionModifiers();
    static void buildRacialMinsMaxes();
};

#endif
