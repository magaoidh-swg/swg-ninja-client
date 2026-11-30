// CommandLine.cpp -- the shared command line parser (see CommandLine.h).
//
//
// Static data of the original: the installed flag, the "parsed" flag, the 4096-byte text, its length, the
// number of absorbed strings, the option table, the tree root (only alive inside parseOptions).
//
// Where the original reads through a null pointer or past an array (an option name that is not in the table, more than 128
// occurrences of one option, more than 4096 bytes of text) this implementation stays inside its storage instead; see

#include "CommandLine.h"

#include "ExitChain.h"
#include "Fatal.h"

#include <cctype>
#include <cstdlib>
#include <cstring>

namespace
{
    using Policy = CommandLine::ArgumentPolicy;
    using Code = CommandLine::MatchCode;

    // ------------------------------------------------------------------
    // heap copy of a name or argument; the original only allocates for non-empty text

    char *duplicateText(const char *text)
    {
        if (text == nullptr || text[0] == '\0')
            return nullptr;
        const std::size_t bytes = std::strlen(text) + 1;
        char *const copy = new char[bytes];
        std::memcpy(copy, text, bytes);
        return copy;
    }

    bool isBlank(char c)
    {
        return std::isspace(static_cast<unsigned char>(c)) != 0;
    }

    Policy policyFromSpec(int value)   // anything but 1 / 2 means "no argument"
    {
        switch (value)
        {
        case 1:
            return CommandLine::AP_Required;
        case 2:
            return CommandLine::AP_Optional;
        default:
            return CommandLine::AP_None;
        }
    }

    // ------------------------------------------------------------------
    // Option table: what the text scan found for one option.  0x218 bytes in the original
    // short name, long name, occurrences written, occurrences claimed by the tree, 128 argument slots, policy, next.

    struct Occurrences
    {
        enum { kSlots = 128 };

        char letter = 0;
        char *word = nullptr;
        int written = 0;
        int claimed = 0;
        char *values[kSlots] = {};
        Policy policy = CommandLine::AP_None;
        Occurrences *next = nullptr;

        Occurrences(char shortName, const char *longName, Policy argumentPolicy)
            : letter(shortName), word(duplicateText(longName)), policy(argumentPolicy)
        {
        }

        ~Occurrences()
        {
            const int used = written < kSlots ? written : kSlots;
            for (int slot = 0; slot < used; ++slot)
                delete[] values[slot];
            delete[] word;
        }

        Occurrences(const Occurrences &) = delete;
        Occurrences &operator=(const Occurrences &) = delete;

        // one more occurrence; an empty or missing argument leaves its slot null
        void record(const char *argument)
        {
            if (written < kSlots)
                values[written] = duplicateText(argument);
            ++written;
        }

        const char *value(int index) const   // the slot array read
        {
            return (index >= 0 && index < kSlots) ? values[index] : nullptr;
        }
    };

    // the table itself: a list with the newest record first (4 bytes in the original)
    class OccurrenceTable
    {
    public:
        OccurrenceTable() = default;
        OccurrenceTable(const OccurrenceTable &) = delete;
        OccurrenceTable &operator=(const OccurrenceTable &) = delete;

        ~OccurrenceTable()
        {
            while (m_first != nullptr)
            {
                Occurrences *const doomed = m_first;
                m_first = doomed->next;
                delete doomed;
            }
        }

        void add(char shortName, const char *longName, Policy policy)
        {
            Occurrences *const fresh = new Occurrences(shortName, longName, policy);
            fresh->next = m_first;
            m_first = fresh;
        }

        Occurrences *find(char shortName) const
        {
            for (Occurrences *entry = m_first; entry != nullptr; entry = entry->next)
                if (entry->letter == shortName)
                    return entry;
            return nullptr;
        }

        Occurrences *find(const char *longName) const   // records without a long name never match
        {
            for (Occurrences *entry = m_first; entry != nullptr; entry = entry->next)
                if (entry->word != nullptr && std::strcmp(entry->word, longName) == 0)
                    return entry;
            return nullptr;
        }

