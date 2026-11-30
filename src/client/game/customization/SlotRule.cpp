// SlotRule.cpp -- see SlotRule.h.
#include "SlotRule.h"

#include "CrcName.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "SlotId.h"
#include "SlotIdManager.h"
#include "Tag.h"

#include <map>
#include <string>
#include <utility>

namespace
{
    typedef SlotRule *(*CreateFunction)(Iff &iff);
    typedef std::map<Tag, CreateFunction> CreateFunctionMap;

    const Tag TAG_ANDT = TAG_STR("ANDT");
    const Tag TAG_NEGT = TAG_STR("NEGT");
    const Tag TAG_ORTS = TAG_STR("ORTS");
    const Tag TAG_SLOT = TAG_STR("SLOT");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG_STR("INFO");

    bool              s_installed;
    CreateFunctionMap s_createFunctionMap;

    // Fatal text with the version tag the way the original prints it (non alphanumeric bytes become '?')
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

    void registerRule(Tag tag, CreateFunction function, const char *failureText)
    {
        if (!s_createFunctionMap.insert(std::make_pair(tag, function)).second)
            Fatal("%s", failureText);
    }

    // ------------------------------------------------------------------------------------------------------------------
    // SlotOccupiedRule
    class SlotOccupiedRule : public SlotRule
    {
    public:
        static SlotRule *create(Iff &iff) { return new SlotOccupiedRule(iff); }
        virtual ~SlotOccupiedRule() {}
        virtual bool test(SlotRuleContainer const &container) const
        {
            int errorCode = 0;
            return container.hasSlot(m_slotId) && !container.isSlotEmpty(m_slotId, errorCode);
        }
    private:
        explicit SlotOccupiedRule(Iff &iff) : SlotRule(), m_slotId(SlotId::invalid)
        {
            iff.enterForm(TAG_SLOT);
            const Tag version = iff.getCurrentName();
            if (version == TAG_0000)
                load_0000(iff);
            else
                Fatal("Unsupported SlotOccupiedRule version [%s].", tagText(version).c_str());
            iff.exitForm();
        }
        void load_0000(Iff &iff)
        {
            iff.enterForm(TAG_0000);
            iff.enterChunk(TAG_INFO);
            std::string slotName = iff.read_string();
            if (slotName.size() > 254)   // char slotName[255] in the original
                slotName.resize(254);
            m_slotId = SlotIdManager::findSlotId(CrcName(slotName));
            if (m_slotId == SlotId::invalid)
                Fatal("SlotOccupiedRule specified slot name [%s] unknown to the system.", slotName.c_str());
            iff.exitChunk();
            iff.exitForm();
        }
        SlotId m_slotId;   // +4
    };

    // ------------------------------------------------------------------------------------------------------------------
    // NegateRule
    class NegateRule : public SlotRule
    {
    public:
        static SlotRule *create(Iff &iff) { return new NegateRule(iff); }
        virtual ~NegateRule() { delete m_negatedRule; }
        virtual bool test(SlotRuleContainer const &container) const { return !m_negatedRule->test(container); }
    private:
        explicit NegateRule(Iff &iff) : SlotRule(), m_negatedRule(nullptr)
        {
            iff.enterForm(TAG_NEGT);
            const Tag version = iff.getCurrentName();
            if (version == TAG_0000)
                load_0000(iff);
            else
                Fatal("Unsupported NegateRule version [%s].", tagText(version).c_str());
            iff.exitForm();
        }
        void load_0000(Iff &iff)
        {
            iff.enterForm(TAG_0000);
            m_negatedRule = SlotRule::create(iff);
            if (!m_negatedRule)
                Fatal("NegateRule specified null negated rule.");
            iff.exitForm();
        }
        SlotRule *m_negatedRule;   // +4
    };

    // ------------------------------------------------------------------------------------------------------------------
    // AndRule
    class AndRule : public SlotRule
    {
    public:
        static SlotRule *create(Iff &iff) { return new AndRule(iff); }
        virtual ~AndRule()
        {
            delete m_rule1;
            delete m_rule2;
        }
        virtual bool test(SlotRuleContainer const &container) const { return m_rule1->test(container) && m_rule2->test(container); }
    private:
        explicit AndRule(Iff &iff) : SlotRule(), m_rule1(nullptr), m_rule2(nullptr)
        {
            iff.enterForm(TAG_ANDT);
            const Tag version = iff.getCurrentName();
            if (version == TAG_0000)
                load_0000(iff);
            else
                Fatal("Unsupported AndRule version [%s].", tagText(version).c_str());
            iff.exitForm();
        }
        void load_0000(Iff &iff)
        {
            iff.enterForm(TAG_0000);
            m_rule1 = SlotRule::create(iff);
            if (!m_rule1)
                Fatal("AndRule specified null rule for first rule.");
            m_rule2 = SlotRule::create(iff);
            if (!m_rule2)
                Fatal("AndRule specified null rule for second rule.");
            iff.exitForm();
        }
        SlotRule *m_rule1;   // +4
        SlotRule *m_rule2;   // +8
    };

    // ------------------------------------------------------------------------------------------------------------------
    // OrRule
    class OrRule : public SlotRule
    {
    public:
        static SlotRule *create(Iff &iff) { return new OrRule(iff); }
        virtual ~OrRule()
        {
            delete m_rule1;
            delete m_rule2;
        }
        virtual bool test(SlotRuleContainer const &container) const { return m_rule1->test(container) || m_rule2->test(container); }
    private:
        explicit OrRule(Iff &iff) : SlotRule(), m_rule1(nullptr), m_rule2(nullptr)
        {
            iff.enterForm(TAG_ORTS);
            const Tag version = iff.getCurrentName();
            if (version == TAG_0000)
                load_0000(iff);
            else
                Fatal("Unsupported OrRule version [%s].", tagText(version).c_str());
            iff.exitForm();
        }
        void load_0000(Iff &iff)
        {
            iff.enterForm(TAG_0000);
            m_rule1 = SlotRule::create(iff);
            if (!m_rule1)
                Fatal("OrRule specified null slot rule for first rule.");
            m_rule2 = SlotRule::create(iff);
            if (!m_rule2)
                Fatal("OrRule specified null slot rule for second rule.");
            iff.exitForm();
        }
        SlotRule *m_rule1;   // +4
        SlotRule *m_rule2;   // +8
    };
}

SlotRule::SlotRule()
{
}

SlotRule::~SlotRule()
{
}

// the four rule types register
void SlotRule::install()
{
    registerRule(TAG_SLOT, &SlotOccupiedRule::create, "Failed to install SlotOccupiedRule.");
    registerRule(TAG_NEGT, &NegateRule::create, "Failed to install NegateRule.");
    registerRule(TAG_ANDT, &AndRule::create, "Failed to install AndRule.");
    registerRule(TAG_ORTS, &OrRule::create, "Failed to install OrRule.");
    s_installed = true;
    ExitChain::add(&SlotRule::remove, "SlotRule", 0, false);
}

// each rule type unregisters itself
void SlotRule::remove()
{
    s_createFunctionMap.clear();
    s_installed = false;
}

bool SlotRule::isInstalled() { return s_installed; }

SlotRule *SlotRule::create(Iff &iff)
{
    const Tag name = iff.getCurrentName();
    CreateFunctionMap::const_iterator it = s_createFunctionMap.find(name);
    if (it == s_createFunctionMap.end())
    {
        Fatal("Data error: cannot load unregistered slot rule [%s].", tagText(name).c_str());
        return nullptr;
    }
    return (*it->second)(iff);
}
