// DraftSchematicInfo.cpp -- see DraftSchematicInfo.h for the layout.
#include "DraftSchematicInfo.h"

#include "ClientObject.h"
#include "Appearance.h"
#include "ClientObjectExternals.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "ObjectTemplateList.h"
#include "SharedDraftSchematicObjectTemplate.h"
#include "SharedObjectTemplate.h"
#include "SkeletalAppearance2.h"
#include "UnicodeUtils.h"

namespace
{
    DraftSchematicInfo::Hooks s_hooks;
    const Unicode::String s_emptyString;
}

void DraftSchematicInfo::setHooks(const Hooks &hooks)
{
    s_hooks = hooks;
}

DraftSchematicInfo::DraftSchematicInfo()
    : m_draftSchematicTemplate(), m_craftedSharedTemplate(), m_clientObject(0), m_slots(new SlotVector), m_lastFrameUpdate(0),
      m_slotsRequested(false), m_slotsReceived(false), m_complexity(0), m_manufactureSchematicVolume(0),
      m_cachedExpAttribWeightMap(new CachedExpAttribWeightMap), m_assemblyWeights(new AttribWeightVector),
      m_resourceMaxWeights(new AttribWeightVector), m_weightsRequested(false), m_weightsReceived(false)
{
}

DraftSchematicInfo::DraftSchematicInfo(uint32_t serverCrc, uint32_t sharedCrc)
    : m_draftSchematicTemplate(serverCrc, sharedCrc), m_craftedSharedTemplate(), m_clientObject(0), m_slots(new SlotVector),
      m_lastFrameUpdate(0), m_slotsRequested(false), m_slotsReceived(false), m_complexity(0), m_manufactureSchematicVolume(0),
      m_cachedExpAttribWeightMap(new CachedExpAttribWeightMap), m_assemblyWeights(new AttribWeightVector),
      m_resourceMaxWeights(new AttribWeightVector), m_weightsRequested(false), m_weightsReceived(false)
{
}

DraftSchematicInfo::DraftSchematicInfo(const std::pair<uint32_t, uint32_t> &crc)
    : m_draftSchematicTemplate(crc), m_craftedSharedTemplate(), m_clientObject(0), m_slots(new SlotVector), m_lastFrameUpdate(0),
      m_slotsRequested(false), m_slotsReceived(false), m_complexity(0), m_manufactureSchematicVolume(0),
      m_cachedExpAttribWeightMap(new CachedExpAttribWeightMap), m_assemblyWeights(new AttribWeightVector),
      m_resourceMaxWeights(new AttribWeightVector), m_weightsRequested(false), m_weightsReceived(false)
{
}

DraftSchematicInfo::~DraftSchematicInfo()
{
    delete m_cachedExpAttribWeightMap;
    delete m_assemblyWeights;
    delete m_resourceMaxWeights;
    m_cachedExpAttribWeightMap = 0;
    m_assemblyWeights = 0;
    m_resourceMaxWeights = 0;

    delete m_clientObject;
    m_clientObject = 0;

    delete m_slots;
    m_slots = 0;
}

// SharedDraftSchematicObjectTemplate::fetchCraftedSharedObjectTemplate: fetch the template named by craftedSharedTemplate.
static const SharedObjectTemplate *fetchCraftedSharedObjectTemplate(const SharedDraftSchematicObjectTemplate &draft)
{
    const std::string &craftedName = draft.getCraftedSharedTemplate();
    const ObjectTemplate *const t = ObjectTemplateList::fetch(craftedName);
    if (!t)
        Warning("SharedDraftSchematicObjectTemplate [%s] could not load craftedSharedTemplate [%s]", draft.getName() ? draft.getName() : "", craftedName.c_str());
    return t ? t->asSharedObjectTemplate() : 0;
}

// SharedDraftSchematicObjectTemplate::getCraftedName: the schematic's own object name, or -- when that is invalid -- the one of the crafted template
static StringId getCraftedName(const SharedDraftSchematicObjectTemplate &draft)
{
    const TemplateStringId own = draft.getObjectName();
    StringId name(own.table, own.index);
    if (name.isInvalid())
    {
        const SharedObjectTemplate *const crafted = fetchCraftedSharedObjectTemplate(draft);
        if (crafted)
        {
            const TemplateStringId c = crafted->getObjectName();
            name = StringId(c.table, c.index);
            crafted->releaseReference();
        }
    }
    return name;
}

