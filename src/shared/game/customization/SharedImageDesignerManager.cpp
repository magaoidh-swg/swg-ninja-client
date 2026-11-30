#include "SharedImageDesignerManager.h"

#include "ConfigSharedGame.h"
#include "CrcString.h"
#include "CustomizationData.h"
#include "CustomizationManager.h"
#include "ExitChain.h"
#include "PaletteArgb.h"
#include "PaletteColorCustomizationVariable.h"

#include <ctime>
#include <map>
#include <string>

std::string const SharedImageDesignerManager::cms_bodySkillModName("body");
std::string const SharedImageDesignerManager::cms_faceSkillModName("face");
std::string const SharedImageDesignerManager::cms_markingsSkillModName("markings");
std::string const SharedImageDesignerManager::cms_hairSkillModName("hair");

namespace
{
    std::map<NetworkId, SharedImageDesignerManager::Session> ms_sessions;
    bool ms_installed;
    SharedImageDesignerManager::TimeSource ms_timeSource;
    const char *const cms_physicalType = "physical";

    int currentTime()   // Os::getRealSystemTime = time(0)
    {
        return ms_timeSource ? ms_timeSource() : static_cast<int>(std::time(nullptr));
    }
}

void SharedImageDesignerManager::setTimeSource(TimeSource source) { ms_timeSource = source; }

// ---------------------------------------------------------------------------------------------------------------------

SharedImageDesignerManager::SkillMods::SkillMods()
    : faceSkillMod(0), bodySkillMod(0), markingsSkillMod(0), hairSkillMod(0)
{
}

// the first member is face (the second argument), the second member is body (the first argument)
SharedImageDesignerManager::SkillMods::SkillMods(int body, int face, int markings, int hair)
    : faceSkillMod(face), bodySkillMod(body), markingsSkillMod(markings), hairSkillMod(hair)
{
}

int SharedImageDesignerManager::SkillMods::getSkillMod(std::string const &skillModName) const
{
    if (skillModName == cms_bodySkillModName)
        return bodySkillMod;
    if (skillModName == cms_faceSkillModName)
        return faceSkillMod;
    if (skillModName == cms_markingsSkillModName)
        return markingsSkillMod;
    if (skillModName == cms_hairSkillModName)
        return hairSkillMod;
    return -1;
}

SharedImageDesignerManagerSession::SharedImageDesignerManagerSession()
    : designerId(), recipientId(), terminalId(), startingTime(0), designType(0), newHairSet(false), newHairAsset(), hairCustomizationData(),
      designerRequiredCredits(0), recipientPaidCredits(0), accepted(false), statMigration(false), morphChanges(), indexChanges(), holoEmote(),
      bodySkillMod(0), faceSkillMod(0), markingsSkillMod(0), hairSkillMod(0)
{
}

SharedImageDesignerManagerSession::SharedImageDesignerManagerSession(ImageDesignChangeFields const &message)
    : designerId(message.designerId), recipientId(message.recipientId), terminalId(message.terminalId), startingTime(message.startingTime),
      designType(message.designType), newHairSet(message.newHairSet), newHairAsset(message.newHairAsset), hairCustomizationData(message.hairCustomizationData),
      designerRequiredCredits(message.designerRequiredCredits), recipientPaidCredits(message.recipientPaidCredits), accepted(message.accepted),
      statMigration(message.statMigration), morphChanges(message.morphParameterChanges), indexChanges(message.indexParameterChanges), holoEmote(message.holoEmote),
      bodySkillMod(message.bodySkillMod), faceSkillMod(message.faceSkillMod), markingsSkillMod(message.markingsSkillMod), hairSkillMod(message.hairSkillMod)
{
}

// ---------------------------------------------------------------------------------------------------------------------

void SharedImageDesignerManager::install()
{
    ms_installed = true;
    ExitChain::add(&SharedImageDesignerManager::remove, "SharedImageDesignerManager::remove", 0, false);
}

// only the flag; the session map is left alone
void SharedImageDesignerManager::remove()
{
    ms_installed = false;
}

bool SharedImageDesignerManager::isInstalled() { return ms_installed; }

void SharedImageDesignerManager::startSession(Session const &session)
{
    if (!ms_installed)
        return;
    if (isCurrentlyDesigning(session.designerId))
        endSession(session.designerId);
    ms_sessions[session.designerId] = session;
}

