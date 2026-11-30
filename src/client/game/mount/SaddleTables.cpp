// SaddleTables.cpp -- the three sorted saddle tables of SaddleManager (library swg_client_game_mount_tables): entry classes, loaders, install / remove and the
// equal_range lookups.  See SaddleManager.h.  The mount side (CreatureObject, appearances, hardpoint objects) is SaddleManager.cpp.
#include "SaddleManager.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "StlportSort.h"

#include <string>
#include <vector>

using namespace SaddleManagerNamespace;

namespace
{
    typedef std::vector<LogicalSaddleMapEntry *> LogicalVector;
    typedef std::vector<SaddleAppearanceMapEntry *> SaddleVector;
    typedef std::vector<RiderPoseMapEntry *> RiderVector;

    LogicalVector s_logicalSaddleMap;
    SaddleVector s_saddleAppearanceMap;
    RiderVector s_riderPoseMap;
    bool s_installed = false;

    // ---- comparators --------------------------------------------------------------------------------------------------------------------------------------
    bool logicalLess(const LogicalSaddleMapEntry *a, const LogicalSaddleMapEntry *b)
    {
        return a->getAppearanceTemplateName() < b->getAppearanceTemplateName();
    }

    bool saddleLess(const SaddleAppearanceMapEntry *a, const SaddleAppearanceMapEntry *b)
    {
        if (a->getLogicalSaddleName() < b->getLogicalSaddleName())
            return true;
        if (a->getLogicalSaddleName() > b->getLogicalSaddleName())
            return false;
        return a->getSeatingCapacity() < b->getSeatingCapacity();
    }

    bool riderLess(const RiderPoseMapEntry *a, const RiderPoseMapEntry *b)
    {
        if (a->getSaddleAppearanceName() < b->getSaddleAppearanceName())
            return true;
        if (a->getSaddleAppearanceName() > b->getSaddleAppearanceName())
            return false;
        return a->getRiderSeatIndex() < b->getRiderSeatIndex();
    }

    // STLport equal_range over a sorted vector of pointers; returns the FIRST element of the
    // equal range, or NULL when the range is empty.
    template <class Entry, class Compare>
    Entry *findFirstEqual(const std::vector<Entry *> &entries, const Entry *key, Compare less)
    {
        const Entry *const *first = entries.empty() ? nullptr : &entries[0];
        int length = static_cast<int>(entries.size());
        while (length > 0)
        {
            const int half = length >> 1;
            const Entry *const *middle = first + half;
            if (less(*middle, key))
            {
                first = middle + 1;
                length = length - 1 - half;
            }
            else if (less(key, *middle))
            {
                length = half;
            }
            else
            {
                // lower_bound(first, middle) is the first element of the equal range
                const Entry *const *left = first;
                int count = static_cast<int>(middle - first);
                while (count > 0)
                {
                    const int h = count >> 1;
                    const Entry *const *m = left + h;
                    if (less(*m, key))
                    {
                        left = m + 1;
                        count = count - 1 - h;
                    }
                    else
                        count = h;
                }
                return const_cast<Entry *>(*left);
            }
        }
        return nullptr;
    }

    template <class Vector, class Less>
    void sortEntries(Vector &entries, Less less)
    {
        if (!entries.empty())
            StlportSort::sort(&entries[0], &entries[0] + entries.size(), less);   // STLport introsort, see StlportSort.h
    }

    template <class Vector>
    void deleteAndClear(Vector &entries)
    {
        for (size_t i = 0; i < entries.size(); ++i)
            delete entries[i];                                            // the original calls the deleting destructor (vtable slot 0, argument 1) of every non-NULL element
        Vector().swap(entries);
    }

    int getRequiredColumnNumberFromNamedTable(const char *filename, const DataTable *table, const char *columnName)
    {
        const int columnNumber = table->findColumnNumber(columnName);
        if (columnNumber < 0)
            Fatal("failed to find column name [%s] in file [%s].", columnName, filename);
        return columnNumber;
    }

    DataTable *openTable(const char *filename)
    {
        DataTable *const table = DataTableManager::getTable(filename, true);
        if (!table)
            Fatal("SaddleManager: failed to open data file [%s].", filename);
        return table;
    }

