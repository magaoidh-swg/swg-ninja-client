// DataTableManager.cpp -- see DataTableManager.h.
#include "DataTableManager.h"
#include "DataTableCell.h"
#include "IffSource.h"
#include "UtilityDiag.h"
#include <map>

namespace
{
    bool s_installed = false;
    bool s_flag = false;
    std::map<std::string, DataTable *> s_tables;
    std::multimap<std::string, DataTableManager::ReloadCallback> s_reloadCallbacks;
    size_t s_liveCellsAtLastRemove = 0;
}

void DataTableManager::install(bool flag)
{
    if (s_installed)
        UtilityDiag::fatal("DataTableManager::install: already installed.");
    s_flag = flag;
    (void)s_flag;
    DataTableCellInt::install();
    DataTableCellFloat::install();
    DataTableCellString::install();
    s_installed = true;
}

bool DataTableManager::isInstalled() { return s_installed; }

void DataTableManager::remove()
{
    if (!s_installed)
        UtilityDiag::fatal("DataTableManager::remove: not installed.");
    for (std::map<std::string, DataTable *>::iterator i = s_tables.begin(); i != s_tables.end(); ++i)
        delete i->second;
    s_tables.clear();
    s_reloadCallbacks.clear();

    size_t live = 0;   // MemoryBlockManager::getAllocatedCount: cells handed out and not yet returned
    if (DataTableCellInt::blockManager()) live += DataTableCellInt::blockManager()->getAllocatedCount();
    if (DataTableCellFloat::blockManager()) live += DataTableCellFloat::blockManager()->getAllocatedCount();
    if (DataTableCellString::blockManager()) live += DataTableCellString::blockManager()->getAllocatedCount();
    s_liveCellsAtLastRemove = live;

    DataTableCellInt::remove();
    DataTableCellFloat::remove();
    DataTableCellString::remove();
    s_installed = false;
}

size_t DataTableManager::liveCellCountAtLastRemove() { return s_liveCellsAtLastRemove; }

DataTable *DataTableManager::open(const std::string &table)
{
    if (!s_installed)
        UtilityDiag::fatal("DataTableManager::open: not installed.");

    DataTable *existing = getTable(table, false);
    if (existing)
        return existing;
    if (!IffSource::exists(table))
        return nullptr;

    Iff iff;
    IffSource::open(table, iff, false);
    DataTable *dt = new DataTable();
    try
    {
        dt->load(iff);
    }
    catch (...)
    {
        delete dt;
        throw;
    }
    s_tables[table] = dt;

    // callbacks registered for this table name (lower_bound + equal-key walk)
    typedef std::multimap<std::string, ReloadCallback>::iterator It;
    std::pair<It, It> range = s_reloadCallbacks.equal_range(table);
    std::vector<ReloadCallback> toCall;
    for (It i = range.first; i != range.second; ++i) toCall.push_back(i->second);
    for (size_t i = 0; i < toCall.size(); ++i) toCall[i]();
    return dt;
}

DataTable *DataTableManager::getTable(const std::string &table, bool openIfNotFound)
{
    std::map<std::string, DataTable *>::const_iterator i = s_tables.find(table);
    if (i != s_tables.end())
        return i->second;
    if (!openIfNotFound)
        return nullptr;
    return open(table);
}

void DataTableManager::close(const std::string &table)
{
    std::map<std::string, DataTable *>::iterator i = s_tables.find(table);
    if (i == s_tables.end())
        return;
    DataTable *dt = i->second;
    s_tables.erase(i);
    delete dt;
}

DataTable *DataTableManager::reload(const std::string &table)
{
    close(table);
    return open(table);
}

DataTable *DataTableManager::reloadIfOpen(const std::string &table)
{
    if (!isOpen(table))
        return nullptr;
    return reload(table);
}

bool DataTableManager::isOpen(const std::string &table)
{
    return s_tables.find(table) != s_tables.end();
}

void DataTableManager::addReloadCallback(const std::string &table, ReloadCallback callback)
{
    s_reloadCallbacks.insert(std::make_pair(table, callback));
}

std::vector<std::string> DataTableManager::getOpenTableNames()
{
    std::vector<std::string> v;
    for (std::map<std::string, DataTable *>::const_iterator i = s_tables.begin(); i != s_tables.end(); ++i)
        v.push_back(i->first);
    return v;
}
