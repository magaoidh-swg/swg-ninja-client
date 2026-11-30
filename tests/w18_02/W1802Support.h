// W1802Support.h -- TEST-ONLY helpers of the command handler and conversation tests.  The Core3 byte writer / reader and the recording command
// queue host are the ones of tests/w17_03/W1703Support.h (engine3 BaseMessage layouts, little endian); this header adds the command table rows with a cppHook, an in-memory
// data table / file provider, the localization manager without string tables ("[table]:text") and the run-a-command helper.
#ifndef SWG_TESTS_W18_02_SUPPORT_H
#define SWG_TESTS_W18_02_SUPPORT_H

#include "W1703Support.h"

#include "AbstractFile.h"
#include "ClientCommandQueue.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "IffSource.h"
#include "LocalizationManager.h"
#include "NetworkId.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace W1802
{
    using namespace W1703;

    // every string table is missing: StringId::localize gives "[table]:text"
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
    inline void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }

    inline Unicode::String wide(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string text(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    // what StringId::localize prints for an id without a string table
    inline std::string localized(const char *table, const char *name) { return text(StringId(table, name).localize()); }

    // a command row of the client's tables with a cppHook (the hook resolves through the CommandTable function map as loadCommandRow does)
    inline void registerCommand(const char *name, const char *cppHook = nullptr)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 3;
        c.m_targetType = 0;
        c.m_cppHook = cppHook ? CommandTable::lookupCppFunc(cppHook) : nullptr;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
    }

    // ClientCommandQueue::enqueueCommand (the radial menu / the command line / a hot key) and the frame step that runs the client functions (ClientWorld::update
    // ClientCommandQueue::executeClientCommands)
    inline void run(const char *name, int64_t target, const std::string &params = std::string())
    {
        ClientCommandQueue::enqueueCommand(std::string(name), NetworkId(target), Unicode::narrowToWide(params));
        ClientCommandQueue::executeClientCommands();
    }

    // ---- in-memory files for the data tables (FORM DTII/0001) ----------------------------------------------------------------------------------------------------------------------
    namespace iffw
    {
        inline void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        inline void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
        inline std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
        inline std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
        typedef std::vector<std::string> Row;
        // cols / types ("s" string, "i" int, "f" float) / rows
        inline std::string table(const Row &cols, const Row &types, const std::vector<Row> &rows)
        {
            std::string colsP;
            le32(colsP, static_cast<uint32_t>(cols.size()));
            for (size_t i = 0; i < cols.size(); ++i)
                cstr(colsP, cols[i]);
            std::string typeP;
            for (size_t i = 0; i < types.size(); ++i)
                cstr(typeP, types[i]);
            std::string rowsP;
            le32(rowsP, static_cast<uint32_t>(rows.size()));
            for (size_t r = 0; r < rows.size(); ++r)
                for (size_t c = 0; c < cols.size(); ++c)
                {
                    const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                    if (types[c][0] == 's')
                        cstr(rowsP, v);
                    else if (types[c][0] == 'f')
                    {
                        const float f = static_cast<float>(std::atof(v.c_str()));
                        uint32_t bits;
                        std::memcpy(&bits, &f, sizeof(bits));
                        le32(rowsP, bits);
                    }
                    else
                        le32(rowsP, static_cast<uint32_t>(std::atoi(v.c_str())));
                }
            return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
        }
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
}

#endif
