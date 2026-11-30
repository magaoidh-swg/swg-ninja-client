// LocalizedStringTable.h -- a loaded string/<locale>/<table>.stf file: id -> LocalizedString and name -> id maps.
//
#ifndef SWG_SHARED_LOCALIZATION_LOCALIZEDSTRINGTABLE_H
#define SWG_SHARED_LOCALIZATION_LOCALIZEDSTRINGTABLE_H

#include "LocalizedString.h"
#include "Unicode.h"

#include <map>
#include <string>

class AbstractFile;
class AbstractFileFactory;

class LocalizedStringTable
{
public:
    friend class LocalizationManager;
    typedef std::map<LocalizedString::id_type, LocalizedString *> Map_t;
    typedef std::map<std::string, LocalizedString::id_type> NameMap_t;
    typedef long magic_type;

    static const magic_type ms_MAGIC;   // 0xABCD

    explicit LocalizedStringTable(const std::string &filename);
    virtual ~LocalizedStringTable();

    const std::string &getName() const { return m_name; }
    const std::string &getFileName() const { return m_filename; }
    const Map_t &getMap() const { return m_map; }
    const NameMap_t &getNameMap() const { return m_nameMap; }
    size_t getReferenceCount() const { return m_referenceCount; }

    static LocalizedStringTable *load(AbstractFileFactory &fileFactory, const std::string &filename);

    const LocalizedString *getLocalizedString(LocalizedString::id_type id) const;
    const LocalizedString *getLocalizedString(const std::string &name) const;
    LocalizedString::id_type getIdByName(const std::string &name) const;
    LocalizedString::id_type getIdByAbbrev(const std::string &name, std::string &fullName) const;
    LocalizedString::id_type getIdByAbbrevNocase(const std::string &name, std::string &fullName) const;
    const std::string *getStringNameByIdSlowly(size_t id) const;
    static const std::string &getValidString();

    char getVersion() const { return m_version; }

private:
    LocalizedStringTable(const LocalizedStringTable &);
    LocalizedStringTable &operator=(const LocalizedStringTable &);

    bool load_0000(AbstractFile &fl);
    bool load_0001(AbstractFile &fl);
    bool loadBody(AbstractFile &fl, bool version1);
    static AbstractFile *openLoadFile(AbstractFileFactory &fileFactory, const std::string &filename, char &version);

    std::string m_name;
    std::string m_filename;
    Map_t m_map;
    NameMap_t m_nameMap;
    LocalizedString::id_type m_nextUniqueId;
    char m_version;
    mutable size_t m_referenceCount;
};

#endif
