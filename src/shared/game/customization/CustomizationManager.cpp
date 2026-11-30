// CustomizationManager.cpp -- see CustomizationManager.h.
#include "CustomizationManager.h"

#include "CustomizationData.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Iff.h"
#include "IffSource.h"
#include "Object.h"
#include "RangedIntCustomizationVariable.h"

#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

std::string const CustomizationManager::cms_shared_owner("/shared_owner/");
std::string const CustomizationManager::cms_shared_owner_no_slash("/shared_owner");
std::string const CustomizationManager::cms_priv("/private/");

namespace
{
    // data table file names
    const char *const cs_holoemotes = "datatables/customization/holoemotes.iff";
    const char *const cs_paletteColumns = "datatables/customization/palette_columns.iff";
    const char *const cs_customizationData = "datatables/customization/customization_data.iff";
    const char *const cs_groupInstance = "datatables/customization/customization_group_instance.iff";
    const char *const cs_groupShared = "datatables/customization/customization_group_shared.iff";
    const char *const cs_allowBald = "datatables/customization/allow_bald.iff";

    std::map<std::string, bool> ms_allowBald;
    std::map<std::string, CustomizationManager::CustomizationSpeciesMap> ms_customizationsBySpeciesGenderAndGroup;
    std::map<std::string, CustomizationManager::CustomizationVector> ms_customizationsBySpeciesGender;
    std::map<std::string, CustomizationManager::CustomizationGroupSharedData> ms_customizationGroupsShared;
    std::map<std::pair<std::string, std::string>, CustomizationManager::CustomizationGroupInstanceData> ms_customizationGroupsInstance;
    std::map<std::string, CustomizationManager::PaletteColumns> ms_paletteColumnData;
    std::map<std::string, int> ms_holoemoteHairSkillRequired;
    bool ms_installed;

    void loadTable(DataTable &table, const char *fileName)
    {
        Iff iff;
        IffSource::open(fileName, iff, false);   // Iff(name, optional = false): Fatal when the file is missing
        table.load(iff);
    }
}