void DraftSchematicInfo::createClientObject() const
{
    if (m_clientObject)
        return;

    const SharedDraftSchematicObjectTemplate *schematicTemplate = 0;
    const ObjectTemplateList::ConstCharCrcString schematicName = ObjectTemplateList::lookUp(getSharedDraftSchematicTemplate());
    if (!schematicName.isEmpty())
        schematicTemplate = dynamic_cast<const SharedDraftSchematicObjectTemplate *>(ObjectTemplateList::fetch(schematicName.text));

    if (!schematicTemplate)
        Warning("DraftSchematicInfo could not find SharedDraftSchematicTemplate [%s]", schematicName.text.c_str());
    else
    {
        const SharedObjectTemplate *const craftedTemplate = fetchCraftedSharedObjectTemplate(*schematicTemplate);
        if (!craftedTemplate)
            Warning("DraftSchematicInfo could not fetch CraftedSharedObjectTemplate from [%s]", schematicName.text.c_str());
        else
        {
            Object *const created = craftedTemplate->createObject();
            m_clientObject = dynamic_cast<ClientObject *>(created);
            if (created && !m_clientObject)
                delete created;                                             // not a ClientObject (the original does not check)
            if (!m_clientObject)
                Warning("DraftSchematicInfo failed to create object from [%s] for [%s]", craftedTemplate->getName() ? craftedTemplate->getName() : "", schematicName.text.c_str());
            else
            {
                m_clientObject->endBaselines();
                m_clientObject->setObjectNameStringId(getCraftedName(*schematicTemplate));
                m_clientObject->setNetworkId(ClientObject::getNextFakeNetworkId());
            }
            craftedTemplate->releaseReference();
        }
        schematicTemplate->releaseReference();
    }

    if (!m_clientObject)
    {
        static const std::string draft_fallbackObject = "object/tangible/crafting/shared_default_draft_not_found.iff";
        m_clientObject = dynamic_cast<ClientObject *>(ObjectTemplate::createObject(draft_fallbackObject.c_str()));
        if (!m_clientObject)
        {
            Warning("DraftSchematicInfo could not create fallback object [%s]", draft_fallbackObject.c_str());
            return;
        }
        m_clientObject->endBaselines();

        Unicode::String localizedName = m_clientObject->getLocalizedName();
        localizedName.append(1, ' ');
        localizedName.append(1, '(');
        localizedName.append(Unicode::narrowToWide(schematicName.text));
        localizedName.append(1, ')');

        m_clientObject->setObjectName(localizedName);
        m_clientObject->setNetworkId(ClientObject::getNextFakeNetworkId());
    }

    // middle: a skeletal appearance (a wearable's .sat) is asked about its first two detail levels now (count, then for level 0 and 1
    // never more than two): the question creates the mesh generators of the level and starts their (asynchronous) load, so the icon the datapad shows for the schematic
    // does not wait for them until it is first drawn
    if (Appearance *const appearance = m_clientObject->getAppearance())
    {
        if (SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()))
        {
            const int count = skeletal->getDetailLevelCount();
            for (int level = 0; level < count && level < 2; ++level)
                (void)skeletal->isDetailLevelAvailable(level);
        }
    }

    if (ClientObjectExternals::hooks().getSinglePlayer())                   // Game::getSinglePlayer: canned test slots
    {
        SlotVector sv;
        Slot slot;
        Option option;

        slot.name = StringId("table_slot", "string_1");
        slot.optional = false;

        option.name = StringId("table_option", "option_1");
        option.ingredient = Unicode::narrowToWide("copper");
        option.type = Crafting::IT_resourceClass;
        option.amountNeeded = 500;
        slot.options.push_back(option);

        option.name = StringId("table_option", "option_2");
        option.ingredient = Unicode::narrowToWide("carbonite");
        option.type = Crafting::IT_resourceClass;
        option.amountNeeded = 100;
        slot.options.push_back(option);

        sv.push_back(slot);
        slot.options.clear();

        slot.name = StringId("table_slot", "string_2");
        option.name = StringId("table_option", "option_3");
        option.ingredient = Unicode::narrowToWide("object/creature/player/shared_rodian_male.iff");
        option.type = Crafting::IT_template;                                // amountNeeded stays 100 (the option variable is reused)
        slot.options.push_back(option);
        sv.push_back(slot);

        const_cast<DraftSchematicInfo *>(this)->setSlots(sv);
        m_lastFrameUpdate = s_hooks.getLoopCount ? s_hooks.getLoopCount() : 0;
    }
}

ClientObject *DraftSchematicInfo::getClientObject() const
{
    if (!m_clientObject)
        createClientObject();
    return m_clientObject;
}

const Unicode::String &DraftSchematicInfo::getLocalizedName() const
{
    ClientObject *const clientObject = getClientObject();
    if (clientObject)
        return clientObject->getLocalizedName();
    return s_emptyString;
}

void DraftSchematicInfo::setSlots(const SlotVector &sv)
{
    *m_slots = sv;
    m_lastFrameUpdate = s_hooks.getLoopCount ? s_hooks.getLoopCount() : 0;
    m_slotsReceived = true;
    if (s_hooks.emitChanged)
        s_hooks.emitChanged(*this);                                         // Transceiver
}

void DraftSchematicInfo::requestDataIfNeeded() const
{
    if (!m_slotsRequested)
    {
        m_slotsRequested = true;
        DraftSchematicManager::requestDraftSlots(this);
    }
    if (!m_weightsRequested)
    {
        m_weightsRequested = true;
        DraftSchematicManager::requestResourceWeights(this);
    }
}

