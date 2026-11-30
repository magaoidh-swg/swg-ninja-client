// w9_18_service_unit_test.cpp -- the knowledge base manager, the customer service listener and the category archive on synthetic data.  Every expectation is derived by hand
// and not by running the code under test.
#include "TestSupport.h"

#include "CuiKnowledgeBaseManager.h"
#include "CuiStringIdsCustomerService.h"
#include "CustomerServiceCategoryArchive.h"
#include "Fatal.h"

#include <algorithm>
#include <cstdio>
#include <functional>

using namespace CsTest;
typedef CuiKnowledgeBaseManager KB;
typedef CuiCSManagerListener::Messages Msgs;

namespace
{
    // ---- the knowledge base ---------------------------------------------------------------------------------------------------------------------------------
    MapProvider g_provider;

    void putFileList(const std::vector<std::string> &names)
    {
        std::vector<Row> rows;
        for (size_t i = 0; i < names.size(); ++i)
            rows.push_back(Row(1, names[i]));
        g_provider.files["datatables/knowledgebase/filelist.iff"] = stringTable(std::vector<std::string>(1, "file"), rows);
    }
    void putTable(const std::string &name, const std::vector<Row> &rows) { g_provider.files["datatables/knowledgebase/" + name] = stringTable(kbColumns(), rows); }

    void resetKnowledgeBase()
    {
        if (KB::isInstalled())
            KB::remove();
        // the tables DataTableManager keeps open belong to the previous scenario
        std::vector<std::string> open = DataTableManager::getOpenTableNames();
        for (size_t i = 0; i < open.size(); ++i)
            DataTableManager::close(open[i]);
        g_provider.files.clear();
    }

    const KB::BaseKBNode *child(const KB::BaseKBNode *parent, const char *name)
    {
        for (size_t i = 0; i < parent->m_children.size(); ++i)
            if (parent->m_children[i]->m_name == name)
                return parent->m_children[i];
        return nullptr;
    }

    size_t countNodes(const KB::BaseKBNode *node)
    {
        size_t n = 1;
        for (size_t i = 0; i < node->m_children.size(); ++i)
            n += countNodes(node->m_children[i]);
        return n;
    }

    bool g_fatalProviderValue = false;
    bool fatalProvider() { return g_fatalProviderValue; }

