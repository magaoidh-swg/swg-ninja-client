// SharedImageDesignerManager.h -- image designer sessions and the rules that decide what a designer may change.
//
#ifndef SWG_SHARED_GAME_CUSTOMIZATION_SHAREDIMAGEDESIGNERMANAGER_H
#define SWG_SHARED_GAME_CUSTOMIZATION_SHAREDIMAGEDESIGNERMANAGER_H

#include "NetworkId.h"

#include <cstdint>
#include <map>
#include <string>

class CustomizationData;
class PaletteArgb;

// the fields of the pre-CU ImageDesignChangeMessage that the session code reads and writes (offsets in the message object in the comments)
struct ImageDesignChangeFields
{
    NetworkId   designerId;                  // +0x08
    NetworkId   recipientId;                 // +0x10
    NetworkId   terminalId;                  // +0x18
    bool        newHairSet;                  // +0x20
    std::string newHairAsset;                // +0x24
    std::string hairCustomizationData;       // +0x30
    int         designType;                  // +0x3c
    int         startingTime;                // +0x40
    int         designerRequiredCredits;     // +0x44
    int         recipientPaidCredits;        // +0x48
    bool        accepted;                    // +0x4c
    int         origin;                      // +0x50 (O_DESIGNER = 0)
    bool        statMigration;               // +0x54
    std::map<std::string, float> morphParameterChanges;   // +0x58
    std::map<std::string, int>   indexParameterChanges;   // +0x64
    std::string holoEmote;                   // +0x70
    int         bodySkillMod;                // +0x7c
    int         faceSkillMod;                // +0x80
    int         markingsSkillMod;            // +0x84
    int         hairSkillMod;                // +0x88
    ImageDesignChangeFields() : newHairSet(false), designType(0), startingTime(0), designerRequiredCredits(0), recipientPaidCredits(0), accepted(false), origin(0), statMigration(false), bodySkillMod(0), faceSkillMod(0), markingsSkillMod(0), hairSkillMod(0) {}
};

class SharedImageDesignerManagerSession
{
public:
    enum DesignType { DT_COSMETIC = 0, DT_PHYSICAL = 1, DT_STAT_MIGRATION = 2 };

    NetworkId   designerId;
    NetworkId   recipientId;
    NetworkId   terminalId;
    int         startingTime;
    int         designType;
    bool        newHairSet;
    std::string newHairAsset;
    std::string hairCustomizationData;
    int         designerRequiredCredits;
    int         recipientPaidCredits;
    bool        accepted;
    bool        statMigration;
    std::map<std::string, float> morphChanges;
    std::map<std::string, int>   indexChanges;
    std::string holoEmote;
    int         bodySkillMod;
    int         faceSkillMod;
    int         markingsSkillMod;
    int         hairSkillMod;

    SharedImageDesignerManagerSession();
    explicit SharedImageDesignerManagerSession(ImageDesignChangeFields const &message);
};

class SharedImageDesignerManager
{
public:
    typedef SharedImageDesignerManagerSession Session;

    struct SkillMods
    {
        int faceSkillMod;        // +0
        int bodySkillMod;        // +4
        int markingsSkillMod;    // +8
        int hairSkillMod;        // +0xc
        int getSkillMod(std::string const &skillModName) const;                 // "body" "face" "markings" "hair"; -1 otherwise
        SkillMods();
        SkillMods(int bodySkillMod, int faceSkillMod, int markingsSkillMod, int hairSkillMod);
    };

    enum ImageDesignerPaletteLevel { IDPL_NOT_A_DESIGNER, IDPL_NOVICE, IDPL_LEVEL1, IDPL_LEVEL2, IDPL_LEVEL3, IDPL_LEVEL4, IDPL_MASTER };

    struct PaletteValues
    {
        int columns;
        int maxIndex;
    };

    static std::string const cms_bodySkillModName;       // "body"
    static std::string const cms_faceSkillModName;       // "face"
    static std::string const cms_markingsSkillModName;   // "markings"
    static std::string const cms_hairSkillModName;       // "hair"

    static void install();
    static void remove();
    static bool isInstalled();

    static void startSession(Session const &session);
    static void updateSession(Session const &session);
    static void endSession(NetworkId const &designerId);
    static bool getSession(NetworkId const &designerId, Session &session);
    static bool isCurrentlyDesigning(NetworkId const &designerId);
    static bool isCurrentlyBeingDesigned(NetworkId const &recipientId);
    static int  getTimeRemaining(NetworkId const &designerId);

    static bool isSessionValid(Session const &session, SkillMods const &designerSkills, std::string const &recipientSpeciesGender, CustomizationData *customizationDataCreature, CustomizationData *customizationDataHair);
    static bool isMorphChangeValid(std::string const &customizationName, float newValue, SkillMods const &designerSkills, std::string const &recipientSpeciesGender);
    static bool isIndexChangeValid(std::string const &customizationName, int newValue, SkillMods const &designerSkills, std::string const &recipientSpeciesGender, CustomizationData *customizationData);
    static bool isASkillModName(std::string const &skillModName);
    static void populateChangeMessage(Session const &session, ImageDesignChangeFields &message);
    static ImageDesignerPaletteLevel getAvailablePaletteLevels(SkillMods const &designerSkills);
    static PaletteValues getPaletteValuesForPaletteAndSkillMods(PaletteArgb const *palette, SkillMods const &designerSkills);
    static PaletteValues getPaletteValuesForPaletteAndLevel(PaletteArgb const *palette, ImageDesignerPaletteLevel const &level);
    // the body of once the palette is known by its name (callers that keep the name of a palette, not the PaletteArgb: the creation color pickers)
    static PaletteValues getPaletteValuesForPaletteNameAndLevel(std::string const &paletteName, ImageDesignerPaletteLevel const &level);
    static bool hasSkillForHoloemote(std::string const &holoemoteName, SkillMods const &designerSkills);
    static void updateDesignType(Session &session, std::string const &recipientSpeciesGender);
    static bool hasSkillForCustomization(std::string const &customizationName, std::string const &recipientSpeciesGender, SkillMods const &designerSkills);

    // test hook: replaces Os::getRealSystemTime (= time(0)); nullptr restores the clock
    typedef int (*TimeSource)();
    static void setTimeSource(TimeSource source);

private:
    SharedImageDesignerManager(SharedImageDesignerManager const &);
    SharedImageDesignerManager &operator=(SharedImageDesignerManager const &);
};

#endif