StringId DraftSchematicInfo::convertNameStringIdToDescription(const StringId &id)
{
    StringId descId(id);
    std::string tableName = descId.getTable();
    const size_t tableSize = tableName.size();
    static const std::string suffixN("_n");
    static const std::string suffixD("_d");
    if (tableSize > 2 && tableName.compare(tableSize - 2, 2, suffixN) == 0)
        tableName.replace(tableSize - 2, 2, suffixD);
    else
        tableName.append(suffixD);
    descId.setTable(tableName);
    return descId;
}

void DraftSchematicInfo::setResourceWeights(const AttribWeightVector &weights, const AttribWeightVector &resourceMaxWeights)
{
    *m_assemblyWeights = weights;
    *m_resourceMaxWeights = resourceMaxWeights;
    m_weightsReceived = true;
    m_cachedExpAttribWeightMap->clear();

    if (m_assemblyWeights->size() != m_resourceMaxWeights->size())
    {
        Warning("DraftSchematicInfo::setResourceWeights [%s] assembly weights size [%d] & resource max weights size [%d] don't match",
                ObjectTemplateList::lookUp(getServerDraftSchematicTemplate()).text.c_str(), static_cast<int>(m_assemblyWeights->size()),
                static_cast<int>(m_resourceMaxWeights->size()));
        return;
    }

    const SharedDraftSchematicObjectTemplate *schematicTemplate = 0;
    const ObjectTemplateList::ConstCharCrcString schematicName = ObjectTemplateList::lookUp(getSharedDraftSchematicTemplate());
    if (!schematicName.isEmpty())
        schematicTemplate = dynamic_cast<const SharedDraftSchematicObjectTemplate *>(ObjectTemplateList::fetch(schematicName.text));

    if (!schematicTemplate)
    {
        Warning("DraftSchematicInfo::setResourceWeights could not find SharedDraftSchematicTemplate [%s]", schematicName.text.c_str());
        return;
    }

    const int attributeCount = schematicTemplate->getAttributesCount();
    const int numWeights = static_cast<int>(m_assemblyWeights->size());

    if (attributeCount < numWeights)
    {
        if (numWeights != 0)
            Warning("DraftSchematicInfo [%s] attribute count [%d] doesn't match weights attribute count [%d]", schematicName.text.c_str(),
                    attributeCount, numWeights);
    }
    else
    {
        CachedAttribWeights caw;
        for (int i = 0; i < numWeights; ++i)
        {
            const WeightVector &weightsResourceMax = (*m_resourceMaxWeights)[static_cast<size_t>(i)];

            // this one is not important
            if (weightsResourceMax.empty())
                continue;

            const SharedDraftSchematicObjectTemplate::_SchematicAttribute *const attribute = schematicTemplate->getAttributes(i);
            const int attribMin = attribute->getValueMin();
            const int attribMax = attribute->getValueMax();

            // this one is not modifiable
            if (attribMin == attribMax)
                continue;

            // the draft schematics' attribute string ids are generally invalid; the client lower-cases the text and forces the name table
            const TemplateStringId experiment = attribute->getExperiment();
            const TemplateStringId name = attribute->getName();
            const StringId fixedExperimentId(experiment.table, Unicode::toLower(experiment.index));
            const StringId fixedNameId("obj_attr_n", Unicode::toLower(name.index));

            const Unicode::String localExpName = fixedExperimentId.isValid() ? fixedExperimentId.localize()
                                                                              : Unicode::String(static_cast<size_t>(1), cms_magicEndingChar);
            const Unicode::String localName = fixedNameId.localize();

            caw.attribIndex = i;
            caw.attribMin = attribMin;
            caw.attribMax = attribMax;
            caw.totalWeights = 0;
            caw.weights.clear();

            for (WeightVector::const_iterator wit = weightsResourceMax.begin(); wit != weightsResourceMax.end(); ++wit)
            {
                const int resourceIndex = wit->first;
                const int weight = wit->second;
                const StringId &resourceAttributeNameStringId = Crafting::getResourceAttributeNameStringId(resourceIndex);
                caw.weights.insert(std::make_pair(resourceAttributeNameStringId.localize(), CachedAttribWeights::WeightPercentPair(weight, 0)));
                caw.totalWeights += weight;
            }

            if (caw.totalWeights)
            {
                for (CachedAttribWeights::LocalWeightMap::iterator lit = caw.weights.begin(); lit != caw.weights.end(); ++lit)
                    lit->second.second = lit->second.first * 100 / caw.totalWeights;
            }

            CachedAttribWeightMap &cawMap = (*m_cachedExpAttribWeightMap)[localExpName];
            cawMap.insert(std::make_pair(localName, caw));
        }
    }

    schematicTemplate->releaseReference();
    if (s_hooks.emitChanged)
        s_hooks.emitChanged(*this);
}
