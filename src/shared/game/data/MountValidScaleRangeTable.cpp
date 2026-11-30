// MountValidScaleRangeTable.cpp -- see MountValidScaleRangeTable.h.
#include "MountValidScaleRangeTable.h"
#include "LessPointerComparator.h"

#include "CrcStrings.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "UtilityDiag.h"

#include <iterator>
#include <map>
#include <memory>
#include <vector>

namespace
{
    struct Saddle                                           // appends one
    {
        int capacity;
        float scaleMin;
        float scaleMax;
    };

    class MountableCreature                                 // constructor, size 0x1c
    {
    public:
        explicit MountableCreature(const CrcString &name) : m_name(name) {}
        const CrcString &getName() const { return m_name; }
        int getNumberOfSeatConfigurations() const { return static_cast<int>(m_saddles.size()); }
        void getSeatConfiguration(int index, int &capacity, float &scaleMin, float &scaleMax) const
        {
            const Saddle &s = m_saddles[static_cast<size_t>(index)];
            capacity = s.capacity;
            scaleMin = s.scaleMin;
            scaleMax = s.scaleMax;
        }
        void addSaddle(int capacity, float scaleMin, float scaleMax)
        {
            Saddle s;
            s.capacity = capacity;
            s.scaleMin = scaleMin;
            s.scaleMax = scaleMax;
            m_saddles.push_back(s);
        }
    private:
        PersistentCrcString m_name;
        std::vector<Saddle> m_saddles;
    };

    typedef LessPointerComparator LessCrcStringPointer;   // CrcString::operator< on the pointees (src/shared/foundation/LessPointerComparator.h)

    typedef std::map<const CrcString *, MountableCreature *, LessCrcStringPointer> CreatureMap;
    CreatureMap s_creatures;
    bool s_installed = false;
    void removeAtExit() { MountValidScaleRangeTable::remove(); }

    int getRequiredColumn(const char *filename, const DataTable *table, const char *columnName)
    {
        const int column = table->findColumnNumber(columnName);
        if (column < 0)
            UtilityDiag::fatal("failed to find column name [%s] in MountValidScaleRangeTable file [%s].", columnName, filename);   // pattern: 018e3c.. text
        return column;
    }

    const MountableCreature *findCreature(const CrcString &name)
    {
        CreatureMap::const_iterator it = s_creatures.find(&name);
        return it == s_creatures.end() ? 0 : it->second;
    }

    void loadTableData(const char *filename)
    {
        DataTable *table = DataTableManager::getTable(filename, true);
        if (!table)
            UtilityDiag::fatal("MountValidScaleRangeTable data file [%s] failed to open.", filename);
        const int nameColumn = getRequiredColumn(filename, table, "appearance_name");
        const int capacityColumn = getRequiredColumn(filename, table, "saddle_capacity");
        const int minColumn = getRequiredColumn(filename, table, "valid_scale_min");
        const int maxColumn = getRequiredColumn(filename, table, "valid_scale_max");

        const int rows = table->getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            const TemporaryCrcString key(table->getStringValue(nameColumn, row).c_str(), true);
            MountableCreature *creature;
            CreatureMap::iterator it = s_creatures.find(&key);
            if (it == s_creatures.end())
            {
                creature = new MountableCreature(key);
                s_creatures.insert(std::make_pair(&creature->getName(), creature));
            }
            else
                creature = it->second;
            const int capacity = table->getIntValue(capacityColumn, row);
            const float scaleMin = table->getFloatValue(minColumn, row);
            const float scaleMax = table->getFloatValue(maxColumn, row);
            creature->addSaddle(capacity, scaleMin, scaleMax);
        }
        DataTableManager::close(filename);
    }
}

void MountValidScaleRangeTable::install(const char *filename)
{
    loadTableData(filename);
    s_installed = true;
    ExitChain::add(removeAtExit, "MountValidScaleRangeTable");
}

void MountValidScaleRangeTable::remove()
{
    for (CreatureMap::iterator it = s_creatures.begin(); it != s_creatures.end(); ++it)
        delete it->second;
    s_creatures.clear();
    s_installed = false;
}

bool MountValidScaleRangeTable::isInstalled() { return s_installed; }

MountValidScaleRangeTable::MountabilityStatus MountValidScaleRangeTable::doesCreatureSupportScaleAndSaddleCapacity(const CrcString &creatureAppearanceName, float creatureScale, int saddleCapacity)
{
    const MountableCreature *creature = findCreature(creatureAppearanceName);
    if (!creature)
        return MS_speciesUnmountable;
    const int count = creature->getNumberOfSeatConfigurations();
    for (int i = 0; i < count; ++i)
    {
        int capacity = 0;
        float scaleMin = 0.0f, scaleMax = 0.0f;
        creature->getSeatConfiguration(i, capacity, scaleMin, scaleMax);
        if (capacity == saddleCapacity)
            return (scaleMin <= creatureScale && creatureScale <= scaleMax) ? MS_creatureMountable : MS_speciesMountableScaleOutOfRange;   // fcomp/test ah,0x41/jp in the original: inclusive on both ends, NaN fails
    }
    return MS_speciesMountableSeatingCapacityUnsupported;
}

int MountValidScaleRangeTable::getCreatureCount() { return static_cast<int>(s_creatures.size()); }

const CrcString &MountValidScaleRangeTable::getCreatureName(int index)  // no range check in the binary: walks the tree `index` steps
{
    CreatureMap::const_iterator it = s_creatures.begin();
    std::advance(it, index);
    if (!it->second)
        return PersistentCrcString::getEmpty();
    return it->second->getName();
}

bool MountValidScaleRangeTable::getScaleRangeForCreatureAndSaddleCapacity(const CrcString &creatureAppearanceName, int saddleCapacity, float &minimumScale, float &maximumScale)
{
    const MountableCreature *creature = findCreature(creatureAppearanceName);
    if (!creature)
        return false;
    const int count = creature->getNumberOfSeatConfigurations();
    for (int i = 0; i < count; ++i)
    {
        int capacity = 0;
        float scaleMin = 0.0f, scaleMax = 0.0f;
        creature->getSeatConfiguration(i, capacity, scaleMin, scaleMax);
        if (capacity == saddleCapacity)
        {
            minimumScale = scaleMin;
            maximumScale = scaleMax;
            return true;
        }
    }
    return false;
}