        bool everythingClaimed() const
        {
            for (const Occurrences *entry = m_first; entry != nullptr; entry = entry->next)
                if (entry->claimed < entry->written)
                    return false;
            return true;
        }

    private:
        Occurrences *m_first = nullptr;
    };

    // ------------------------------------------------------------------
    // module state

    enum { kTextCapacity = 4096 };

    bool g_installed = false;
    bool g_parsed = false;
    char g_text[kTextCapacity];
    int g_textLength = 0;
    int g_absorbedCount = 0;                    // never reset, not even by remove
    OccurrenceTable *g_table = nullptr;
    CommandLine::Collection *g_root = nullptr;

    // ------------------------------------------------------------------
    // Lexer over the text.  A token is 0x444 bytes in the original: kind, 64-byte name, 1024-byte argument.

    enum TokenKind
    {
        TK_Error,
        TK_End,
        TK_DoubleDash,
        TK_Letter,
        TK_Word,
        TK_Equals,
        TK_Argument
    };

    struct Token
    {
        TokenKind kind = TK_Error;
        char name[64] = {};
        char argument[1024] = {};
    };

    class Scanner
    {
    public:
        explicit Scanner(const char *text) : m_cursor(text) {}

        const char *position() const { return m_cursor; }

        void skipBlanks()
        {
            while (isBlank(*m_cursor))
                ++m_cursor;
        }

        // the next token; false (and kind TK_Error) on malformed input
        bool next(Token &out)
        {
            out = Token();
            skipBlanks();

            const char lead = *m_cursor;
            if (lead == '\0')
            {
                out.kind = TK_End;
                return true;
            }

            if (lead == '=')
            {
                ++m_cursor;
                out.kind = TK_Equals;
                return true;
            }

            if (lead != '-')
                return finish(out, TK_Argument, readWord(out.argument, sizeof(out.argument)));

            ++m_cursor;
            const char second = *m_cursor;
            if (second == '-')
            {
                ++m_cursor;
                // "--" alone (end of text or blank after it) ends the options; otherwise a long name follows
                if (*m_cursor == '\0' || isBlank(*m_cursor))
                {
                    out.kind = TK_DoubleDash;
                    return true;
                }
                return finish(out, TK_Word, readWord(out.name, sizeof(out.name)));
            }

            if (second != '\0' && std::isalnum(static_cast<unsigned char>(second)) != 0)
            {
                out.name[0] = second;
                out.name[1] = '\0';
                ++m_cursor;
                out.kind = TK_Letter;
                return true;
            }

            out.kind = TK_Error;
            return false;
        }

    private:
        static bool finish(Token &out, TokenKind kind, bool ok)
        {
            out.kind = ok ? kind : TK_Error;
            return ok;
        }

        // always called with "must not be empty": copies one name or argument into dest.  Outside double quotes it stops at
        // '-', '=', a blank or the end; inside them everything is taken and a backslash escapes the next character (\n becomes CR LF,
        // \r CR, \t TAB, anything else itself).  Fails when the destination fills up, a quote is left open or nothing was copied.
        bool readWord(char *dest, int capacity)
        {
            const int limit = capacity - 1;
            int length = 0;
            bool quoted = false;

            while (*m_cursor != '\0')
            {
                const char c = *m_cursor;
                if (!quoted && (c == '-' || isBlank(c) || c == '='))
                    break;
                if (length >= limit)
                    return false;

                if (c == '"')
                {
                    quoted = !quoted;
                    ++m_cursor;
                    continue;
                }

                if (quoted && c == '\\')
                {
                    // the escaped character is consumed whatever it is (a trailing backslash even steps over the terminator, as in
                    // the original)
                    ++m_cursor;
                    const char escaped = *m_cursor;
                    ++m_cursor;
                    if (escaped == 'n')
                    {
                        if (limit < length + 2)
                            return false;
                        dest[length++] = '\r';
                        dest[length++] = '\n';
                    }
                    else if (escaped == 'r')
                        dest[length++] = '\r';
                    else if (escaped == 't')
                        dest[length++] = '\t';
                    else
                        dest[length++] = escaped;
                    continue;
                }

                dest[length++] = c;
                ++m_cursor;
            }

            if (quoted || length == 0)
                return false;
            dest[length] = '\0';
            return true;
        }

