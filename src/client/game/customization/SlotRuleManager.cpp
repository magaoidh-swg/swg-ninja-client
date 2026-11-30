// SlotRuleManager.cpp -- see SlotRuleManager.h.
#include "SlotRuleManager.h"

#include "CrcName.h"
#include "CustomizationData.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffSource.h"
#include "SlotCustomizationVariable.h"
#include "SlotIdManager.h"
#include "SlotRule.h"
#include "Tag.h"

#include <string>
#include <vector>

namespace
{
    const Tag TAG_SRMG = TAG_STR("SRMG");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_BIND = TAG_STR("BIND");
    const Tag TAG_INFO = TAG_STR("INFO");

    std::vector<SlotRuleManager::Rule *> s_rules;
    bool s_installed;

    const size_t cs_maxNameLength = 254;

    std::string tagText(Tag tag)
    {
        std::string s;
        for (int shift = 24; shift >= 0; shift -= 8)
        {
            const int c = static_cast<int>((tag >> shift) & 0xff);
            s.push_back((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ? static_cast<char>(c) : '?');
        }
        return s;
    }

    void load_0000(Iff &iff)
    {
        iff.enterForm(TAG_0000);
        while (!iff.atEndOfForm())
        {
            iff.enterForm(TAG_BIND);
            iff.enterChunk(TAG_INFO);
            std::string slotName = iff.read_string();
            std::string variableName = iff.read_string();
            if (slotName.size() > cs_maxNameLength)
                slotName.resize(cs_maxNameLength);
            if (variableName.size() > cs_maxNameLength)
                variableName.resize(cs_maxNameLength);
            const SlotId slotId = SlotIdManager::findSlotId(CrcName(slotName));
            if (slotId == SlotId::invalid)
                Fatal("SlotRuleManager: initialization file specified non-existing slot name [%s].", slotName.c_str());
            iff.exitChunk();
            SlotRule *const rule = SlotRule::create(iff);
            s_rules.push_back(new SlotRuleManager::Rule(slotId, variableName, rule));
            iff.exitForm();
        }
        iff.exitForm();
    }
}

SlotRuleManager::Rule::Rule(SlotId id, const std::string &name, SlotRule *rule)
    : slotId(id), variableName(name), slotRule(rule)
{
}

SlotRuleManager::Rule::~Rule()
{
    delete slotRule;
}

void SlotRuleManager::load(Iff &iff)
{
    iff.enterForm(TAG_SRMG);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
    {
        load_0000(iff);
        iff.exitForm();
        return;
    }
    Fatal("SlotRuleManager: unsupported file version [%s].", tagText(version).c_str());
    iff.exitForm();
}

void SlotRuleManager::install(char const *dataFilename)
{
    Iff iff;
    if (!IffSource::open(dataFilename, iff, true))
        Fatal("SlotRuleManager: required initialization file [%s] not found.", dataFilename);
    load(iff);
    s_installed = true;
    ExitChain::add(&SlotRuleManager::remove, "SlotRuleManager", 0, false);
}

void SlotRuleManager::remove()
{
    s_installed = false;
    for (size_t i = 0; i < s_rules.size(); ++i)
        delete s_rules[i];
    s_rules.clear();
}

bool SlotRuleManager::isInstalled() { return s_installed; }

int SlotRuleManager::getRuleCount() { return static_cast<int>(s_rules.size()); }

SlotRuleManager::Rule const &SlotRuleManager::getRule(int ruleIndex) { return *s_rules[static_cast<size_t>(ruleIndex)]; }

SlotId const &SlotRuleManager::getSlotRequiredForRule(int ruleIndex) { return s_rules[static_cast<size_t>(ruleIndex)]->slotId; }

// a SlotCustomizationVariable for the rule, added under the rule's variable name
void SlotRuleManager::addCustomizationVariableForRule(int ruleIndex, CustomizationData &customizationData)
{
    const Rule *const rule = s_rules[static_cast<size_t>(ruleIndex)];
    customizationData.addVariableTakeOwnership(rule->variableName, new SlotCustomizationVariable(rule->slotRule));
}
