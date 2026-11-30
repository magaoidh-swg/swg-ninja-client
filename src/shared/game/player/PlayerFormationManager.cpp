// PlayerFormationManager.cpp -- see PlayerFormationManager.h.
#include "PlayerFormationManager.h"

#include "Crc.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "IffSource.h"

#include <map>

namespace
{
    typedef std::vector<PlayerFormationManager::FormationLocation> FormationData;

    const char *const cms_filelistTableName = "datatables/space/formation/filelist.iff";
    const char *const cms_formationTableNamePre = "datatables/space/formation/";
    const char *const cms_formationTableNamePost = ".iff";
    const int cms_maxGroupMembers = 20;

    std::map<std::string, FormationData> ms_formations;
    std::map<uint32_t, std::string> ms_crcToFormationName;

    void removeAtExit() { PlayerFormationManager::remove(); }
}

bool PlayerFormationManager::FormationLocation::operator==(const FormationLocation &rhs) const
{
    return m_3d.x == rhs.m_3d.x && m_3d.y == rhs.m_3d.y && m_3d.z == rhs.m_3d.z && m_2d.x == rhs.m_2d.x && m_2d.y == rhs.m_2d.y;
}

bool PlayerFormationManager::FormationLocation::operator!=(const FormationLocation &rhs) const
{
    return !operator==(rhs);
}

void PlayerFormationManager::install()
{
    ExitChain::add(removeAtExit, "PlayerFormationManager::remove");
    loadTables();
}

void PlayerFormationManager::remove() { clear(); }

void PlayerFormationManager::clear()
{
    ms_formations.clear();
    ms_crcToFormationName.clear();
}

void PlayerFormationManager::loadTables()
{
    clear();
    if (!IffSource::exists(cms_filelistTableName))
        return;
    const DataTable *filelist = DataTableManager::getTable(cms_filelistTableName, true);
    std::string formationFileName;
    if (filelist)
    {
        const int rows = filelist->getNumRows();
        for (int i = 0; i < rows; ++i)
        {
            formationFileName = filelist->getStringValue("FILENAME", i);
            loadFormationFile(formationFileName);
        }
    }
}

void PlayerFormationManager::loadFormationFile(const std::string &formationFileName)
{
    const std::string fullFormationFilename = cms_formationTableNamePre + formationFileName + cms_formationTableNamePost;
    if (!IffSource::exists(fullFormationFilename))
        return;
    const DataTable *table = DataTableManager::getTable(fullFormationFilename, true);
    if (!table)
        return;
    if (table->getNumRows() != cms_maxGroupMembers)
        return;

    FormationData formationData;
    for (int i = 0; i < table->getNumRows(); ++i)
    {
        FormationLocation location;
        location.m_3d.x = table->getFloatValue("X", i);
        location.m_3d.y = table->getFloatValue("Y", i);
        location.m_3d.z = table->getFloatValue("Z", i);
        location.m_2d.x = table->getFloatValue("X2D", i);
        location.m_2d.y = table->getFloatValue("Z2D", i);
        for (FormationData::const_iterator j = formationData.begin(); j != formationData.end(); ++j)
            if (*j == location)
                return;                                                                  // a position defined twice rejects the whole formation
        formationData.push_back(location);
    }
    if (formationData.size() != static_cast<size_t>(cms_maxGroupMembers))
        return;
    if (ms_formations.find(formationFileName) != ms_formations.end())
        return;
    ms_formations[formationFileName] = formationData;
    ms_crcToFormationName[Crc::normalizeAndCalculate(formationFileName.c_str())] = formationFileName;
}

void PlayerFormationManager::getFormationNames(FormationNameList &formationNames)
{
    formationNames.reserve(ms_formations.size());
    for (std::map<std::string, FormationData>::const_iterator i = ms_formations.begin(); i != ms_formations.end(); ++i)
        formationNames.push_back(i->first);
}

bool PlayerFormationManager::isValidFormationName(const std::string &formationName)
{
    return ms_formations.find(formationName) != ms_formations.end();
}

int PlayerFormationManager::getMaximumFormationGroupMembers() { return cms_maxGroupMembers; }

bool PlayerFormationManager::getPositionOffsetFormationLocation(uint32_t formationCrc, int index, FormationLocation &formationLocation)
{
    if (index < 0 || index > cms_maxGroupMembers)
        return false;
    std::map<uint32_t, std::string>::const_iterator it = ms_crcToFormationName.find(formationCrc);
    if (it == ms_crcToFormationName.end())
        return false;
    std::map<std::string, FormationData>::const_iterator it2 = ms_formations.find(it->second);
    if (it2 == ms_formations.end())
        return false;
    if (it2->second.size() <= static_cast<size_t>(index))
        return false;
    formationLocation = it2->second[static_cast<size_t>(index)];
    return true;
}

bool PlayerFormationManager::getPositionOffset(uint32_t formationCrc, int index, Vector &offset)
{
    offset.makeZero();
    FormationLocation location;
    if (!getPositionOffsetFormationLocation(formationCrc, index, location))
        return false;
    offset = location.m_3d;
    return true;
}

bool PlayerFormationManager::getPositionOffset(uint32_t formationCrc, int index, Vector2d &offset)
{
    offset.makeZero();
    FormationLocation location;
    if (!getPositionOffsetFormationLocation(formationCrc, index, location))
        return false;
    offset = location.m_2d;
    return true;
}
