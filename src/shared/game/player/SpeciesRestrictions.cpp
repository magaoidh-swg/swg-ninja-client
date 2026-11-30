#include "SpeciesRestrictions.h"
#include "Crc.h"
#include "DataTableManager.h"
#include <map>

namespace
{
    std::map<uint32_t, uint32_t> s_restrictions;
}

bool SpeciesRestrictions::canCreateCharacter(uint32_t gameFeatureBits, uint32_t serverTemplateCrc)
{
    // uses insert, so the first row for each CRC wins. Its read gate
    // is never set in the available code: repeated cached-table scans are kept.
    DataTable *const table = DataTableManager::getTable("datatables/creation/species_account_features_restrictions.iff", true);
    if (table)
        for (int row = 0; row < table->getNumRows(); ++row)
            // calls raw Crc::calculate: case is significant.
            s_restrictions.insert(std::make_pair(Crc::calculate(table->getStringValue("objectTemplate", row).c_str()),
                                                 static_cast<uint32_t>(table->getIntValue("requiredGameFeatures", row))));
    const auto found = s_restrictions.find(serverTemplateCrc);
    return found == s_restrictions.end() || (found->second & gameFeatureBits) == found->second;
}

void SpeciesRestrictions::clear() { s_restrictions.clear(); }