void CustomizationManager::install()
{
    ms_installed = true;   // set before anything is loaded
    clearData();

    {
        DataTable table;
        loadTable(table, cs_allowBald);
        for (int i = 0; i < table.getNumRows(); ++i)
        {
            const std::string speciesGender = table.getStringValue("SPECIES_GENDER", i);
            const int allowBald = table.getIntValue("ALLOW_BALD", i);
            ms_allowBald[speciesGender] = (allowBald == 1);
        }
    }

    {
        DataTable table;
        loadTable(table, cs_groupShared);
        for (int i = 0; i < table.getNumRows(); ++i)
        {
            CustomizationGroupSharedData group;
            group.name = table.getStringValue("CUSTOMIZATION_GROUP", i);
            const int isMarking = table.getIntValue("IS_MARKING", i);
            const int isHair = table.getIntValue("IS_HAIR", i);
            group.isMarking = (isMarking == 1);
            group.isHair = (isHair == 1);
            ms_customizationGroupsShared[group.name] = group;   // value is stored at node +0x1c: name (string), +0x28 isMarking, +0x29 isHair
        }
    }

    {
        DataTable table;
        loadTable(table, cs_groupInstance);
        for (int i = 0; i < table.getNumRows(); ++i)
        {
            CustomizationGroupInstanceData data;
            data.species_gender = table.getStringValue("SPECIES_GENDER", i);
            data.groupName = table.getStringValue("CUSTOMIZATION_GROUP", i);
            data.isColorLinkedToHair = (table.getIntValue("IS_COLOR_LINKED_TO_HAIR", i) == 1);
            data.isColorLinkedToBody = (table.getIntValue("IS_COLOR_LINKED_TO_BODY", i) == 1);
            data.lookAtBone = table.getStringValue("LOOK_AT_BONE", i);
            data.zoomFactor = table.getFloatValue("ZOOM_FACTOR", i);
            ms_customizationGroupsInstance[std::make_pair(data.species_gender, data.groupName)] = data;
        }
    }

    {
        DataTable table;
        loadTable(table, cs_customizationData);
        for (int i = 0; i < table.getNumRows(); ++i)
        {
            const std::string speciesGender = table.getStringValue("SPECIES_GENDER", i);
            const std::string customizationGroup = table.getStringValue("CUSTOMIZATION_GROUP", i);

            Customization cust;
            cust.name = table.getStringValue("CUSTOMIZATION_NAME", i);
            cust.type = table.getStringValue("TYPE", i);
            cust.variables = table.getStringValue("VARIABLES", i);
            cust.isScale = (table.getIntValue("IS_SCALE", i) == 1);
            cust.reverse = (table.getIntValue("REVERSE", i) == 1);
            cust.colorLinked = table.getStringValue("COLOR_LINKED", i);
            cust.colorLinkedToSelf0 = table.getStringValue("COLOR_LINKED_TO_SELF_0", i);
            cust.colorLinkedToSelf1 = table.getStringValue("COLOR_LINKED_TO_SELF_1", i);
            cust.cameraYaw = table.getFloatValue("CAMERA_YAW", i);
            cust.discrete = (table.getIntValue("DISCRETE", i) == 1);
            cust.randomizable = (table.getIntValue("RAMDOMIZABLE", i) == 1);   // (sic)
            cust.randomizableGroup = (table.getIntValue("RANDOMIZABLE_GROUP", i) == 1);
            cust.isVarHairColor = (table.getIntValue("IS_VAR_HAIR_COLOR", i) == 1);
            cust.skillMod = table.getStringValue("IMAGEDESIGN_SKILLMOD", i);
            cust.skillModValue = table.getIntValue("SKILLMOD_VALUE", i);
            cust.modificationType = table.getStringValue("MODIFICATION_TYPE", i);

            ms_customizationsBySpeciesGenderAndGroup[speciesGender][customizationGroup].push_back(cust);
            ms_customizationsBySpeciesGender[speciesGender].push_back(cust);
        }
    }

    {
        DataTable table;
        loadTable(table, cs_paletteColumns);
        for (int i = 0; i < table.getNumRows(); ++i)
        {
            PaletteColumns paletteData;
            std::memset(&paletteData, 0, sizeof(paletteData));
            const std::string palette = table.getStringValue("PALETTE", i);
            paletteData.creationColumns = table.getIntValue("CREATION_COLUMNS", i);
            paletteData.creationIndexes = table.getIntValue("CREATION_INDEXES", i);
            paletteData.noviceColumns = table.getIntValue("ID_NOVICE_COLUMNS", i);
            paletteData.noviceIndexes = table.getIntValue("ID_NOVICE_INDEXES", i);
            paletteData.level1Columns = table.getIntValue("ID_LEVEL1_COLUMNS", i);
            paletteData.level1Indexes = table.getIntValue("ID_LEVEL1_INDEXES", i);
            paletteData.level2Columns = table.getIntValue("ID_LEVEL2_COLUMNS", i);
            paletteData.level2Indexes = table.getIntValue("ID_LEVEL2_INDEXES", i);
            paletteData.level3Columns = table.getIntValue("ID_LEVEL3_COLUMNS", i);
            paletteData.level3Indexes = table.getIntValue("ID_LEVEL3_INDEXES", i);
            paletteData.level4Columns = table.getIntValue("ID_LEVEL4_COLUMNS", i);
            paletteData.level4Indexes = table.getIntValue("ID_LEVEL4_INDEXES", i);
            paletteData.masterColumns = table.getIntValue("ID_MASTER_COLUMNS", i);
            paletteData.masterIndexes = table.getIntValue("ID_MASTER_INDEXES", i);
            ms_paletteColumnData[palette] = paletteData;
        }
    }

    {
        DataTable table;
        loadTable(table, cs_holoemotes);
        for (int i = 0; i < table.getNumRows(); ++i)
        {
            const std::string holoemoteName = table.getStringValue("HOLOEMOTE", i);
            ms_holoemoteHairSkillRequired[holoemoteName] = table.getIntValue("REQUIRED_HAIR_SKILLMOD", i);
        }
    }

    ExitChain::add(&CustomizationManager::remove, "CustomizationManager::remove", 0, false);
}

