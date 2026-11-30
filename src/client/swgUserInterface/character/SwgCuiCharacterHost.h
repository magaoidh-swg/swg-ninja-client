// SwgCuiCharacterHost.h -- what the character sheet / skills / experience monitor screens need from the rest of the client.
//
// The screens (SwgCuiCharacterSheet, SwgCuiSkills2 and its pages, SwgCuiExpMonitor, CuiDeleteSkillConfirmation) talk to widgets of other libraries (UIComboBox,
// UITable, UITreeView) and to game objects (the local player's creature and PlayerObject).  Those neighbours are reached through this single interface, as other
// screens do with their Host classes (CuiManagersHost, SwgCuiLoginHost, CuiChatHost).  Every method has a default that answers neutrally; the defaults that cannot
// do their work log "UNIMPLEMENTED: <what>" once (to stderr) -- nothing ever succeeds silently.  The tree view methods of the default drive the real UITreeView.
// The production host (CharacterScreenHost, backed by Game / CreatureObject / PlayerObject and the UIComboBox / UITable widgets) is installed by the executable's
// setup; tests install a recording host with plain data (tests/swgCuiCharacter/CharTestSupport.h).
//
// The player's skills, skill points, experience and jedi state come through CuiManagersHost, which the CuiSkillManager the screens sit on already
// uses; this host adds only what that interface does not have.  The original function behind every method is named.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERHOST_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

class Callback;
class CuiMediator;
class DraftSchematicInfo;
class UIBaseObject;
class UIPage;
class UIDataSourceContainer;
class UITableModelDefault;
class UIWidget;

// one entry of the player's skill modifier map (creature +0x77c: name -> (value, bonus))
struct SwgCuiCharacterSkillMod
{
    std::string name;
    int value;
    int bonus;
};

// one entry of the player's experience map (PlayerObject +0x310: name -> points)
struct SwgCuiCharacterExperience
{
    std::string name;
    int value;
};

// what the character sheet shows about the local player's creature (Game::getPlayerCreature)
struct SwgCuiCharacterCreatureInfo
{
    SwgCuiCharacterCreatureInfo() : shockWounds(0), hasSpecies(false) {}
    NetworkId networkId;               // Object::getNetworkId
    Unicode::String name;              // ClientObject::getLocalizedName
    bool hasSpecies;                   // the creature has an object template (creature +0x10)
    Unicode::String speciesName;       // Species::getLocalizedName (SharedCreatureObjectTemplate::getSpecies)
    Unicode::String rankName;          // CreatureObject::getRankName (rank byte at creature +0x8ac)
    int shockWounds;                   // creature +0x4f0
};

// what the character sheet shows about the local player's PlayerObject (Game::getPlayerObject)
struct SwgCuiCharacterGhostInfo
{
    SwgCuiCharacterGhostInfo() : birthDate(0), playedTime(0), food(0), foodMax(0), drink(0), drinkMax(0), forcePower(0), maxForcePower(0), biographyRetrieved(false) {}
    int birthDate;                     // +0x54c
    int playedTime;                    // ftol(+0x56c) + +0x560
    int food, foodMax, drink, drinkMax;
    int forcePower, maxForcePower;     // +0x380, +0x36c
    Unicode::String biography;         // +0x3f8
    bool biographyRetrieved;           // +0x411
};

class SwgCuiCharacterHost
{
public:
    typedef SwgCuiCharacterSkillMod SkillMod;
    typedef SwgCuiCharacterExperience Experience;

    virtual ~SwgCuiCharacterHost() {}

    // the local player (the creature is Game::getPlayerCreature, the ghost its PlayerObject slot)
    virtual bool hasPlayerGhost();                                 // CreatureObject::getPlayerObject != 0 (the "ghost" slot; creature +0x608 is the skill count)
    virtual bool playerGhostInitialized();                         // PlayerObject::isInitialized (virtual slot 1)
    virtual int getTotalSkillPoints();                             // CreatureObject::getTotalSkillPoints; 0 without a creature
    virtual void getSkillMods(std::vector<SkillMod> &out);         // the skill modifier map of the player creature (+0x77c), copied
    virtual void getExperience(std::vector<Experience> &out);      // the experience map of the player's PlayerObject (+0x310)
    virtual void getCommands(std::vector<std::string> &out);       // the command list of the player's PlayerObject (+0x2a0)

