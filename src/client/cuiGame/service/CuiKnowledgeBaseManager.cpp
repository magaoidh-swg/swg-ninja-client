// CuiKnowledgeBaseManager.cpp -- see CuiKnowledgeBaseManager.h.
#include "CuiKnowledgeBaseManager.h"

#include "DataTable.h"
#include "DataTableManager.h"

#include <map>
#include <utility>

namespace
{
    typedef CuiKnowledgeBaseManager::BaseKBNode BaseKBNode;
    typedef std::map<std::string, BaseKBNode *> NamePageMap;

    bool s_installed = false;
    bool s_tablesLoaded = false;
    bool s_fatalOnBadKBEntry = false;
    CuiKnowledgeBaseManager::FatalOnBadEntryProvider s_fatalProvider = nullptr;

    const std::string s_baseDir("datatables/knowledgebase/");
    const std::string s_filenameExt(".iff");
    const std::string s_rootName("Root");
    NamePageMap s_namePageMap;

    // the function-local static of loadTables (guard; initialiser inside)
    const std::string &fileTableName()
    {
        static const std::string s_name("datatables/knowledgebase/filelist.iff");
        return s_name;
    }

    // a column value of a row (DataTable::getStringValue(column, row))
    const std::string &cell(const DataTable &table, int column, int row) { return table.getStringValue(column, row); }
}

CuiKnowledgeBaseManager::PageKBNode *CuiKnowledgeBaseManager::m_kbRoot = nullptr;

// the node type names (initialisers Page, String, Image, CommandButton, LinkButton, ScriptMessageButton)
const std::string CuiKnowledgeBaseManager::s_pageType("Page");
const std::string CuiKnowledgeBaseManager::s_stringType("String");
const std::string CuiKnowledgeBaseManager::s_imageType("Image");
const std::string CuiKnowledgeBaseManager::s_commandButtonType("CommandButton");
const std::string CuiKnowledgeBaseManager::s_linkButtonType("LinkButton");
const std::string CuiKnowledgeBaseManager::s_scriptMessageButtonType("ScriptMessageButton");

// ---- the nodes -----------------------------------------------------------------------------------------------------------------------------------------------------------

CuiKnowledgeBaseManager::BaseKBNode::BaseKBNode(const std::string &type, BaseKBNode *parent, const std::string &name) : m_parent(parent), m_name(name), m_children(), m_type(type) {}

// forgets the family (the children are NOT deleted) and the whole name map
void CuiKnowledgeBaseManager::BaseKBNode::clear()
{
    m_parent = nullptr;
    m_name.clear();
    m_children.clear();
    s_namePageMap.clear();
}

// the scalar deleting destructor ... calls it after the derived body
CuiKnowledgeBaseManager::BaseKBNode::~BaseKBNode()
{
    for (std::vector<BaseKBNode *>::iterator i = m_children.begin(); i != m_children.end(); ++i)
        delete *i;
    m_parent = nullptr;
}

CuiKnowledgeBaseManager::StringKBNode::StringKBNode(BaseKBNode *parent, const std::string &name, const StringId &s) : BaseKBNode(s_stringType, parent, name), m_string(s) {}
CuiKnowledgeBaseManager::PageKBNode::PageKBNode(BaseKBNode *parent, const std::string &name, const StringId &s) : BaseKBNode(s_pageType, parent, name), m_string(s) {}
CuiKnowledgeBaseManager::ImageKBNode::ImageKBNode(BaseKBNode *parent, const std::string &name, const std::string &path) : BaseKBNode(s_imageType, parent, name), m_path(path) {}
CuiKnowledgeBaseManager::CommandButtonKBNode::CommandButtonKBNode(BaseKBNode *parent, const std::string &name, const std::string &str, const std::string &command)
    : BaseKBNode(s_commandButtonType, parent, name), m_string(str), m_command(command)
{
}
CuiKnowledgeBaseManager::LinkButtonKBNode::LinkButtonKBNode(BaseKBNode *parent, const std::string &name, const std::string &str, const std::string &link)
    : BaseKBNode(s_linkButtonType, parent, name), m_string(str), m_link(link)
{
}
CuiKnowledgeBaseManager::ScriptMessageButtonKBNode::ScriptMessageButtonKBNode(BaseKBNode *parent, const std::string &name, const std::string &str, const std::string &messageName)
    : BaseKBNode(s_scriptMessageButtonType, parent, name), m_string(str), m_messageName(messageName)
{
}

// ---- the manager ---------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiKnowledgeBaseManager::setFatalOnBadEntryProvider(FatalOnBadEntryProvider provider) { s_fatalProvider = provider; }

