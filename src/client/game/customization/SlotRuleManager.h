// SlotRuleManager.h -- the data file customization/slot_rule_manager.iff: which slot rule drives which customization variable.
//
#ifndef SWG_CLIENT_GAME_CUSTOMIZATION_SLOTRULEMANAGER_H
#define SWG_CLIENT_GAME_CUSTOMIZATION_SLOTRULEMANAGER_H

#include "SlotId.h"

#include <string>

class CustomizationData;
class Iff;
class SlotRule;

class SlotRuleManager
{
public:
    struct Rule
    {
        SlotId      slotId;          // +0
        std::string variableName;    // +4
        SlotRule   *slotRule;        // +0x10 (owned)
        Rule(SlotId id, const std::string &name, SlotRule *rule);
        ~Rule();
    private:
        Rule(const Rule &);
        Rule &operator=(const Rule &);
    };

    static void install(char const *dataFilename);
    static void remove();
    static bool isInstalled();
    static void load(Iff &iff);                                                     // exposed for tests
    static int  getRuleCount();
    static Rule const &getRule(int ruleIndex);
    static SlotId const &getSlotRequiredForRule(int ruleIndex);
    static void addCustomizationVariableForRule(int ruleIndex, CustomizationData &customizationData);
};

#endif
