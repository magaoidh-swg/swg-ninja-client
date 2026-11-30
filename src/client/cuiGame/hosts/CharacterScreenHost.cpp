// CharacterScreenHost.cpp -- the production SwgCuiCharacterHost: the character sheet, the skills window, the experience monitor and the community window's character page over
// the local player's creature and PlayerObject, the badge table, the preferences and the combo box / table widgets.
// Not reconstructed and therefore still logged by the default: the UITreeView members (the skills tree), CuiCreatureAttributeTable, the command icon path
// (CuiDragInfo + CuiIconManager) and DraftSchematicInfo::formatDescription.
#include "SwgCuiCharacterHost.h"

#include "BadgeManager.h"
#include "ClientCommandQueue.h"
#include "CuiCreatureAttributeTable.h"
#include "DraftSchematicText.h"
#include "CreatureObject.h"
#include "CuiDragInfo.h"
#include "CuiIconManager.h"
#include "CuiPreferences.h"
#include "Game.h"
#include "PlayerCreationManager.h"
#include "PlayerObject.h"
#include "ScreenHostsInternal.h"
#include "Species.h"
#include "SwgCuiStatMigration.h"
#include "UIComboBox.h"
#include "UIImageStyle.h"
#include "UITable.h"
#include "UITableModelDefault.h"

namespace
{
    class ProductionCharacterHost : public SwgCuiCharacterHost
    {
    public:
        // the icon of a command in the skill window's command table (SwgCuiSkills2Profession::updateCommands): a CuiDragInfo of type command (2) whose CmdStr is the
        // lower cased command, CuiIconManager::findIconImageStyle, the style's full path; no style, no icon
        std::string getCommandIconPath(const std::string &command) override
        {
            CuiDragInfo info;
            info.type = CuiDragInfoTypes::CDIT_command;
            info.str = command;
            const UIImageStyle *const style = CuiIconManager::findIconImageStyle(info);
            return style ? style->GetFullPath() : std::string();
        }

        // the draft schematic tooltips of the skill trees: DraftSchematicInfo::formatDescription(header, description, attributes, true, false)
        // SwgCuiSkills2Profession shows the name and the description
        void getDraftSchematicDescription(const DraftSchematicInfo &info, Unicode::String &out) override
        {
            Unicode::String header;
            Unicode::String attributes;
            out.clear();
            DraftSchematicText::formatDescription(info, header, out, attributes, true, nullptr);
        }