void CustomizationManager::remove()
{
    clearData();
    ms_installed = false;
}

bool CustomizationManager::isInstalled() { return ms_installed; }

// clears the seven maps, only when installed
void CustomizationManager::clearData()
{
    if (!ms_installed)
        return;
    ms_allowBald.clear();
    ms_customizationsBySpeciesGenderAndGroup.clear();
    ms_customizationsBySpeciesGender.clear();
    ms_customizationGroupsShared.clear();
    ms_customizationGroupsInstance.clear();
    ms_paletteColumnData.clear();
    ms_holoemoteHairSkillRequired.clear();
}

bool CustomizationManager::getAllowBald(std::string const &species_gender)
{
    if (ms_installed)
    {
        std::map<std::string, bool>::const_iterator i = ms_allowBald.find(species_gender);
        if (i != ms_allowBald.end())
            return i->second;
    }
    return false;
}

// map::operator: inserts an empty entry
CustomizationManager::CustomizationSpeciesMap const &CustomizationManager::getCustomizationSpeciesMap(std::string const &species_gender)
{
    return ms_customizationsBySpeciesGenderAndGroup[species_gender];
}

CustomizationManager::CustomizationGroupSharedData const &CustomizationManager::getCustomizationGroupSharedData(std::string const &customizationGroupName)
{
    return ms_customizationGroupsShared[customizationGroupName];
}

CustomizationManager::CustomizationGroupInstanceData const &CustomizationManager::getCustomizationGroupInstanceData(std::string const &species_gender, std::string const &customizationGroupName)
{
    return ms_customizationGroupsInstance[std::make_pair(species_gender, customizationGroupName)];
}

bool CustomizationManager::getCustomization(std::string const &species_gender, std::string const &customizationName, Customization &result)
{
    if (!ms_installed)
        return false;
    std::map<std::string, CustomizationVector>::const_iterator i = ms_customizationsBySpeciesGender.find(species_gender);
    if (i == ms_customizationsBySpeciesGender.end())
        return false;
    for (CustomizationVector::const_iterator j = i->second.begin(); j != i->second.end(); ++j)
    {
        if (j->name == customizationName)
        {
            result = *j;
            return true;
        }
    }
    return false;
}

// the text between the last '/' and ".iff" of the object template name
std::string CustomizationManager::getServerSpeciesGender(Object const &creature)
{
    std::string result;
    if (!ms_installed)
        return result;
    const char *const name = creature.getObjectTemplateName();
    const std::string templateName(name ? name : "");   // (the original dereferences a null name)
    std::string::size_type serverPos = templateName.rfind('/');
    const std::string::size_type iffPos = templateName.find(".iff", 0);
    if (serverPos != std::string::npos && iffPos != std::string::npos)
    {
        serverPos += 1;
        result = templateName.substr(serverPos, iffPos - serverPos);
    }
    return result;
}

// the text between "shared_" and ".iff"
std::string CustomizationManager::getSharedSpeciesGender(Object const &creature)
{
    std::string result;
    if (!ms_installed)
        return result;
    const char *const name = creature.getObjectTemplateName();
    const std::string templateName(name ? name : "");
    std::string::size_type sharedPos = templateName.find("shared_", 0);
    const std::string::size_type iffPos = templateName.find(".iff", 0);
    if (sharedPos != std::string::npos && iffPos != std::string::npos)
    {
        sharedPos += std::strlen("shared_");
        result = templateName.substr(sharedPos, iffPos - sharedPos);
    }
    return result;
}

CustomizationVariable *CustomizationManager::findVariable(CustomizationData &cdata, std::string const &partialName)
{
    if (!ms_installed)
        return nullptr;
    PathType type = PT_none;
    return findVariable(cdata, partialName, type);
}