        const char *m_cursor;
    };

    // scan the whole text into the option table
    Code fillTable()
    {
        Scanner scanner(g_text);
        Token token;
        bool ok = scanner.next(token);

        for (;;)
        {
            if (!ok)
                return CommandLine::MC_SYNTAX_ERROR;

            switch (token.kind)
            {
            case TK_Error:
                return CommandLine::MC_SYNTAX_ERROR;

            case TK_DoubleDash:
                return CommandLine::MC_MATCH;

            case TK_Letter:
            {
                Occurrences *const entry = g_table->find(token.name[0]);
                if (entry == nullptr)
                    return CommandLine::MC_UNKNOWN_OPTION;
                ok = scanner.next(token);
                if (!ok)
                    break;
                // a letter option takes the following plain word when it accepts an argument; a missing required argument is
                // only noticed by the tree (MC_ARG_MISSING)
                if (entry->policy != CommandLine::AP_None && token.kind == TK_Argument)
                {
                    entry->record(token.argument);
                    ok = scanner.next(token);
                }
                else
                    entry->record(nullptr);
                break;
            }

            case TK_Word:
            {
                Occurrences *const entry = g_table->find(token.name);
                if (entry == nullptr)
                    return CommandLine::MC_UNKNOWN_OPTION;
                ok = scanner.next(token);
                if (!ok)
                    break;
                if (token.kind != TK_Equals)
                {
                    if (entry->policy == CommandLine::AP_Required)
                        return CommandLine::MC_ARG_EXPECTED;
                    entry->record(nullptr);
                    break;
                }
                // "--name = value"
                if (entry->policy == CommandLine::AP_None)
                    return CommandLine::MC_ARG_NOT_ALLOWED;
                ok = scanner.next(token);
                if (!ok)
                    break;
                if (token.kind != TK_Argument)
                    return CommandLine::MC_ARG_EXPECTED;
                entry->record(token.argument);
                ok = scanner.next(token);
                break;
            }

            case TK_Argument:
            {
                Occurrences *const entry = g_table->find(static_cast<char>(OP_SNAME_UNTAGGED));
                if (entry == nullptr)
                    return CommandLine::MC_UNTAGGED_NOT_ALLOWED;
                entry->record(token.argument);
                ok = scanner.next(token);
                break;
            }

            default:
                // TK_End leaves the loop below.  The original does not consume a stray '=' here either, so text such as "-v = x" for
                // an option without argument keeps returning the same token: it never finishes (kept as found).
                break;
            }

            if (ok && token.kind == TK_End)
                return CommandLine::MC_MATCH;
        }
    }

    // ------------------------------------------------------------------
    // walking the OptionSpec array: the original passes (const OptionSpec **, int *) pairs through every builder

    struct SpecReader
    {
        const CommandLine::OptionSpec *at;
        int left;

        bool sees(CommandLine::OptionSpecType type) const { return left != 0 && at->optionType == type; }

        // the cursor moves on unconditionally, also over an end marker that is not there (malformed descriptions are not checked)
        const CommandLine::OptionSpec &take()
        {
            const CommandLine::OptionSpec &current = *at;
            ++at;
            --left;
            return current;
        }
    };

    CommandLine::Collection *buildCollection(SpecReader &reader);

    // A leaf option of the tree (12 bytes in the original: short name, long name copy, policy).  Its match claims the next unclaimed
    // occurrence of the table record with the same name.
    struct TreeOption
    {
        char letter;
        char *word;
        Policy policy;

        TreeOption(char shortName, const char *longName, Policy argumentPolicy)
            : letter(shortName), word(duplicateText(longName)), policy(argumentPolicy)
        {
        }

        ~TreeOption() { delete[] word; }

        TreeOption(const TreeOption &) = delete;
        TreeOption &operator=(const TreeOption &) = delete;