        // the attribute table (CuiCreatureAttributeTable with the player creature)
        CuiMediator *createAttributeTable(UIPage &page) override { return new CuiCreatureAttributeTable(page); }
        void setAttributeTableFlag(CuiMediator &table, bool on) override
        {
            if (CuiCreatureAttributeTable *const t = dynamic_cast<CuiCreatureAttributeTable *>(&table))
                t->setShowMaximum(on);
        }
        void updateAttributeTable(CuiMediator &table) override
        {
            CuiCreatureAttributeTable *const t = dynamic_cast<CuiCreatureAttributeTable *>(&table);
            const CreatureObject *const c = Game::getPlayerCreature();
            if (!t || !c)
                return;
            CuiCreatureAttributeTable::Values values;
            for (int i = 0; i < CuiCreatureAttributeTable::AttributeCount; ++i)
            {
                values.value[i] = c->getAttribute(i);
                values.maximum[i] = c->getMaxAttribute(i);
                values.wounds[i] = c->getAttributeWound(i);
                values.unmodifiedMaximum[i] = c->getUnmodifiedMaxAttribute(i);
                values.encumbrance[i] = c->getAttributeBonus(i);
            }
            t->update(values);
        }
        // ---- the local player ----------------------------------------------------------------------------------------------------------------------
        bool hasPlayerGhost() override { const CreatureObject *const c = Game::getPlayerCreature(); return c && c->getPlayerObject(); }
        bool playerGhostInitialized() override                                                                                          // PlayerObject::isInitialized (slot 1)
        {
            const CreatureObject *const c = Game::getPlayerCreature();
            const PlayerObject *const p = c ? c->getPlayerObject() : nullptr;
            return p && p->isInitialized();
        }
        int getTotalSkillPoints() override { const CreatureObject *const c = Game::getPlayerCreature(); return c ? c->getTotalSkillPoints() : 0; }
        void getSkillMods(std::vector<SkillMod> &out) override                                                                          // +0x77c
        {
            out.clear();
            const CreatureObject *const c = Game::getPlayerCreature();
            if (!c)
                return;
            const Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject> &mods = c->getSkillMods();
            for (Archive::AutoDeltaMap<std::string, std::pair<int, int>, CreatureObject>::const_iterator i = mods.begin(); i != mods.end(); ++i)
            {
                SkillMod mod;
                mod.name = i->first;
                mod.value = i->second.first;
                mod.bonus = i->second.second;
                out.push_back(mod);
            }
        }
        void getExperience(std::vector<Experience> &out) override                                                                       // PlayerObject +0x310
        {
            out.clear();
            const PlayerObject *const p = Game::getPlayerObject();
            if (!p)
                return;
            const Archive::AutoDeltaMap<std::string, int, PlayerObject> &experience = p->getExperience();
            for (Archive::AutoDeltaMap<std::string, int, PlayerObject>::const_iterator i = experience.begin(); i != experience.end(); ++i)
            {
                Experience e;
                e.name = i->first;
                e.value = i->second;
                out.push_back(e);
            }
        }
        void getCommands(std::vector<std::string> &out) override                                                                        // PlayerObject +0x2a0
        {
            out.clear();
            if (const PlayerObject *const p = Game::getPlayerObject())
                out = p->getCommands();
        }
        bool getPlayerCreatureInfo(SwgCuiCharacterCreatureInfo &out) override
        {
            out = SwgCuiCharacterCreatureInfo();
            const CreatureObject *const c = Game::getPlayerCreature();
            if (!c)
                return false;
            out.networkId = c->getNetworkId();
            out.name = c->getLocalizedName();
            out.hasSpecies = c->getObjectTemplate() != nullptr;                                                                         // creature +0x10
            if (out.hasSpecies)
                out.speciesName = Species::getLocalizedName(c->getSpecies());
            out.rankName = CreatureObject::getRankName(c->getRank());
            out.shockWounds = c->getShockWounds();                                                                                      // +0x4f0
            return true;
        }
        bool getPlayerGhostInfo(SwgCuiCharacterGhostInfo &out) override
        {
            out = SwgCuiCharacterGhostInfo();
            const PlayerObject *const p = Game::getPlayerObject();
            if (!p)
                return false;
            out.birthDate = p->getBirthDate();
            out.playedTime = p->getPlayedSeconds();
            out.food = p->getFood();
            out.foodMax = p->getMaxFood();
            out.drink = p->getDrink();
            out.drinkMax = p->getMaxDrink();
            out.forcePower = p->getForcePower();                                                                                        // +0x380
            out.maxForcePower = p->getMaxForcePower();                                                                                  // +0x36c
            out.biography = p->getBiography();
            out.biographyRetrieved = p->isBiographyRetrieved();
            return true;
        }
        void requestBiography() override
        {
            if (const PlayerObject *const p = Game::getPlayerObject())
                ScreenHostsInternal::requestBiography(*p);
        }
        void requestBadges() override
        {
            if (const PlayerObject *const p = Game::getPlayerObject())
                ScreenHostsInternal::requestBadges(*p);
        }

        // ---- badges --------------------------------------------------------------------------------------------------------------------------------
        void getBadgeNames(const std::vector<uint32_t> &words, bool unearned, std::vector<Unicode::String> &out) override
        {
            out = unearned ? BadgeManager::getBadgeDescriptions(words) : BadgeManager::getBadgeNames(words);
        }
        bool isBadgeNameDisplayed(const Unicode::String &name) override { return BadgeManager::isBadgeShown(name); }

