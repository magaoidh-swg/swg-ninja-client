// LocalizedStringTable.cpp -- see LocalizedStringTable.h.
#include "LocalizedStringTable.h"

#include "AbstractFile.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#ifdef _MSC_VER
#include <string.h>
#define SWG_STRNICMP _strnicmp
#else
#include <strings.h>
#define SWG_STRNICMP strncasecmp
#endif

const LocalizedStringTable::magic_type LocalizedStringTable::ms_MAGIC = 0xabcd;

namespace
{
    // AbstractFile::read (slot 5, +0x14) returns the byte count.  The original loaders only test it for non-zero (`test eax, eax` after each call,
    // in openLoadFile for example), so a short non-zero read passes there and leaves the rest of the destination
    // uninitialised.  This implementation requires the full count instead (deterministic; identical for every well-formed .stf).
    bool readExact(AbstractFile &file, void *destination, size_t bytes)
    {
        return file.read(destination, static_cast<int>(bytes)) == static_cast<int>(bytes);
    }
}

namespace
{
    const int FILE_VERSION = 1;

    // Reads `count` bytes in bounded chunks (the original allocates count+1 bytes up front and fails on a short read;
    // see LocalizedString.cpp). The name is cut at the first NUL because the original builds the std::string from the
    // NUL-terminated buffer (strlen + range constructor).
    bool readName(AbstractFile &fl, unsigned long count, std::string &out)
    {
        out.clear();
        char chunk[4096];
        unsigned long remaining = count;
        while (remaining)
        {
            const unsigned long n = remaining < sizeof(chunk) ? remaining : static_cast<unsigned long>(sizeof(chunk));
            if (!readExact(fl, chunk, static_cast<size_t>(n)))
                return false;
            out.append(chunk, static_cast<size_t>(n));
            remaining -= n;
        }
        const size_t nul = out.find('\0');
        if (nul != std::string::npos)
            out.resize(nul);
        return true;
    }
}

LocalizedStringTable::LocalizedStringTable(const std::string &filename)
    : m_name(), m_filename(filename), m_map(), m_nameMap(), m_nextUniqueId(0), m_version(static_cast<char>(FILE_VERSION)), m_referenceCount(0)
{
}

// every owned LocalizedString is deleted, both maps are cleared
LocalizedStringTable::~LocalizedStringTable()
{
    for (Map_t::iterator iter = m_map.begin(); iter != m_map.end(); ++iter)
    {
        delete iter->second;
        iter->second = 0;
    }
    m_map.clear();
    m_nameMap.clear();
}

// the two bodies differ only in the LocalizedString loader and the stored version
bool LocalizedStringTable::loadBody(AbstractFile &fl, bool version1)
{
    if (!readExact(fl, &m_nextUniqueId, sizeof(LocalizedString::id_type)))
        return false;
    LocalizedString::id_type numEntries = 0;
    if (!readExact(fl, &numEntries, sizeof(LocalizedString::id_type)))
        return false;

    for (LocalizedString::id_type i = 0; i < numEntries; ++i)
    {
        LocalizedString *locStr = version1 ? LocalizedString::load_0001(fl) : LocalizedString::load_0000(fl);
        if (locStr == 0)
            return false;
        if (!m_map.insert(Map_t::value_type(locStr->getId(), locStr)).second)
        {
            delete locStr;   // the original leaks it on a duplicate id
            return false;
        }
        m_nextUniqueId = std::max(m_nextUniqueId, locStr->getId() + 1);
    }

    for (LocalizedString::id_type i = 0; i < numEntries; ++i)
    {
        LocalizedString::id_type id = 0;
        if (!readExact(fl, &id, sizeof(LocalizedString::id_type)))
            return false;
        LocalizedString::id_type buflen = 0;
        if (!readExact(fl, &buflen, sizeof(LocalizedString::id_type)))
            return false;
        std::string name;
        if (!readName(fl, buflen, name))
            return false;
        if (!m_nameMap.insert(NameMap_t::value_type(name, id)).second)
            return false;
    }
    m_version = version1 ? 1 : 0;
    return true;
}