void SharedImageDesignerManager::updateSession(Session const &session)
{
    if (!ms_installed)
        return;
    ms_sessions[session.designerId] = session;
}

void SharedImageDesignerManager::endSession(NetworkId const &designerId)
{
    if (ms_installed && isCurrentlyDesigning(designerId))
        ms_sessions.erase(designerId);
}

bool SharedImageDesignerManager::getSession(NetworkId const &designerId, Session &session)
{
    if (!ms_installed)
        return false;
    std::map<NetworkId, Session>::const_iterator i = ms_sessions.find(designerId);
    if (i == ms_sessions.end())
        return false;
    session = i->second;
    return true;
}

bool SharedImageDesignerManager::isCurrentlyDesigning(NetworkId const &designerId)
{
    return ms_installed && ms_sessions.find(designerId) != ms_sessions.end();
}

bool SharedImageDesignerManager::isCurrentlyBeingDesigned(NetworkId const &recipientId)
{
    if (!ms_installed)
        return false;
    for (std::map<NetworkId, Session>::const_iterator i = ms_sessions.begin(); i != ms_sessions.end(); ++i)
        if (i->second.recipientId == recipientId)
            return true;
    return false;
}

int SharedImageDesignerManager::getTimeRemaining(NetworkId const &designerId)
{
    if (!ms_installed || !isCurrentlyDesigning(designerId))
        return 0;
    Session session;
    if (!getSession(designerId, session))
        return 0;
    if (session.startingTime == 0)
        return 0;

    const SkillMods skillMods(session.bodySkillMod, session.faceSkillMod, session.markingsSkillMod, session.hairSkillMod);
    const ImageDesignerPaletteLevel designerLevel = getAvailablePaletteLevels(skillMods);
    const int elapsedTime = currentTime() - session.startingTime;

    const bool hasTerminal = !(session.terminalId == NetworkId::cms_invalid);
    int minimumTime;
    if (session.designType == Session::DT_COSMETIC || session.designType == Session::DT_PHYSICAL)
    {
        minimumTime = session.designType == Session::DT_COSMETIC ? ConfigSharedGame::getImageDesignerCosmeticSessionTime() : ConfigSharedGame::getImageDesignerPhysicalSessionTime();
        if (hasTerminal || designerLevel == IDPL_MASTER)
            minimumTime /= 2;
        if (hasTerminal && designerLevel == IDPL_MASTER)
            minimumTime = 0;
    }
    else
        minimumTime = ConfigSharedGame::getImageDesignerStatMigrationSessionTime();

    int timeLeft = minimumTime - elapsedTime;
    if (timeLeft < 0)
        timeLeft = 0;
    return timeLeft;
}

bool SharedImageDesignerManager::isSessionValid(Session const &session, SkillMods const &designerSkills, std::string const &recipientSpeciesGender, CustomizationData *customizationDataCreature, CustomizationData *customizationDataHair)
{
    if (!ms_installed || !customizationDataCreature)
        return false;
    if (getTimeRemaining(session.designerId) > 0)
        return false;

    for (std::map<std::string, float>::const_iterator i = session.morphChanges.begin(); i != session.morphChanges.end(); ++i)
        if (!isMorphChangeValid(i->first, i->second, designerSkills, recipientSpeciesGender))
            return false;

    CustomizationManager::Customization customization;
    for (std::map<std::string, int>::const_iterator j = session.indexChanges.begin(); j != session.indexChanges.end(); ++j)
    {
        if (!CustomizationManager::getCustomization(recipientSpeciesGender, j->first, customization))
            return false;
        CustomizationData *const data = customization.isVarHairColor ? customizationDataHair : customizationDataCreature;
        if (data && !isIndexChangeValid(j->first, j->second, designerSkills, recipientSpeciesGender, data) && !customization.isVarHairColor)
            return false;
    }

    if (session.newHairSet && session.newHairAsset.empty() && !CustomizationManager::getAllowBald(recipientSpeciesGender))
        return false;

    if (!session.holoEmote.empty() && !hasSkillForHoloemote(session.holoEmote, designerSkills))
        return false;

    if (session.statMigration)
    {
        const bool hasTerminal = !(session.terminalId == NetworkId::cms_invalid);
        if (session.designerId == session.recipientId || !hasTerminal)
            return false;
    }
    return true;
}