        // ---- widgets -------------------------------------------------------------------------------------------------------------------------------
        void comboClear(UIWidget &combo) override { if (UIComboBox *const c = dynamic_cast<UIComboBox *>(&combo)) c->Clear(); }          // vtable +0xf0
        void comboAddItem(UIWidget &combo, const Unicode::String &text, const std::string &value) override
        {
            if (UIComboBox *const c = dynamic_cast<UIComboBox *>(&combo))
                c->AddItem(text, value);
        }
        bool comboGetSelectedValue(UIWidget &combo, std::string &value) override
        {
            UIComboBox *const c = dynamic_cast<UIComboBox *>(&combo);
            if (!c || c->GetSelectedIndex() < 0)
                return false;
            UINarrowString name;
            if (!c->GetIndexName(static_cast<int>(c->GetSelectedIndex()), name))
                return false;
            value = name;
            return true;
        }
        void comboSetSelectedIndex(UIWidget &combo, int index, bool notify) override { if (UIComboBox *const c = dynamic_cast<UIComboBox *>(&combo)) c->SetSelectedIndex(index, notify); }
        UITableModelDefault *tableGetModel(UIWidget &table) override                                                                     // UITable +0x120
        {
            UITable *const t = dynamic_cast<UITable *>(&table);
            return t ? dynamic_cast<UITableModelDefault *>(t->GetTableModel()) : nullptr;
        }
        void tableSetModel(UIWidget &table, UITableModelDefault *model) override { if (UITable *const t = dynamic_cast<UITable *>(&table)) t->SetTableModel(model); }

        // ---- preferences ---------------------------------------------------------------------------------------------------------------------------
        void setUseExpMonitor(bool on) override { CuiPreferences::setUseExpMonitor(on); }
        bool getUseExpMonitor() override { return CuiPreferences::getUseExpMonitor(); }
        Callback *getPreferencesCallback() override { return &CuiPreferences::getUseExpMonitorCallback(); }

    };

    ProductionCharacterHost s_characterHost;
}

// PlayerObject::requestBiography / requestBadges are members of the reconstructed PlayerObject now (the local player asks for its biography once, in the +0x410 byte
// of the object; the commands go to the creature that holds the object)
void ScreenHostsInternal::requestBiography(const PlayerObject &player) { player.requestBiography(); }
void ScreenHostsInternal::requestBadges(const PlayerObject &player) { player.requestBadges(); }

void ScreenHostsInternal::installCharacterHost()
{
    SwgCuiCharacterHost::setHost(&s_characterHost);
    // the stat migration window (SwgCuiStatMigration): the player creature's base attributes (+0x480, m_unmodifiedMaxAttributes), the species limits of its
    // template (PlayerCreationManager::getRacialMinMaxes; the manager is installed on first use here, the original installs it at start-up)
    // the player commands (ClientCommandQueue::enqueueCommand on the player) and the single player flag
    SwgCuiStatMigration::Services &stat = SwgCuiStatMigration::services();
    stat.getBaseAttributes = [](int out[SwgCuiStatMigration::StatCount]) -> bool {
        const CreatureObject *const c = Game::getPlayerCreature();
        if (!c)
            return false;
        for (int i = 0; i < SwgCuiStatMigration::StatCount; ++i)
            out[i] = c->getUnmodifiedMaxAttribute(i);
        return true;
    };
    stat.getRacialMinMaxes = [](std::vector<std::pair<int, int> > &limits) -> bool {
        const CreatureObject *const c = Game::getPlayerCreature();
        if (!c || !c->getObjectTemplateName())
            return false;
        if (!PlayerCreationManager::isInstalled())
            PlayerCreationManager::install(false);
        return PlayerCreationManager::getRacialMinMaxes(c->getObjectTemplateName(), limits);
    };
    stat.sendPlayerCommand = [](const std::string &command, const Unicode::String &params) {
        if (const CreatureObject *const c = Game::getPlayerCreature())
            ClientCommandQueue::enqueueCommand(command, c->getNetworkId(), params);
    };
    stat.isSinglePlayer = []() { return Game::getSinglePlayer(); };
}
void ScreenHostsInternal::removeCharacterHost() { SwgCuiCharacterHost::setHost(nullptr); }
bool ScreenHostsInternal::isCharacterHostInstalled() { return &SwgCuiCharacterHost::get() == &s_characterHost; }
