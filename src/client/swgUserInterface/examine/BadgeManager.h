// BadgeManager.h -- the badge table of the client: datatables/badge/badge_map.iff (badge index -> badge key) and the localized texts of the badges a character owns.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_BADGEMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_BADGEMANAGER_H

#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class BadgeManager
{
public:
    static const char *const DefaultTableName;     // "datatables/badge/badge_map.iff"
    static const int WordCount = 15;               // a badge bit mask is 15 words (0x3c bytes)

    static void install(const char *tableName = DefaultTableName);
    static void remove();                                                                // the atexit function and the table path destructor
    static bool isInstalled();

    static std::vector<Unicode::String> getBadgeNames(const std::vector<uint32_t> &words);
    static std::vector<Unicode::String> getBadgeDescriptions(const std::vector<uint32_t> &words);
    static bool isBadgeShown(const Unicode::String &description);

    // test access
    static size_t getBadgeCount();
    static bool findBadgeKey(int index, std::string &key);
};

#endif