    void loadLogicalSaddleNameMapTableData(const char *filename)
    {
        DataTable *const table = openTable(filename);
        if (!table)
            return;
        const int appearanceTemplateNameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "sat_or_skt_name");
        const int logicalSaddleNameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "logical_saddle_name");
        const int rowCount = table->getNumRows();
        if (s_logicalSaddleMap.capacity() < static_cast<size_t>(rowCount))
            s_logicalSaddleMap.reserve(static_cast<size_t>(rowCount));
        for (int row = 0; row < rowCount; ++row)
        {
            const std::string &appearanceTemplateName = table->getStringValue(appearanceTemplateNameColumn, row);
            const std::string &logicalSaddleName = table->getStringValue(logicalSaddleNameColumn, row);
            s_logicalSaddleMap.push_back(new PersistentLogicalSaddleMapEntry(appearanceTemplateName.c_str(), logicalSaddleName.c_str()));
        }
        DataTableManager::close(filename);
        sortEntries(s_logicalSaddleMap, &logicalLess);
    }

    void loadSaddleAppearanceMapTableData(const char *filename)
    {
        DataTable *const table = openTable(filename);
        if (!table)
            return;
        const int logicalSaddleNameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "logical_saddle_name");
        const int seatingCapacityColumn = getRequiredColumnNumberFromNamedTable(filename, table, "saddle_capacity");
        const int saddleAppearanceNameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "saddle_appearance_name");
        const int clientDataFilenameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "client_data_filename");
        const int rowCount = table->getNumRows();
        if (s_saddleAppearanceMap.capacity() < static_cast<size_t>(rowCount))
            s_saddleAppearanceMap.reserve(static_cast<size_t>(rowCount));
        for (int row = 0; row < rowCount; ++row)
        {
            const std::string &logicalSaddleName = table->getStringValue(logicalSaddleNameColumn, row);
            const int seatingCapacity = table->getIntValue(seatingCapacityColumn, row);
            const std::string &saddleAppearanceName = table->getStringValue(saddleAppearanceNameColumn, row);
            const std::string &clientDataFilename = table->getStringValue(clientDataFilenameColumn, row);
            s_saddleAppearanceMap.push_back(new PersistentSaddleAppearanceMapEntry(logicalSaddleName.c_str(), seatingCapacity, saddleAppearanceName.c_str(), clientDataFilename.c_str()));
        }
        DataTableManager::close(filename);
        sortEntries(s_saddleAppearanceMap, &saddleLess);
    }

    void loadRiderPoseMapTableData(const char *filename)
    {
        DataTable *const table = openTable(filename);
        if (!table)
            return;
        const int saddleAppearanceNameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "saddle_appearance_name");
        const int riderSeatIndexColumn = getRequiredColumnNumberFromNamedTable(filename, table, "seat_index");
        const int riderPoseNameColumn = getRequiredColumnNumberFromNamedTable(filename, table, "rider_pose");
        const int rowCount = table->getNumRows();
        if (s_riderPoseMap.capacity() < static_cast<size_t>(rowCount))
            s_riderPoseMap.reserve(static_cast<size_t>(rowCount));
        for (int row = 0; row < rowCount; ++row)
        {
            const std::string &saddleAppearanceName = table->getStringValue(saddleAppearanceNameColumn, row);
            const int riderSeatIndex = table->getIntValue(riderSeatIndexColumn, row);
            const std::string &riderPoseName = table->getStringValue(riderPoseNameColumn, row);
            s_riderPoseMap.push_back(new PersistentRiderPoseMapEntry(saddleAppearanceName.c_str(), riderSeatIndex, riderPoseName.c_str()));
        }
        DataTableManager::close(filename);
        sortEntries(s_riderPoseMap, &riderLess);
    }

    void removeAtExit() { SaddleManager::remove(); }
}

// ======================================================================================================================================================
// entry classes
// ======================================================================================================================================================

LogicalSaddleMapEntry::LogicalSaddleMapEntry() {}
LogicalSaddleMapEntry::~LogicalSaddleMapEntry() {}

PersistentLogicalSaddleMapEntry::PersistentLogicalSaddleMapEntry(const char *mountAppearanceTemplateName, const char *logicalSaddleName)
    : LogicalSaddleMapEntry(), m_mountAppearanceTemplateName(mountAppearanceTemplateName, true), m_logicalSaddleName(logicalSaddleName, true)
{
}
PersistentLogicalSaddleMapEntry::~PersistentLogicalSaddleMapEntry() {}
const CrcString &PersistentLogicalSaddleMapEntry::getAppearanceTemplateName() const { return m_mountAppearanceTemplateName; }
const CrcString *PersistentLogicalSaddleMapEntry::getLogicalSaddleName() const { return &m_logicalSaddleName; }

