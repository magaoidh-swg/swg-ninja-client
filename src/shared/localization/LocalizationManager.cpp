#include "LocalizationManager.h"

#include "AbstractFile.h"
#include "LocalizedStringTable.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <cctype>
#include <ctime>

namespace
{
    // image globals (see the header): "string/", ".stf", "en"
    const std::string s_pathString = "string/";
    const std::string s_suffix = ".stf";
    const std::string s_englishLocale = "en";
    // "string/<locale>/" and "string/en/" are overwritten by EVERY manager constructor (so with several
    // locales installed the last constructed locale decides the path of all of them -- reproduced)
    std::string s_pathStringWithLocale;
    std::string s_pathStringWithEnglishLocale;
    bool s_debugStrings = false;
    bool s_installed = false;
    LocalizationManager::LocalizationManagerHashMap *s_singletonHashMap = 0;
    std::string *s_firstLocaleLoaded = 0;
}

LocalizationManager::LocalizationManager(const std::shared_ptr<AbstractFileFactory> &fileFactory, const Unicode::NarrowString &localeName,
                                         DebugBadStringsFunc debugBadStringsFunc, bool displayBadStringIds)
    : m_fileFactory(fileFactory),
      m_stringTableMap(100),
      m_englishStringTableMap(100),
      m_localeName(localeName),
      m_debugBadStringsFunc(debugBadStringsFunc),
      m_displayBadStringIds(displayBadStringIds),
      m_usingEnglishLocale(false)
{
    s_pathStringWithLocale = s_pathString + m_localeName;
    s_pathStringWithLocale.push_back('/');
    s_pathStringWithEnglishLocale = s_pathString + s_englishLocale;
    s_pathStringWithEnglishLocale.push_back('/');
    m_usingEnglishLocale = (s_englishLocale.compare(m_localeName) == 0);
}

LocalizationManager::LocalizationManager(AbstractFileFactory *fileFactory, const Unicode::NarrowString &localeName, DebugBadStringsFunc debugBadStringsFunc,
                                         bool displayBadStringIds)
    : m_fileFactory(fileFactory),
      m_stringTableMap(100),
      m_englishStringTableMap(100),
      m_localeName(localeName),
      m_debugBadStringsFunc(debugBadStringsFunc),
      m_displayBadStringIds(displayBadStringIds),
      m_usingEnglishLocale(false)
{
    s_pathStringWithLocale = s_pathString + m_localeName;
    s_pathStringWithLocale.push_back('/');
    s_pathStringWithEnglishLocale = s_pathString + s_englishLocale;
    s_pathStringWithEnglishLocale.push_back('/');
    m_usingEnglishLocale = (s_englishLocale.compare(m_localeName) == 0);
}

// no reference-count check; every cached table of the locale map (and, for a non-English locale, of the English
// map) is destroyed, then the file factory is released
LocalizationManager::~LocalizationManager()
{
    m_debugBadStringsFunc = 0;
    for (StringTableMap_t::iterator iter = m_stringTableMap.begin(); iter != m_stringTableMap.end(); ++iter)
    {
        delete iter->second.second;
        iter->second.second = 0;
    }
    m_stringTableMap.clear();
    for (StringTableMap_t::iterator iter = m_englishStringTableMap.begin(); iter != m_englishStringTableMap.end(); ++iter)
    {
        delete iter->second.second;
        iter->second.second = 0;
    }
    m_englishStringTableMap.clear();
    m_fileFactory.reset();
}

// The first name of the vector becomes the default locale. A locale that appears twice replaces the first
// manager (the original leaks it).
void LocalizationManager::install(AbstractFileFactory *fileFactory, const Unicode::UnicodeNarrowStringVector &localeNames, bool debugStrings,
                                  DebugBadStringsFunc debugBadStringsFunc, bool displayBadStringIds)
{
    s_singletonHashMap = new LocalizationManagerHashMap(100);
    std::shared_ptr<AbstractFileFactory> factory(fileFactory);
    for (Unicode::UnicodeNarrowStringVector::const_iterator iter = localeNames.begin(); iter != localeNames.end(); ++iter)
    {
        LocalizationManager *manager = new LocalizationManager(factory, *iter, debugBadStringsFunc, displayBadStringIds);
        LocalizationManager *&slot = (*s_singletonHashMap)[*iter];
        delete slot;
        slot = manager;
    }
    s_firstLocaleLoaded = new std::string(localeNames.empty() ? std::string() : localeNames.front());
    s_debugStrings = debugStrings;
    s_installed = true;
}

