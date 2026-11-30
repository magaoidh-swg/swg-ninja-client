// SwgCuiCommunity_Search.cpp -- see SwgCuiCommunity_Search.h.
#include "SwgCuiCommunity_Search.h"

#include "Crc.h"
#include "CuiSkillManager.h"
#include "CuiStringIdsCommunity.h"
#include "DataTable.h"
#include "Iff.h"
#include "IffSource.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "Species.h"
#include "StringId.h"
#include "SwgCuiCommunityMessages.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIList.h"
#include "UIPage.h"
#include "UnicodeUtils.h"
#include "WhoManager.h"

#include <cstdlib>
#include <cstring>
#include <map>

const int SwgCuiCommunity::Search::s_speciesIds[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 0x21, 0x31 };

namespace
{
    typedef std::map<Unicode::String, std::string> LocalizedMap;     // the sorted (localized text, name) maps of the combo boxes

    // every combo box starts with the "any" entry, then the sorted entries of the map.  The name of the "any" entry is the text of the StringId ("any": the original
    // pushes StringId + 0xc, its text member) for the profession, faction and title combo boxes, and "-1" for the species
    std::string anyText() { return CuiStringIdsCommunity::any().getText(); }

    void fillCombo(UIComboBox &combo, const std::string &anyName, const LocalizedMap &entries)
    {
        combo.AddItem(CuiStringIdsCommunity::any().localize(), anyName);                               // the ui_cmnty "any" id
        for (LocalizedMap::const_iterator i = entries.begin(); i != entries.end(); ++i)
            combo.AddItem(i->first, i->second);
        combo.SetSelectedIndex(0, true);
    }

    // called for the ten species ids: the localized species name -> the decimal id (_itoa)
    void addSpecies(LocalizedMap &species, int id)
    {
        char text[256];
        std::snprintf(text, sizeof(text), "%d", id);
        species.insert(std::make_pair(Species::getLocalizedName(id), std::string(text)));
    }

