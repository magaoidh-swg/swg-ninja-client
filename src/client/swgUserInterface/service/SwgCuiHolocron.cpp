// SwgCuiHolocron.cpp -- see SwgCuiHolocron.h.
#include "SwgCuiHolocron.h"

#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "NetworkId.h"
#include "ServiceHost.h"
#include "ServiceUiUtil.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIDataSourceContainer.h"
#include "UIImage.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIText.h"

#include <algorithm>

namespace
{
    // the first activation selects the first row of the tree (once per process)
    bool s_treeFirstRowSelected = false;
    // set while the page itself moves the tree selection, so that OnGenericSelectionChanged does not show the page a second time
    bool s_ignoreTreeSelection = false;

    // the property names the dynamic buttons carry (static UILowerStrings, initialisers)
    const UILowerString &commandButtonProperty() { static const UILowerString name("CommandButtonCommand"); return name; }
    const UILowerString &linkButtonProperty() { static const UILowerString name("LinkButtonLink"); return name; }
    const UILowerString &scriptButtonProperty() { static const UILowerString name("ScriptMessageButtonScript"); return name; }

    // the property of a data source node that a tree row displays
    const UILowerString &localTextProperty() { static const UILowerString name("LocalText"); return name; }

    typedef CuiKnowledgeBaseManager KB;
    const char *const cs_hiddenNodeName = "Test";                    // a node of this name is never listed in the tree
    const char *const cs_executeKnowledgeBaseMessage = "executeKnowledgeBaseMessage";