bool SharedImageDesignerManager::isMorphChangeValid(std::string const &customizationName, float, SkillMods const &designerSkills, std::string const &recipientSpeciesGender)
{
    if (!ms_installed)
        return false;
    CustomizationManager::Customization customization;
    if (!CustomizationManager::getCustomization(recipientSpeciesGender, customizationName, customization))
        return false;
    if (!isASkillModName(customization.skillMod))
        return false;
    return designerSkills.getSkillMod(customization.skillMod) >= customization.skillModValue;
}

bool SharedImageDesignerManager::isIndexChangeValid(std::string const &customizationName, int newValue, SkillMods const &designerSkills, std::string const &recipientSpeciesGender, CustomizationData *customizationData)
{
    if (!ms_installed || newValue < 0 || !customizationData)
        return false;
    CustomizationManager::Customization customization;
    if (!CustomizationManager::getCustomization(recipientSpeciesGender, customizationName, customization))
        return false;
    if (!isASkillModName(customization.skillMod))
        return false;
    if (designerSkills.getSkillMod(customization.skillMod) < customization.skillModValue)
        return false;

    CustomizationVariable *const cv = CustomizationManager::findVariable(*customizationData, customization.variables);
    PaletteColorCustomizationVariable *const paletteVariable = dynamic_cast<PaletteColorCustomizationVariable *>(cv);
    if (!paletteVariable)
        return false;
    const PaletteArgb *const palette = paletteVariable->fetchPalette();
    if (!palette)
        return false;
    const PaletteValues values = getPaletteValuesForPaletteAndSkillMods(palette, designerSkills);
    palette->release();
    return newValue <= values.maxIndex;
}

bool SharedImageDesignerManager::isASkillModName(std::string const &skillModName)
{
    if (!ms_installed)
        return false;
    return skillModName == cms_bodySkillModName || skillModName == cms_faceSkillModName || skillModName == cms_markingsSkillModName || skillModName == cms_hairSkillModName;
}

void SharedImageDesignerManager::populateChangeMessage(Session const &session, ImageDesignChangeFields &message)
{
    if (!ms_installed)
        return;
    message.designerId = session.designerId;
    message.recipientId = session.recipientId;
    message.terminalId = session.terminalId;
    message.startingTime = session.startingTime;
    message.designType = session.designType;
    message.newHairSet = session.newHairSet;
    message.origin = 0;   // ImageDesignChangeMessage::O_DESIGNER
    message.newHairAsset = session.newHairAsset;
    message.hairCustomizationData = session.hairCustomizationData;
    message.designerRequiredCredits = session.designerRequiredCredits;
    message.recipientPaidCredits = session.recipientPaidCredits;
    message.accepted = session.accepted;
    message.statMigration = session.statMigration;
    message.morphParameterChanges = session.morphChanges;
    message.indexParameterChanges = session.indexChanges;
    message.holoEmote = session.holoEmote;
    message.bodySkillMod = session.bodySkillMod;
    message.faceSkillMod = session.faceSkillMod;
    message.markingsSkillMod = session.markingsSkillMod;
    message.hairSkillMod = session.hairSkillMod;
}

// the highest level any of the four skill mods reaches
SharedImageDesignerManager::ImageDesignerPaletteLevel SharedImageDesignerManager::getAvailablePaletteLevels(SkillMods const &designerSkills)
{
    ImageDesignerPaletteLevel level = IDPL_NOT_A_DESIGNER;
    if (designerSkills.faceSkillMod >= 4 || designerSkills.bodySkillMod >= 1 || designerSkills.hairSkillMod >= 5 || designerSkills.markingsSkillMod >= 2)
        level = IDPL_NOVICE;
    if (designerSkills.faceSkillMod >= 5 || designerSkills.bodySkillMod >= 2 || designerSkills.hairSkillMod >= 6 || designerSkills.markingsSkillMod >= 2)
        level = IDPL_LEVEL1;
    if (designerSkills.faceSkillMod >= 6 || designerSkills.bodySkillMod >= 3 || designerSkills.hairSkillMod >= 8 || designerSkills.markingsSkillMod >= 3)
        level = IDPL_LEVEL2;
    if (designerSkills.faceSkillMod >= 8 || designerSkills.bodySkillMod >= 5 || designerSkills.hairSkillMod >= 10 || designerSkills.markingsSkillMod >= 5)
        level = IDPL_LEVEL3;
    if (designerSkills.faceSkillMod >= 10 || designerSkills.bodySkillMod >= 7 || designerSkills.hairSkillMod >= 12 || designerSkills.markingsSkillMod >= 7)
        level = IDPL_LEVEL4;
    if (designerSkills.faceSkillMod >= 12 || designerSkills.bodySkillMod >= 9 || designerSkills.hairSkillMod >= 13 || designerSkills.markingsSkillMod >= 9)
        level = IDPL_MASTER;
    return level;
}

