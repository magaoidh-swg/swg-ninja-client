// LocalizationManager.h -- per-locale cache of loaded string tables and the StringId -> text resolver.
//
#ifndef SWG_SHARED_LOCALIZATION_LOCALIZATIONMANAGER_H
#define SWG_SHARED_LOCALIZATION_LOCALIZATIONMANAGER_H

#include "Unicode.h"
#include "UnicodeUtils.h"

#include <ctime>
#include <map>
#include <string>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

class AbstractFileFactory;
class LocalizedStringTable;
class StringId;

class LocalizationManager
{
public:
    enum StringValueCode
    {
        SVC_ok,
        SVC_bad_table,
        SVC_bad_name
    };

    typedef void (*DebugBadStringsFunc)(const StringId &, bool);
    typedef std::pair<time_t, LocalizedStringTable *> TimedStringTable;
    typedef std::unordered_map<std::string, TimedStringTable> StringTableMap_t;
    typedef std::unordered_map<std::string, LocalizationManager *> LocalizationManagerHashMap;

    // Takes ownership of fileFactory (the destructor deletes it).
    LocalizationManager(AbstractFileFactory *fileFactory, const Unicode::NarrowString &localeName, DebugBadStringsFunc debugBadStringsFunc = 0,
                        bool displayBadStringIds = true);
    ~LocalizationManager();

    static LocalizationManager &getManager();                          // the first installed locale
    static LocalizationManager &getManager(const Unicode::NarrowString &locale);   // falls back to the first locale

    // install() gives the SAME file factory to every locale manager. The original calls `delete m_fileFactory` in each
    // manager's destructor, i.e. a double delete as soon as two locales are installed; here the factory is
    // shared and deleted once, when the last manager goes away.
    static void install(AbstractFileFactory *fileFactory, const Unicode::UnicodeNarrowStringVector &localeNames, bool debugStrings,
                        DebugBadStringsFunc debugBadStringsFunc = 0, bool displayBadStringIds = true);
    static void remove();
    static bool isInstalled();

    LocalizedStringTable *fetchStringTable(const Unicode::NarrowString &name);   // adds a reference; null when the table does not exist
    static void fetchStringTable(const LocalizedStringTable *table);              // adds a reference
    void releaseStringTable(const LocalizedStringTable *table);
    void purgeUnusedStringTables();

    const Unicode::NarrowString &getLocaleName() const { return m_localeName; }
    void setLocaleName(const Unicode::NarrowString &name) { m_localeName = name; }
    const StringTableMap_t &getTableMap() const { return m_stringTableMap; }
    bool isUsingEnglishLocale() const { return m_usingEnglishLocale; }

    StringValueCode getLocalizedStringValue(const StringId &id, Unicode::String &value, bool useEnglish = false);

    // text of the id's "text" part with '_' -> ' ' and the first character upper-cased (table-less fallback)
    static void createBadStringRepresentation(const StringId &id, Unicode::String &value);

private:
    LocalizationManager();
    LocalizationManager(const std::shared_ptr<AbstractFileFactory> &fileFactory, const Unicode::NarrowString &localeName,
                        DebugBadStringsFunc debugBadStringsFunc, bool displayBadStringIds);
    LocalizationManager(const LocalizationManager &);
    LocalizationManager &operator=(const LocalizationManager &);

    LocalizedStringTable *fetchStringTable(const Unicode::NarrowString &name, bool forceEnglish);

    std::shared_ptr<AbstractFileFactory> m_fileFactory;
    StringTableMap_t m_stringTableMap;
    StringTableMap_t m_englishStringTableMap;
    Unicode::NarrowString m_localeName;
    DebugBadStringsFunc m_debugBadStringsFunc;
    bool m_displayBadStringIds;
    bool m_usingEnglishLocale;
};

#endif
