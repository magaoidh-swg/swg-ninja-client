// SwgCuiCraftDraft.h -- the first page of a crafting session: the draft schematics the player knows, in a tree (category tab -> game object type -> schematic) with the info view of
// the selected schematic and the next / back buttons; "next" asks the server for the slots of the chosen schematic and the session moves on to the assembly page.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICRAFTDRAFT_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICRAFTDRAFT_H

#include "CraftMessages.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

class CraftTreeView;
class UIButton;
class UICheckbox;
class UIDataSourceContainer;
class UITabbedPane;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiCraftDraft : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;        // "WS_CraftDraft", the CuiMediatorFactory name
    static const char *const PagePath;            // "/Craft.Draft"
    static const char *const BaseName;            // "SwgCuiCraftDraft", the debug name

    struct InternalSchematicData
    {
        std::pair<uint32_t, uint32_t> crc;   // +0
        Unicode::String displayName;         // +8
        int gameType;                        // +14
        int category;                        // +18
        int index;                           // +1C
        InternalSchematicData(const std::pair<uint32_t, uint32_t> &_crc, int _category, int _index);
    };

    struct InternalCategoryData
    {
        Unicode::String displayName;         // +0
        int category;                        // +C
        explicit InternalCategoryData(int _category);
        bool operator<(const InternalCategoryData &rhs) const { return displayName < rhs.displayName; }
    };

    struct InternalGameTypeData
    {
        Unicode::String displayName;         // +0
        int gameType;                        // +C
        explicit InternalGameTypeData(int _gameType);
        bool operator<(const InternalGameTypeData &rhs) const { return displayName < rhs.displayName; }
    };

    typedef std::vector<InternalSchematicData> SchematicDataVector;
    typedef std::map<InternalGameTypeData, SchematicDataVector> SchematicDataMap;
    typedef std::map<InternalCategoryData, SchematicDataMap> SchematicCategoryMap;
    typedef std::map<int, uint32_t> CategoryCrcMap;

    explicit SwgCuiCraftDraft(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);

    virtual bool close();

    // ---- test / diagnostics access
    UIButton *getButtonBack() const { return m_buttonBack; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UITabbedPane *getTabs() const { return m_tabs; }
    CuiMediator *getInfo() const { return m_info; }
    UIWidget *getTreeView() const { return m_treeView; }
    UICheckbox *getCheckShowAll() const { return m_checkShowAll; }
    int getSelectedCategory() const { return m_selectedCategory; }
    int getLastCategorySelected() const { return m_lastCategorySelected; }
    const SchematicCategoryMap &getSchematics() const { return *m_schematics; }
    const CategoryCrcMap &getLastSchematicSelectedCrcs() const { return *m_lastSchematicSelectedCrcs; }
    void resetForTest() { reset(); }
    void resetCategoryForTest() { resetCategory(); }
    void updateInfoForTest() { updateInfo(); }
    void okForTest(bool fromTree) { ok(fromTree); }

protected:
    virtual void performActivate();
    virtual void performDeactivate();
    virtual ~SwgCuiCraftDraft();

private:
    SwgCuiCraftDraft();
    SwgCuiCraftDraft(const SwgCuiCraftDraft &);
    SwgCuiCraftDraft &operator=(const SwgCuiCraftDraft &);

    void reset();
    void resetCategory();
    void updateInfo();
    void ok(bool fromTree);
    void onDraftSlotsReceived(const std::vector<DraftSlot> &);
    void onDraftSchematicsReceived(const std::vector<CraftDraftEntry> &);
    void onSessionEnded(const bool &);

    static UIDataSourceContainer *populateGameTypeDraftData(const SchematicDataVector &sdv, UIDataSourceContainer &dsc_gameType, uint32_t match_crc);

    CraftTreeView *treeFace() const;
    mutable CraftTreeView *m_treeFaceAdapter;            // the face of the real UITreeView (CraftTreeViewAdapter.h), made on first use

    UIButton *m_buttonBack;                              // +88 "buttonBack"
    UIButton *m_buttonNext;                              // +8C "buttonNext"
    MessageDispatch::Callback *m_callback;               // +90
    SchematicCategoryMap *m_schematics;                  // +94
    UITabbedPane *m_tabs;                                // +98 "tabs"
    CuiMediator *m_info;                                 // +9C SwgCuiInventoryInfo "info"
    int m_selectedCategory;                              // +A0
    UIWidget *m_treeView;                                // +A4 "treeView" (UITreeView)
    int m_lastCategorySelected;                          // +A8
    UICheckbox *m_checkShowAll;                          // +AC "checkShowAll"
    CategoryCrcMap *m_lastSchematicSelectedCrcs;         // +B0
};

#endif