    void testKnowledgeBaseTree()
    {
        std::printf("-- knowledge base: install, the node kinds, the dotted names\n");
        resetKnowledgeBase();
        putFileList(std::vector<std::string>(1, "a.iff"));
        std::vector<Row> rows;
        rows.push_back({ "", "intro", "Page", "@kb:intro", "" });
        rows.push_back({ "intro", "text1", "String", "@kb:t1", "" });
        rows.push_back({ "intro", "pic", "Image", "ui_icon_foo", "" });
        rows.push_back({ "intro", "btnCmd", "CommandButton", "Label", "someCommand" });
        rows.push_back({ "intro", "btnLink", "LinkButton", "Link label", "http://example.invalid/x" });
        rows.push_back({ "intro", "btnMsg", "ScriptMessageButton", "Msg label", "scriptMessage" });
        rows.push_back({ "intro", "sub", "Page", "@kb:sub", "" });
        rows.push_back({ "intro.sub", "leaf", "String", "@kb:leaf", "" });
        rows.push_back({ "Root", "other", "Page", "@kb:other", "" });
        putTable("a.iff", rows);

        KB::setFatalOnBadEntryProvider(&fatalProvider);
        g_fatalProviderValue = true;
        KB::install();
        CS_CHECK(KB::isInstalled(), "installed");
        CS_CHECK(KB::getFatalOnBadEntry(), "install reads the fatalOnBadKnowledgeBaseEntry option");
        CS_CHECK(KB::areTablesLoaded(), "the tables are marked loaded");

        const KB::BaseKBNode *const root = KB::getRoot();
        CS_CHECK(root != nullptr && root->m_name == "Root" && root->m_parent == nullptr && root->m_type == "Page", "the root node: Page named Root without a parent");
        CS_CHECK(root && root->m_children.size() == 2, "two children below the root (intro, other)");
        CS_CHECK(KB::findNode("Root") == root, "findNode(Root)");
        CS_CHECK(KB::findNode("") == nullptr, "an empty name finds nothing");
        CS_CHECK(KB::findNode("nothing") == nullptr, "an unknown name finds nothing");
        CS_CHECK(KB::getNameMapSize() == 10, "the name map holds the root and nine nodes");
        CS_CHECK(root && countNodes(root) == 10, "ten nodes");

        const KB::BaseKBNode *const intro = KB::findNode("intro");
        CS_CHECK(intro != nullptr && intro->m_type == "Page" && intro->m_parent == root && intro->m_children.size() == 6, "intro: a page below the root with six children");
        const KB::PageKBNode *const introPage = dynamic_cast<const KB::PageKBNode *>(intro);
        CS_CHECK(introPage && introPage->m_string.getTable() == "kb" && introPage->m_string.getText() == "intro", "the page keeps StringId(@kb:intro)");

        const KB::StringKBNode *const text1 = dynamic_cast<const KB::StringKBNode *>(KB::findNode("intro.text1"));
        CS_CHECK(text1 && text1->m_type == "String" && text1->m_string.getText() == "t1" && text1->m_parent == intro, "intro.text1: a string node");
        const KB::ImageKBNode *const pic = dynamic_cast<const KB::ImageKBNode *>(KB::findNode("intro.pic"));
        CS_CHECK(pic && pic->m_type == "Image" && pic->m_path == "ui_icon_foo", "intro.pic: an image node");
        const KB::CommandButtonKBNode *const cmd = dynamic_cast<const KB::CommandButtonKBNode *>(KB::findNode("intro.btnCmd"));
        CS_CHECK(cmd && cmd->m_type == "CommandButton" && cmd->m_string == "Label" && cmd->m_command == "someCommand", "intro.btnCmd: a command button");
        const KB::LinkButtonKBNode *const link = dynamic_cast<const KB::LinkButtonKBNode *>(KB::findNode("intro.btnLink"));
        CS_CHECK(link && link->m_type == "LinkButton" && link->m_string == "Link label" && link->m_link == "http://example.invalid/x", "intro.btnLink: a link button");
        const KB::ScriptMessageButtonKBNode *const msg = dynamic_cast<const KB::ScriptMessageButtonKBNode *>(KB::findNode("intro.btnMsg"));
        CS_CHECK(msg && msg->m_type == "ScriptMessageButton" && msg->m_string == "Msg label" && msg->m_messageName == "scriptMessage", "intro.btnMsg: a script message button");

        const KB::BaseKBNode *const sub = KB::findNode("intro.sub");
        const KB::BaseKBNode *const leaf = KB::findNode("intro.sub.leaf");
        CS_CHECK(sub && leaf && leaf->m_parent == sub && sub->m_parent == intro && child(sub, "intro.sub.leaf") == leaf, "a name below a page with a dotted name");
        const KB::BaseKBNode *const other = KB::findNode("other");
        CS_CHECK(other && other->m_parent == root, "a parent column of Root is the root: the full name has no prefix");
        CS_CHECK(child(root, "intro") == intro && child(root, "other") == other, "the children are in row order");
        CS_CHECK(root && root->m_children[0] == intro && root->m_children[1] == other, "child order");

        KB::remove();
        CS_CHECK(!KB::isInstalled() && KB::getRoot() == nullptr, "remove: not installed, no root");
        KB::setFatalOnBadEntryProvider(nullptr);
    }

