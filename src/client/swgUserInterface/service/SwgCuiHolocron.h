// SwgCuiHolocron.h -- the holocron: the help window that shows the pages of the knowledge base (CuiKnowledgeBaseManager).  A tree of page titles on the left, the page on
// the right (text, images and buttons), back / next history, and buttons that start the bug report, the service window and the harassment message.
//
//
// Original layout (sizeof 0x150): CuiMediator (0x84) | UIEventCallback at +0x84 | +0x88 buttonBack | +0x8c buttonNext | +0x90 buttonBug | +0x94 buttonReportPlayer |
//   +0x98 buttonServices | +0x9c buttonreload | +0xa0 treeTopics | +0xa4 entrycomp (UIComposite) | +0xa8 textsample | +0xac imagesample | +0xb0 buttonsample |
//   +0xb4 vector<command buttons> | +0xc0 vector<link buttons> | +0xcc vector<script message buttons> | +0xd8 map<string, tree node> | +0xe4 deque<string> back history |
//   +0x10c deque<string> forward history | +0x134 string current page | +0x140 string page to show on the next activation | +0x14c entrytitle (UIText).
// The STLport containers are the standard library here, so the in-memory layout is not kept.
//
// Process-wide state of the original (the first activation selects the first row of the tree) (the tree selection callback is ignored while the
// page itself moves the selection).
//
// DIFFERENCE to the original: the "treeTopics" widget is looked up as a plain widget (the UI library has no UITreeView, the page loader makes a UIUnknown of it) and driven
// through SwgCuiServiceTreeView (ServiceHost.h).  Without a tree wrapper (the default host) the window shows its pages but not the topic tree.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUIHOLOCRON_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUIHOLOCRON_H

#include "CuiKnowledgeBaseManager.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <deque>
#include <map>
#include <string>
#include <vector>

class SwgCuiServiceTreeView;
class UIButton;
class UIComposite;
class UIDataSourceContainer;
class UIImage;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiHolocron : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiHolocron(UIPage &page);

    // UIEventCallback -
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // shows the page `name` (a dotted name of the knowledge base tree).  Nothing happens for the page that is already shown, for an unknown name or for a node
    // that is not a page.  `fromHistory` is set by the back / next buttons (they manage the stacks themselves); otherwise the forward history is dropped, and `pushCurrent`
    // puts the page that is being left on the back history.
    void showPage(const std::string &name, bool fromHistory, bool pushCurrent);
    // the page the holocron shows when it is activated next (the client commands that open the holocron at a page)
    void setPendingPage(const std::string &name);

    // no callers in the executable: splits "head.tail" at the first '.'; false (head = the whole name, tail empty) without one or for an empty name
    static bool splitPageName(const std::string &full, std::string &head, std::string &tail);

    // ---- state read-outs (tests and the window manager) ----------------------------------------------------------------------------------------------------
    const std::string &getCurrentPage() const { return m_currentPage; }
    const std::string &getPendingPage() const { return m_pendingPage; }
    const std::deque<std::string> &getBackHistory() const { return m_backHistory; }
    const std::deque<std::string> &getForwardHistory() const { return m_forwardHistory; }
    UIComposite *getEntryComposite() const { return m_entryComposite; }
    UIText *getEntryTitle() const { return m_entryTitle; }
    UIWidget *getButtonBack() const { return m_buttonBack; }
    UIWidget *getButtonNext() const { return m_buttonNext; }
    UIWidget *getButtonReload() const { return m_buttonReload; }
    SwgCuiServiceTreeView *getTreeView() const { return m_tree; }
    size_t getDynamicButtonCount() const { return m_commandButtons.size() + m_linkButtons.size() + m_scriptButtons.size(); }
    static bool isFirstActivationPending();
    static void resetStatics();                                                             // 0 (test support)

    // fills the tree from the knowledge base (the root's children; "Test" nodes and everything that is not a page are left out)
    void populateTree(const CuiKnowledgeBaseManager::BaseKBNode *root);

protected:
    virtual ~SwgCuiHolocron();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiHolocron();
    SwgCuiHolocron(const SwgCuiHolocron &);
    SwgCuiHolocron &operator=(const SwgCuiHolocron &);

    void addTreeNode(const CuiKnowledgeBaseManager::BaseKBNode *node, UIDataSourceContainer *parent);
    void removeDynamicButtonCallbacks(bool clearLists);
    void addDynamicButtonCallbacks();
    void showNode(const CuiKnowledgeBaseManager::BaseKBNode &page);
    void pushBackHistory(const std::string &name);
    void pushForwardHistory(const std::string &name);
    void performReportPlayer();                                                             // the buttonReportPlayer branch

    UIWidget *m_buttonBack;                                                                 // +0x88 "buttonBack"
    UIWidget *m_buttonNext;                                                                 // +0x8c "buttonNext"
    UIWidget *m_buttonBug;                                                                  // +0x90 "buttonBug"
    UIWidget *m_buttonReportPlayer;                                                         // +0x94 "buttonReportPlayer"
    UIWidget *m_buttonServices;                                                             // +0x98 "buttonServices"
    UIWidget *m_buttonReload;                                                               // +0x9c "buttonreload"
    UIWidget *m_treeTopics;                                                                 // +0xa0 "treeTopics" (UITreeView)
    UIComposite *m_entryComposite;                                                          // +0xa4 "entrycomp"
    UIText *m_textSample;                                                                   // +0xa8 "textsample"
    UIImage *m_imageSample;                                                                 // +0xac "imagesample"
    UIButton *m_buttonSample;                                                               // +0xb0 "buttonsample"
    std::vector<UIButton *> m_commandButtons;                                               // +0xb4
    std::vector<UIButton *> m_linkButtons;                                                  // +0xc0
    std::vector<UIButton *> m_scriptButtons;                                                // +0xcc
    std::map<std::string, UIDataSourceContainer *> m_nodeMap;                               // +0xd8
    std::deque<std::string> m_backHistory;                                                  // +0xe4
    std::deque<std::string> m_forwardHistory;                                               // +0x10c
    std::string m_currentPage;                                                              // +0x134
    std::string m_pendingPage;                                                              // +0x140
    UIText *m_entryTitle;                                                                   // +0x14c "entrytitle"
    SwgCuiServiceTreeView *m_tree;                                                          // (no counterpart: the wrapper of m_treeTopics)
};

#endif