        Code claim() const
        {
            // (an option with neither name finds no record; the original then reads through null)
            Occurrences *const entry = letter != '\0' ? g_table->find(letter) : (word != nullptr ? g_table->find(word) : nullptr);
            if (entry == nullptr || entry->claimed >= entry->written)
                return CommandLine::MC_NO_MATCH;

            const char *const argument = entry->value(entry->claimed++);
            const bool hasArgument = argument != nullptr && argument[0] != '\0';
            if (policy == CommandLine::AP_None && hasArgument)
                return CommandLine::MC_ARG_UNEXPECTED;
            if (policy == CommandLine::AP_Required && !hasArgument)
                return CommandLine::MC_ARG_MISSING;
            return CommandLine::MC_MATCH;
        }
    };

    // reads an option entry; the table learns about the option unless one of its names is already there
    TreeOption *buildOption(SpecReader &reader)
    {
        const CommandLine::OptionSpec &entry = reader.take();
        const Policy policy = policyFromSpec(entry.int1);
        const char letter = entry.char1;
        const char *const word = entry.charp1;

        const bool known = (letter != '\0' && g_table->find(letter) != nullptr) || (word != nullptr && g_table->find(word) != nullptr);
        if (!known)
            g_table->add(letter, word, policy);
        return new TreeOption(letter, word, policy);
    }

    // A node of a list or a switch: an option, a nested collection or both, chained to the next node.  List nodes
    // also know whether they are required; switch nodes leave that flag unused.
    struct TreeNode
    {
        TreeOption *option = nullptr;
        CommandLine::Collection *child = nullptr;
        bool repeatable = false;
        bool required = false;
        TreeNode *next = nullptr;

        TreeNode() = default;
        TreeNode(const TreeNode &) = delete;
        TreeNode &operator=(const TreeNode &) = delete;
        ~TreeNode();

        Code match() const;

        // how often in a row the node matches; on anything other than MC_NO_MATCH that code is returned in *failure
        int countMatches(Code *failure) const
        {
            int hits = 0;
            Code result = match();
            while (result == CommandLine::MC_MATCH)
            {
                ++hits;
                result = match();
            }
            *failure = result;
            return hits;
        }
    };

    // a list node or a switch node: flags entry, optional option, optional collection, end entry
    TreeNode *buildNode(SpecReader &reader, bool listNode)
    {
        const CommandLine::OptionSpec &head = reader.take();
        TreeNode *const node = new TreeNode;
        node->repeatable = head.int1 != 0;
        node->required = listNode && head.int2 != 0;
        if (reader.sees(CommandLine::OST_Option))
            node->option = buildOption(reader);
        if (reader.sees(CommandLine::OST_BeginList) || reader.sees(CommandLine::OST_BeginSwitch))
            node->child = buildCollection(reader);
        reader.take();
        return node;
    }

    // the node chain of a list / switch up to its end entry (the loops)
    TreeNode *buildNodes(SpecReader &reader, CommandLine::OptionSpecType endType, bool listNodes)
    {
        TreeNode *first = nullptr;
        TreeNode **link = &first;
        while (reader.left != 0 && reader.at->optionType != endType)
        {
            TreeNode *const node = buildNode(reader, listNodes);
            *link = node;
            link = &node->next;
        }
        reader.take();
        return first;
    }

    void destroyChain(TreeNode *node)   // the node loops
    {
        while (node != nullptr)
        {
            TreeNode *const following = node->next;
            delete node;
            node = following;
        }
    }
}

// ======================================================================
// tree collections

class CommandLine::Collection
{
public:
    virtual ~Collection() = default;
    virtual MatchCode match() const = 0;   // vtable slot 1
};

// ?AVList@CommandLine@@ (vtable, 16 bytes: vtable, first node, list type, minimum node count)
class CommandLine::List : public CommandLine::Collection
{
public:
    List(OP_ListType type, TreeNode *first, int minimum)   // a normal list (minimum 0) or a minimum match list
        : m_first(first), m_type(type), m_minimum(minimum)
    {
    }

    ~List() override { destroyChain(m_first); }   // deleting form