    void testKnowledgeBaseStopRules()
    {
        std::printf("-- knowledge base: the row that ends a table\n");
        struct Scenario
        {
            const char *name;
            std::vector<Row> rows;
            size_t expectedChildren;   // below the root
        };
        std::vector<Scenario> scenarios;
        scenarios.push_back({ "unknown parent", { { "", "a", "Page", "@k:a", "" }, { "ghost", "b", "Page", "@k:b", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "duplicate full name", { { "", "a", "Page", "@k:a", "" }, { "", "a", "String", "@k:a2", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "page without text", { { "", "a", "Page", "@k:a", "" }, { "", "b", "Page", "", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "string without text", { { "", "a", "Page", "@k:a", "" }, { "", "b", "String", "", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "image without a path", { { "", "a", "Page", "@k:a", "" }, { "", "b", "Image", "", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "command button without a command", { { "", "a", "Page", "@k:a", "" }, { "", "b", "CommandButton", "text", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "command button without text", { { "", "a", "Page", "@k:a", "" }, { "", "b", "CommandButton", "", "cmd" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "link button without a link", { { "", "a", "Page", "@k:a", "" }, { "", "b", "LinkButton", "text", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "link button without text", { { "", "a", "Page", "@k:a", "" }, { "", "b", "LinkButton", "", "http://x" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "script message button without a message", { { "", "a", "Page", "@k:a", "" }, { "", "b", "ScriptMessageButton", "text", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "script message button without text", { { "", "a", "Page", "@k:a", "" }, { "", "b", "ScriptMessageButton", "", "m" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "unknown type", { { "", "a", "Page", "@k:a", "" }, { "", "b", "Banner", "@k:b", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "the type is case sensitive", { { "", "a", "Page", "@k:a", "" }, { "", "b", "page", "@k:b", "" }, { "", "c", "Page", "@k:c", "" } }, 1 });
        scenarios.push_back({ "all good", { { "", "a", "Page", "@k:a", "" }, { "", "b", "String", "@k:b", "" }, { "", "c", "Page", "@k:c", "" } }, 3 });
        scenarios.push_back({ "a data2 text is not needed for a page", { { "", "a", "Page", "@k:a", "ignored" }, { "", "b", "Image", "p", "ignored" } }, 2 });
        scenarios.push_back({ "the second duplicate stops after the first node of a child name", { { "", "a", "Page", "@k:a", "" }, { "a", "x", "String", "@k:x", "" }, { "a", "x", "String", "@k:y", "" }, { "a", "z", "String", "@k:z", "" } }, 1 });

        for (size_t s = 0; s < scenarios.size(); ++s)
        {
            resetKnowledgeBase();
            putFileList(std::vector<std::string>(1, "t.iff"));
            putTable("t.iff", scenarios[s].rows);
            KB::install();
            CS_CHECK(KB::getRoot() && KB::getRoot()->m_children.size() == scenarios[s].expectedChildren, scenarios[s].name);
            if (std::string(scenarios[s].name) == "the second duplicate stops after the first node of a child name")
            {
                CS_CHECK(KB::findNode("a.x") != nullptr && KB::findNode("a.z") == nullptr, "a.x exists, a.z (after the duplicate) is not loaded");
                CS_CHECK(KB::findNode("a") && KB::findNode("a")->m_children.size() == 1, "a has just a.x");
            }
        }

        // a bad row ends ITS table only
        resetKnowledgeBase();
        putFileList({ "one.iff", "two.iff" });
        putTable("one.iff", { { "", "a", "Page", "@k:a", "" }, { "", "bad", "Nonsense", "x", "" }, { "", "lost", "Page", "@k:lost", "" } });
        putTable("two.iff", { { "a", "b", "String", "@k:b", "" } });
        KB::install();
        CS_CHECK(KB::findNode("a") && KB::findNode("a.b") && !KB::findNode("lost") && !KB::findNode("bad"), "the second table loads after a bad row of the first");

        // a table named by the list that does not exist is skipped silently
        resetKnowledgeBase();
        putFileList({ "missing.iff", "ok.iff" });
        putTable("ok.iff", { { "", "x", "Page", "@k:x", "" } });
        KB::install();
        CS_CHECK(KB::findNode("x") != nullptr, "a missing table is skipped, the next one loads");

        // no file list at all: just the root, and the tables count as loaded
        resetKnowledgeBase();
        KB::install();
        CS_CHECK(KB::isInstalled() && KB::getRoot() && KB::getRoot()->m_children.empty() && KB::getNameMapSize() == 1 && KB::areTablesLoaded(), "no file list: just the root");

        // empty names: the full name "" finds nothing, so the rows are never duplicates; the map keeps the first
        resetKnowledgeBase();
        putFileList(std::vector<std::string>(1, "e.iff"));
        putTable("e.iff", { { "", "", "Page", "@k:one", "" }, { "", "", "Page", "@k:two", "" }, { "", "n", "Page", "@k:n", "" } });
        KB::install();
        CS_CHECK(KB::getRoot() && KB::getRoot()->m_children.size() == 3, "two nodes with the empty name and one more");
        CS_CHECK(KB::getNameMapSize() == 3, "the name map holds Root, the first empty name and n");
        KB::remove();
    }

    void testKnowledgeBaseReload()
    {
        std::printf("-- knowledge base: reloadData, remove, install again\n");
        resetKnowledgeBase();
        putFileList(std::vector<std::string>(1, "r.iff"));
        putTable("r.iff", { { "", "first", "Page", "@k:first", "" } });
        KB::install();
        CS_CHECK(KB::findNode("first") != nullptr, "first");

        // the table changes on disk; reloadData reads it again (DataTableManager::reload for the list and every file, because the tables were loaded once)
        putTable("r.iff", { { "", "second", "Page", "@k:second", "" }, { "second", "child", "String", "@k:c", "" } });
        KB::reloadData();
        CS_CHECK(KB::findNode("first") == nullptr && KB::findNode("second") != nullptr && KB::findNode("second.child") != nullptr, "reloadData builds the new tree");
        CS_CHECK(KB::getRoot() && KB::getRoot()->m_children.size() == 1 && KB::getNameMapSize() == 3, "one child below the root, three names");

        // the list changes too
        putFileList({ "r.iff", "s.iff" });
        putTable("s.iff", { { "second", "more", "Page", "@k:more", "" } });
        KB::reloadData();
        CS_CHECK(KB::findNode("second.more") != nullptr, "a table added to the list is read by the next reload");

        KB::remove();
        CS_CHECK(KB::getRoot() == nullptr && !KB::isInstalled(), "removed");
        KB::install();
        CS_CHECK(KB::getRoot() && KB::findNode("second.more") != nullptr && KB::getNameMapSize() == 4, "installed again: the tree is read again");
        KB::remove();
    }

    // ---- the category archive -----------------------------------------------------------------------------------------------------------------------------------
    CustomerServiceCategory makeCategory(const char *name, uint32_t id, bool bug, bool service)
    {
        return CustomerServiceCategory(W(name), id, bug, service);
    }

    void testCategoryArchive()
    {
        std::printf("-- category archive\n");
        // hand built bytes: u32 count, then per category: u32 length + UTF-16 name, u32 id, u32 sub count + subs, u8 bug, u8 service
        std::vector<uint8_t> bytes;
        auto u32 = [&bytes](uint32_t v) { for (int i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>(v >> (8 * i))); };
        auto text = [&bytes, &u32](const char *s) { const std::string str(s); u32(static_cast<uint32_t>(str.size())); for (size_t i = 0; i < str.size(); ++i) { bytes.push_back(static_cast<uint8_t>(str[i])); bytes.push_back(0); } };
        u32(2);                                  // two categories
        text("Hi"); u32(7); u32(1);              //   "Hi", id 7, one sub category
        text("Sub"); u32(70); u32(0); bytes.push_back(1); bytes.push_back(0);   //     "Sub", id 70, bug only
        bytes.push_back(0); bytes.push_back(1);  //   "Hi": service only
        text(""); u32(8); u32(0); bytes.push_back(1); bytes.push_back(1);       // "", id 8, bug and service
        std::vector<CustomerServiceCategory> list;
        CS_CHECK(CustomerServiceCategoryArchive::decodeList(bytes, list), "the hand built bytes decode");
        CS_CHECK(list.size() == 2, "two categories");
        if (list.size() == 2)
        {
            CS_CHECK(list[0].m_categoryName == W("Hi") && list[0].m_categoryId == 7 && !list[0].m_isBugType && list[0].m_isServiceType && list[0].m_subCategories.size() == 1, "Hi");
            CS_CHECK(list[0].m_subCategories[0].m_categoryName == W("Sub") && list[0].m_subCategories[0].m_categoryId == 70 && list[0].m_subCategories[0].m_isBugType &&
                         !list[0].m_subCategories[0].m_isServiceType,
                     "Sub");
            CS_CHECK(list[1].m_categoryName.empty() && list[1].m_categoryId == 8 && list[1].m_isBugType && list[1].m_isServiceType && list[1].m_subCategories.empty(), "the empty name");
        }

        // the writer produces the same bytes
        Archive::ByteStream out;
        CustomerServiceCategoryArchive::putList(out, list);
        CS_CHECK(std::vector<uint8_t>(out.getBuffer(), out.getBuffer() + out.getSize()) == bytes, "putList writes the bytes back");

        // a truncated stream and an absurd count are rejected (a read beyond the end throws)
        std::vector<CustomerServiceCategory> bad;
        std::vector<uint8_t> cut(bytes.begin(), bytes.end() - 1);
        CS_CHECK(!CustomerServiceCategoryArchive::decodeList(cut, bad), "truncated");
        // trailing bytes are ignored: the message unpack reads its variables and never checks what is left
        std::vector<uint8_t> extra(bytes);
        extra.push_back(0);
        std::vector<CustomerServiceCategory> withExtra;
        CS_CHECK(CustomerServiceCategoryArchive::decodeList(extra, withExtra) && withExtra.size() == 2 && withExtra[0].m_categoryName == W("Hi") &&
                     withExtra[1].m_categoryId == 8,
                 "a trailing byte is ignored (the list decodes as without it)");
        // the sub category count is signed (the original tests it with test eax,eax / jle): 0x80000000 reads no sub category, the two flags follow at once
        {
            bytes.clear();
            u32(1);                                                               // one category
            text("N"); u32(5); u32(0x80000000u); bytes.push_back(1); bytes.push_back(0);
            std::vector<CustomerServiceCategory> negative;
            CS_CHECK(CustomerServiceCategoryArchive::decodeList(bytes, negative) && negative.size() == 1 && negative[0].m_subCategories.empty() &&
                         negative[0].m_categoryId == 5 && negative[0].m_isBugType && !negative[0].m_isServiceType,
                     "a negative sub category count reads no sub category");
        }
        std::vector<uint8_t> huge;
        for (int i = 0; i < 4; ++i)
            huge.push_back(0xff);
        CS_CHECK(!CustomerServiceCategoryArchive::decodeList(huge, bad), "a count that the stream cannot hold");
        CS_CHECK(!CustomerServiceCategoryArchive::decodeList(std::vector<uint8_t>(), bad), "empty");
        std::vector<uint8_t> none(4, 0);
        CS_CHECK(CustomerServiceCategoryArchive::decodeList(none, bad) && bad.empty(), "a list of zero categories");
    }

    // ---- the listener ----------------------------------------------------------------------------------------------------------------------------------------------
    struct Sink
    {
        MessageDispatch::Callback callback;
        std::vector<bool> connect;
        std::vector<std::pair<bool, unsigned int> > created;
        std::vector<std::vector<CustomerServiceCategory> > categories;
        std::vector<std::pair<bool, std::vector<NetCsSearchResult> > > searches;
        std::vector<std::pair<bool, Unicode::String> > articles;
        Sink()
        {
            callback.connect(*this, &Sink::onConnect, static_cast<Msgs::ConnectPlayerResponse *>(nullptr));
            callback.connect(*this, &Sink::onCreated, static_cast<Msgs::CreateTicketResponse *>(nullptr));
            callback.connect(*this, &Sink::onCategories, static_cast<Msgs::RequestCategoriesResponse *>(nullptr));
            callback.connect(*this, &Sink::onSearch, static_cast<Msgs::SearchKnowledgeBaseResponse *>(nullptr));
            callback.connect(*this, &Sink::onArticle, static_cast<Msgs::GetArticleResponse *>(nullptr));
        }
        void onConnect(const bool &b) { connect.push_back(b); }
        void onCreated(const std::pair<bool, unsigned int> &p) { created.push_back(p); }
        void onCategories(const std::vector<CustomerServiceCategory> &c) { categories.push_back(c); }
        void onSearch(const std::pair<bool, std::vector<NetCsSearchResult> > &p) { searches.push_back(p); }
        void onArticle(const std::pair<bool, Unicode::String> &p) { articles.push_back(p); }
        void clear()
        {
            connect.clear();
            created.clear();
            categories.clear();
            searches.clear();
            articles.clear();
        }
    };

    bool chatHas(const RecordingHost &host, const char *needle)
    {
        for (size_t i = 0; i < host.chat.size(); ++i)
            if (N(host.chat[i]).find(needle) != std::string::npos)
                return true;
        return false;
    }
    int sentCount(const RecordingHost &host, const char *name)
    {
        int n = 0;
        for (size_t i = 0; i < host.sent.size(); ++i)
            if (host.sent[i].name == name)
                ++n;
        return n;
    }

    Unicode::String firstChat(const RecordingHost &host) { return host.chat.empty() ? Unicode::String() : host.chat[0]; }

    RequestCategoriesResponseMessage categoriesMessage(int32_t result, const std::vector<CustomerServiceCategory> &list)
    {
        Archive::ByteStream bs;
        CustomerServiceCategoryArchive::putList(bs, list);
        RawTail tail;
        tail.bytes.assign(bs.getBuffer(), bs.getBuffer() + bs.getSize());
        return RequestCategoriesResponseMessage(result, tail);
    }

    void testListener()
    {
        std::printf("-- the listener: every message of the original receiveMessage\n");
        RecordingHost host;
        CustomerServiceManager::setHost(&host);
        CustomerServiceManager::resetForTest();
        CustomerServiceManager::install();
        CuiCSManagerListener::install();
        CS_CHECK(CuiCSManagerListener::isInstalled() && CuiCSManagerListener::getReceiver() != nullptr, "installed");
        MessageDispatch::Receiver *const receiver = CuiCSManagerListener::getReceiver();
        Sink sink;

        // ConnectPlayerResponseMessage: ok = result 0 or 16
        deliver(receiver, ConnectPlayerResponseMessage(0));
        CS_CHECK(sink.connect.size() == 1 && sink.connect[0], "connect result 0: emitted true");
        CS_CHECK(CustomerServiceManager::isConnected(), "connect result 0: the manager is connected");
        CS_CHECK(sentCount(host, "RequestCategoriesMessage") == 1 && sentCount(host, "NewTicketActivityMessage") == 1, "connect: the categories and the ticket activity are requested");
        deliver(receiver, ConnectPlayerResponseMessage(0));
        CS_CHECK(sentCount(host, "RequestCategoriesMessage") == 2 && sentCount(host, "NewTicketActivityMessage") == 1, "a second connect: the categories again (none yet), the activity once");

        CustomerServiceManager::gameStart();
        host.sent.clear();
        sink.clear();
        deliver(receiver, ConnectPlayerResponseMessage(16));
        CS_CHECK(sink.connect.size() == 1 && sink.connect[0] && CustomerServiceManager::isConnected(), "connect result 16 (already registered) counts as connected");
        CustomerServiceManager::gameStart();
        host.sent.clear();
        sink.clear();
        deliver(receiver, ConnectPlayerResponseMessage(7));
        CS_CHECK(sink.connect.size() == 1 && !sink.connect[0] && !CustomerServiceManager::isConnected() && host.sent.empty(), "connect result 7: emitted false, nothing requested");

        // RequestCategoriesResponseMessage: no result check; emit, then the manager sorts the lists
        std::vector<CustomerServiceCategory> categories;
        CustomerServiceCategory zeta = makeCategory("Zeta", 1, false, false);
        zeta.m_subCategories.push_back(makeCategory("b", 11, false, true));
        zeta.m_subCategories.push_back(makeCategory("a", 12, true, true));
        CustomerServiceCategory alpha = makeCategory("Alpha", 2, false, false);
        alpha.m_subCategories.push_back(makeCategory("c", 21, true, false));
        CustomerServiceCategory empty = makeCategory("Empty", 3, false, false);
        categories.push_back(zeta);
        categories.push_back(alpha);
        categories.push_back(empty);
        sink.clear();
        deliver(receiver, categoriesMessage(12345, categories));       // any result code
        CS_CHECK(sink.categories.size() == 1 && sink.categories[0].size() == 3 && sink.categories[0][0].m_categoryName == W("Zeta") && sink.categories[0][0].m_subCategories.size() == 2,
                 "categories: the list is emitted as it came");
        const CustomerServiceManager::TicketCategoryList &service = CustomerServiceManager::getServiceCategoryList();
        const CustomerServiceManager::TicketCategoryList &bug = CustomerServiceManager::getBugCategoryList();
        CS_CHECK(service.size() == 1 && service[0].m_categoryName == W("Zeta") && service[0].m_subCategories.size() == 2 && service[0].m_subCategories[0].m_categoryName == W("a") &&
                     service[0].m_subCategories[1].m_categoryName == W("b"),
                 "the service list: Zeta with its service sub categories sorted by name");
        CS_CHECK(bug.size() == 2 && bug[0].m_categoryName == W("Alpha") && bug[1].m_categoryName == W("Zeta") && bug[1].m_subCategories.size() == 1 && bug[1].m_subCategories[0].m_categoryName == W("a"),
                 "the bug list: Alpha and Zeta (sorted), Zeta with the one bug sub category");
        Unicode::String categoryText;
        CS_CHECK(CustomerServiceManager::getCategoryText(2, categoryText) && categoryText == W("Alpha"), "the manager keeps the category tree (getCategoryText)");

        // an unparsable categories body is dropped
        sink.clear();
        {
            RawTail broken;
            broken.bytes.assign(3, 0xff);
            deliver(receiver, RequestCategoriesResponseMessage(0, broken));
            CS_CHECK(sink.categories.empty(), "a broken category list is dropped");
        }

        // CreateTicketResponseMessage
        sink.clear();
        host.chat.clear();
        host.sent.clear();
        deliver(receiver, CreateTicketResponseMessage(0, 77));
        CS_CHECK(sink.created.size() == 1 && sink.created[0].first && sink.created[0].second == 77, "create ticket result 0: emitted (true, 77)");
        CS_CHECK(sentCount(host, "GetTicketsMessage") == 1 && chatHas(host, "create_ticket_success 77"), "create ticket success: the ticket list is requested, the success text is printed");
        sink.clear();
        host.chat.clear();
        host.sent.clear();
        deliver(receiver, CreateTicketResponseMessage(6, 0));
        CS_CHECK(sink.created.empty() && host.sent.empty(), "result 6 without a ticket id: nothing emitted, nothing sent");
        CS_CHECK(host.chat.size() == 1 && chatHas(host, "ticket_create_failed_ticket_limit_reached"), "result 6 without a ticket id: the ticket limit text");
        sink.clear();
        host.chat.clear();
        deliver(receiver, CreateTicketResponseMessage(6, 5));
        CS_CHECK(sink.created.size() == 1 && !sink.created[0].first && sink.created[0].second == 5, "result 6 with a ticket id: a normal failure");
        CS_CHECK(host.chat.size() == 1 && !chatHas(host, "ticket_create_failed_ticket_limit_reached"), "result 6 with a ticket id: the plain failure text");
        sink.clear();
        host.chat.clear();
        deliver(receiver, CreateTicketResponseMessage(2, 0));
        CS_CHECK(sink.created.size() == 1 && !sink.created[0].first && sink.created[0].second == 0 && host.chat.size() == 1 && !chatHas(host, "limit_reached"), "result 2 without a ticket id: emitted (false, 0)");

        // AppendCommentResponseMessage / CancelTicketResponseMessage
        host.chat.clear();
        host.sent.clear();
        deliver(receiver, AppendCommentResponseMessage(0, 9));
        CS_CHECK(chatHas(host, "comment_add_success 9") && sentCount(host, "GetCommentsMessage") == 1, "append comment result 0: success text, the comments are requested");
        host.chat.clear();
        host.sent.clear();
        deliver(receiver, AppendCommentResponseMessage(8, 9));
        CS_CHECK(chatHas(host, "comment_add_fail 9") && sentCount(host, "GetCommentsMessage") == 0, "append comment result 8: failure text only");
        host.chat.clear();
        host.sent.clear();
        deliver(receiver, CancelTicketResponseMessage(0, 4));
        CS_CHECK(chatHas(host, "cancel_ticket_success 4") && host.sent.empty(), "cancel ticket result 0: success text");
        host.chat.clear();
        host.sent.clear();
        deliver(receiver, CancelTicketResponseMessage(5, 4));
        CS_CHECK(chatHas(host, "cancel_ticket_failure 4") && sentCount(host, "GetTicketsMessage") == 1, "cancel ticket result 5: failure text, the tickets are requested again");

        // GetTicketsResponseMessage
        std::vector<NetCsTicket> tickets(2);
        tickets[0].ticketId = 100;
        tickets[0].read = 1;
        tickets[0].characterName = "alice";
        tickets[1].ticketId = 101;
        tickets[1].read = 0;
        tickets[1].characterName = "alice";
        host.chat.clear();
        deliver(receiver, GetTicketsResponseMessage(0, 2, tickets));
        CS_CHECK(CustomerServiceManager::getTicketList().size() == 2 && CustomerServiceManager::getTicketList()[1].ticketId == 101, "get tickets result 0: the manager keeps the list");
        deliver(receiver, GetTicketsResponseMessage(3, 0, std::vector<NetCsTicket>()));
        CS_CHECK(CustomerServiceManager::getTicketList().size() == 2, "get tickets result 3: the list is kept");

        // GetCommentsResponseMessage
        std::vector<NetCsComment> comments(1);
        comments[0].ticketId = 100;
        comments[0].commentId = 3;
        comments[0].comment = W("hello");
        deliver(receiver, GetCommentsResponseMessage(0, comments));
        CS_CHECK(CustomerServiceManager::getTicketCommentsList().size() == 1 && CustomerServiceManager::getTicketCommentsList()[0].commentId == 3, "get comments result 0: the manager keeps the comments");
        deliver(receiver, GetCommentsResponseMessage(4, std::vector<NetCsComment>()));
        CS_CHECK(CustomerServiceManager::getTicketCommentsList().size() == 1, "get comments result 4: the comments are kept");

        // SearchKnowledgeBaseResponseMessage / GetArticleResponseMessage
        std::vector<NetCsSearchResult> results(2);
        results[0].title = W("First");
        results[0].id = "doc1";
        results[0].matchPercent = 90;
        results[1].title = W("Second");
        results[1].id = "doc2";
        results[1].matchPercent = 40;
        sink.clear();
        deliver(receiver, SearchKnowledgeBaseResponseMessage(0, results));
        CS_CHECK(sink.searches.size() == 1 && sink.searches[0].first && sink.searches[0].second == results, "search result 0: emitted (true, the results)");
        deliver(receiver, SearchKnowledgeBaseResponseMessage(13, results));
        CS_CHECK(sink.searches.size() == 2 && !sink.searches[1].first && sink.searches[1].second == results, "search result 13: emitted (false, the results)");
        deliver(receiver, GetArticleResponseMessage(0, W("the article")));
        CS_CHECK(sink.articles.size() == 1 && sink.articles[0].first && sink.articles[0].second == W("the article"), "article result 0: emitted (true, the text)");
        deliver(receiver, GetArticleResponseMessage(14, Unicode::String()));
        CS_CHECK(sink.articles.size() == 2 && !sink.articles[1].first && sink.articles[1].second.empty(), "article result 14: emitted (false, empty)");

        // NewTicketActivityResponseMessage
        host.sent.clear();
        deliver(receiver, NewTicketActivityResponseMessage(true, 3));
        CS_CHECK(sentCount(host, "GetTicketsMessage") == 1, "new ticket activity with tickets: the tickets are requested");
        host.sent.clear();
        deliver(receiver, NewTicketActivityResponseMessage(false, 0));
        CS_CHECK(host.sent.empty(), "new ticket activity without tickets: nothing");

        // messages the listener does not know, and a body that does not parse
        const size_t emitted = sink.connect.size() + sink.created.size() + sink.categories.size() + sink.searches.size() + sink.articles.size();
        host.sent.clear();
        host.chat.clear();
        deliver(receiver, GetTicketsMessage(0, 10));
        {
            std::vector<uint8_t> shortBody(6, 0);
            deliverBytes(receiver, GameNetworkMessage::calculateType("CreateTicketResponseMessage"), shortBody);
            deliverBytes(receiver, GameNetworkMessage::calculateType("GetTicketsResponseMessage"), shortBody);
        }
        MessageDispatch::MessageBase plain(static_cast<unsigned long>(5));
        MessageDispatch::Emitter emitter;
        receiver->receiveMessage(emitter, plain);
        CS_CHECK(host.sent.empty() && host.chat.empty() && sink.connect.size() + sink.created.size() + sink.categories.size() + sink.searches.size() + sink.articles.size() == emitted,
                 "unknown message types, short bodies and non-game messages do nothing");

        CuiCSManagerListener::remove();
        CS_CHECK(!CuiCSManagerListener::isInstalled(), "removed");
        CustomerServiceManager::remove();
        CustomerServiceManager::setHost(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    installFoundation();
    installLocalization();
    FoundationDebug::setReportSink([](int, const char *) {});
    IffSource::setProvider(&g_provider);

    testKnowledgeBaseTree();
    testKnowledgeBaseStopRules();
    testKnowledgeBaseReload();
    testCategoryArchive();
    testListener();

    resetKnowledgeBase();
    IffSource::setProvider(nullptr);
    std::printf("w9_18_service_unit_test: %d checks, %d failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