void CuiKnowledgeBaseManager::install()
{
    s_installed = true;
    s_fatalOnBadKBEntry = s_fatalProvider ? s_fatalProvider() : false;            // ConfigClientUserInterface::getFatalOnBadKnowldgeBaseEntry

    m_kbRoot = new PageKBNode(nullptr, s_rootName, StringId::cms_invalid);
    m_kbRoot->clear();
    m_kbRoot->m_name = s_rootName;
    s_namePageMap.insert(std::make_pair(s_rootName, static_cast<BaseKBNode *>(m_kbRoot)));

    loadTables();
}

// clearData (a fresh root node), the installed flag, then the root node is deleted with everything below it
void CuiKnowledgeBaseManager::remove()
{
    clearData();

    s_installed = false;

    delete m_kbRoot;
    m_kbRoot = nullptr;
}

void CuiKnowledgeBaseManager::reloadData()
{
    clearData();
    loadTables();
}

// deletes the tree, makes a new root and a name map that holds just that
void CuiKnowledgeBaseManager::clearData()
{
    delete m_kbRoot;
    m_kbRoot = new PageKBNode(nullptr, s_rootName, StringId::cms_invalid);
    m_kbRoot->m_name = s_rootName;
    s_namePageMap.clear();
    s_namePageMap.insert(std::make_pair(s_rootName, static_cast<BaseKBNode *>(m_kbRoot)));
}

// the file list, then every table it names (a table that cannot be loaded is skipped silently)
void CuiKnowledgeBaseManager::loadTables()
{
    // reload the table if necessary in case we're rebuilding the kb
    if (s_tablesLoaded)
        DataTableManager::reload(fileTableName());

    const DataTable *const fileTable = DataTableManager::getTable(fileTableName(), true);
    if (fileTable)
    {
        const int numRows = fileTable->getNumRows();

        for (int i = 0; i < numRows; ++i)
        {
            const std::string tableName = s_baseDir + cell(*fileTable, 0, i);
            if (s_tablesLoaded)
                DataTableManager::reload(tableName);
            const DataTable *const table = DataTableManager::getTable(tableName, true);
            if (table)
                loadTable(*table);
        }
    }

    s_tablesLoaded = true;
}

// one row = parent, name, type, data, data2.  The first bad row (unknown parent, a name that exists, missing text, unknown type) ends the table.
void CuiKnowledgeBaseManager::loadTable(const DataTable &table)
{
    const int numRows = table.getNumRows();

    for (int i = 0; i < numRows; ++i)
    {
        const std::string &parent = cell(table, 0, i);
        const std::string &name = cell(table, 1, i);
        const std::string &type = cell(table, 2, i);
        const std::string &data = cell(table, 3, i);
        const std::string &data2 = cell(table, 4, i);

        BaseKBNode *const parentNode = parent.empty() ? findNode(s_rootName) : findNode(parent);
        if (!parentNode)
            return;

        std::string fullName = (parentNode->m_name == s_rootName) ? std::string() : parentNode->m_name + ".";
        fullName += name;

        if (findNode(fullName))
            return;

        BaseKBNode *newNode = nullptr;

        if (type == s_pageType)
        {
            if (data.empty())
                return;
            newNode = new PageKBNode(parentNode, fullName, StringId(data));
        }
        else if (type == s_stringType)
        {
            if (data.empty())
                return;
            newNode = new StringKBNode(parentNode, fullName, StringId(data));
        }
        else if (type == s_imageType)
        {
            if (data.empty())
                return;
            newNode = new ImageKBNode(parentNode, fullName, data);
        }
        else if (type == s_commandButtonType)
        {
            if (data.empty() || data2.empty())
                return;
            newNode = new CommandButtonKBNode(parentNode, fullName, data, data2);
        }
        else if (type == s_linkButtonType)
        {
            if (data.empty() || data2.empty())
                return;
            newNode = new LinkButtonKBNode(parentNode, fullName, data, data2);
        }
        else if (type == s_scriptMessageButtonType)
        {
            if (data.empty() || data2.empty())
                return;
            newNode = new ScriptMessageButtonKBNode(parentNode, fullName, data, data2);
        }
        else
            return;

        parentNode->m_children.push_back(newNode);
        s_namePageMap.insert(std::make_pair(newNode->m_name, newNode));
    }
}

CuiKnowledgeBaseManager::BaseKBNode *CuiKnowledgeBaseManager::findNode(const std::string &name)
{
    if (name.empty())
        return nullptr;

    const NamePageMap::const_iterator it = s_namePageMap.find(name);
    if (it != s_namePageMap.end())
        return it->second;

    return nullptr;
}

bool CuiKnowledgeBaseManager::isInstalled() { return s_installed; }
bool CuiKnowledgeBaseManager::getFatalOnBadEntry() { return s_fatalOnBadKBEntry; }
bool CuiKnowledgeBaseManager::areTablesLoaded() { return s_tablesLoaded; }
size_t CuiKnowledgeBaseManager::getNameMapSize() { return s_namePageMap.size(); }