    virtual bool getPlayerCreatureInfo(SwgCuiCharacterCreatureInfo &out);      // false without a creature
    virtual bool getPlayerGhostInfo(SwgCuiCharacterGhostInfo &out);            // false without a PlayerObject
    virtual void requestBiography();                                           // "requestBiography" command, once per session for the local player
    virtual void requestBadges();

    // badges (the badge map of datatables/badge/badge_map.iff; BadgeManager in the production host)
    // the localized badge names of the set bits of a bit mask of exactly 15 words, in bit order (the names
    // come from the string table "badge_n" for earned and "badge_d" for unearned badges); an empty list for any other mask size
    virtual void getBadgeNames(const std::vector<uint32_t> &words, bool unearned, std::vector<Unicode::String> &out);
    virtual bool isBadgeNameDisplayed(const Unicode::String &name);

    // the creature attribute table (CuiCreatureAttributeTable, ham/wound bars)
    virtual CuiMediator *createAttributeTable(UIPage &page);                   // nullptr when the class is not available
    virtual void setAttributeTableFlag(CuiMediator &table, bool on);
    virtual void updateAttributeTable(CuiMediator &table);                     // updates the table from the player creature

    // ---- widgets of other libraries ----------------------------------------------------------------------------------------------------------------------------
    // UIComboBox (type 0x10): Clear (virtual), AddItem, GetItemAt (selection index at +0x15c), SetSelectedIndex
    virtual void comboClear(UIWidget &combo);
    virtual void comboAddItem(UIWidget &combo, const Unicode::String &text, const std::string &value);
    virtual bool comboGetSelectedValue(UIWidget &combo, std::string &value);   // false when nothing is selected
    virtual void comboSetSelectedIndex(UIWidget &combo, int index, bool notify);
    // UITable (type 0x55): the model is at +0x120
    virtual UITableModelDefault *tableGetModel(UIWidget &table);
    virtual void tableSetModel(UIWidget &table, UITableModelDefault *model);
    // UITreeView (type 0x25): the data source container is at +0x120 (SetDataSourceContainer), selected row, node of a row
    virtual UIDataSourceContainer *treeGetContainer(UIWidget &tree);
    virtual void treeSetContainer(UIWidget &tree, UIDataSourceContainer *container, bool rebuild);
    virtual int treeGetSelectedRow(UIWidget &tree);
    virtual void treeSelectRow(UIWidget &tree, int row);
    virtual UIBaseObject *treeGetNodeAt(UIWidget &tree, int row);

    // ---- preferences -------------------------------------------------------------------------------------------------------------------------------------
    virtual void setUseExpMonitor(bool on);                        // CuiPreferences::setUseExpMonitor
    virtual bool getUseExpMonitor();                               // CuiPreferences::getUseExpMonitor
    virtual Callback *getPreferencesCallback();                    // the callback of the preferences object, nullptr when there is none

    // ---- commands and schematics --------------------------------------------------------------------------------------------------------------------------
    virtual std::string getCommandIconPath(const std::string &command);              // CuiDragInfo type 2 + CuiIconManager
    virtual void getDraftSchematicDescription(const DraftSchematicInfo &info, Unicode::String &out);   // DraftSchematicInfo::formatDescription

    // ---- reporting ---------------------------------------------------------------------------------------------------------------------------------------
    static void unimplemented(const char *what);                   // logs "UNIMPLEMENTED: <what>" once per distinct text (CuiMediatorHost::reportUnimplemented)
    static void setHost(SwgCuiCharacterHost *host);                // nullptr restores the logging default
    static SwgCuiCharacterHost &get();                             // the installed host, else the logging default
};

#endif
