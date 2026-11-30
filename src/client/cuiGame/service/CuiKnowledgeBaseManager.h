// CuiKnowledgeBaseManager.h -- the client's knowledge base (the help articles of the holocron and the service window): a tree of pages, strings, images and buttons that is
// read from the data tables datatables/knowledgebase/filelist.iff and the files it lists, and looked up by dotted node name.
//
#ifndef SWG_CLIENT_CUIGAME_SERVICE_CUIKNOWLEDGEBASEMANAGER_H
#define SWG_CLIENT_CUIGAME_SERVICE_CUIKNOWLEDGEBASEMANAGER_H

#include "StringId.h"

#include <cstddef>
#include <string>
#include <vector>

class DataTable;

class CuiKnowledgeBaseManager
{
public:
    static const std::string s_pageType;                  // "Page"
    static const std::string s_stringType;                // "String"
    static const std::string s_imageType;
    static const std::string s_commandButtonType;         // "CommandButton"
    static const std::string s_linkButtonType;            // "LinkButton"
    static const std::string s_scriptMessageButtonType;   // "ScriptMessageButton"

    struct BaseKBNode
    {
        BaseKBNode *m_parent;                 // +0x04
        std::string m_name;                   // +0x08 the full dotted name ("" for a child of the root without a prefix)
        std::vector<BaseKBNode *> m_children; // +0x14
        std::string m_type;                   // +0x20

        BaseKBNode(const std::string &type, BaseKBNode *parent, const std::string &name);
        void clear();                                                                       // also empties the name map
        virtual ~BaseKBNode();                                                              // deletes the children
        BaseKBNode(const BaseKBNode &) = delete;
        BaseKBNode &operator=(const BaseKBNode &) = delete;
    };

    struct StringKBNode : public BaseKBNode
    {
        StringId m_string;                    // +0x2C
        StringKBNode(BaseKBNode *parent, const std::string &name, const StringId &s);
    };

    struct PageKBNode : public BaseKBNode
    {
        StringId m_string;                    // +0x2C
        PageKBNode(BaseKBNode *parent, const std::string &name, const StringId &s);
    };

    struct ImageKBNode : public BaseKBNode
    {
        std::string m_path;                   // +0x2C
        ImageKBNode(BaseKBNode *parent, const std::string &name, const std::string &path);
    };

    struct CommandButtonKBNode : public BaseKBNode
    {
        std::string m_string;                 // +0x2C
        std::string m_command;                // +0x38
        CommandButtonKBNode(BaseKBNode *parent, const std::string &name, const std::string &str, const std::string &command);
    };

    struct LinkButtonKBNode : public BaseKBNode
    {
        std::string m_string;                 // +0x2C
        std::string m_link;                   // +0x38
        LinkButtonKBNode(BaseKBNode *parent, const std::string &name, const std::string &str, const std::string &link);
    };

    struct ScriptMessageButtonKBNode : public BaseKBNode
    {
        std::string m_string;                 // +0x2C
        std::string m_messageName;            // +0x38
        ScriptMessageButtonKBNode(BaseKBNode *parent, const std::string &name, const std::string &str, const std::string &messageName);
    };

    // The "fatalOnBadKnowledgeBaseEntry" option (ConfigClientUserInterface::getFatalOnBadKnowldgeBaseEntry) is read at install.  The option lives in
    // cuiGame/settings, which this library does not depend on; CuiServiceBindings installs the provider.  Without one the option is false (its default).
    typedef bool (*FatalOnBadEntryProvider)();
    static void setFatalOnBadEntryProvider(FatalOnBadEntryProvider provider);

    static void install();
    static void remove();
    static void reloadData();

    static BaseKBNode *getRoot();                         // the inline accessor of the header (the root node)
    static BaseKBNode *findNode(const std::string &name); // an empty name finds nothing

    // test support
    static bool isInstalled();
    static bool getFatalOnBadEntry();
    static bool areTablesLoaded();
    static size_t getNameMapSize();

private:
    static void clearData();
    static void loadTables();
    static void loadTable(const DataTable &table);
    static PageKBNode *m_kbRoot;
};

inline CuiKnowledgeBaseManager::BaseKBNode *CuiKnowledgeBaseManager::getRoot() { return m_kbRoot; }

#endif