// "/shared_owner/<name>" unless that variable is a dependent one, then "/private/<name>"
CustomizationVariable *CustomizationManager::findVariable(CustomizationData &cdata, std::string const &partialName, PathType &type)
{
    if (!ms_installed)
        return nullptr;
    type = PT_none;

    CustomizationVariable *cv = cdata.findVariable(cms_shared_owner + partialName);
    RangedIntCustomizationVariable const *const rangedCV = dynamic_cast<RangedIntCustomizationVariable *>(cv);
    if ((rangedCV == nullptr || !rangedCV->getIsDependentVariable()) && cv != nullptr)
    {
        type = PT_shared;
        return cv;
    }

    cv = cdata.findVariable(cms_priv + partialName);
    if (!cv)
        return nullptr;
    type = PT_private;
    return cv;
}

std::string CustomizationManager::getCustomizationNameForVariables(std::string const &species_gender, std::string const &variables, bool isOnHair)
{
    std::string result;
    if (!ms_installed)
        return result;
    std::map<std::string, CustomizationVector>::const_iterator i = ms_customizationsBySpeciesGender.find(species_gender);
    if (i != ms_customizationsBySpeciesGender.end())
    {
        for (CustomizationVector::const_iterator j = i->second.begin(); j != i->second.end(); ++j)
        {
            if (j->variables == variables && j->isVarHairColor == isOnHair)
                return j->name;
        }
    }
    return result;
}

// removes the first "shared_"; the result is empty when the name has none
std::string CustomizationManager::convertSharedHairTemplateNameToServerHairTemplateName(std::string const &sharedHairTemplateName)
{
    static std::string const shared("shared_");
    std::string result;
    const std::string::size_type pos = sharedHairTemplateName.find(shared);
    if (pos != std::string::npos)
    {
        result = sharedHairTemplateName.substr(0, pos);
        result += sharedHairTemplateName.substr(pos + shared.size());
    }
    return result;
}

// inserts "shared_" after the last '/'; the result is empty when the name has no '/'
std::string CustomizationManager::convertServerHairTemplateNameToSharedHairTemplateName(std::string const &serverHairTemplateName)
{
    static std::string const shared("shared_");
    std::string result;
    const std::string::size_type pos = serverHairTemplateName.rfind('/');
    if (pos != std::string::npos)
    {
        result = serverHairTemplateName.substr(0, pos + 1);
        result += shared;
        result += serverHairTemplateName.substr(pos + 1);
    }
    return result;
}

CustomizationManager::PaletteColumns CustomizationManager::getPaletteColumnDataShortName(std::string const &paletteName)
{
    PaletteColumns defaults;
    std::memset(&defaults, 0, sizeof(defaults));
    return ms_paletteColumnData.insert(std::make_pair(paletteName, defaults)).first->second;
}

CustomizationManager::PaletteColumns CustomizationManager::getPaletteColumnDataLongName(std::string const &paletteName)
{
    return getPaletteColumnDataShortName(shortenPaletteName(paletteName));
}

std::map<std::string, CustomizationManager::PaletteColumns> const &CustomizationManager::getPaletteColumnData()
{
    return ms_paletteColumnData;
}

// "palette/pn_hum_eyes.pal" -> "pn_hum_eyes"
std::string CustomizationManager::shortenPaletteName(std::string const &longPaletteName)
{
    std::string result;
    std::string::size_type startingPos = longPaletteName.rfind('/');
    if (startingPos != std::string::npos)
    {
        ++startingPos;
        if (startingPos + 4 <= longPaletteName.size())   // the search is skipped when ".pal" cannot fit behind the start
        {
            const std::string::size_type endingPos = longPaletteName.find(".pal", startingPos);
            if (endingPos != std::string::npos && startingPos < endingPos)
                result = longPaletteName.substr(startingPos, endingPos - startingPos);
        }
    }
    return result;
}

bool CustomizationManager::isHoloemoteName(std::string const &holoemoteName)
{
    return ms_holoemoteHairSkillRequired.find(holoemoteName) != ms_holoemoteHairSkillRequired.end();
}

// 0 for the empty name, 10000 for an unknown one
int CustomizationManager::getRequiredHairSkillForHoloemote(std::string const &holoemoteName)
{
    if (holoemoteName.empty())
        return 0;
    std::map<std::string, int>::const_iterator i = ms_holoemoteHairSkillRequired.find(holoemoteName);
    return i != ms_holoemoteHairSkillRequired.end() ? i->second : 10000;
}
