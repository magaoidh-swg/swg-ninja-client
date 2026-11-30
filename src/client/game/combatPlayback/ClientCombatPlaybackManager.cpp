// ClientCombatPlaybackManager.cpp -- see ClientCombatPlaybackManager.h.
#include "ClientCombatPlaybackManager.h"

#include "ClientCombatActionInfo.h"
#include "CombatPlaybackExternals.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "PlaybackScriptManager.h"
#include "PlaybackScriptTemplate.h"
#include "PlaybackScriptTemplateList.h"
#include "PriorityPlaybackScriptManager.h"
#include "Random.h"
#include "TreeFile.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace
{
    const Tag TAG_AEPS = TAG_STR("AEPS");
    const Tag TAG_ATRG = TAG_STR("ATRG");
    const Tag TAG_ATYP = TAG_STR("ATYP");
    const Tag TAG_AWPN = TAG_STR("AWPN");
    const Tag TAG_CBTM = TAG_STR("CBTM");
    const Tag TAG_DAMG = TAG_STR("DAMG");
    const Tag TAG_DDFS = TAG_STR("DDFS");
    const Tag TAG_DDSP = TAG_STR("DDSP");
    const Tag TAG_DEPS = TAG_STR("DEPS");
    const Tag TAG_DISP = TAG_STR("DISP");
    const Tag TAG_DTYP = TAG_STR("DTYP");
    const Tag TAG_ENTR = TAG_STR("ENTR");
    const Tag TAG_FLOT = TAG_STR("FLOT");
    const Tag TAG_INT  = TAG_STR("INT ");
    const Tag TAG_KEY  = TAG_STR("KEY ");
    const Tag TAG_NAME = TAG_STR("NAME");
    const Tag TAG_POST = TAG_STR("POST");
    const Tag TAG_PROB = TAG_STR("PROB");
    const Tag TAG_RAND = TAG_STR("RAND");
    const Tag TAG_SNGL = TAG_STR("SNGL");
    const Tag TAG_STRN = TAG_STR("STRN");
    const Tag TAG_TRBF = TAG_STR("TRBF");
    const Tag TAG_TYPE = TAG_STR("TYPE");
    const Tag TAG_VARS = TAG_STR("VARS");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");

    // Postures::Dead / Incapacitated (swgSharedUtility Postures.def; the binary compares with 0xe / 0xd)
    const int cs_postureIncapacitated = 0xd;
    const int cs_postureDead = 0xe;

    // float 0x33480000 (= 100 * 2^-31): the scale of the random roll (the roll is `fild random * scale`, rounded once to a float)
    const float cs_rollScale = 4.6566128730773926e-08f;

    // the (createFunction[postLoadFunction]) constructors of the binding (an aggregate here)
    struct VariableFillerBinding
    {
        ClientCombatPlaybackManager::VariableFillerCreateFunction createFunction;
        ClientCombatPlaybackManager::VariableFillerPostLoadFunction postLoadFunction;
    };

    typedef std::map<Tag, VariableFillerBinding> VariableFillerBindingMap;
    typedef std::map<uint32_t, ClientCombatPlaybackManager::ScriptSelector *> ScriptSelectorMap;
    typedef std::set<CrcLowerString> CrcLowerStringSet;
    typedef std::vector<ClientCombatPlaybackManager::ScriptSelector *> ScriptSelectorVector;
    typedef std::vector<const PlaybackScriptTemplate *> PlaybackScriptTemplateVector;

    bool                         s_installed = false;
    bool                         s_logCombatManagerActivity = false;
    VariableFillerBindingMap     s_variableFillerBindingMap;
    ScriptSelectorMap            s_scriptSelectorMap;
    CrcLowerStringSet            s_playbackScriptTemplateNames;
    PlaybackScriptTemplateVector s_preloadedPlaybackScriptTemplates;
    PlaybackScriptManager::ConstPlaybackScriptVector s_playbackScriptVector;
    const TreeFile              *s_fileSystem = nullptr;

    void destroySelectors(ScriptSelectorVector &selectors)
    {
        for (ScriptSelectorVector::iterator i = selectors.begin(); i != selectors.end(); ++i)
            delete *i;
        selectors.clear();
    }

    // Iff::enterForm(tag, true) of the original returns false without moving when the next block is not that form (the code then reads from the wrong
    // level).  The reconstruction stops with a Fatal instead.
    void enterFormRequired(Iff &iff, Tag tag)
    {
        if (!iff.enterForm(tag))
            Fatal("ClientCombatPlaybackManager: expected FORM [%s]", tagToString(tag).c_str());
    }
    void enterChunkRequired(Iff &iff, Tag tag)
    {
        if (!iff.enterChunk(tag))
            Fatal("ClientCombatPlaybackManager: expected chunk [%s]", tagToString(tag).c_str());
    }

    // `a_selectors[index]` with the indexing of the original table access, but a negative / too large index reads as "no selector"
    ClientCombatPlaybackManager::ScriptSelector *selectorAt(const ScriptSelectorVector &selectors, int index)
    {
        if (index < 0 || static_cast<size_t>(index) >= selectors.size())
            return nullptr;
        return selectors[static_cast<size_t>(index)];
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // VariableFiller family

    class BaseStringVariableFiller : public ClientCombatPlaybackManager::VariableFiller
    {
    public:
        virtual void fillPlaybackScriptVariable(PlaybackScript &playbackScript) const
        {
            playbackScript.setStringVariable(getVariableTag(), m_value);
        }
        const std::string &getValue() const { return m_value; }
    protected:
        BaseStringVariableFiller(const Tag &variableTag, const char *value) : VariableFiller(variableTag), m_value(value) {}
    private:
        std::string m_value;                                                              // +8
    };

    class StringVariableFiller : public BaseStringVariableFiller
    {
    public:
        static void install();
        static void remove();
        static ClientCombatPlaybackManager::VariableFiller *create(Iff &iff)
        {
            enterChunkRequired(iff, TAG_STRN);
            const Tag variableTag = iff.read_uint32();
            const std::string value = iff.read_string();     // read into a 1024 byte stack buffer by the original (Iff::read_string(buffer, 1023))
            iff.exitChunk();
            return new StringVariableFiller(variableTag, value.c_str());
        }
    private:
        StringVariableFiller(const Tag &variableTag, const char *value) : BaseStringVariableFiller(variableTag, value) {}
    };

    class FloatVariableFiller : public ClientCombatPlaybackManager::VariableFiller
    {
    public:
        static void install();
        static void remove();
        static ClientCombatPlaybackManager::VariableFiller *create(Iff &iff)
        {
            enterChunkRequired(iff, TAG_FLOT);
            const Tag variableTag = iff.read_uint32();
            const float value = iff.read_float();
            iff.exitChunk();
            return new FloatVariableFiller(variableTag, value);
        }
        virtual void fillPlaybackScriptVariable(PlaybackScript &playbackScript) const
        {
            playbackScript.setFloatVariable(getVariableTag(), m_value);
        }
        float getValue() const { return m_value; }
    private:
        FloatVariableFiller(const Tag &variableTag, float value) : VariableFiller(variableTag), m_value(value) {}
        float m_value;                                                                    // +8
    };

    class IntVariableFiller : public ClientCombatPlaybackManager::VariableFiller
    {
    public:
        static void install();
        static void remove();
        static ClientCombatPlaybackManager::VariableFiller *create(Iff &iff)
        {
            enterChunkRequired(iff, TAG_INT);
            const Tag variableTag = iff.read_uint32();
            const int value = iff.read_int32();
            iff.exitChunk();
            return new IntVariableFiller(variableTag, value);
        }
        virtual void fillPlaybackScriptVariable(PlaybackScript &playbackScript) const
        {
            playbackScript.setIntVariable(getVariableTag(), m_value, false);
        }
        int getValue() const { return m_value; }
    private:
        IntVariableFiller(const Tag &variableTag, int value) : VariableFiller(variableTag), m_value(value) {}
        int m_value;                                                                      // +8
    };

    void StringVariableFiller::install() { ClientCombatPlaybackManager::registerVariableFiller(TAG_STRN, create); }
    void StringVariableFiller::remove() { ClientCombatPlaybackManager::deregisterVariableFiller(TAG_STRN); }
    void FloatVariableFiller::install() { ClientCombatPlaybackManager::registerVariableFiller(TAG_FLOT, create); }
    void FloatVariableFiller::remove() { ClientCombatPlaybackManager::deregisterVariableFiller(TAG_FLOT); }
    void IntVariableFiller::install() { ClientCombatPlaybackManager::registerVariableFiller(TAG_INT, create); }
    void IntVariableFiller::remove() { ClientCombatPlaybackManager::deregisterVariableFiller(TAG_INT); }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // ScriptSelector family

    // vtable; sizeof 0x24: +4 CrcLowerString name, +0x14 vector<VariableFiller *>, +0x20 int priority
    class SingleScriptSelector : public ClientCombatPlaybackManager::ScriptSelector
    {
    public:
        static ClientCombatPlaybackManager::ScriptSelector *create_0002(Iff &iff);

        SingleScriptSelector(const char *playbackScriptTemplateName, int scriptPriority) :
            m_playbackScriptTemplateName(playbackScriptTemplateName), m_variableFillers(), m_scriptPriority(scriptPriority) {}
        virtual ~SingleScriptSelector()
        {
            for (std::vector<ClientCombatPlaybackManager::VariableFiller *>::iterator i = m_variableFillers.begin(); i != m_variableFillers.end(); ++i)
                delete *i;
        }
        void addVariableFiller(ClientCombatPlaybackManager::VariableFiller *variableFiller) { m_variableFillers.push_back(variableFiller); }

        virtual void addPlaybackScriptNames(CrcLowerStringSet &scriptNames) const
        {
            scriptNames.insert(m_playbackScriptTemplateName);
        }
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const;

        const CrcLowerString &getPlaybackScriptTemplateName() const { return m_playbackScriptTemplateName; }
        int getScriptPriority() const { return m_scriptPriority; }
        const std::vector<ClientCombatPlaybackManager::VariableFiller *> &getVariableFillers() const { return m_variableFillers; }

    private:
        CrcLowerString m_playbackScriptTemplateName;
        std::vector<ClientCombatPlaybackManager::VariableFiller *> m_variableFillers;
        int m_scriptPriority;
    };

    // vtable; sizeof 0x1c: +4 vector<ScriptSelector *>, +0x10 vector<float> cumulativeProbability
    class RandomScriptSelector : public ClientCombatPlaybackManager::ScriptSelector
    {
    public:
        static ClientCombatPlaybackManager::ScriptSelector *create_0002(Iff &iff);

        RandomScriptSelector(const ScriptSelectorVector &scriptSelectors, const std::vector<float> &cumulativeProbability) :
            m_scriptSelectors(scriptSelectors), m_cumulativeProbability(cumulativeProbability) {}
        virtual ~RandomScriptSelector() { destroySelectors(m_scriptSelectors); }

        virtual void addPlaybackScriptNames(CrcLowerStringSet &scriptNames) const
        {
            for (ScriptSelectorVector::const_iterator i = m_scriptSelectors.begin(); i != m_scriptSelectors.end(); ++i)
                if (*i)
                    (*i)->addPlaybackScriptNames(scriptNames);
        }
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const;

        const ScriptSelectorVector &getSelectors() const { return m_scriptSelectors; }
        const std::vector<float> &getCumulativeProbability() const { return m_cumulativeProbability; }

    private:
        ScriptSelectorVector m_scriptSelectors;
        std::vector<float>   m_cumulativeProbability;
    };

    // vtable (abstract): sizeof 0x14: +4 vector<ScriptSelector *>, +0x10 int defaultTypeIndex
    class BaseTypeScriptSelector : public ClientCombatPlaybackManager::ScriptSelector
    {
    public:
        static void load_0002(Iff &iff, Tag formTag, ScriptSelectorVector &scriptSelectors, int &defaultTypeIndex)
        {
            scriptSelectors.assign(static_cast<size_t>(ClientCombatPlaybackManager::AT_count), nullptr);
            defaultTypeIndex = 0;
            enterFormRequired(iff, formTag);
            while (!iff.atEndOfForm())
            {
                enterFormRequired(iff, TAG_ENTR);
                enterChunkRequired(iff, TAG_TYPE);
                const int typeIndex = iff.read_int16();
                defaultTypeIndex = typeIndex;                    // the default is the last entry of the list
                iff.exitChunk();
                ClientCombatPlaybackManager::ScriptSelector *const selector = ClientCombatPlaybackManager::ScriptSelector::create_generic_0002(iff);
                if (typeIndex >= 0 && typeIndex < static_cast<int>(scriptSelectors.size()))
                    scriptSelectors[static_cast<size_t>(typeIndex)] = selector;
                else
                {
                    Fatal("ClientCombatPlaybackManager: appearance type index [%d] out of range", typeIndex);   // the original writes past the table
                    delete selector;
                }
                iff.exitForm();
            }
            iff.exitForm();
        }

        BaseTypeScriptSelector(const ScriptSelectorVector &scriptSelectors, int defaultTypeIndex) : m_scriptSelectors(scriptSelectors), m_defaultTypeIndex(defaultTypeIndex) {}
        virtual ~BaseTypeScriptSelector() { destroySelectors(m_scriptSelectors); }

        int getDefaultTypeIndex() const { return m_defaultTypeIndex; }
        virtual void addPlaybackScriptNames(CrcLowerStringSet &scriptNames) const
        {
            for (ScriptSelectorVector::const_iterator i = m_scriptSelectors.begin(); i != m_scriptSelectors.end(); ++i)
                if (*i)
                    (*i)->addPlaybackScriptNames(scriptNames);
        }
        void createPlaybackScriptByTypeIndex(int typeIndex, const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
        {
            ClientCombatPlaybackManager::ScriptSelector *scriptSelector = selectorAt(m_scriptSelectors, typeIndex);
            if (!scriptSelector)
                scriptSelector = selectorAt(m_scriptSelectors, m_defaultTypeIndex);       // no selector for the type: the default entry
            if (!scriptSelector)
            {
                WarningStrictFatal("failed to resolve BaseTypeScriptSelector for combatant type [%d].", typeIndex);
                playbackScript = nullptr;
                return;
            }
            scriptSelector->createPlaybackScript(info, playbackScript);
        }

        const ScriptSelectorVector &getSelectors() const { return m_scriptSelectors; }

    private:
        ScriptSelectorVector m_scriptSelectors;
        int m_defaultTypeIndex;
    };

    class AttackerTypeScriptSelector : public BaseTypeScriptSelector
    {
    public:
        static ClientCombatPlaybackManager::ScriptSelector *create_0002(Iff &iff)
        {
            ScriptSelectorVector scriptSelectors;
            int defaultTypeIndex = 0;
            load_0002(iff, TAG_ATYP, scriptSelectors, defaultTypeIndex);
            return new AttackerTypeScriptSelector(scriptSelectors, defaultTypeIndex);
        }
        AttackerTypeScriptSelector(const ScriptSelectorVector &s, int d) : BaseTypeScriptSelector(s, d) {}
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
        {
            const Object *const object = info.getAttacker();
            const int typeIndex = object ? ClientCombatPlaybackManager::getAppearanceTypeIndex(*object) : getDefaultTypeIndex();
            createPlaybackScriptByTypeIndex(typeIndex, info, playbackScript);
        }
    };

    class DefenderTypeScriptSelector : public BaseTypeScriptSelector
    {
    public:
        static ClientCombatPlaybackManager::ScriptSelector *create_0002(Iff &iff)
        {
            ScriptSelectorVector scriptSelectors;
            int defaultTypeIndex = 0;
            load_0002(iff, TAG_DTYP, scriptSelectors, defaultTypeIndex);
            return new DefenderTypeScriptSelector(scriptSelectors, defaultTypeIndex);
        }
        DefenderTypeScriptSelector(const ScriptSelectorVector &s, int d) : BaseTypeScriptSelector(s, d) {}
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
        {
            const Object *const object = info.getDefender();
            const int typeIndex = object ? ClientCombatPlaybackManager::getAppearanceTypeIndex(*object) : getDefaultTypeIndex();
            createPlaybackScriptByTypeIndex(typeIndex, info, playbackScript);
        }
    };

    // vtable (abstract): sizeof 0x14: +4 vector<ScriptSelector *>, +0x10 int defaultPostureIndex
    class BasePostureScriptSelector : public ClientCombatPlaybackManager::ScriptSelector
    {
    public:
        static void load_0002(Iff &iff, Tag formTag, ScriptSelectorVector &scriptSelectors, int &defaultPostureIndex)
        {
            const size_t postureCount = static_cast<size_t>(ClientCombatActionInfo::getPostureCount());
            scriptSelectors.assign(postureCount, nullptr);
            defaultPostureIndex = 0;
            enterFormRequired(iff, formTag);
            while (!iff.atEndOfForm())
            {
                enterFormRequired(iff, TAG_ENTR);
                enterChunkRequired(iff, TAG_POST);
                int postureIndex = iff.read_int16();
                if (postureIndex < 0)
                    postureIndex = findNullScriptSelectorIndex(scriptSelectors);   // a negative index is the default entry: the first free slot
                defaultPostureIndex = postureIndex;                                          // the default is the last entry of the list
                iff.exitChunk();
                ClientCombatPlaybackManager::ScriptSelector *const selector = ClientCombatPlaybackManager::ScriptSelector::create_generic_0002(iff);
                if (postureIndex >= 0 && postureIndex < static_cast<int>(scriptSelectors.size()))
                    scriptSelectors[static_cast<size_t>(postureIndex)] = selector;
                else
                {
                    Fatal("ClientCombatPlaybackManager: posture index [%d] out of range", postureIndex);   // the original writes past the table
                    delete selector;
                }
                iff.exitForm();
            }
            iff.exitForm();
        }

        BasePostureScriptSelector(const ScriptSelectorVector &scriptSelectors, int defaultPostureIndex) : m_scriptSelectors(scriptSelectors), m_defaultPostureIndex(defaultPostureIndex) {}
        virtual ~BasePostureScriptSelector() { destroySelectors(m_scriptSelectors); }

        int getDefaultPostureIndex() const { return m_defaultPostureIndex; }
        const ScriptSelectorVector &getSelectors() const { return m_scriptSelectors; }
        virtual void addPlaybackScriptNames(CrcLowerStringSet &scriptNames) const
        {
            for (ScriptSelectorVector::const_iterator i = m_scriptSelectors.begin(); i != m_scriptSelectors.end(); ++i)
                if (*i)
                    (*i)->addPlaybackScriptNames(scriptNames);
        }
        void createPlaybackScriptByPostureIndex(int postureIndex, const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
        {
            ClientCombatPlaybackManager::ScriptSelector *scriptSelector = selectorAt(m_scriptSelectors, postureIndex);
            // dead and incapacitated are treated alike: a missing DEAD selector falls back to INCAPACITATED
            if (!scriptSelector && postureIndex == cs_postureDead)
                scriptSelector = selectorAt(m_scriptSelectors, cs_postureIncapacitated);
            if (!scriptSelector)
                scriptSelector = selectorAt(m_scriptSelectors, m_defaultPostureIndex);
            if (!scriptSelector)
            {
                WarningStrictFatal("failed to resolve BasePostureScriptSelector for posture id [%d].", postureIndex);
                playbackScript = nullptr;
                return;
            }
            scriptSelector->createPlaybackScript(info, playbackScript);
        }

    private:
        static int findNullScriptSelectorIndex(const ScriptSelectorVector &selectors)
        {
            for (size_t i = 0; i < selectors.size(); ++i)
                if (!selectors[i])
                    return static_cast<int>(i);
            return -1;
        }
        ScriptSelectorVector m_scriptSelectors;
        int m_defaultPostureIndex;
    };

    class AttackerEndPostureScriptSelector : public BasePostureScriptSelector
    {
    public:
        static ClientCombatPlaybackManager::ScriptSelector *create_0002(Iff &iff)
        {
            ScriptSelectorVector scriptSelectors;
            int defaultPostureIndex = 0;
            load_0002(iff, TAG_AEPS, scriptSelectors, defaultPostureIndex);
            return new AttackerEndPostureScriptSelector(scriptSelectors, defaultPostureIndex);
        }
        AttackerEndPostureScriptSelector(const ScriptSelectorVector &s, int d) : BasePostureScriptSelector(s, d) {}
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
        {
            const int postureIndex = info.getAttacker() ? info.getAttackerPostureEnd() : getDefaultPostureIndex();
            createPlaybackScriptByPostureIndex(postureIndex, info, playbackScript);
        }
    };

    class DefenderEndPostureScriptSelector : public BasePostureScriptSelector
    {
    public:
        static ClientCombatPlaybackManager::ScriptSelector *create_0002(Iff &iff)
        {
            ScriptSelectorVector scriptSelectors;
            int defaultPostureIndex = 0;
            load_0002(iff, TAG_DEPS, scriptSelectors, defaultPostureIndex);
            return new DefenderEndPostureScriptSelector(scriptSelectors, defaultPostureIndex);
        }
        DefenderEndPostureScriptSelector(const ScriptSelectorVector &s, int d) : BasePostureScriptSelector(s, d) {}
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
        {
            const int postureIndex = info.getDefender() ? info.getDefenderPostureEnd() : getDefaultPostureIndex();
            createPlaybackScriptByPostureIndex(postureIndex, info, playbackScript);
        }
    };

    // vtable; sizeof 0x14: +4 vector<ScriptSelector *> (ClientCombatActionInfo::DD_count entries), +0x10 int defaultDispositionIndex
    class DefenderDispositionScriptSelector : public ClientCombatPlaybackManager::ScriptSelector
    {
    public:
        static ClientCombatPlaybackManager::ScriptSelector *create_0002(Iff &iff)
        {
            ScriptSelectorVector scriptSelectors(static_cast<size_t>(ClientCombatActionInfo::DD_count), nullptr);
            int defaultDispositionIndex = 0;
            enterFormRequired(iff, TAG_DDSP);
            while (!iff.atEndOfForm())
            {
                enterFormRequired(iff, TAG_ENTR);
                enterChunkRequired(iff, TAG_DISP);
                int dispositionIndex = iff.read_int16();
                if (dispositionIndex < 0)
                {
                    dispositionIndex = -1;                                                  // the first free slot
                    for (size_t i = 0; i < scriptSelectors.size(); ++i)
                        if (!scriptSelectors[i])
                        {
                            dispositionIndex = static_cast<int>(i);
                            break;
                        }
                }
                defaultDispositionIndex = dispositionIndex;                                // the default is the last entry of the list
                iff.exitChunk();
                ClientCombatPlaybackManager::ScriptSelector *const selector = ClientCombatPlaybackManager::ScriptSelector::create_generic_0002(iff);
                if (dispositionIndex >= 0 && dispositionIndex < static_cast<int>(scriptSelectors.size()))
                    scriptSelectors[static_cast<size_t>(dispositionIndex)] = selector;
                else
                {
                    Fatal("ClientCombatPlaybackManager: disposition index [%d] out of range", dispositionIndex);
                    delete selector;
                }
                iff.exitForm();
            }
            iff.exitForm();
            return new DefenderDispositionScriptSelector(scriptSelectors, defaultDispositionIndex);
        }

        DefenderDispositionScriptSelector(const ScriptSelectorVector &scriptSelectors, int defaultDispositionIndex) :
            m_scriptSelectors(scriptSelectors), m_defaultDispositionIndex(defaultDispositionIndex) {}
        virtual ~DefenderDispositionScriptSelector() { destroySelectors(m_scriptSelectors); }

        virtual void addPlaybackScriptNames(CrcLowerStringSet &scriptNames) const
        {
            for (ScriptSelectorVector::const_iterator i = m_scriptSelectors.begin(); i != m_scriptSelectors.end(); ++i)
                if (*i)
                    (*i)->addPlaybackScriptNames(scriptNames);
        }
        virtual void createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
        {
            const int dispositionIndex = static_cast<int>(info.getDefenderDefense());
            ClientCombatPlaybackManager::ScriptSelector *scriptSelector = selectorAt(m_scriptSelectors, dispositionIndex);
            if (!scriptSelector)
                scriptSelector = selectorAt(m_scriptSelectors, m_defaultDispositionIndex);
            if (!scriptSelector)
            {
                WarningStrictFatal("failed to resolve DefenderDispositionScriptSelector for posture id [%d].", dispositionIndex);
                playbackScript = nullptr;
                return;
            }
            scriptSelector->createPlaybackScript(info, playbackScript);
        }

        int getDefaultDispositionIndex() const { return m_defaultDispositionIndex; }
        const ScriptSelectorVector &getSelectors() const { return m_scriptSelectors; }

    private:
        ScriptSelectorVector m_scriptSelectors;
        int m_defaultDispositionIndex;
    };

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // test support: the canonical text of a selector tree

    std::string floatBits(float value)
    {
        uint32_t bits;
        std::memcpy(&bits, &value, 4);
        char text[16];
        std::snprintf(text, sizeof(text), "%08x", bits);
        return text;
    }

    std::string describeTable(char letter, int defaultIndex, const ScriptSelectorVector &selectors);

    std::string describe(const ClientCombatPlaybackManager::ScriptSelector *selector)
    {
        if (!selector)
            return "null";
        char text[512];
        if (const SingleScriptSelector *single = dynamic_cast<const SingleScriptSelector *>(selector))
        {
            std::string fillers;
            for (size_t i = 0; i < single->getVariableFillers().size(); ++i)
            {
                const ClientCombatPlaybackManager::VariableFiller *filler = single->getVariableFillers()[i];
                if (i)
                    fillers += ";";
                if (const StringVariableFiller *s = dynamic_cast<const StringVariableFiller *>(filler))
                {
                    std::snprintf(text, sizeof(text), "STRN:%08x=%s", filler->getVariableTag(), s->getValue().c_str());
                    fillers += text;
                }
                else if (const FloatVariableFiller *f = dynamic_cast<const FloatVariableFiller *>(filler))
                {
                    std::snprintf(text, sizeof(text), "FLOT:%08x=%s", filler->getVariableTag(), floatBits(f->getValue()).c_str());
                    fillers += text;
                }
                else if (const IntVariableFiller *n = dynamic_cast<const IntVariableFiller *>(filler))
                {
                    std::snprintf(text, sizeof(text), "INT:%08x=%d", filler->getVariableTag(), n->getValue());
                    fillers += text;
                }
                else
                    fillers += "?";
            }
            return std::string("S(") + single->getPlaybackScriptTemplateName().getString() + "," + std::to_string(single->getScriptPriority()) + "," + fillers + ")";
        }
        if (const RandomScriptSelector *random = dynamic_cast<const RandomScriptSelector *>(selector))
        {
            std::string weights, children;
            for (size_t i = 0; i < random->getCumulativeProbability().size(); ++i)
                weights += (i ? "," : "") + floatBits(random->getCumulativeProbability()[i]);
            for (size_t i = 0; i < random->getSelectors().size(); ++i)
                children += (i ? "," : "") + describe(random->getSelectors()[i]);
            return "R(" + weights + ":" + children + ")";
        }
        if (const AttackerTypeScriptSelector *s = dynamic_cast<const AttackerTypeScriptSelector *>(selector))
            return describeTable('A', s->getDefaultTypeIndex(), s->getSelectors());
        if (const DefenderTypeScriptSelector *s = dynamic_cast<const DefenderTypeScriptSelector *>(selector))
            return describeTable('D', s->getDefaultTypeIndex(), s->getSelectors());
        if (const AttackerEndPostureScriptSelector *s = dynamic_cast<const AttackerEndPostureScriptSelector *>(selector))
            return describeTable('E', s->getDefaultPostureIndex(), s->getSelectors());
        if (const DefenderEndPostureScriptSelector *s = dynamic_cast<const DefenderEndPostureScriptSelector *>(selector))
            return describeTable('F', s->getDefaultPostureIndex(), s->getSelectors());
        if (const DefenderDispositionScriptSelector *s = dynamic_cast<const DefenderDispositionScriptSelector *>(selector))
            return describeTable('P', s->getDefaultDispositionIndex(), s->getSelectors());
        return "?";
    }

    std::string describeTable(char letter, int defaultIndex, const ScriptSelectorVector &selectors)
    {
        std::string entries;
        for (size_t i = 0; i < selectors.size(); ++i)
            if (selectors[i])
                entries += (entries.empty() ? "" : ",") + std::to_string(i) + "=" + describe(selectors[i]);
        return std::string(1, letter) + "(" + std::to_string(defaultIndex) + ":" + entries + ")";
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // SingleScriptSelector

    ClientCombatPlaybackManager::ScriptSelector *SingleScriptSelector::create_0002(Iff &iff)
    {
        enterFormRequired(iff, TAG_SNGL);

        //-- the playback script template name and the script priority
        enterChunkRequired(iff, TAG_NAME);
        const std::string name = iff.read_string();           // a 2048 byte stack buffer in the original
        const int priority = static_cast<int>(iff.read_int8());
        iff.exitChunk();

        SingleScriptSelector *const scriptSelector = new SingleScriptSelector(name.c_str(), priority);

        //-- the variable fillers
        if (iff.enterForm(TAG_VARS))
        {
            while (!iff.atEndOfForm())
            {
                const Tag variableFillerTag = iff.getCurrentName();
                const VariableFillerBindingMap::const_iterator found = s_variableFillerBindingMap.find(variableFillerTag);
                if (found == s_variableFillerBindingMap.end())
                {
                    Fatal("failed to find variable filler create function for tag [%s]", tagToString(variableFillerTag).c_str());   // the original dereferences end()
                    delete scriptSelector;
                    return nullptr;
                }
                scriptSelector->addVariableFiller(found->second.createFunction(iff));
            }
            iff.exitForm();
        }

        iff.exitForm();
        return scriptSelector;
    }

    void SingleScriptSelector::createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
    {
        playbackScript = nullptr;

        //-- the actors: the attacker and (when there is one) the defender
        PlaybackScriptTemplate::ObjectVector actorObjects;
        Object *const attackerObject = info.getAttacker();
        actorObjects.push_back(attackerObject);
        Object *const defenderObject = info.getDefender();
        if (defenderObject)
            actorObjects.push_back(defenderObject);

        //-- bump up the priority when the local player is hit or hits
        int effectiveScriptPriority = m_scriptPriority;
        Object *const playerObject = CombatPlaybackExternals::hooks().getPlayer();
        if (playerObject)
        {
            if (attackerObject == playerObject && info.getDefenderDefense() == ClientCombatActionInfo::DD_hit)
                effectiveScriptPriority += CombatPlaybackExternals::config().playerAttackerCombatPriorityBoost;
            else if (defenderObject == playerObject && info.getDefenderDefense() == ClientCombatActionInfo::DD_hit)
                effectiveScriptPriority += CombatPlaybackExternals::config().playerDefenderCombatPriorityBoost;
        }

        //-- create the playback script
        const PlaybackScriptTemplate *const psTemplate = PlaybackScriptTemplateList::fetch(m_playbackScriptTemplateName);
        if (!psTemplate)
            return;      // the original only warns (compiled out)
        playbackScript = psTemplate->createPlaybackScript(effectiveScriptPriority, actorObjects);
        psTemplate->release();

        //-- the variables of the data file
        for (std::vector<ClientCombatPlaybackManager::VariableFiller *>::const_iterator i = m_variableFillers.begin(); i != m_variableFillers.end(); ++i)
            (*i)->fillPlaybackScriptVariable(*playbackScript);

        //-- damage for the defender when hit
        if (info.getDefenderDefense() == ClientCombatActionInfo::DD_hit)
            playbackScript->setIntVariable(TAG_DAMG, 25, false);

        //-- the defender defense / disposition (created when the script does not have it)
        playbackScript->setIntVariable(TAG_DDFS, static_cast<int>(info.getDefenderDefense()), true);

        //-- end postures: only handed to the script when they differ from the current visual posture
        int playbackAttackerEndPosture = -1;
        int playbackDefenderEndPosture = -1;
        if (info.getAttackerPostureEnd() >= 0 && attackerObject)
        {
            CreatureObject *const attackerAsCreature = dynamic_cast<CreatureObject *>(attackerObject);
            if (attackerAsCreature && static_cast<int>(static_cast<int8_t>(attackerAsCreature->getVisualPosture())) != info.getAttackerPostureEnd())   // movsx of the byte at +0x3d4
                playbackAttackerEndPosture = info.getAttackerPostureEnd();
        }
        if (info.getDefenderPostureEnd() >= 0 && defenderObject)
        {
            CreatureObject *const defenderAsCreature = dynamic_cast<CreatureObject *>(defenderObject);
            if (defenderAsCreature && static_cast<int>(static_cast<int8_t>(defenderAsCreature->getVisualPosture())) != info.getDefenderPostureEnd())
                playbackDefenderEndPosture = info.getDefenderPostureEnd();
        }
        playbackScript->setIntVariable(TAG_AEPS, playbackAttackerEndPosture, false);
        playbackScript->setIntVariable(TAG_DEPS, playbackDefenderEndPosture, false);

        //-- the attacker's target is the defender
        if (defenderObject)
            playbackScript->setObjectVariable(TAG_ATRG, defenderObject);

        //-- the attacker's weapon and the trail bit fields
        playbackScript->setObjectVariable(TAG_AWPN, info.getAttackerWeapon());
        playbackScript->setIntVariable(TAG_TRBF, info.getAttackerTrailBits(), false);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // RandomScriptSelector

    ClientCombatPlaybackManager::ScriptSelector *RandomScriptSelector::create_0002(Iff &iff)
    {
        ScriptSelectorVector scriptSelectors;
        std::vector<float> rawWeights;
        float totalWeight = 0.0f;

        enterFormRequired(iff, TAG_RAND);
        while (!iff.atEndOfForm())
        {
            enterFormRequired(iff, TAG_ENTR);
            enterChunkRequired(iff, TAG_PROB);
            const float rawWeight = static_cast<float>(iff.read_uint8());
            rawWeights.push_back(rawWeight);
            totalWeight = rawWeight + totalWeight;                 // `local_18 + local_1c`
            iff.exitChunk();
            scriptSelectors.push_back(ClientCombatPlaybackManager::ScriptSelector::create_generic_0002(iff));
            iff.exitForm();
        }
        iff.exitForm();

        //-- the cumulative probability table (percent): (1 / total) * cumulativeWeight * 100, every step rounded to a float like the x87 at 24 bit precision
        std::vector<float> cumulativeProbability(rawWeights.size());
        float cumulativeWeight = 0.0f;
        for (size_t i = 0; i < rawWeights.size(); ++i)
        {
            cumulativeWeight = cumulativeWeight + rawWeights[i];
            const float reciprocal = 1.0f / totalWeight;
            const float scaled = reciprocal * cumulativeWeight;
            cumulativeProbability[i] = scaled * 100.0f;
        }

        return new RandomScriptSelector(scriptSelectors, cumulativeProbability);
    }

    void RandomScriptSelector::createPlaybackScript(const ClientCombatActionInfo &info, PlaybackScript *&playbackScript) const
    {
        //-- roll the die: random() * (100 / 2^31), one rounding to float
        const int32_t random = Random::random();
        const float roll = static_cast<float>(static_cast<double>(random) * static_cast<double>(cs_rollScale));

        //-- the selector whose cumulative probability exceeds the roll
        ClientCombatPlaybackManager::ScriptSelector *randomScriptSelector = nullptr;
        for (size_t i = 0; i < m_scriptSelectors.size(); ++i)
        {
            if (roll < m_cumulativeProbability[i])
            {
                randomScriptSelector = m_scriptSelectors[i];
                break;
            }
        }

        if (!randomScriptSelector)
        {
            WarningStrictFatal("failed to resolve roll of %g %% to one of the %u script selectors, no playback script will be returned.", static_cast<double>(roll), static_cast<unsigned>(m_scriptSelectors.size()));
            playbackScript = nullptr;
            return;
        }

        randomScriptSelector->createPlaybackScript(info, playbackScript);
    }
}

// ======================================================================================================================================================
// VariableFiller / ScriptSelector base classes

ClientCombatPlaybackManager::VariableFiller::VariableFiller(const Tag &variableTag) : m_variableTag(variableTag) {}
ClientCombatPlaybackManager::VariableFiller::~VariableFiller() {}
ClientCombatPlaybackManager::ScriptSelector::~ScriptSelector() {}

ClientCombatPlaybackManager::ScriptSelector *ClientCombatPlaybackManager::ScriptSelector::create_generic_0002(Iff &iff)
{
    const Tag currentTag = iff.getCurrentName();
    if (currentTag == TAG_SNGL)
        return SingleScriptSelector::create_0002(iff);
    if (currentTag == TAG_RAND)
        return RandomScriptSelector::create_0002(iff);
    if (currentTag == TAG_ATYP)
        return AttackerTypeScriptSelector::create_0002(iff);
    if (currentTag == TAG_DTYP)
        return DefenderTypeScriptSelector::create_0002(iff);
    if (currentTag == TAG_AEPS)
        return AttackerEndPostureScriptSelector::create_0002(iff);
    if (currentTag == TAG_DEPS)
        return DefenderEndPostureScriptSelector::create_0002(iff);
    if (currentTag == TAG_DDSP)
        return DefenderDispositionScriptSelector::create_0002(iff);

    // unsupported ScriptSelector type: the original builds the tag text (the DEBUG_FATAL that would print it is compiled out) and returns NULL
    return nullptr;
}

// ======================================================================================================================================================
// ClientCombatPlaybackManager

void ClientCombatPlaybackManager::setFileSystem(const TreeFile *fileSystem) { s_fileSystem = fileSystem; }
bool ClientCombatPlaybackManager::isInstalled() { return s_installed; }

void ClientCombatPlaybackManager::install(const std::string &combatManagerFilename)
{
    s_installed = true;

    //-- install the locally defined variable fillers
    StringVariableFiller::install();
    FloatVariableFiller::install();
    IntVariableFiller::install();

    // the seven selector memory block managers are replaced by new / delete

    //-- load the initialisation data
    load(combatManagerFilename);

    //-- DebugFlags::registerFlag("ClientGame/Character", "logCombatManager") -> s_logCombatManagerActivity (the registry is not reconstructed)

    ExitChain::add(remove, "ClientCombatPlaybackManager", 0, false);
}

void ClientCombatPlaybackManager::remove()
{
    clearSelectors();

    IntVariableFiller::remove();
    FloatVariableFiller::remove();
    StringVariableFiller::remove();
    s_variableFillerBindingMap.clear();

    for (PlaybackScriptTemplateVector::iterator i = s_preloadedPlaybackScriptTemplates.begin(); i != s_preloadedPlaybackScriptTemplates.end(); ++i)
        (*i)->release();
    s_preloadedPlaybackScriptTemplates.clear();

    s_playbackScriptTemplateNames.clear();
    s_installed = false;
}

void ClientCombatPlaybackManager::clearSelectors()
{
    for (ScriptSelectorMap::iterator i = s_scriptSelectorMap.begin(); i != s_scriptSelectorMap.end(); ++i)
        delete i->second;
    s_scriptSelectorMap.clear();
}

void ClientCombatPlaybackManager::registerVariableFiller(const Tag &fillerTag, VariableFillerCreateFunction createFunction, VariableFillerPostLoadFunction postLoadFunction)
{
    if (s_variableFillerBindingMap.find(fillerTag) != s_variableFillerBindingMap.end())
    {
        Warning("variable filler [0x%08x] already registered\n", static_cast<unsigned int>(fillerTag));
        return;
    }
    VariableFillerBinding binding;
    binding.createFunction = createFunction;
    binding.postLoadFunction = postLoadFunction;
    s_variableFillerBindingMap.insert(std::make_pair(fillerTag, binding));
}

void ClientCombatPlaybackManager::deregisterVariableFiller(const Tag &fillerTag)
{
    VariableFillerBindingMap::iterator found = s_variableFillerBindingMap.find(fillerTag);
    if (found == s_variableFillerBindingMap.end())
    {
        Warning("variable filler [0x%08x] not registered\n", static_cast<unsigned int>(fillerTag));
        return;
    }
    s_variableFillerBindingMap.erase(found);
}

void ClientCombatPlaybackManager::executePostLoadFunctions()
{
    for (VariableFillerBindingMap::const_iterator i = s_variableFillerBindingMap.begin(); i != s_variableFillerBindingMap.end(); ++i)
        if (i->second.postLoadFunction)
            i->second.postLoadFunction();
}

// fetch (and keep a reference to) every playback script template the selectors can create
void ClientCombatPlaybackManager::preloadPlaybackScriptTemplates(const std::set<CrcLowerString> &names)
{
    for (std::set<CrcLowerString>::const_iterator i = names.begin(); i != names.end(); ++i)
    {
        const PlaybackScriptTemplate *const playbackScriptTemplate = PlaybackScriptTemplateList::fetch(*i);
        if (playbackScriptTemplate)
            s_preloadedPlaybackScriptTemplates.push_back(playbackScriptTemplate);
    }
}

const std::set<CrcLowerString> &ClientCombatPlaybackManager::getPendingPlaybackScriptTemplateNames() { return s_playbackScriptTemplateNames; }

void ClientCombatPlaybackManager::load(const std::string &combatManagerFilename)
{
    std::vector<uint8_t> bytes;
    if (!s_fileSystem || !s_fileSystem->open(combatManagerFilename, bytes))
    {
        Fatal("ClientCombatPlaybackManager: could not open [%s]", combatManagerFilename.c_str());   // Iff(filename, optional = false)
        return;
    }
    Iff iff(std::move(bytes));

    enterFormRequired(iff, TAG_CBTM);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0002)
    {
        load_0002(iff);
        iff.exitForm();                                      // the CBTM form itself is never left
        preloadPlaybackScriptTemplates(s_playbackScriptTemplateNames);
        s_playbackScriptTemplateNames.clear();
        executePostLoadFunctions();
    }
    else if (version == TAG_0000 || version == TAG_0001)
    {
        WarningStrictFatal("ClientCombatPlaybackManager: file [%s] out of date, version no longer supported.", combatManagerFilename.c_str());
    }
    else
    {
        WarningStrictFatal("unsupported combat manager version [%s]", tagToString(version).c_str());
    }
}

void ClientCombatPlaybackManager::load_0002(Iff &iff)
{
    enterFormRequired(iff, TAG_0002);
    while (!iff.atEndOfForm())
    {
        enterFormRequired(iff, TAG_ENTR);

        //-- the key: the combat action name, matched by its CRC
        enterChunkRequired(iff, TAG_KEY);
        const std::string keyName = iff.read_string();       // a 1024 byte buffer in the original
        const uint32_t key = CrcLowerString::calculateCrc(keyName.c_str());
        iff.exitChunk();

        //-- the selector tree
        ScriptSelector *const scriptSelector = ScriptSelector::create_generic_0002(iff);
        iff.exitForm();

        if (scriptSelector)
        {
            scriptSelector->addPlaybackScriptNames(s_playbackScriptTemplateNames);
            if (s_scriptSelectorMap.find(key) == s_scriptSelectorMap.end())
                s_scriptSelectorMap.insert(std::make_pair(key, scriptSelector));
            else
            {
                Warning("ClientCombatPlaybackManager: multiple entries map to same value key=[%d], string=[%s], dropping new entry.", static_cast<int>(key), keyName.c_str());
                delete scriptSelector;
            }
        }
    }
    iff.exitForm();
}

void ClientCombatPlaybackManager::loadSelectorsFromIff(Iff &iff)
{
    load_0002(iff);
}

std::string ClientCombatPlaybackManager::describeScriptSelector(const ScriptSelector *selector) { return describe(selector); }

void ClientCombatPlaybackManager::getScriptSelectorKeys(std::vector<uint32_t> &keys)
{
    keys.clear();
    for (ScriptSelectorMap::const_iterator i = s_scriptSelectorMap.begin(); i != s_scriptSelectorMap.end(); ++i)
        keys.push_back(i->first);
}

const ClientCombatPlaybackManager::ScriptSelector *ClientCombatPlaybackManager::lookupScriptSelector(uint32_t attackerActionId)
{
    const ScriptSelectorMap::const_iterator found = s_scriptSelectorMap.find(attackerActionId);
    return found != s_scriptSelectorMap.end() ? found->second : nullptr;
}

int ClientCombatPlaybackManager::getScriptSelectorCount() { return static_cast<int>(s_scriptSelectorMap.size()); }
int ClientCombatPlaybackManager::getVariableFillerBindingCount() { return static_cast<int>(s_variableFillerBindingMap.size()); }
int ClientCombatPlaybackManager::getPreloadedPlaybackScriptTemplateCount() { return static_cast<int>(s_preloadedPlaybackScriptTemplates.size()); }
bool ClientCombatPlaybackManager::getLogCombatManagerActivity() { return s_logCombatManagerActivity; }
void ClientCombatPlaybackManager::setLogCombatManagerActivity(bool enable) { s_logCombatManagerActivity = enable; }

int ClientCombatPlaybackManager::getAppearanceTypeIndex(const Object &object)
{
    const Appearance *const appearance = object.getAppearance();
    if (!appearance)
        return -1;
    return CombatPlaybackExternals::hooks().isSkeletalAppearance(*appearance) ? AT_skeletal : AT_none;   // `(dynamic_cast != 0) - 1`
}

const char *ClientCombatPlaybackManager::getAppearanceTypeName(int typeIndex)
{
    return typeIndex == 0 ? "skeletal" : "non-skeletal";
}

void ClientCombatPlaybackManager::stopAllPlaybackScriptsForObject(Object &object)
{
    s_playbackScriptVector.clear();
    PlaybackScriptManager::getPlaybackScriptsForActor(&object, s_playbackScriptVector);

    const size_t count = s_playbackScriptVector.size();
    for (size_t scriptIndex = 0; scriptIndex < count; ++scriptIndex)
    {
        PlaybackScript *const script = const_cast<PlaybackScript *>(s_playbackScriptVector[scriptIndex]);
        if (!script)
            continue;

        //-- the other actors of the script still get the end posture the script was going to give them
        const int actorCount = script->getSupportedActorCount();
        for (int actorIndex = 0; actorIndex < actorCount; ++actorIndex)
        {
            Object *const actor = script->getActor(actorIndex);
            if (!actor || actor == &object)
                continue;

            int endPosture = -1;
            bool known = false;
            if (actorIndex == 0)
                known = script->getIntVariable(TAG_AEPS, endPosture);
            else if (actorIndex == 1)
                known = script->getIntVariable(TAG_DEPS, endPosture);
            else
                continue;

            if (known && endPosture >= 0)
            {
                CreatureObject *const creatureActor = dynamic_cast<CreatureObject *>(actor);
                if (creatureActor)
                    creatureActor->setVisualPosture(static_cast<uint8_t>(endPosture));
            }
        }

        PlaybackScriptManager::killPlaybackScript(script);
    }
}

void ClientCombatPlaybackManager::handleCombatAction(const ClientCombatActionInfo &info)
{
    CombatPlaybackExternals::Hooks &hooks = CombatPlaybackExternals::hooks();

    Object *const attackerObject = info.getAttacker();
    CreatureObject *const attackerCreature = dynamic_cast<CreatureObject *>(attackerObject);
    Object *const defenderObject = info.getDefender();
    CreatureObject *const defenderCreature = dynamic_cast<CreatureObject *>(defenderObject);
    Object *const playerObject = hooks.getPlayer();

    //-- special move effects: only when the local player is involved
    if (attackerObject && info.getAttackerClientEffectId() != 0 && !CombatPlaybackExternals::config().disableCombatSpecialMoveEffects &&
        (attackerObject == playerObject || defenderObject == playerObject))
        hooks.queueSpecialMoveEffect(*attackerObject, info.getAttackerClientEffectId());
    if (defenderObject && info.getDefenderClientEffectId() != 0 && !CombatPlaybackExternals::config().disableCombatSpecialMoveEffects &&
        (attackerObject == playerObject || defenderObject == playerObject))
        hooks.queueSpecialMoveEffect(*defenderObject, info.getDefenderClientEffectId());

    const int attackerEndPosture = info.getAttackerPostureEnd();
    const int defenderEndPosture = info.getDefenderPostureEnd();
    const int attackerCurrentPosture = attackerCreature ? static_cast<int>(static_cast<int8_t>(attackerCreature->getVisualPosture())) : 0;
    const int defenderCurrentPosture = defenderCreature ? static_cast<int>(static_cast<int8_t>(defenderCreature->getVisualPosture())) : 0;

    // does the action end with the combatant down?
    const bool attackerGoesDown = attackerCreature && (attackerEndPosture == cs_postureDead || attackerEndPosture == cs_postureIncapacitated);
    const bool defenderGoesDown = defenderCreature && (defenderEndPosture == cs_postureDead || defenderEndPosture == cs_postureIncapacitated);
    // is the combatant down already (timed flag or posture)?
    const bool attackerIsDown = attackerCreature && (hooks.getCreatureTimedFlag(*attackerCreature) || attackerCurrentPosture == cs_postureIncapacitated || attackerCurrentPosture == cs_postureDead);
    const bool defenderIsDown = defenderCreature && (hooks.getCreatureTimedFlag(*defenderCreature) || defenderCurrentPosture == cs_postureIncapacitated || defenderCurrentPosture == cs_postureDead);

    if (attackerIsDown || defenderIsDown)
    {
        //-- somebody is already down: no playback, only the posture change
        if (attackerCreature && static_cast<int>(static_cast<int8_t>(attackerCreature->getVisualPosture())) != attackerEndPosture && !hooks.getCreatureTimedFlag(*attackerCreature))
        {
            stopAllPlaybackScriptsForObject(*attackerCreature);
            attackerCreature->setVisualPosture(static_cast<uint8_t>(attackerEndPosture));
        }
        if (defenderCreature && static_cast<int>(static_cast<int8_t>(defenderCreature->getVisualPosture())) != defenderEndPosture && !hooks.getCreatureTimedFlag(*defenderCreature))
        {
            stopAllPlaybackScriptsForObject(*defenderCreature);
            defenderCreature->setVisualPosture(static_cast<uint8_t>(defenderEndPosture));
        }
        return;
    }

    if (attackerGoesDown)
    {
        stopAllPlaybackScriptsForObject(*attackerCreature);
        hooks.startCreatureTimedFlag(*attackerCreature);
    }
    if (defenderGoesDown)
    {
        stopAllPlaybackScriptsForObject(*defenderCreature);
        hooks.startCreatureTimedFlag(*defenderCreature);
    }

    //-- find the selector of the attacker's action
    const uint32_t attackerActionId = info.getAttackerActionId();
    const ScriptSelector *const scriptSelector = lookupScriptSelector(attackerActionId);
    if (!scriptSelector)
    {
        const char *attackerName = attackerObject ? attackerObject->getDebugName() : nullptr;
        const char *defenderName = defenderObject ? defenderObject->getDebugName() : nullptr;
        Warning("failed to find a ScriptSelector instance mapped to attacker action id [%d], action details follow.", static_cast<int>(attackerActionId));
        FoundationDebug::reportf(FoundationDebug::RF_log, "-| attacker action id [%u].\n", attackerActionId);
        FoundationDebug::reportf(FoundationDebug::RF_log, "-| attacker debugName [%s].\n", attackerName ? attackerName : "<no name>");
        FoundationDebug::reportf(FoundationDebug::RF_log, "-| defender debugName [%s].\n", defenderName ? defenderName : "<no name>");
        FoundationDebug::reportf(FoundationDebug::RF_log, "-| attacker type [%s].\n", attackerObject ? getAppearanceTypeName(getAppearanceTypeIndex(*attackerObject)) : "<no type>");
        FoundationDebug::reportf(FoundationDebug::RF_log, "-| defender type [%s].\n", defenderObject ? getAppearanceTypeName(getAppearanceTypeIndex(*defenderObject)) : "<no type>");
        return;
    }

    PlaybackScript *playbackScript = nullptr;
    scriptSelector->createPlaybackScript(info, playbackScript);
    if (!playbackScript)
        return;

    //-- play the script, with priority when somebody goes down
    const bool alwaysPlayScript = attackerGoesDown || defenderGoesDown;
    // (the original also casts the attacker weapon's object template to a SharedWeaponObjectTemplate and drops the result)
    if (!PriorityPlaybackScriptManager::submitPlaybackScript(playbackScript, alwaysPlayScript))
        return;

    //-- the attacker's controller aims at the target of the script
    Object *const targetObject = playbackScript->getObjectVariable(TAG_ATRG);
    if (!targetObject)
        return;
    Object *const firstActor = playbackScript->getActor(0);
    if (!firstActor)
        return;
    CreatureController *const controller = dynamic_cast<CreatureController *>(firstActor->getController());
    if (controller)
        hooks.setCreatureControllerTarget(*controller, *targetObject);              // controller, target, true
}
