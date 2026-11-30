// DataTableManager.h -- registry/cache of opened DataTables, keyed by file path.
//
#ifndef SWG_SHARED_UTILITY_DATATABLEMANAGER_H
#define SWG_SHARED_UTILITY_DATATABLEMANAGER_H

#include "DataTable.h"
#include <string>
#include <vector>

class DataTableManager
{
public:
    typedef void (*ReloadCallback)();

    static void install(bool flag);
    static void remove();
    static bool isInstalled();

    static DataTable *open(const std::string &table);
    static DataTable *getTable(const std::string &table, bool openIfNotFound);
    static void close(const std::string &table);
    static DataTable *reload(const std::string &table);
    static DataTable *reloadIfOpen(const std::string &table);
    static bool isOpen(const std::string &table);
    static void addReloadCallback(const std::string &table, ReloadCallback callback);

    // diagnostics (reconstruction additions)
    static std::vector<std::string> getOpenTableNames();
    // sum of live cell objects in the three pools measured by remove() just before the pools are destroyed (0 == no leak)
    static size_t liveCellCountAtLastRemove();
};

#endif
