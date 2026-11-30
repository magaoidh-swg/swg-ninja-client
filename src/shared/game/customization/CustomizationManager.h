// CustomizationManager.h -- data tables behind the character creation / image designer customization UI.
//
#ifndef SWG_SHARED_GAME_CUSTOMIZATION_CUSTOMIZATIONMANAGER_H
#define SWG_SHARED_GAME_CUSTOMIZATION_CUSTOMIZATIONMANAGER_H

#include <map>
#include <string>
#include <vector>

class CustomizationData;
class CustomizationVariable;
class Object;

class CustomizationManagerPaletteColumns
{
public:
    int palette;          // (never read from the table; kept for the layout of the original, 15 ints)
    int creationColumns;
    int creationIndexes;
    int noviceColumns;
    int noviceIndexes;
    int level1Columns;
    int level1Indexes;
    int level2Columns;
    int level2Indexes;
    int level3Columns;
    int level3Indexes;
    int level4Columns;
    int level4Indexes;
    int masterColumns;
    int masterIndexes;
};

class CustomizationManager
{
public:
    struct Customization
    {
        std::string name;
        std::string type;
        std::string variables;
        bool        isScale;
        bool        reverse;
        std::string colorLinked;
        std::string colorLinkedToSelf0;
        std::string colorLinkedToSelf1;
        float       cameraYaw;
        bool        discrete;
        bool        randomizable;
        bool        randomizableGroup;
        bool        isVarHairColor;
        std::string skillMod;
        int         skillModValue;
        std::string modificationType;
        Customization() : isScale(false), reverse(false), cameraYaw(0.0f), discrete(false), randomizable(false), randomizableGroup(false), isVarHairColor(false), skillModValue(0) {}
    };

    struct CustomizationGroupSharedData
    {
        std::string name;
        bool        isMarking;
        bool        isHair;
        CustomizationGroupSharedData() : isMarking(false), isHair(false) {}
    };

    struct CustomizationGroupInstanceData
    {
        std::string species_gender;
        std::string groupName;
        bool        isColorLinkedToHair;
        bool        isColorLinkedToBody;
        std::string lookAtBone;
        float       zoomFactor;
        CustomizationGroupInstanceData() : isColorLinkedToHair(false), isColorLinkedToBody(false), zoomFactor(0.0f) {}
    };

    enum PathType { PT_none, PT_shared, PT_private };

    typedef CustomizationManagerPaletteColumns PaletteColumns;
    typedef std::vector<Customization> CustomizationVector;
    typedef std::map<std::string, CustomizationVector> CustomizationSpeciesMap;

    static std::string const cms_shared_owner;           // "/shared_owner/"
    static std::string const cms_shared_owner_no_slash;  // "/shared_owner"
    static std::string const cms_priv;                   // "/private/"

    static void install();
    static void remove();
    static bool isInstalled();

    static bool getAllowBald(std::string const &species_gender);
    static CustomizationSpeciesMap const &getCustomizationSpeciesMap(std::string const &species_gender);   // inserts an empty entry when missing
    static CustomizationGroupSharedData const &getCustomizationGroupSharedData(std::string const &customizationGroupName);   // inserts when missing
    static CustomizationGroupInstanceData const &getCustomizationGroupInstanceData(std::string const &species_gender, std::string const &customizationGroupName);
    static bool getCustomization(std::string const &species_gender, std::string const &customizationName, Customization &result);

    static std::string getServerSpeciesGender(Object const &creature);
    static std::string getSharedSpeciesGender(Object const &creature);

    static CustomizationVariable *findVariable(CustomizationData &cdata, std::string const &partialName, PathType &type);
    static CustomizationVariable *findVariable(CustomizationData &cdata, std::string const &partialName);

    static std::string getCustomizationNameForVariables(std::string const &species_gender, std::string const &variables, bool isOnHair);
    static std::string convertSharedHairTemplateNameToServerHairTemplateName(std::string const &sharedHairTemplateName);
    static std::string convertServerHairTemplateNameToSharedHairTemplateName(std::string const &serverHairTemplateName);

    static PaletteColumns getPaletteColumnDataShortName(std::string const &paletteName);
    static PaletteColumns getPaletteColumnDataLongName(std::string const &paletteName);         // "palette/pn_hum_eyes.pal"
    static std::map<std::string, PaletteColumns> const &getPaletteColumnData();

    static bool isHoloemoteName(std::string const &holoemoteName);
    static int  getRequiredHairSkillForHoloemote(std::string const &holoemoteName);

    // exposed for tests
    static std::string shortenPaletteName(std::string const &longPaletteName);

private:
    CustomizationManager(CustomizationManager const &);
    CustomizationManager &operator=(CustomizationManager const &);
    static void clearData();
};

#endif