TemporaryLogicalSaddleMapEntry::TemporaryLogicalSaddleMapEntry(const CrcString &mountAppearanceTemplateName)
    : LogicalSaddleMapEntry(), m_mountAppearanceTemplateName(mountAppearanceTemplateName)
{
}
TemporaryLogicalSaddleMapEntry::~TemporaryLogicalSaddleMapEntry() {}
const CrcString &TemporaryLogicalSaddleMapEntry::getAppearanceTemplateName() const { return m_mountAppearanceTemplateName; }
const CrcString *TemporaryLogicalSaddleMapEntry::getLogicalSaddleName() const { return nullptr; }

SaddleAppearanceMapEntry::SaddleAppearanceMapEntry() {}
SaddleAppearanceMapEntry::~SaddleAppearanceMapEntry() {}

PersistentSaddleAppearanceMapEntry::PersistentSaddleAppearanceMapEntry(const char *logicalSaddleName, int seatingCapacity, const char *saddleAppearanceName, const char *clientDataFilename)
    : SaddleAppearanceMapEntry(), m_logicalSaddleName(logicalSaddleName, true), m_seatingCapacity(seatingCapacity), m_saddleAppearanceName(saddleAppearanceName, true),
      m_clientDataFilename(clientDataFilename, true)
{
}
PersistentSaddleAppearanceMapEntry::~PersistentSaddleAppearanceMapEntry() {}
const CrcString &PersistentSaddleAppearanceMapEntry::getLogicalSaddleName() const { return m_logicalSaddleName; }
int PersistentSaddleAppearanceMapEntry::getSeatingCapacity() const { return m_seatingCapacity; }
const CrcString *PersistentSaddleAppearanceMapEntry::getSaddleAppearanceName() const { return &m_saddleAppearanceName; }
const CrcString *PersistentSaddleAppearanceMapEntry::getClientDataFilename() const { return &m_clientDataFilename; }

TemporarySaddleAppearanceMapEntry::TemporarySaddleAppearanceMapEntry(const CrcString &logicalSaddleName, int seatingCapacity)
    : SaddleAppearanceMapEntry(), m_logicalSaddleName(logicalSaddleName), m_seatingCapacity(seatingCapacity)
{
}
TemporarySaddleAppearanceMapEntry::~TemporarySaddleAppearanceMapEntry() {}
const CrcString &TemporarySaddleAppearanceMapEntry::getLogicalSaddleName() const { return m_logicalSaddleName; }
int TemporarySaddleAppearanceMapEntry::getSeatingCapacity() const { return m_seatingCapacity; }
const CrcString *TemporarySaddleAppearanceMapEntry::getSaddleAppearanceName() const { return nullptr; }
const CrcString *TemporarySaddleAppearanceMapEntry::getClientDataFilename() const { return nullptr; }

RiderPoseMapEntry::RiderPoseMapEntry() {}
RiderPoseMapEntry::~RiderPoseMapEntry() {}

PersistentRiderPoseMapEntry::PersistentRiderPoseMapEntry(const char *saddleAppearanceName, int riderSeatIndex, const char *riderPoseName)
    : RiderPoseMapEntry(), m_saddleAppearanceName(saddleAppearanceName, true), m_riderSeatIndex(riderSeatIndex), m_riderPoseName(riderPoseName, true)
{
}
PersistentRiderPoseMapEntry::~PersistentRiderPoseMapEntry() {}
const CrcString &PersistentRiderPoseMapEntry::getSaddleAppearanceName() const { return m_saddleAppearanceName; }
int PersistentRiderPoseMapEntry::getRiderSeatIndex() const { return m_riderSeatIndex; }
const CrcString *PersistentRiderPoseMapEntry::getRiderPoseName() const { return &m_riderPoseName; }

