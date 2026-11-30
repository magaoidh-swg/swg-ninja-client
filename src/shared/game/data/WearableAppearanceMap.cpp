// WearableAppearanceMap.cpp -- see WearableAppearanceMap.h.
#include "WearableAppearanceMap.h"

#include "CrcStrings.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "StlportSort.h"
#include "UtilityDiag.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace
{
    struct MapEntry                                         // PersistentMapEntry (0x28 bytes in the binary)
    {
        MapEntry(const char *source, const char *wearer, const char *mapped) :
            sourceName(source, true), wearerName(wearer, true), mappedName(mapped ? new PersistentCrcString(mapped, true) : 0) {}
        PersistentCrcString sourceName;
        PersistentCrcString wearerName;
        std::unique_ptr<PersistentCrcString> mappedName;    // null == forbidden
    };

    struct KeyView                                          // TemporaryMapEntry: the search key
    {
        const CrcString *source;
        const CrcString *wearer;
    };

    // source <, else (source > false) wearer <
    bool lessKey(const CrcString &sa, const CrcString &wa, const CrcString &sb, const CrcString &wb)
    {
        if (sa < sb)
            return true;
        if (sa > sb)                                        // operator>
            return false;
        return wa < wb;
    }

    std::vector<MapEntry *> s_entries;
    bool s_installed = false;
    void removeAtExit() { WearableAppearanceMap::remove(); }

    int getRequiredColumn(const char *filename, const DataTable *table, const char *columnName)
    {
        const int column = table->findColumnNumber(columnName);
        if (column < 0)
            UtilityDiag::fatal("failed to find column name [%s] in MountValidScaleRangeTable file [%s].", columnName, filename);
        return column;
    }

    void loadTableData(const char *filename)
    {
        DataTable *table = DataTableManager::getTable(filename, true);
        if (!table)
            UtilityDiag::fatal("WearableAppearanceMap data file [%s] failed to open.", filename);
        const int sourceColumn = getRequiredColumn(filename, table, "source_wearable_appearance_name");
        const int wearerColumn = getRequiredColumn(filename, table, "wearer_appearance_name");
        const int mappedColumn = getRequiredColumn(filename, table, "mapped_wearable_appearance_name");

        const int rows = table->getNumRows();
        s_entries.reserve(static_cast<size_t>(rows));
        for (int row = 0; row < rows; ++row)
        {
            const std::string &mapped = table->getStringValue(mappedColumn, row);
            s_entries.push_back(new MapEntry(table->getStringValue(sourceColumn, row).c_str(), table->getStringValue(wearerColumn, row).c_str(),
                                             mapped == "x" ? 0 : mapped.c_str()));       // see the header: the pre-CU marker is "x"
        }
        DataTableManager::close(filename);

        // the STLport introsort inlined at the end of (median, partition, loop, partial_sort
        // final insertion sort) with the comparator: the same algorithm, so ties (duplicate keys) are ordered as in the binary
        if (!s_entries.empty())
            StlportSort::sort(&s_entries[0], &s_entries[0] + s_entries.size(), [](const MapEntry *a, const MapEntry *b) {
                return lessKey(a->sourceName, a->wearerName, b->sourceName, b->wearerName);
            });
    }
}

void WearableAppearanceMap::install(const char *filename)
{
    loadTableData(filename);
    s_installed = true;
    ExitChain::add(removeAtExit, "WearableAppearanceMap");
}

void WearableAppearanceMap::remove()
{
    for (size_t i = 0; i < s_entries.size(); ++i)
        delete s_entries[i];
    s_entries.clear();
    s_installed = false;
}

bool WearableAppearanceMap::isInstalled() { return s_installed; }
int WearableAppearanceMap::getEntryCount() { return static_cast<int>(s_entries.size()); }

WearableAppearanceMap::MapResult WearableAppearanceMap::getMapResultForWearableAndWearer(const CrcString &source, const CrcString &wearer)
{
    // equal_range with the key comparator; the result is the first element of the range
    size_t lo = 0, hi = s_entries.size();
    while (lo < hi)                                         // lower bound
    {
        const size_t mid = lo + (hi - lo) / 2;
        const MapEntry *e = s_entries[mid];
        if (lessKey(e->sourceName, e->wearerName, source, wearer))
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo == s_entries.size() || lessKey(source, wearer, s_entries[lo]->sourceName, s_entries[lo]->wearerName))
        return MapResult(false, false, 0);
    const CrcString *mapped = s_entries[lo]->mappedName.get();
    return MapResult(true, mapped == 0, mapped);
}