void LocalizationManager::remove()
{
    if (s_singletonHashMap)
    {
        for (LocalizationManagerHashMap::iterator it = s_singletonHashMap->begin(); it != s_singletonHashMap->end(); ++it)
        {
            LocalizationManager *current = it->second;
            it->second = 0;
            delete current;
        }
        s_singletonHashMap->clear();
        delete s_singletonHashMap;
        s_singletonHashMap = 0;
    }
    delete s_firstLocaleLoaded;
    s_firstLocaleLoaded = 0;
    s_installed = false;
}

bool LocalizationManager::isInstalled() { return s_installed; }

LocalizationManager &LocalizationManager::getManager()
{
    return *(*s_singletonHashMap)[*s_firstLocaleLoaded];
}

LocalizationManager &LocalizationManager::getManager(const Unicode::NarrowString &locale)
{
    LocalizationManagerHashMap::iterator f = s_singletonHashMap->find(locale);
    if (f != s_singletonHashMap->end())
        return *f->second;
    return getManager();
}

LocalizedStringTable *LocalizationManager::fetchStringTable(const Unicode::NarrowString &name)
{
    return fetchStringTable(name, false);
}

void LocalizationManager::fetchStringTable(const LocalizedStringTable *table)
{
    if (table)
        ++table->m_referenceCount;
}

//   force == false, locale != "en": locale cache, "string/<locale>/", on a miss retry once with force == true
//   force == false, locale == "en": locale cache, "string/<locale>/" ("string/en/"), no retry
//   force == true                 : English cache, "string/en/", no retry
// The cache stores (time of last use, table or null); a failed load is cached as null. A successful load adds a reference
// for the cache, and every successful return adds one for the caller.
LocalizedStringTable *LocalizationManager::fetchStringTable(const Unicode::NarrowString &name, bool forceEnglish)
{
    bool useEnglish = forceEnglish;
    StringTableMap_t *map;
    if (!forceEnglish && !m_usingEnglishLocale)
    {
        map = &m_stringTableMap;
    }
    else
    {
        useEnglish = true;
        map = forceEnglish ? &m_englishStringTableMap : &m_stringTableMap;
    }
    const std::string &prefix = forceEnglish ? s_pathStringWithEnglishLocale : s_pathStringWithLocale;

    LocalizedStringTable *table = 0;
    StringTableMap_t::iterator it = map->find(name);
    if (it == map->end())
    {
        static std::string filename;
        filename = prefix + name + s_suffix;
        table = m_fileFactory ? LocalizedStringTable::load(*m_fileFactory, filename) : 0;
        if (table)
        {
            table->m_name = name;
            fetchStringTable(table);
        }
        (*map)[name] = TimedStringTable(std::time(0), table);
    }
    else
    {
        table = it->second.second;
        it->second.first = std::time(0);
    }

    if (table == 0)
    {
        if (!useEnglish)
            return fetchStringTable(name, true);
        return 0;
    }
    fetchStringTable(table);
    return table;
}

// NOTE: when the count reaches zero the entry of that NAME is removed from the locale cache and, for a
// non-English locale, also from the English cache -- without checking which of the two caches actually holds `table`.
// ORIGINAL BUG: the English-cache lookup is the bare hash-node search, whose
// result is dereferenced (+0x14) WITHOUT a null check, so the original crashes (read of address 0x14) when a non-English
// manager drops a table to zero references while the English cache has no entry of that name (e.g. purgeUnusedStringTables
// on a table that was found in the locale cache). This version skips the missing entry instead.
void LocalizationManager::releaseStringTable(const LocalizedStringTable *table)
{
    if (table == 0)
        return;
    if (--table->m_referenceCount != 0)
        return;

    const std::string name = table->getName();
    StringTableMap_t::iterator it = m_stringTableMap.find(name);
    if (it != m_stringTableMap.end())
    {
        delete it->second.second;
        it->second.second = 0;
        m_stringTableMap.erase(it);
    }
    if (!m_usingEnglishLocale)
    {
        StringTableMap_t::iterator eit = m_englishStringTableMap.find(name);
        if (eit != m_englishStringTableMap.end())
        {
            delete eit->second.second;
            eit->second.second = 0;
            m_englishStringTableMap.erase(eit);
        }
    }
}