SharedImageDesignerManager::PaletteValues SharedImageDesignerManager::getPaletteValuesForPaletteAndSkillMods(PaletteArgb const *palette, SkillMods const &designerSkills)
{
    const ImageDesignerPaletteLevel level = getAvailablePaletteLevels(designerSkills);
    return getPaletteValuesForPaletteAndLevel(palette, level);
}

// returns (0, 10000) without a palette or for an unknown level
SharedImageDesignerManager::PaletteValues SharedImageDesignerManager::getPaletteValuesForPaletteAndLevel(PaletteArgb const *palette, ImageDesignerPaletteLevel const &level)
{
    if (!palette)
    {
        PaletteValues values;
        values.columns = 0;
        values.maxIndex = 10000;
        return values;
    }
    return getPaletteValuesForPaletteNameAndLevel(palette->getName().getString(), level);
}

SharedImageDesignerManager::PaletteValues SharedImageDesignerManager::getPaletteValuesForPaletteNameAndLevel(std::string const &paletteName, ImageDesignerPaletteLevel const &level)
{
    PaletteValues values;
    values.columns = 0;
    values.maxIndex = 10000;
    const CustomizationManager::PaletteColumns data = CustomizationManager::getPaletteColumnDataLongName(paletteName);
    switch (level)
    {
    case IDPL_NOT_A_DESIGNER:
        values.columns = data.creationColumns;
        values.maxIndex = data.creationIndexes;
        break;
    case IDPL_NOVICE:
        values.columns = data.noviceColumns;
        values.maxIndex = data.noviceIndexes;
        break;
    case IDPL_LEVEL1:
        values.columns = data.level1Columns;
        values.maxIndex = data.level1Indexes;
        break;
    case IDPL_LEVEL2:
        values.columns = data.level2Columns;
        values.maxIndex = data.level2Indexes;
        break;
    case IDPL_LEVEL3:
        values.columns = data.level3Columns;
        values.maxIndex = data.level3Indexes;
        break;
    case IDPL_LEVEL4:
        values.columns = data.level4Columns;
        values.maxIndex = data.level4Indexes;
        break;
    case IDPL_MASTER:
        values.columns = data.masterColumns;
        values.maxIndex = data.masterIndexes;
        break;
    }
    return values;
}

bool SharedImageDesignerManager::hasSkillForHoloemote(std::string const &holoemoteName, SkillMods const &designerSkills)
{
    if (!CustomizationManager::isHoloemoteName(holoemoteName))
        return false;
    return CustomizationManager::getRequiredHairSkillForHoloemote(holoemoteName) <= designerSkills.hairSkillMod;
}

// stat migration wins, then any "physical" change makes the session physical, else cosmetic
void SharedImageDesignerManager::updateDesignType(Session &session, std::string const &recipientSpeciesGender)
{
    CustomizationManager::Customization customization;
    session.designType = Session::DT_COSMETIC;
    if (session.statMigration)
    {
        session.designType = Session::DT_STAT_MIGRATION;
        return;
    }
    for (std::map<std::string, float>::const_iterator i = session.morphChanges.begin(); i != session.morphChanges.end(); ++i)
    {
        if (CustomizationManager::getCustomization(recipientSpeciesGender, i->first, customization) && customization.modificationType == cms_physicalType)
        {
            session.designType = Session::DT_PHYSICAL;
            return;
        }
    }
    for (std::map<std::string, int>::const_iterator j = session.indexChanges.begin(); j != session.indexChanges.end(); ++j)
    {
        if (CustomizationManager::getCustomization(recipientSpeciesGender, j->first, customization) && customization.modificationType == cms_physicalType)
        {
            session.designType = Session::DT_PHYSICAL;
            return;
        }
    }
}

bool SharedImageDesignerManager::hasSkillForCustomization(std::string const &customizationName, std::string const &recipientSpeciesGender, SkillMods const &designerSkills)
{
    CustomizationManager::Customization customization;
    if (!CustomizationManager::getCustomization(recipientSpeciesGender, customizationName, customization))
        return false;
    return designerSkills.getSkillMod(customization.skillMod) >= customization.skillModValue;
}
