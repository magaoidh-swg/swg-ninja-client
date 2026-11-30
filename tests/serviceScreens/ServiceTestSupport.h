// ServiceTestSupport.h -- TEST-ONLY helpers of the help screen tests: the page loader that knows the widgets of the help pages (the tree view is a stand-in: the code base has no
// UITreeView), the recording SwgCuiServiceHost, a stand-in message box, the recording CustomerServiceManager host and the synthetic knowledge base tables.
#ifndef SWG_TESTS_SERVICESCREENS_SUPPORT_H
#define SWG_TESTS_SERVICESCREENS_SUPPORT_H

#include "../customerService/TestSupport.h"

#include "CommunityManager.h"
#include "CuiKnowledgeBaseManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CustomerServiceMessages.h"
#include "TradeMessages.h"
#include "CuiStringVariablesData.h"
#include "CustomerServiceManager.h"
#include "GameNetworkMessage.h"
#include "MiscServerClientMessages.h"
#include "NetworkId.h"
#include "ServiceHost.h"
#include "UIButton.h"
#include "UIComboBox.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIFontCharacter.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UITable.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"

#include <map>
#include <string>
#include <vector>

namespace SvcTest
{
    using CsTest::N;
    using CsTest::W;
    inline UIString UW(const char *s) { return UIUnicode::narrowToWide(s); }
    inline std::string UN(const UIString &s) { return UIUnicode::wideToNarrow(s); }
    inline std::string localized(const StringId &id) { return N(id.localize()); }

    // ---------------------------------------------------------------------------------------------------------------------------------------- widgets
    // the tree view: a page that answers IsA for the tree type id; its rows are the descendants of the data source container in depth first order (everything is expanded)
    class FakeTreeWidget : public UIPage
    {
    public:
        FakeTreeWidget() {}
        virtual bool IsA(const UITypeID t) const { return t == TUITreeView || UIPage::IsA(t); }
        virtual const char *GetTypeName() const { return "TreeView"; }
        virtual UIBaseObject *Clone() const { return new FakeTreeWidget; }
        // UITreeView::SelectRow ends by telling its callbacks that the selection changed
        void notifySelection()
        {
            SendCallback(&UIEventCallback::OnGenericSelectionChanged, UILowerString("OnGenericSelectionChanged"));
        }
        virtual ~FakeTreeWidget() {}
    };

    class FakeTree : public SwgCuiServiceTreeView
    {
    public:
        explicit FakeTree(FakeTreeWidget &w) : widget(&w), container(new UIDataSourceContainer), selected(-1), clears(0), sets(0), scrolledTo(-1), expands(0), selects(0)
        {
            container->Attach(nullptr);
        }
        virtual ~FakeTree() {}
        virtual UIWidget *getWidget() { return widget; }
        virtual UIDataSourceContainer *getContainer() { return container; }
        virtual void clear() { ++clears; if (container) container->Clear(); selected = -1; }
        virtual void setContainer(UIDataSourceContainer *c, bool) { ++sets; if (c) container = c; }
        virtual int getSelectedRow() { return selected; }
        virtual UIDataSourceBase *getNodeAtRow(int row)
        {
            std::vector<const UIDataSourceBase *> rows;
            flatten(container, rows);
            return row >= 0 && row < static_cast<int>(rows.size()) ? const_cast<UIDataSourceBase *>(rows[static_cast<size_t>(row)]) : nullptr;
        }
        virtual void *findRowNode(const UIDataSourceBase *data, int &row)
        {
            std::vector<const UIDataSourceBase *> rows;
            flatten(container, rows);
            row = 0;
            for (size_t i = 0; i < rows.size(); ++i)
            {
                if (rows[i] == data)
                {
                    row = static_cast<int>(i);
                    return &token;
                }
            }
            return nullptr;
        }
        virtual void expandToNode(void *) { ++expands; }
        virtual void selectRow(int row) { selected = row; ++selects; widget->notifySelection(); }
        virtual void scrollToRow(int row) { scrolledTo = row; }