// release every cached table only the cache still references (count == 1). The original walks the hash chains
// while the release erases and frees the very node it iterates (a use after free); this version collects the names first.
void LocalizationManager::purgeUnusedStringTables()
{
    std::vector<std::string> names;
    for (StringTableMap_t::iterator it = m_stringTableMap.begin(); it != m_stringTableMap.end(); ++it)
        if (it->second.second && it->second.second->m_referenceCount == 1)
            names.push_back(it->first);
    for (size_t i = 0; i < names.size(); ++i)
    {
        StringTableMap_t::iterator it = m_stringTableMap.find(names[i]);
        if (it != m_stringTableMap.end() && it->second.second && it->second.second->m_referenceCount == 1)
            releaseStringTable(it->second.second);
    }

    if (!m_usingEnglishLocale)
    {
        names.clear();
        for (StringTableMap_t::iterator it = m_englishStringTableMap.begin(); it != m_englishStringTableMap.end(); ++it)
            if (it->second.second && it->second.second->m_referenceCount == 1)
                names.push_back(it->first);
        for (size_t i = 0; i < names.size(); ++i)
        {
            StringTableMap_t::iterator it = m_englishStringTableMap.find(names[i]);
            if (it != m_englishStringTableMap.end() && it->second.second && it->second.second->m_referenceCount == 1)
            {
                LocalizedStringTable *table = it->second.second;
                releaseStringTable(table);
            }
        }
    }
}

void LocalizationManager::createBadStringRepresentation(const StringId &id, Unicode::String &value)
{
    value = Unicode::narrowToWide(id.getText());
    if (!value.empty())
    {
        size_t pos = 0;
        while (pos < value.size())
        {
            const size_t underscore = value.find(static_cast<Unicode::unicode_char_t>('_'), pos);
            if (underscore == Unicode::String::npos)
                break;
            value[underscore] = ' ';
            pos = underscore + 1;
        }
        const Unicode::unicode_char_t first = value[0];
        value[0] = (first < 0x100) ? static_cast<Unicode::unicode_char_t>(std::toupper(static_cast<int>(first))) : first;
    }
}

// Result codes: SVC_ok == 0 (found), SVC_bad_table == 1, SVC_bad_name == 2.
//  * a missing table / name first retries the English tables (useEnglish == true, locale != "en"); the retry's output stays in
//    `value` and the "bad string" text of the outer call is APPENDED to it when m_displayBadStringIds is set (so it shows
//    twice) and replaces it otherwise (createBadStringRepresentation assigns);
//  * on the "name missing, English retry succeeded" path the table reference taken by fetchStringTable is NOT released
//    (the original returns without calling releaseStringTable) -- the table then stays cached forever;
//  * the debug callback fires only when debugStrings was set at install time.
LocalizationManager::StringValueCode LocalizationManager::getLocalizedStringValue(const StringId &id, Unicode::String &value, bool useEnglish)
{
    value.clear();

    LocalizedStringTable *const table = fetchStringTable(id.getTable(), useEnglish);
    if (!table)
    {
        if (!useEnglish && !m_usingEnglishLocale)
        {
            if (getLocalizedStringValue(id, value, true) == SVC_ok)
            {
                releaseStringTable(0);
                return SVC_ok;
            }
        }
        if (!m_displayBadStringIds)
            createBadStringRepresentation(id, value);
        else
        {
            value.push_back('[');
            value.append(Unicode::narrowToWide(id.getTable()));
            value.push_back(']');
            value.push_back(':');
            value.append(Unicode::narrowToWide(id.getText()));
        }
        if (s_debugStrings && m_debugBadStringsFunc)
            m_debugBadStringsFunc(id, true);
        return SVC_bad_table;
    }

    const LocalizedString *locstr = 0;
    if (id.getTextIndex() == 0)
    {
        locstr = table->getLocalizedString(id.getText());
        if (locstr)
            id.setTextIndex(locstr->getId());
    }
    else
        locstr = table->getLocalizedString(id.getTextIndex());

    if (locstr)
    {
        value = locstr->getString();
        releaseStringTable(table);
        return SVC_ok;
    }

    if (!useEnglish && !m_usingEnglishLocale)
    {
        if (getLocalizedStringValue(id, value, true) == SVC_ok)
            return SVC_ok;   // the table reference is leaked, as in the original
    }
    if (!m_displayBadStringIds)
        createBadStringRepresentation(id, value);
    else
    {
        value.append(Unicode::narrowToWide(id.getTable()));
        value.push_back(':');
        value.push_back('[');
        value.append(Unicode::narrowToWide(id.getText()));
        value.push_back(']');
    }
    releaseStringTable(table);
    if (s_debugStrings && m_debugBadStringsFunc)
        m_debugBadStringsFunc(id, false);
    return SVC_bad_name;
}