    // the skills of the skill manager (starts the walk over its map)
    bool isJedi(const SkillObject &skill) { return std::strstr(skill.getSkillName().c_str(), "jedi") != nullptr; }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiCommunity::Search::Search(UIPage &page, const SwgCuiCommunity &communityMediator)
: CuiMediator("SwgCuiCommunity_Search", page),                                                  // name
  UIEventCallback(),
  m_communityMediator(communityMediator),
  m_speciesCombo(nullptr),
  m_factionCombo(nullptr),
  m_professionCombo(nullptr),
  m_titleCombo(nullptr),
  m_searchButton(nullptr),
  m_groupCheck(nullptr),
  m_newbieCheck(nullptr),
  m_rolePlayerCheck(nullptr),
  m_resultList(nullptr),
  m_savedSpecies(0),
  m_savedFaction(0),
  m_savedProfession(0),
  m_savedTitle(0),
  m_preferenceId(),
  m_callBack(new MessageDispatch::Callback)
{
    m_callBack->connect(*this, &SwgCuiCommunity::Search::onCharacterMatchRetrieved, static_cast<SwgCuiCommunityMessages::CharacterMatchRetrieved *>(nullptr));

    getCodeDataObject(TUIComboBox, m_speciesCombo, "comboSpecies", false);
    registerMediatorObject(*m_speciesCombo, true);
    getCodeDataObject(TUIComboBox, m_factionCombo, "comboFaction", false);
    registerMediatorObject(*m_factionCombo, true);
    getCodeDataObject(TUIComboBox, m_professionCombo, "comboProfession", false);
    registerMediatorObject(*m_professionCombo, true);
    getCodeDataObject(TUIComboBox, m_titleCombo, "comboTitle", false);
    registerMediatorObject(*m_titleCombo, true);
    getCodeDataObject(TUIButton, m_searchButton, "buttonSearch", false);
    registerMediatorObject(*m_searchButton, true);

    getCodeDataObject(TUICheckbox, m_groupCheck, "checkGroup", false);
    registerMediatorObject(*m_groupCheck, true);
    m_groupCheck->SetChecked(false, true);
    getCodeDataObject(TUICheckbox, m_newbieCheck, "checkNewbie", false);
    registerMediatorObject(*m_newbieCheck, true);
    m_newbieCheck->SetChecked(false, true);
    getCodeDataObject(TUICheckbox, m_rolePlayerCheck, "checkRolePlayer", false);
    registerMediatorObject(*m_rolePlayerCheck, true);
    m_rolePlayerCheck->SetChecked(false, true);

    getCodeDataObject(TUIList, m_resultList, "listSearchResults", false);
    registerMediatorObject(*m_resultList, true);
    m_resultList->Clear();

    // the professions: every profession skill of the skill system that is not a jedi skill
    m_professionCombo->Clear();                                                                   // vtable +0xf0
    {
        SkillManager &skillManager = SkillManager::getInstance();
        skillManager.getSkill(SkillObject::rootSkillName);                                        // loads the root skill
        LocalizedMap professions;
        const std::unordered_map<std::string, SkillObject *> &skills = skillManager.getSkillMap();
        for (std::unordered_map<std::string, SkillObject *>::const_iterator i = skills.begin(); i != skills.end(); ++i)
        {
            const SkillObject *const skill = i->second;
            if (skill && !isJedi(*skill) && skill->isProfession())
            {
                Unicode::String localized;
                CuiSkillManager::localizeSkillName(skill->getSkillName(), localized);
                professions.insert(std::make_pair(localized, skill->getSkillName()));
            }
        }
        fillCombo(*m_professionCombo, anyText(), professions);
    }

    // the factions: pvp_factions.iff, the "stringIdLabel" column localized through the "pvp_factions" table
    m_factionCombo->Clear();
    {
        LocalizedMap factions;
        DataTable dataTable;
        Iff factionIff;
        IffSource::open("datatables/player/pvp_factions.iff", factionIff, false);
        dataTable.load(factionIff);
        for (int row = 0; row < dataTable.getNumRows(); ++row)
        {
            const std::string &label = dataTable.getStringValue("stringIdLabel", row);
            const StringId stringId("pvp_factions", label);
            factions.insert(std::make_pair(stringId.localize(), label));
        }
        fillCombo(*m_factionCombo, anyText(), factions);
    }

    // the species
    m_speciesCombo->Clear();
    {
        LocalizedMap species;
        for (int i = 0; i < 10; ++i)
            addSpecies(species, s_speciesIds[i]);
        fillCombo(*m_speciesCombo, "-1", species);
    }

    OnGenericSelectionChanged(m_professionCombo);
}

SwgCuiCommunity::Search::~Search()
{
    delete m_callBack;
    m_callBack = nullptr;
    m_speciesCombo = nullptr;
    m_factionCombo = nullptr;
    m_professionCombo = nullptr;
    m_titleCombo = nullptr;
    m_searchButton = nullptr;
    m_groupCheck = nullptr;
    m_newbieCheck = nullptr;
    m_rolePlayerCheck = nullptr;
    m_resultList = nullptr;
}

void SwgCuiCommunity::Search::performActivate()
{
}

void SwgCuiCommunity::Search::performDeactivate()
{
    m_savedSpecies = static_cast<int>(m_speciesCombo->GetSelectedIndex());                        // combo +0x15c
    m_savedFaction = static_cast<int>(m_factionCombo->GetSelectedIndex());
    m_savedProfession = static_cast<int>(m_professionCombo->GetSelectedIndex());
    m_savedTitle = static_cast<int>(m_titleCombo->GetSelectedIndex());
}

void SwgCuiCommunity::Search::OnButtonPressed(UIWidget *context)
{
    if (context == m_searchButton)
        WhoManager::requestWhoMatch(m_preferenceId);
}

void SwgCuiCommunity::Search::OnCheckboxSet(UIWidget *context)
{
    int bit;
    if (context == m_groupCheck)
        bit = MatchMakingId::B_lookingForGroup;
    else if (context == m_newbieCheck)
        bit = MatchMakingId::B_helper;
    else if (context == m_rolePlayerCheck)
        bit = MatchMakingId::B_rolePlay;
    else
        return;
    MatchMakingId id(m_preferenceId.getSearchAttribute());
    id.setBit(static_cast<MatchMakingId::Bit>(bit));
    m_preferenceId.setSearchAttribute(id);
}

void SwgCuiCommunity::Search::OnCheckboxUnset(UIWidget *context)
{
    int bit;
    if (context == m_groupCheck)
        bit = MatchMakingId::B_lookingForGroup;
    else if (context == m_newbieCheck)
        bit = MatchMakingId::B_helper;
    else if (context == m_rolePlayerCheck)
        bit = MatchMakingId::B_rolePlay;
    else
        return;
    MatchMakingId id(m_preferenceId.getSearchAttribute());
    id.resetBit(static_cast<MatchMakingId::Bit>(bit));
    m_preferenceId.setSearchAttribute(id);
}

void SwgCuiCommunity::Search::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_professionCombo)
    {
        m_titleCombo->Clear();                                                                    // vtable +0xf0
        LocalizedMap titles;
        SkillManager &skillManager = SkillManager::getInstance();
        const std::unordered_map<std::string, SkillObject *> &skills = skillManager.getSkillMap();
        if (m_professionCombo->GetSelectedIndex() == 0)
        {
            // "any": the titles of all the skills that are not jedi skills
            for (std::unordered_map<std::string, SkillObject *>::const_iterator i = skills.begin(); i != skills.end(); ++i)
            {
                const SkillObject *const skill = i->second;
                if (skill && !isJedi(*skill) && skill->isTitle())
                {
                    Unicode::String localized;
                    CuiSkillManager::localizeSkillTitle(skill->getSkillName(), localized);
                    titles.insert(std::make_pair(localized, skill->getSkillName()));
                }
            }
            fillCombo(*m_titleCombo, anyText(), titles);
        }
        else
        {
            // a profession: the titles below it
            std::string selected;
            m_professionCombo->GetSelectedIndexName(selected);
            const SkillObject *profession = nullptr;
            for (std::unordered_map<std::string, SkillObject *>::const_iterator i = skills.begin(); i != skills.end() && !profession; ++i)
            {
                const SkillObject *const skill = i->second;
                if (skill && skill->isProfession() && skill->getSkillName() == selected)
                    profession = skill;
            }
            // the original keeps the last skill of its hash map walk when no profession matches (the name always comes from this combo box, so it matches); the
            // reconstructed map has another walk order, so that unreachable case does nothing here
            if (profession)
            {
                m_communityMediator.getProfessionTitles(profession->getNextSkillBoxes(), titles);
                fillCombo(*m_titleCombo, anyText(), titles);
            }
        }
    }
    else if (context == m_speciesCombo)
    {
        std::string name;
        m_speciesCombo->GetSelectedIndexName(name);
        m_preferenceId.setSpecies(std::atoi(name.c_str()));
    }
    else if (context == m_factionCombo)
    {
        if (m_factionCombo->GetSelectedIndex() < 1)
            m_preferenceId.setFaction(0);
        else
        {
            std::string name;
            m_factionCombo->GetSelectedIndexName(name);
            if (name == "imperial")
                m_preferenceId.setFaction(static_cast<int>(Crc::normalizeAndCalculate("imperial")));
            else if (name == "neutral")
                m_preferenceId.setFaction(0);
            else if (name == "rebel")
                m_preferenceId.setFaction(static_cast<int>(Crc::normalizeAndCalculate("rebel")));
        }
    }

    // the profession / title name of the criteria: the selected title, else the selected profession, else none
    std::string profession;
    UIComboBox *const nameCombo = m_titleCombo->GetSelectedIndex() > 0 ? m_titleCombo : (m_professionCombo->GetSelectedIndex() > 0 ? m_professionCombo : nullptr);
    if (nameCombo)
        nameCombo->GetSelectedIndexName(profession);
    m_preferenceId.setProfession(profession);
}

void SwgCuiCommunity::Search::onCharacterMatchRetrieved(const std::vector<MatchMakingCharacterResult> &results)
{
    m_resultList->Clear();
    if (results.empty())
    {
        m_resultList->AddRow(WhoManager::empty().localize(), std::string());                       // ui_who:empty
        return;
    }

    std::vector<Unicode::String> lines;
    WhoManager::buildResultStrings(results, lines);
    for (size_t i = lines.size(); i > 0; --i)                                                     // the list is filled from the last line to the first
        m_resultList->AddRow(lines[i - 1], std::string());
    m_resultList->ScrollToRow(m_resultList->GetRowCount());
}