bool LocalizedStringTable::load_0000(AbstractFile &fl) { return loadBody(fl, false); }
bool LocalizedStringTable::load_0001(AbstractFile &fl) { return loadBody(fl, true); }

// createFile(filename, "rb"); s32 magic must be 0xABCD; then the version byte. Every failure destroys the file.
AbstractFile *LocalizedStringTable::openLoadFile(AbstractFileFactory &fileFactory, const std::string &filename, char &version)
{
    AbstractFile *fl = fileFactory.createFile(filename.c_str(), "rb");
    if (fl == 0)
        return 0;

    magic_type magic = 0;
    if (!readExact(*fl, &magic, sizeof(magic_type)))
    {
        delete fl;
        return 0;
    }
    if (magic != ms_MAGIC)
    {
        delete fl;
        return 0;
    }
    char localVersion = 0;
    if (!readExact(*fl, &localVersion, sizeof(char)))
    {
        delete fl;
        return 0;
    }
    version = localVersion;
    return fl;
}

LocalizedStringTable *LocalizedStringTable::load(AbstractFileFactory &fileFactory, const std::string &filename)
{
    char version = -1;
    AbstractFile *fl = openLoadFile(fileFactory, filename, version);
    if (fl == 0)
        return 0;

    LocalizedStringTable *table = 0;
    switch (version)
    {
    case 0:
        table = new LocalizedStringTable(filename);
        if (!table->load_0000(*fl))
        {
            delete table;
            table = 0;
        }
        break;
    case 1:
        table = new LocalizedStringTable(filename);
        if (!table->load_0001(*fl))
        {
            delete table;
            table = 0;
        }
        break;
    default:
        break;
    }
    delete fl;
    return table;
}

const LocalizedString *LocalizedStringTable::getLocalizedString(LocalizedString::id_type id) const
{
    Map_t::const_iterator iter = m_map.find(id);
    return (iter != m_map.end()) ? iter->second : 0;
}

LocalizedString::id_type LocalizedStringTable::getIdByName(const std::string &name) const
{
    NameMap_t::const_iterator iter = m_nameMap.find(name);
    return (iter != m_nameMap.end()) ? iter->second : 0;
}

const LocalizedString *LocalizedStringTable::getLocalizedString(const std::string &name) const
{
    return getLocalizedString(getIdByName(name));
}

// first entry (in name order) whose name starts with `name`, ignoring case
LocalizedString::id_type LocalizedStringTable::getIdByAbbrev(const std::string &name, std::string &fullName) const
{
    for (NameMap_t::const_iterator it = m_nameMap.begin(); it != m_nameMap.end(); ++it)
    {
        if (SWG_STRNICMP(it->first.c_str(), name.c_str(), name.length()) == 0)
        {
            fullName = it->first;
            return it->second;
        }
    }
    return 0;
}

LocalizedString::id_type LocalizedStringTable::getIdByAbbrevNocase(const std::string &name, std::string &fullName) const
{
    return getIdByAbbrev(Unicode::toLower(name), fullName);
}

const std::string *LocalizedStringTable::getStringNameByIdSlowly(size_t id) const
{
    for (NameMap_t::const_iterator it = m_nameMap.begin(); it != m_nameMap.end(); ++it)
        if (it->second == id)
            return &it->first;
    return 0;
}

// "abcdefghijklmnopqrstuvwxyz0123456789_+" (26 + 10 + 2 characters, reserved 38)
const std::string &LocalizedStringTable::getValidString()
{
    static std::string valid;
    static bool init = false;
    if (!init)
    {
        valid.reserve(38);
        for (int c = 'a'; c <= 'z'; ++c)
            valid.push_back(static_cast<char>(c));
        for (int c = '0'; c <= '9'; ++c)
            valid.push_back(static_cast<char>(c));
        valid.push_back('_');
        valid.push_back('+');
        init = true;
    }
    return valid;
}
