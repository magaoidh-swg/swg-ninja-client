// AppearanceManager.cpp -- see AppearanceManager.h.
#include "AppearanceManager.h"

#include "ConfigFile.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"

#include <map>
#include <set>
#include <vector>

namespace
{
    struct LessCrcStringPointer
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }       // CrcString::operator<
    };

    typedef std::set<const CrcString *, LessCrcStringPointer> AppearanceTemplateNameSet;
    typedef std::vector<const CrcString *> CrcStringVector;
    typedef std::map<const CrcString *, CrcStringVector *, LessCrcStringPointer> ObjectTemplateAppearanceTemplateMap;

    AppearanceTemplateNameSet ms_appearanceTemplateNameSet;
    ObjectTemplateAppearanceTemplateMap ms_objectTemplateAppearanceTemplateMap;
    bool ms_installed = false;
    bool ms_verboseWarnings = false;

    void removeAtExit() { AppearanceManager::remove(); }
}

void AppearanceManager::install(const ConfigFile &config)
{
    ms_installed = true;
    ms_verboseWarnings = config.getKeyBool("SharedGame/AppearanceManager", "verboseWarnings", 0, false);

    Iff iff;
    if (IffSource::open("datatables/appearance/appearance_table.iff", iff, false))
    {
        DataTable dataTable;
        dataTable.load(iff);

        const int numberOfColumns = dataTable.getNumColumns();
        const int numberOfRows = dataTable.getNumRows();
        for (int row = 0; row < numberOfRows; ++row)
        {
            const std::string &sourceName = dataTable.getStringValue(0, row);
            const TemporaryCrcString crcSourceName(sourceName.c_str(), true);

            if (ms_objectTemplateAppearanceTemplateMap.find(&crcSourceName) != ms_objectTemplateAppearanceTemplateMap.end())
                continue;                                       // duplicate entry: the first row wins

            CrcStringVector *crcStringVector = new CrcStringVector();
            crcStringVector->reserve(static_cast<size_t>(numberOfColumns));
            ms_objectTemplateAppearanceTemplateMap.insert(std::make_pair(static_cast<const CrcString *>(new PersistentCrcString(crcSourceName)), crcStringVector));

            for (int column = 1; column < numberOfColumns; ++column)
            {
                const std::string &fileName = dataTable.getStringValue(column, row);
                const TemporaryCrcString crcFileName(fileName.c_str(), true);

                const CrcString *appearanceTemplateName = 0;
                AppearanceTemplateNameSet::iterator iter = ms_appearanceTemplateNameSet.find(&crcFileName);
                if (iter != ms_appearanceTemplateNameSet.end())
                    appearanceTemplateName = *iter;
                else
                {
                    appearanceTemplateName = new PersistentCrcString(crcFileName);
                    ms_appearanceTemplateNameSet.insert(appearanceTemplateName);
                }
                crcStringVector->push_back(appearanceTemplateName);
            }
        }
    }

    ExitChain::add(removeAtExit, "AppearanceManagerNamespace::remove");
}

bool AppearanceManager::isInstalled() { return ms_installed; }

void AppearanceManager::remove()
{
    ms_installed = false;
    for (AppearanceTemplateNameSet::iterator i = ms_appearanceTemplateNameSet.begin(); i != ms_appearanceTemplateNameSet.end(); ++i)
        delete *i;
    ms_appearanceTemplateNameSet.clear();
    for (ObjectTemplateAppearanceTemplateMap::iterator i = ms_objectTemplateAppearanceTemplateMap.begin(); i != ms_objectTemplateAppearanceTemplateMap.end(); ++i)
    {
        delete i->first;
        delete i->second;
    }
    ms_objectTemplateAppearanceTemplateMap.clear();
}

bool AppearanceManager::isAppearanceManaged(const std::string &fileName)
{
    const TemporaryCrcString crcFileName(fileName.c_str(), true);
    return ms_objectTemplateAppearanceTemplateMap.find(&crcFileName) != ms_objectTemplateAppearanceTemplateMap.end();
}

bool AppearanceManager::getAppearanceName(std::string &targetName, const std::string &sourceName, int sourceColumn)
{
    const TemporaryCrcString crcSourceName(sourceName.c_str(), true);
    ObjectTemplateAppearanceTemplateMap::const_iterator iter = ms_objectTemplateAppearanceTemplateMap.find(&crcSourceName);
    if (iter == ms_objectTemplateAppearanceTemplateMap.end())
        return false;

    const CrcStringVector &crcStringVector = *iter->second;
    const int column = sourceColumn - 1;
    if (column < 0 || column >= static_cast<int>(crcStringVector.size()))
        return false;
    targetName = crcStringVector[static_cast<size_t>(column)]->getString();
    return true;
}

int AppearanceManager::getManagedCount() { return static_cast<int>(ms_objectTemplateAppearanceTemplateMap.size()); }
bool AppearanceManager::getVerboseWarnings() { return ms_verboseWarnings; }
