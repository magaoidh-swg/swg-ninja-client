// SwgCuiSkills2ProfessionList.h -- the list of professions (a tree view) on the left of the skills window.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 int ownedOnly | +0x8c tree (UITreeView, type 0x25) | +0x90 std::string iconPath (property
//   "iconPathMyProfession") | +0x9c MessageDispatch::Callback *  (sizeof 0xa0)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2PROFESSIONLIST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2PROFESSIONLIST_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <string>
#include <vector>

class CreatureObject;
class PlayerObject;
class SkillObject;
class UIPage;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiSkills2ProfessionList : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiSkills2ProfessionList(UIPage &page);

    virtual void OnGenericSelectionChanged(UIWidget *context);         // the tree selection changed -> updateSelection

    // true shows only the professions the player owns something of (the first tab of the skills window), false every profession the player may learn
    void setOwnedOnly(bool ownedOnly);
    bool isOwnedOnly() const { return m_ownedOnly != 0; }

    // rebuilds the tree: the professions that are a single chain are listed first (the last of them underlined), the others after; the professions the
    // player owns carry the "my profession" icon; the first row is selected when there is no selection
    void updateList();
    // CuiSkillManager::setSelectedProfession(the selected row's profession), or both selections cleared when no row is selected
    void updateSelection();

    void onSkillsChanged(const CreatureObject &creature);
    void onJediStateChanged(const PlayerObject &player);

    UIWidget *getTree() const { return m_tree; }
    const std::string &getIconPath() const { return m_iconPath; }

    // the professions the player owns something of, sorted by pointer and without duplicates: the parent of every owned skill that is a profession
    static void getOwnedProfessions(std::vector<const SkillObject *> &out);

protected:
    virtual ~SwgCuiSkills2ProfessionList();
    virtual void performActivate();
    // slot 10 is not part of the function table of the export: the matching disconnect, see the .cpp
    virtual void performDeactivate();

private:
    SwgCuiSkills2ProfessionList();
    SwgCuiSkills2ProfessionList(const SwgCuiSkills2ProfessionList &);
    SwgCuiSkills2ProfessionList &operator=(const SwgCuiSkills2ProfessionList &);

    int m_ownedOnly;                                                   // +0x88
    UIWidget *m_tree;                                                  // +0x8c  "tree" (UITreeView)
    std::string m_iconPath;                                            // +0x90
    MessageDispatch::Callback *m_callback;                             // +0x9c
};

#endif