    // every node in order claims as many occurrences as it can
    MatchCode match() const override
    {
        int matchedNodes = 0;
        for (const TreeNode *node = m_first; node != nullptr; node = node->next)
        {
            MatchCode stop;
            const int hits = node->countMatches(&stop);
            if (stop != MC_NO_MATCH)
                return stop;

            if (hits == 0)
            {
                // a required node that is absent: "no match" while nothing matched yet, an error once something did
                if (node->required)
                    return matchedNodes == 0 ? MC_NO_MATCH : MC_REQUIRED_MISSING;
                continue;
            }
            ++matchedNodes;
            if (hits > 1 && !node->repeatable)
                return MC_NODE_REPEATED;
        }

        if (m_type != OPLT_MinimumMatch)
            return MC_MATCH;
        if (matchedNodes == 0)
            return MC_NO_MATCH;
        return matchedNodes < m_minimum ? MC_TOO_FEW_NODES : MC_MATCH;
    }

private:
    TreeNode *m_first;
    OP_ListType m_type;
    int m_minimum;
};

// ?AVSwitch@CommandLine@@ (vtable, 12 bytes: vtable, first node, "one branch required")
class CommandLine::Switch : public CommandLine::Collection
{
public:
    Switch(TreeNode *first, bool oneRequired)
        : m_first(first), m_oneRequired(oneRequired)
    {
    }

    ~Switch() override { destroyChain(m_first); }

    // at most one branch may match
    MatchCode match() const override
    {
        int matchedBranches = 0;
        for (const TreeNode *node = m_first; node != nullptr; node = node->next)
        {
            MatchCode stop;
            const int hits = node->countMatches(&stop);
            if (stop != MC_NO_MATCH)
                return stop;
            if (hits == 0)
                continue;
            if (++matchedBranches > 1)
                return MC_SWITCH_CONFLICT;
            if (hits > 1 && !node->repeatable)
                return MC_NODE_REPEATED;
        }
        if (matchedBranches != 0)
            return MC_MATCH;
        return m_oneRequired ? MC_REQUIRED_MISSING : MC_NO_MATCH;
    }

private:
    TreeNode *m_first;
    bool m_oneRequired;
};

namespace
{
    TreeNode::~TreeNode()
    {
        delete option;
        delete child;
    }

    Code TreeNode::match() const
    {
        if (option != nullptr)
        {
            const Code own = option->claim();
            if (own != CommandLine::MC_MATCH)
                return own;
        }
        return child != nullptr ? child->match() : CommandLine::MC_MATCH;
    }

    // list entry (int1 type, int2 minimum), nodes, end entry
    CommandLine::Collection *buildList(SpecReader &reader)
    {
        const CommandLine::OptionSpec &head = reader.take();
        TreeNode *const first = buildNodes(reader, CommandLine::OST_EndList, true);
        switch (head.int1)
        {
        case OPLT_Normal:
            return new CommandLine::List(OPLT_Normal, first, 0);
        case OPLT_MinimumMatch:
            return new CommandLine::List(OPLT_MinimumMatch, first, head.int2);
        default:
            Fatal("tried to create unknown list type %d", head.int1);
            destroyChain(first);
            return nullptr;
        }
    }

    // switch entry (int1 "one required"), nodes, end entry
    CommandLine::Collection *buildSwitch(SpecReader &reader)
    {
        const bool oneRequired = reader.take().int1 != 0;
        TreeNode *const first = buildNodes(reader, CommandLine::OST_EndSwitch, false);
        return new CommandLine::Switch(first, oneRequired);
    }

    // a list or a switch at the reader's position; null for any other entry
    CommandLine::Collection *buildCollection(SpecReader &reader)
    {
        if (reader.at->optionType == CommandLine::OST_BeginList)
            return buildList(reader);
        if (reader.at->optionType == CommandLine::OST_BeginSwitch)
            return buildSwitch(reader);
        return nullptr;
    }

    Occurrences *lookup(char shortName)
    {
        return g_table != nullptr ? g_table->find(shortName) : nullptr;
    }

