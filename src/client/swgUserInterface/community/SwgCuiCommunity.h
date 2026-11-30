// SwgCuiCommunity.h -- the community window ("/Community.main"): a tabbed page that hosts the six community mediators (Personal, History, Character, Search, Friend,
// Ignore) and the helpers they share (the matchmaking type index, sorted list editing, the profession titles).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_H

#include "CuiMediator.h"
#include "SkillObject.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <map>
#include <string>
#include <vector>

class CreatureObject;
class UIButton;
class UIDataSource;
class UIList;
class UIPage;
class UITabbedPane;

class SwgCuiCommunity : public CuiMediator, public UIEventCallback
{
public:
    typedef std::map<Unicode::String, std::string> UnicodeStringToStringIdMap;
    typedef std::vector<std::string> StringVector;
    typedef std::vector<Unicode::String> UnicodeStringVector;

    class Personal;
    class History;
    class Character;
    class Search;
    class Friend;
    class Ignore;

    enum Mediator
    {
        M_personal,
        M_history,
        M_character,
        M_search,
        M_friend,
        M_ignore,
        M_count
    };

    explicit SwgCuiCommunity(UIPage &page);

    static SwgCuiCommunity *createInto(UIPage *parent);                                        // "/Community.main" duplicated into the parent, centered

    virtual void OnTabbedPaneChanged(UIWidget *context);
    virtual void OnButtonPressed(UIWidget *context);

    int getMatchMakingTypeIndex(const std::string &type) const;                                // the row of the type in datatables/matchmaking/matchmaking.iff, 0 when unknown
    typedef std::map<std::string, int> StringToIntMap;
    static int findTypeIndex(const StringToIntMap *typeIndexes, const std::string &type);   // the body of getMatchMakingTypeIndex, public for the differential test
    void getProfessionTitles(const SkillObject::SkillVector &skillBoxes, UnicodeStringToStringIdMap &listItems) const;

    void removeSelectedItemsFromList(UIList &list, StringVector &names) const;
    void removeSelectedItemsFromList(UIList &list, UnicodeStringVector &labels) const;
    void addItemToSortedList(UIList &list, const Unicode::String &localizedString, const std::string &nameString) const;
    void addItem(UIDataSource &dataSource, const Unicode::String &localText, const std::string &name) const;

    CreatureObject *getLocalCreatureObject() const;                                            // dynamic_cast<CreatureObject *>(Game::getPlayer())

    // ---- read access for the tests (private in the original) ------------------------------------------------------------------------------------------------
    CuiMediator *getMediatorAt(int index) const { return m_mediators[index]; }
    UIButton *getDoneButton() const { return m_doneButton; }
    UITabbedPane *getTabs() const { return m_tabs; }
    Personal *getPersonal() const { return m_personalMediator; }
    History *getHistory() const { return m_historyMediator; }
    Character *getCharacter() const { return m_characterMediator; }
    Search *getSearch() const { return m_searchMediator; }
    Friend *getFriend() const { return m_friendMediator; }
    Ignore *getIgnore() const { return m_ignoreMediator; }
    size_t getMatchMakingTypeCount() const;

    static const char *const PagePath;                                                         // "/Community.main"

protected:
    virtual ~SwgCuiCommunity();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiCommunity(const SwgCuiCommunity &);
    SwgCuiCommunity &operator=(const SwgCuiCommunity &);

    CuiMediator *m_mediators[M_count];                                                         // +0x88
    UIButton *m_doneButton;                                                                    // +0xa0 "buttonDone"
    Personal *m_personalMediator;                                                              // +0xa4 "pagePersonal"
    History *m_historyMediator;                                                                // +0xa8 "pageHistory"
    Character *m_characterMediator;                                                            // +0xac "pageCharacter"
    Search *m_searchMediator;                                                                  // +0xb0 "pageSearch"
    Friend *m_friendMediator;                                                                  // +0xb4 "pageFriend"
    Ignore *m_ignoreMediator;                                                                  // +0xb8 "pageIgnore"
    UITabbedPane *m_tabs;                                                                      // +0xbc "tabs"
    StringToIntMap *m_matchMakingTypeIndexes;                                                  // +0xc0
};

#endif