    void removeCallbacks(std::vector<UIButton *> &buttons, UIEventCallback *callback)
    {
        for (std::vector<UIButton *>::iterator it = buttons.begin(); it != buttons.end(); ++it)
        {
            if (!*it)
                return;
            (*it)->RemoveCallback(callback);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiHolocron::SwgCuiHolocron(UIPage &page)
: CuiMediator("SwgCuiHolocron", page),
  UIEventCallback(),
  m_buttonBack(nullptr),
  m_buttonNext(nullptr),
  m_buttonBug(nullptr),
  m_buttonReportPlayer(nullptr),
  m_buttonServices(nullptr),
  m_buttonReload(nullptr),
  m_treeTopics(nullptr),
  m_entryComposite(nullptr),
  m_textSample(nullptr),
  m_imageSample(nullptr),
  m_buttonSample(nullptr),
  m_commandButtons(),
  m_linkButtons(),
  m_scriptButtons(),
  m_nodeMap(),
  m_backHistory(),
  m_forwardHistory(),
  m_currentPage(),
  m_pendingPage(),
  m_entryTitle(nullptr),
  m_tree(nullptr)
{
    UIButton *button = nullptr;
    getCodeDataObject(TUIButton, button, "buttonBack", false);
    m_buttonBack = button;
    getCodeDataObject(TUIButton, button, "buttonNext", false);
    m_buttonNext = button;
    getCodeDataObject(TUIButton, button, "buttonBug", false);
    m_buttonBug = button;
    getCodeDataObject(TUIButton, button, "buttonReportPlayer", false);
    m_buttonReportPlayer = button;
    getCodeDataObject(TUIButton, button, "buttonServices", false);
    m_buttonServices = button;
    getCodeDataObject(TUIButton, button, "buttonreload", false);
    m_buttonReload = button;
    // looks the tree up as a UITreeView (type 0x25); the UI library has no such class, so it is a widget here (see the header)
    getCodeDataObject(TUIWidget, m_treeTopics, "treeTopics", false);
    getCodeDataObject(TUIComposite, m_entryComposite, "entrycomp", false);
    getCodeDataObject(TUIText, m_textSample, "textsample", false);
    getCodeDataObject(TUIImage, m_imageSample, "imagesample", false);
    getCodeDataObject(TUIButton, m_buttonSample, "buttonsample", false);
    getCodeDataObject(TUIText, m_entryTitle, "entrytitle", false);

    if (m_treeTopics)
        m_tree = SwgCuiServiceHost::get().createTreeView(*m_treeTopics);

    if (m_textSample)
        m_textSample->SetPreLocalized(true);
    if (m_entryTitle)
        ServiceUiUtil::clearText(*m_entryTitle);
    if (m_buttonReload)
        m_buttonReload->SetVisible(false);                           // vtable +0xb4

    setState(MS_closeable);                                          // states |= 4
    setState(MS_closeDeactivates);                                   // states |= 0x4000
    populateTree(CuiKnowledgeBaseManager::getRoot());
    s_treeFirstRowSelected = false;
}

SwgCuiHolocron::~SwgCuiHolocron()
{
    removeDynamicButtonCallbacks(true);
    delete m_tree;
    m_tree = nullptr;
}

bool SwgCuiHolocron::isFirstActivationPending() { return !s_treeFirstRowSelected; }
void SwgCuiHolocron::resetStatics()
{
    s_treeFirstRowSelected = false;
    s_ignoreTreeSelection = false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHolocron::performActivate()
{
    UIEventCallback *const callback = this;
    if (m_treeTopics)
        m_treeTopics->AddCallback(callback);
    if (m_buttonBack)
        m_buttonBack->AddCallback(callback);
    if (m_buttonNext)
        m_buttonNext->AddCallback(callback);
    if (m_buttonReload)
        m_buttonReload->AddCallback(callback);
    if (m_buttonBug)
        m_buttonBug->AddCallback(callback);
    if (m_buttonReportPlayer)
        m_buttonReportPlayer->AddCallback(callback);
    if (m_buttonServices)
        m_buttonServices->AddCallback(callback);
    addDynamicButtonCallbacks();

    if (!s_treeFirstRowSelected)
    {
        s_treeFirstRowSelected = true;
        if (m_tree)
            m_tree->selectRow(0);
    }
    if (!m_pendingPage.empty())
    {
        const std::string pending = m_pendingPage;
        showPage(pending, false, true);
        m_pendingPage.clear();
    }
    CuiManager::requestPointer(true);
}

void SwgCuiHolocron::performDeactivate()
{
    UIEventCallback *const callback = this;
    if (m_buttonBug)
        m_buttonBug->RemoveCallback(callback);
    if (m_buttonReportPlayer)
        m_buttonReportPlayer->RemoveCallback(callback);
    if (m_buttonServices)
        m_buttonServices->RemoveCallback(callback);
    if (m_buttonReload)
        m_buttonReload->RemoveCallback(callback);
    if (m_buttonNext)
        m_buttonNext->RemoveCallback(callback);
    if (m_buttonBack)
        m_buttonBack->RemoveCallback(callback);
    if (m_treeTopics)
        m_treeTopics->RemoveCallback(callback);
    removeDynamicButtonCallbacks(false);
    SwgCuiServiceHost::get().performAction("holocronClosed", Unicode::String());
    CuiManager::requestPointer(false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHolocron::populateTree(const KB::BaseKBNode *root)
{
    if (!root || !m_tree)
        return;
    m_tree->clear();
    m_nodeMap.clear();                                               // the map is emptied when it has entries
    UIDataSourceContainer *const container = m_tree->getContainer();
    if (!container)
        return;
    container->Attach(&getPage());                                   // vtable +0x10 (the page)
    m_tree->setContainer(nullptr, true);
    for (std::vector<KB::BaseKBNode *>::const_iterator it = root->m_children.begin(); it != root->m_children.end(); ++it)
        addTreeNode(*it, container);
    m_tree->setContainer(container, true);
    container->Detach(&getPage());                                   // vtable +0x14
}

void SwgCuiHolocron::addTreeNode(const KB::BaseKBNode *node, UIDataSourceContainer *parent)
{
    if (!node)
        return;
    if (node->m_name == cs_hiddenNodeName)                           // the hidden "Test" node and its subtree
        return;
    if (!parent)
        return;
    if (node->m_type != KB::s_pageType)                              // only pages are listed
        return;

    UIDataSourceContainer *const data = new UIDataSourceContainer;
    data->SetName(node->m_name);
    const Unicode::String title = static_cast<const KB::PageKBNode *>(node)->m_string.localize();
    data->SetProperty(localTextProperty(), title);                   // vtable +0x2c
    parent->AddChild(data);                                          // vtable +0x40
    m_nodeMap[node->m_name] = data;                                  // the node's map entry
    for (std::vector<KB::BaseKBNode *>::const_iterator it = node->m_children.begin(); it != node->m_children.end(); ++it)
        addTreeNode(*it, data);
}

void SwgCuiHolocron::removeDynamicButtonCallbacks(bool clearLists)
{
    UIEventCallback *const callback = this;
    // a null entry ends the whole function (also the clearing): the lists only ever hold buttons, so it does not happen
    for (std::vector<UIButton *>::iterator it = m_commandButtons.begin(); it != m_commandButtons.end(); ++it)
    {
        if (!*it)
            return;
        (*it)->RemoveCallback(callback);
    }
    for (std::vector<UIButton *>::iterator it = m_linkButtons.begin(); it != m_linkButtons.end(); ++it)
    {
        if (!*it)
            return;
        (*it)->RemoveCallback(callback);
    }
    for (std::vector<UIButton *>::iterator it = m_scriptButtons.begin(); it != m_scriptButtons.end(); ++it)
    {
        if (!*it)
            return;
        (*it)->RemoveCallback(callback);
    }
    if (!clearLists)
        return;
    m_commandButtons.clear();
    m_linkButtons.clear();
    m_scriptButtons.clear();
}

void SwgCuiHolocron::addDynamicButtonCallbacks()
{
    UIEventCallback *const callback = this;
    for (std::vector<UIButton *>::iterator it = m_commandButtons.begin(); it != m_commandButtons.end(); ++it)
    {
        if (!*it)
            return;
        (*it)->AddCallback(callback);
    }
    for (std::vector<UIButton *>::iterator it = m_linkButtons.begin(); it != m_linkButtons.end(); ++it)
    {
        if (!*it)
            return;
        (*it)->AddCallback(callback);
    }
    for (std::vector<UIButton *>::iterator it = m_scriptButtons.begin(); it != m_scriptButtons.end(); ++it)
    {
        if (!*it)
            return;
        (*it)->AddCallback(callback);
    }
}

void SwgCuiHolocron::pushBackHistory(const std::string &name)        // the same page twice in a row is kept once
{
    if (!m_backHistory.empty() && m_backHistory.back() == name)
        return;
    m_backHistory.push_back(name);
}

void SwgCuiHolocron::pushForwardHistory(const std::string &name)
{
    if (!m_forwardHistory.empty() && m_forwardHistory.back() == name)
        return;
    m_forwardHistory.push_back(name);
}

void SwgCuiHolocron::setPendingPage(const std::string &name)         // an assignment of the string at +0x140
{
    m_pendingPage = name;
}

bool SwgCuiHolocron::splitPageName(const std::string &full, std::string &head, std::string &tail)
{
    head.clear();
    tail.clear();
    if (full.empty())
        return false;
    const std::string::size_type separator = full.find('.');
    if (separator == std::string::npos)
    {
        head = full;
        return false;
    }
    head = full.substr(0, separator);
    tail = full.substr(separator + 1);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHolocron::showPage(const std::string &requestedName, bool fromHistory, bool pushCurrent)
{
    const std::string name = requestedName;                          // the argument may be the page's own string
    if (name == m_currentPage)
        return;
    const KB::BaseKBNode *const node = KB::findNode(name);
    if (!node)
        return;
    if (node->m_type != KB::s_pageType)
        return;

    if (!fromHistory)
    {
        m_forwardHistory.clear();                                    // the pages that were left by "back" are gone
        if (pushCurrent)
            pushBackHistory(m_currentPage);
    }
    showNode(*node);
    m_currentPage = name;
    if (m_entryTitle)
        m_entryTitle->SetLocalText(static_cast<const KB::PageKBNode *>(node)->m_string.localize());   // the node's string is +0x2c
}

void SwgCuiHolocron::showNode(const KB::BaseKBNode &page)
{
    removeDynamicButtonCallbacks(true);
    if (m_entryComposite)
        m_entryComposite->Clear();                                   // vtable +0xf0

    for (std::vector<KB::BaseKBNode *>::const_iterator it = page.m_children.begin(); it != page.m_children.end(); ++it)
    {
        const KB::BaseKBNode &child = **it;
        if (child.m_type == KB::s_stringType)
        {
            UIText *const text = m_textSample ? static_cast<UIText *>(m_textSample->DuplicateObject()) : nullptr;   // vtable +0x6c
            if (!text)
                continue;
            text->SetVisible(true);                                  // vtable +0xb4
            text->SetLocalText(static_cast<const KB::StringKBNode &>(child).m_string.localize());
            text->SizeToContent();
            if (m_entryComposite)
                m_entryComposite->AddChild(text);                    // vtable +0x40
        }
        else if (child.m_type == KB::s_imageType)
        {
            UIImage *const image = m_imageSample ? static_cast<UIImage *>(m_imageSample->DuplicateObject()) : nullptr;
            if (!image)
                continue;
            image->SetVisible(true);
            image->SetSourceResource(UIUnicode::narrowToWide(static_cast<const KB::ImageKBNode &>(child).m_path));
            if (image->GetCanvas())
                image->AutoSetCanvasRect();                          // the original calls it for a missing image as well
            UIRect rect(0, 0, 0, 0);
            image->GetSourceRect(rect);                              // the source rectangle when there is one
            image->SetRect(rect);                                    // vtable +0x74
            if (m_entryComposite)
                m_entryComposite->AddChild(image);
            image->Center();
        }
        else if (child.m_type == KB::s_commandButtonType || child.m_type == KB::s_linkButtonType || child.m_type == KB::s_scriptMessageButtonType)
        {
            // the three kinds of button differ in the property they carry and the list they go to
            std::string label;
            std::string payload;
            const UILowerString *property = nullptr;
            std::vector<UIButton *> *list = nullptr;
            if (child.m_type == KB::s_commandButtonType)
            {
                const KB::CommandButtonKBNode &button = static_cast<const KB::CommandButtonKBNode &>(child);
                label = button.m_string;
                payload = button.m_command;
                property = &commandButtonProperty();
                list = &m_commandButtons;
            }
            else if (child.m_type == KB::s_linkButtonType)
            {
                const KB::LinkButtonKBNode &button = static_cast<const KB::LinkButtonKBNode &>(child);
                label = button.m_string;
                payload = button.m_link;
                property = &linkButtonProperty();
                list = &m_linkButtons;
            }
            else
            {
                const KB::ScriptMessageButtonKBNode &button = static_cast<const KB::ScriptMessageButtonKBNode &>(child);
                label = button.m_string;
                payload = button.m_messageName;
                property = &scriptButtonProperty();
                list = &m_scriptButtons;
            }
            UIButton *const button = m_buttonSample ? static_cast<UIButton *>(m_buttonSample->DuplicateObject()) : nullptr;
            if (!button)
                continue;
            button->SetVisible(true);
            button->AddCallback(static_cast<UIEventCallback *>(this));
            button->SetText(UIUnicode::narrowToWide(label));
            button->SetPropertyNarrow(*property, payload);
            if (m_entryComposite)
                m_entryComposite->AddChild(button);
            if (list)
                list->push_back(button);                             // null buttons are not added
            button->Center();
        }
    }

    if (m_entryComposite)
    {
        m_entryComposite->Link();                                    // vtable +0x68
        m_entryComposite->Pack();                                    // vtable +0xec
        m_entryComposite->ScrollToPoint(UIPoint(0, 0));
    }

    // the page's row in the tree is selected (without this window reacting to the selection)
    const std::map<std::string, UIDataSourceContainer *>::const_iterator found = m_nodeMap.find(page.m_name);
    if (found != m_nodeMap.end() && found->second)
    {
        if (m_tree)
        {
            int row = -1;
            void *const rowNode = m_tree->findRowNode(found->second, row);
            if (rowNode && row >= 0)
            {
                s_ignoreTreeSelection = true;
                m_tree->expandToNode(rowNode);
                m_tree->selectRow(row);
                m_tree->scrollToRow(row);
                s_ignoreTreeSelection = false;
            }
        }
        if (m_buttonBack)
            m_buttonBack->SetEnabled(!m_backHistory.empty());
        if (m_buttonNext)
            m_buttonNext->SetEnabled(!m_forwardHistory.empty());
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHolocron::OnGenericSelectionChanged(UIWidget *context)
{
    if (!m_tree || !context || context != m_treeTopics || s_ignoreTreeSelection || !m_tree->getContainer())
        return;
    int row = m_tree->getSelectedRow();
    if (row == -1)
        row = 0;
    const UIDataSourceBase *const node = m_tree->getNodeAtRow(row);
    if (!node)
        return;
    showPage(node->GetName(), false, true);
}

void SwgCuiHolocron::performReportPlayer()
{
    if (!ServiceUiUtil::checkCanReportHarassment())                  // the info boxes
        return;
    SwgCuiServiceHost::get().performAction("harassmentMessage", Unicode::String());
}

void SwgCuiHolocron::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonBack)
    {
        if (m_backHistory.empty())
            return;
        const std::string name = m_backHistory.back();
        m_backHistory.pop_back();
        if (name != m_currentPage)
        {
            pushForwardHistory(m_currentPage);
            showPage(name, true, false);
        }
        return;
    }
    if (context == m_buttonNext)
    {
        if (m_forwardHistory.empty())
            return;
        const std::string name = m_forwardHistory.back();
        m_forwardHistory.pop_back();
        if (name != m_currentPage)
        {
            pushBackHistory(m_currentPage);
            showPage(name, true, true);
        }
        return;
    }
    if (context == m_buttonReload)
    {
        CuiKnowledgeBaseManager::reloadData();
        populateTree(CuiKnowledgeBaseManager::getRoot());
        return;
    }
    if (context == m_buttonServices)
    {
        SwgCuiServiceHost::get().performAction("service", Unicode::String());
        return;
    }
    if (context == m_buttonBug)
    {
        SwgCuiServiceHost::get().performAction("bugReport", Unicode::String());
        return;
    }
    if (context == m_buttonReportPlayer)
    {
        performReportPlayer();
        return;
    }

    for (std::vector<UIButton *>::const_iterator it = m_commandButtons.begin(); it != m_commandButtons.end(); ++it)
    {
        if (context != *it)
            continue;
        if (!*it)
            return;
        UIString command;
        (*it)->GetProperty(commandButtonProperty(), command);        // vtable +0x34
        SwgCuiServiceHost::get().executeCommandByString(UIUnicode::wideToNarrow(command), true);
        return;
    }
    for (std::vector<UIButton *>::const_iterator it = m_linkButtons.begin(); it != m_linkButtons.end(); ++it)
    {
        if (context != *it)
            continue;
        if (!*it)
            return;
        UIString link;
        (*it)->GetProperty(linkButtonProperty(), link);
        showPage(UIUnicode::wideToNarrow(link), false, true);
        return;
    }
    for (std::vector<UIButton *>::const_iterator it = m_scriptButtons.begin(); it != m_scriptButtons.end(); ++it)
    {
        if (context != *it)
            continue;
        if (!*it)
            return;
        UIString message;
        (*it)->GetProperty(scriptButtonProperty(), message);
        SwgCuiServiceHost::get().enqueueCommand(cs_executeKnowledgeBaseMessage, NetworkId::cms_invalid, message);
        return;
    }
}