    Occurrences *lookup(const char *longName)
    {
        return (g_table != nullptr && longName != nullptr) ? g_table->find(longName) : nullptr;
    }

    int toInt(const char *text)   // atoi of the argument (a missing argument reads as 0 here instead of faulting)
    {
        return text != nullptr ? std::atoi(text) : 0;
    }
}

// ======================================================================

void CommandLine::install()
{
    g_installed = true;
    ExitChain::add(&CommandLine::remove, "CommandLine::remove", 0, false);
}

void CommandLine::remove()   // the text itself and the absorbed-string count survive
{
    g_installed = false;
    delete g_table;
    g_table = nullptr;
    g_textLength = 0;
    g_parsed = false;
}

void CommandLine::absorbString(const char *text)   // strings are joined with one blank
{
    if (g_absorbedCount != 0 && g_textLength < kTextCapacity - 1)
        g_text[g_textLength++] = ' ';

    const std::size_t room = static_cast<std::size_t>(kTextCapacity - 1 - g_textLength);
    std::size_t length = std::strlen(text);
    if (length > room)
        length = room;   // the original copies past the buffer
    std::memcpy(g_text + g_textLength, text, length);
    g_textLength += static_cast<int>(length);
    g_text[g_textLength] = '\0';
    ++g_absorbedCount;
}

void CommandLine::absorbStrings(const char **texts, int textCount)
{
    for (int index = 0; index < textCount; ++index)
        absorbString(texts[index]);
}

const char *CommandLine::getPostCommandLineString()   // the text after a "--", without its leading blanks
{
    Scanner scanner(g_text);
    Token token;
    do
    {
        if (!scanner.next(token) || token.kind == TK_Error)
            return nullptr;
        if (token.kind == TK_DoubleDash)
        {
            scanner.skipBlanks();
            return scanner.position();
        }
    } while (token.kind != TK_End);
    return nullptr;
}

CommandLine::MatchCode CommandLine::parseOptions(const OptionSpec *specs, int specCount)
{
    delete g_table;
    g_table = new OccurrenceTable;

    if (specCount != 0)
    {
        SpecReader reader{ specs, specCount };
        g_root = buildCollection(reader);
    }

    const MatchCode scanned = fillTable();
    Collection *const root = g_root;
    g_root = nullptr;

    if (scanned != MC_MATCH)
    {
        delete root;
        return scanned;
    }

    if (root != nullptr)
    {
        const MatchCode matched = root->match();
        delete root;
        if (matched != MC_MATCH)
            return matched;
    }

    if (!g_table->everythingClaimed())
        return MC_OPTIONS_LEFT_OVER;
    g_parsed = true;
    return MC_MATCH;
}

bool CommandLine::getOptionExists(char shortName, int occurrence)
{
    const Occurrences *const entry = lookup(shortName);
    return entry != nullptr && occurrence < entry->written;
}

bool CommandLine::getOptionExists(const char *longName, int occurrence)
{
    const Occurrences *const entry = lookup(longName);
    return entry != nullptr && occurrence < entry->written;
}

int CommandLine::getOccurrenceCount(char shortName)
{
    const Occurrences *const entry = lookup(shortName);
    return entry != nullptr ? entry->written : 0;
}

int CommandLine::getOccurrenceCount(const char *longName)
{
    const Occurrences *const entry = lookup(longName);
    return entry != nullptr ? entry->written : 0;
}

const char *CommandLine::getOptionString(char shortName, int occurrence)
{
    const Occurrences *const entry = lookup(shortName);
    return entry != nullptr ? entry->value(occurrence) : nullptr;
}

const char *CommandLine::getOptionString(const char *longName, int occurrence)
{
    const Occurrences *const entry = lookup(longName);
    return entry != nullptr ? entry->value(occurrence) : nullptr;
}

int CommandLine::getOptionInt(char shortName, int occurrence)
{
    return toInt(getOptionString(shortName, occurrence));
}

int CommandLine::getOptionInt(const char *longName, int occurrence)
{
    return toInt(getOptionString(longName, occurrence));
}