        static void flatten(const UIDataSourceContainer *c, std::vector<const UIDataSourceBase *> &rows)
        {
            if (!c)
                return;
            const UIDataSourceContainer::DataSourceBaseList &list = c->GetDataSourceBaseList();
            for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = list.begin(); it != list.end(); ++it)
            {
                rows.push_back(*it);
                if (const UIDataSourceContainer *child = dynamic_cast<const UIDataSourceContainer *>(*it))
                    flatten(child, rows);
            }
        }

        FakeTreeWidget *widget;
        UIDataSourceContainer *container;
        int selected, clears, sets, scrolledTo, expands, selects;
        int token = 0;
    };

    // a text box with a style (the caret code of UITextbox needs one)
    inline UITextboxStyle *sharedTextboxStyle()
    {
        static UITextboxStyle *style = nullptr;
        if (!style)
        {
            UITextStyle *font = new UITextStyle;
            font->SetName("fnt");
            font->SetProperty(UILowerString("Leading"), UW("12"));
            for (int c = 32; c < 127; ++c)
            {
                UIFontCharacter *g = new UIFontCharacter;
                g->SetName("g" + std::to_string(c));
                g->SetProperty(UILowerString("Code"), UW(std::to_string(c).c_str()));
                g->SetProperty(UILowerString("Advance"), UW(std::to_string(5 + (c * 7) % 6).c_str()));
                g->SetProperty(UILowerString("SourceRect"), UW("0,0,5,12"));
                g->Attach(nullptr);
                font->AddChild(g);
            }
            font->Attach(nullptr);
            style = new UITextboxStyle;
            style->SetName("tbs");
            style->SetTextStyle(0, font);
        }
        return style;
    }
    class StyledTextbox : public UITextbox
    {
    public:
        StyledTextbox() { SetStyle(sharedTextboxStyle()); SetSize(UISize(200, 20)); }
        virtual UIBaseObject *Clone() const { return new StyledTextbox; }
        virtual ~StyledTextbox() {}
    };

    class ServiceLoader : public UILoader
    {
    public:
        ServiceLoader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Text", &m_text);
            AddToken("Image", &m_image);
            AddToken("Composite", &m_composite);
            AddToken("Table", &m_table);
            AddToken("Textbox", &m_textbox);
            AddToken("TabbedPane", &m_tabs);
            AddToken("ComboBox", &m_combo);
            AddToken("TreeView", &m_tree);
            AddToken("DataSource", &m_dataSource);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<StyledTextbox> m_textbox;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIComboBox> m_combo;
        UIStandardLoader<FakeTreeWidget> m_tree;
        UIStandardLoader<UIDataSource> m_dataSource;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        ServiceLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        if (root)
            root->Link();                                                    // the link properties (the data source of a tabbed pane)
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------- message boxes
    // a box that never needs the "/MsgBox" page: its main page is a plain visible page and its buttons carry the BUTTON_TYPE property of the real boxes
    class FakeBox : public CuiMessageBox
    {
    public:
        FakeBox() : CuiMessageBox(true, nullptr), page(new UIPage), yes(new UIButton), ok(new UIButton), no(new UIButton)
        {
            page->Attach(nullptr);
            page->SetVisible(true);
            setWidgets(page, nullptr, nullptr);
            yes->SetPropertyNarrow(UILowerString("BUTTON_TYPE"), "4");       // GBT_Yes
            ok->SetPropertyNarrow(UILowerString("BUTTON_TYPE"), "1");        // GBT_Ok
            no->SetPropertyNarrow(UILowerString("BUTTON_TYPE"), "3");        // GBT_No
            yes->Attach(nullptr);
            ok->Attach(nullptr);
            no->Attach(nullptr);
            addButtonWidget(yes);
            addButtonWidget(ok);
            addButtonWidget(no);
        }
        virtual ~FakeBox() {}
        UIPage *page;
        UIButton *yes, *ok, *no;
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------- the recording hosts
    struct Sent
    {
        std::string name;
        std::string a, b;     // GetArticleMessage: article id, language;  SearchKnowledgeBaseMessage: search text, language
        bool reliable;
    };

    struct RecHost : public SwgCuiServiceHost
    {
        RecHost() : playerKnown(true), now(1000), box(nullptr), yesNoBox(nullptr) { config["SwgClientUserInterface/SwgCuiService|knownIssuesArticle"] = "11092"; }
        std::vector<std::string> actions;
        std::vector<std::pair<std::string, bool> > commands;
        std::vector<std::pair<std::string, std::string> > queued;       // enqueueCommand: name, params
        std::vector<Sent> sent;
        std::vector<std::string> chat;
        std::vector<std::string> infoBoxes, yesNoBoxes, processedLog;
        std::map<std::string, std::string> config;
        bool playerKnown;
        std::string playerName = "Test Player";
        long now;
        FakeBox *box, *yesNoBox;
        FakeTree *tree = nullptr;
        bool noTree = false;
        NetworkId lastTarget;

        virtual void performAction(const std::string &action, const Unicode::String &) { actions.push_back(action); }
        virtual bool executeCommandByString(const std::string &command, bool convertPlus) { commands.push_back(std::make_pair(command, convertPlus)); return true; }
        virtual bool getPlayerName(Unicode::String &name) { if (!playerKnown) return false; name = W(playerName.c_str()); return true; }
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable)
        {
            Sent s;
            s.name = message.getCmdName();
            s.reliable = reliable;
            if (const GetArticleMessage *const g = dynamic_cast<const GetArticleMessage *>(&message))
            {
                s.a = g->getArticleId();
                s.b = g->getLanguage();
            }
            else if (const SearchKnowledgeBaseMessage *const q = dynamic_cast<const SearchKnowledgeBaseMessage *>(&message))
            {
                s.a = N(q->getSearchText());
                s.b = q->getLanguage();
            }
            sent.push_back(s);
        }
        virtual void sendPrelocalizedChat(const Unicode::String &text) { chat.push_back(N(text)); }
        virtual Unicode::String process(const StringId &id, const CuiStringVariablesData &v)
        {
            const std::string text = "<" + id.getText() + " " + std::to_string(v.digit_i) + " " + N(v.targetName) + ">";
            processedLog.push_back(text);
            return W(text.c_str());
        }
        virtual long getSystemSeconds() { return now; }
        virtual std::string getConfigString(const char *section, const char *key, const char *defaultValue)
        {
            const std::map<std::string, std::string>::const_iterator it = config.find(std::string(section) + "|" + key);
            return it != config.end() ? it->second : std::string(defaultValue);
        }
        virtual CuiMessageBox *createInfoBox(const Unicode::String &text) { infoBoxes.push_back(N(text)); return box; }
        virtual CuiMessageBox *createYesNoBox(const Unicode::String &text) { yesNoBoxes.push_back(N(text)); return yesNoBox; }
        virtual void enqueueCommand(const std::string &commandName, const NetworkId &target, const Unicode::String &params)
        {
            queued.push_back(std::make_pair(commandName, N(params)));
            lastTarget = target;
        }
        virtual SwgCuiServiceTreeView *createTreeView(UIBaseObject &widget)
        {
            FakeTreeWidget *const w = dynamic_cast<FakeTreeWidget *>(&widget);
            if (noTree || !w)
                return nullptr;
            tree = new FakeTree(*w);
            return tree;
        }
    };

    // the customer service manager's host: the recording host of the customer service tests (tests/customerService), with the messages described
    struct CsmHost : public CsTest::RecordingHost
    {
        std::vector<std::string> described;
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override
        {
            CsTest::RecordingHost::sendNetworkMessage(message, reliable);
            std::string d = message.getCmdName();
            if (const CreateTicketMessage *const c = dynamic_cast<const CreateTicketMessage *>(&message))
                d = "Create:" + c->getCharacterName() + "," + std::to_string(c->getCategory()) + "," + std::to_string(c->getSubCategory()) + "," + N(Unicode::String(c->getDetails().begin(), c->getDetails().end())) +
                    "," + N(Unicode::String(c->getHarassingPlayerName().begin(), c->getHarassingPlayerName().end()));
            else if (const AppendCommentMessage *const a = dynamic_cast<const AppendCommentMessage *>(&message))
                d = "Append:" + std::to_string(a->getTicketId()) + "," + a->getCharacterName() + "," + N(Unicode::String(a->getComment().begin(), a->getComment().end()));
            else if (const GetCommentsMessage *const g = dynamic_cast<const GetCommentsMessage *>(&message))
                d = "Comments:" + std::to_string(g->getTicketId());
            else if (const CancelTicketMessage *const x = dynamic_cast<const CancelTicketMessage *>(&message))
                d = "Cancel:" + std::to_string(x->getTicketId());
            described.push_back(d);
        }
    };

    // the community manager's host (the name verification of the harassment report)
    struct CmHost : public CommunityManager::Host
    {
        CmHost() : playerId(77) {}
        std::vector<std::string> sent;
        int64_t playerId;
        bool getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &) override { return false; }
        bool playerIsLastPlayer() override { return false; }
        void enqueueCommand(uint32_t, const NetworkId &, const Unicode::String &) override {}
        bool getPlayerId(NetworkId &id) override { id = NetworkId(playerId); return true; }
        void sendNetworkMessage(const GameNetworkMessage &message, bool) override
        {
            std::string d = message.getCmdName();
            if (const VerifyPlayerNameMessage *const v = dynamic_cast<const VerifyPlayerNameMessage *>(&message))
                d += ":" + N(Unicode::String(v->getPlayerName().begin(), v->getPlayerName().end()));
            sent.push_back(d);
        }
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------- the knowledge base tables
    using CsTest::Row;
    inline CsTest::MapProvider &provider() { static CsTest::MapProvider p; return p; }
    inline void putFileList(const std::vector<std::string> &files)
    {
        std::vector<std::vector<std::string> > rows;
        for (size_t i = 0; i < files.size(); ++i)
            rows.push_back(std::vector<std::string>(1, files[i]));
        provider().files["datatables/knowledgebase/filelist.iff"] = CsTest::stringTable(std::vector<std::string>(1, "file"), rows);
    }
    inline void putTable(const std::string &name, const std::vector<Row> &rows) { provider().files["datatables/knowledgebase/" + name] = CsTest::stringTable(CsTest::kbColumns(), rows); }
    inline void reinstallKnowledgeBase()
    {
        if (CuiKnowledgeBaseManager::isInstalled())
            CuiKnowledgeBaseManager::remove();
        CuiKnowledgeBaseManager::install();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------- customer service data
    // a service category with one service sub category (CustomerServiceManager::requestTicketCategoriesResponse drops the categories without sub categories of the wanted kind)
    inline CustomerServiceCategory category(const char *name, unsigned int id, bool bug = false, bool service = true)
    {
        CustomerServiceCategory c(W(name), id, bug, service);
        c.m_subCategories.push_back(CustomerServiceCategory(W("sub"), id * 10, bug, service));
        return c;
    }
    inline NetCsTicket ticket(unsigned int id, unsigned int cat, unsigned int sub, const char *character, const char *details, bool read, bool closed, int64_t date = 0)
    {
        NetCsTicket t;
        t.categoryId = cat;
        t.subCategoryId = sub;
        t.characterName = character;
        t.details = std::u16string(W(details));
        t.language = "en";
        t.ticketId = id;
        t.modifiedDate = date;
        t.read = read ? 1 : 0;
        t.closed = closed ? 1 : 0;
        return t;
    }
    inline void setCategories(const std::vector<CustomerServiceCategory> &categories) { CustomerServiceManager::requestTicketCategoriesResponse(categories); }
    inline void setTickets(const std::vector<NetCsTicket> &tickets)
    {
        const GetTicketsResponseMessage message(0, static_cast<uint32_t>(tickets.size()), tickets);
        CustomerServiceManager::requestTicketsResponse(true, message);
    }
    inline void setComments(const std::vector<NetCsComment> &comments) { CustomerServiceManager::requestTicketCommentsResponse(true, comments); }

    // lets the mediator garbage collection run the destructor (CuiMediator::release only marks the mediator)
    inline void closeWindow(CuiMediator *m)
    {
        m->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }
}

#endif