TemporaryRiderPoseMapEntry::TemporaryRiderPoseMapEntry(const CrcString &saddleAppearanceName, int riderSeatIndex)
    : RiderPoseMapEntry(), m_saddleAppearanceName(saddleAppearanceName), m_riderSeatIndex(riderSeatIndex)
{
}
TemporaryRiderPoseMapEntry::~TemporaryRiderPoseMapEntry() {}
const CrcString &TemporaryRiderPoseMapEntry::getSaddleAppearanceName() const { return m_saddleAppearanceName; }
int TemporaryRiderPoseMapEntry::getRiderSeatIndex() const { return m_riderSeatIndex; }
const CrcString *TemporaryRiderPoseMapEntry::getRiderPoseName() const { return nullptr; }

// ======================================================================================================================================================
// SaddleManager
// ======================================================================================================================================================

void SaddleManager::install(const char *logicalSaddleNameMapFile, const char *saddleAppearanceMapFile, const char *riderPoseMapFile)
{
    loadLogicalSaddleNameMapTableData(logicalSaddleNameMapFile);
    loadSaddleAppearanceMapTableData(saddleAppearanceMapFile);
    loadRiderPoseMapTableData(riderPoseMapFile);
    s_installed = true;
    ExitChain::add(removeAtExit, "SaddleManager", 0, false);
}

void SaddleManager::remove()
{
    s_installed = false;
    deleteAndClear(s_logicalSaddleMap);
    deleteAndClear(s_saddleAppearanceMap);
    deleteAndClear(s_riderPoseMap);
}

bool SaddleManager::isInstalled() { return s_installed; }

const CrcString *SaddleManager::getLogicalSaddleNameForMountAppearance(const CrcString &mountAppearanceTemplateName)
{
    const TemporaryLogicalSaddleMapEntry key(mountAppearanceTemplateName);
    const LogicalSaddleMapEntry *const entry = findFirstEqual<LogicalSaddleMapEntry>(s_logicalSaddleMap, &key, &logicalLess);
    return entry ? entry->getLogicalSaddleName() : nullptr;
}

const CrcString *SaddleManager::getSaddleAppearanceForLogicalSaddleName(const CrcString &logicalSaddleName, int seatingCapacity)
{
    const TemporarySaddleAppearanceMapEntry key(logicalSaddleName, seatingCapacity);
    const SaddleAppearanceMapEntry *const entry = findFirstEqual<SaddleAppearanceMapEntry>(s_saddleAppearanceMap, &key, &saddleLess);
    return entry ? entry->getSaddleAppearanceName() : nullptr;
}

const CrcString *SaddleManager::getClientDataFilenameForLogicalSaddleName(const CrcString &logicalSaddleName, int seatingCapacity)
{
    const TemporarySaddleAppearanceMapEntry key(logicalSaddleName, seatingCapacity);
    const SaddleAppearanceMapEntry *const entry = findFirstEqual<SaddleAppearanceMapEntry>(s_saddleAppearanceMap, &key, &saddleLess);
    return entry ? entry->getClientDataFilename() : nullptr;
}

const CrcString *SaddleManager::getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex(const CrcString &saddleAppearanceName, int riderSeatIndex)
{
    const TemporaryRiderPoseMapEntry key(saddleAppearanceName, riderSeatIndex);
    const RiderPoseMapEntry *const entry = findFirstEqual<RiderPoseMapEntry>(s_riderPoseMap, &key, &riderLess);
    return entry ? entry->getRiderPoseName() : nullptr;
}

int SaddleManager::getLogicalSaddleEntryCount() { return static_cast<int>(s_logicalSaddleMap.size()); }
const LogicalSaddleMapEntry *SaddleManager::getLogicalSaddleEntry(int index) { return s_logicalSaddleMap[static_cast<size_t>(index)]; }
int SaddleManager::getSaddleAppearanceEntryCount() { return static_cast<int>(s_saddleAppearanceMap.size()); }
const SaddleAppearanceMapEntry *SaddleManager::getSaddleAppearanceEntry(int index) { return s_saddleAppearanceMap[static_cast<size_t>(index)]; }
int SaddleManager::getRiderPoseEntryCount() { return static_cast<int>(s_riderPoseMap.size()); }
const RiderPoseMapEntry *SaddleManager::getRiderPoseEntry(int index) { return s_riderPoseMap[static_cast<size_t>(index)]; }

const CrcString &SaddleManager::getSaddleHardpointName()
{
    static const ConstCharCrcString s_name("saddle");
    return s_name;
}

const CrcString &SaddleManager::getDefaultCoveringLogicalAppearanceName()
{
    static const ConstCharCrcString s_name("lookup/mnt_wr_default_covering");
    return s_name;
}
