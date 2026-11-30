// ClientImageDesignerManager.cpp -- see ClientImageDesignerManager.h.
#include "ClientImageDesignerManager.h"

#include "ClientObject.h"
#include "CreatureObject.h"
#include "CustomizationData.h"
#include "CustomizationMorphParameter.h"
#include "ExitChain.h"
#include "InstallTimer.h"
#include "NetworkIdManager.h"
#include "PaletteColorCustomizationVariable.h"
#include "RangedIntCustomizationVariable.h"
#include "SharedObjectTemplate.h"
#include "TangibleCustomization.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "WorldSnapshot.h"

namespace ClientImageDesignerManagerNamespace
{
    // the receiver of the scale message (its vtable has one slot: the deleting destructor)
    class MyCallback : public MessageDispatch::Callback
    {
    public:
        MyCallback() : MessageDispatch::Callback()
        {
            // OwnedTransceiver<pair<NetworkId, float> const &, MyCallback, ScaleFactorChanged>: owner at +0x3c, function at +0x40
            connect(*this, &MyCallback::onScaleFactorChanged, static_cast<CustomizationMorphParameter::Messages::ScaleFactorChanged *>(nullptr));
        }

        void onScaleFactorChanged(CustomizationMorphParameter::Messages::ScaleFactorChanged::Payload const &payload)
        {
            Object *const o = NetworkIdManager::getObjectById(payload.first);
            ClientObject *const co = o ? o->asClientObject() : nullptr;               // vtable +0x44
            CreatureObject *const creature = co ? co->asCreatureObject() : nullptr;   // vtable +0x60
            if (creature)
            {
                // the object template of the creature (+0x10), dynamic_cast<SharedObjectTemplate const *>
                ObjectTemplate const *const tmp = creature->getObjectTemplate();
                SharedObjectTemplate const *const tmpl = dynamic_cast<SharedObjectTemplate const *>(tmp);
                if (tmpl)
                {
                    float const denormalized = CustomizationMorphParameter::denormalizeScale(tmpl, payload.second);
                    creature->setScaleFactor(denormalized);
                }
            }
        }
    };

    bool ms_installed = false;
    MyCallback *s_callback = nullptr;
    int s_lastUsedNetworkId = 1;
}

using namespace ClientImageDesignerManagerNamespace;

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void ClientImageDesignerManager::install()
{
    InstallTimer const installTimer("ClientImageDesignerManager::install");

    ms_installed = true;
    s_callback = new MyCallback;
    ExitChain::add(&ClientImageDesignerManager::remove, "ClientImageDesignerManager::remove", 0, false);
}

void ClientImageDesignerManager::remove()
{
    delete s_callback;
    s_callback = nullptr;
    ms_installed = false;
}

bool ClientImageDesignerManager::isInstalled()
{
    return ms_installed;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void ClientImageDesignerManager::setMorphCustomization(CreatureObject &creature, std::string const &customizationName, float const value)
{
    if (!ms_installed)
        return;

    std::string const species_gender = CustomizationManager::getSharedSpeciesGender(creature);
    CustomizationManager::Customization customization;
    bool const result = CustomizationManager::getCustomization(species_gender, customizationName, customization);
    if (result)
    {
        CustomizationData *const customizationData = fetchCustomizationDataForCustomization(creature, customization);
        if (customizationData)
        {
            // the original looks the customization up a second time before building the parameter
            CustomizationManager::Customization secondLookup;
            bool const secondResult = CustomizationManager::getCustomization(CustomizationManager::getSharedSpeciesGender(creature), customizationName, secondLookup);
            if (secondResult)
            {
                CustomizationMorphParameter param(*customizationData, secondLookup);
                param.update(creature, value);
            }
            customizationData->release();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void ClientImageDesignerManager::setIndexCustomization(CreatureObject &creature, std::string const &customizationName, int const value)
{
    if (!ms_installed)
        return;

    std::string const species_gender = CustomizationManager::getSharedSpeciesGender(creature);
    CustomizationManager::Customization customization;
    bool const result = CustomizationManager::getCustomization(species_gender, customizationName, customization);
    if (result)
    {
        CustomizationData *const customizationData = fetchCustomizationDataForCustomization(creature, customization);
        if (customizationData)
        {
            CustomizationVariable *const cv = CustomizationManager::findVariable(*customizationData, customization.variables);
            PaletteColorCustomizationVariable *const paletteVariable = dynamic_cast<PaletteColorCustomizationVariable *>(cv);
            if (paletteVariable)
            {
                int rangeMin = 0;
                int rangeMax = 0;
                paletteVariable->getRange(rangeMin, rangeMax);                              // slot 9
                // value < min -> min; min <= value <= max -> value; value > max -> max (the original tests min <= value first, then value <= max)
                int finalValue = rangeMin;
                if (rangeMin <= value)
                    finalValue = (value <= rangeMax) ? value : rangeMax;
                paletteVariable->setValue(finalValue);                                      // slot 8
            }
            customizationData->release();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
float ClientImageDesignerManager::getMorphCustomization(CreatureObject &creature, std::string const &customizationName)
{
    if (!ms_installed)
        return 0.0f;

    CustomizationManager::Customization customization;
    bool const result = CustomizationManager::getCustomization(CustomizationManager::getSharedSpeciesGender(creature), customizationName, customization);
    if (result)
    {
        CustomizationData *const customizationData = fetchCustomizationDataForCustomization(creature, customization);
        if (customizationData)
        {
            CustomizationVariable *const cv = CustomizationManager::findVariable(*customizationData, customization.variables);
            RangedIntCustomizationVariable *const rangedIntVariable = dynamic_cast<RangedIntCustomizationVariable *>(cv);
            if (rangedIntVariable)
                return rangedIntVariable->getNormalizedFloatValue();                        // the reference is not released (as in the original)
            customizationData->release();
        }
    }
    return 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
int ClientImageDesignerManager::getIndexCustomization(CreatureObject &creature, std::string const &customizationName)
{
    if (!ms_installed)
        return 0;

    std::string const species_gender = CustomizationManager::getSharedSpeciesGender(creature);
    CustomizationManager::Customization customization;
    bool const result = CustomizationManager::getCustomization(species_gender, customizationName, customization);
    if (result)
    {
        CustomizationData *const customizationData = fetchCustomizationDataForCustomization(creature, customization);
        if (customizationData)
        {
            CustomizationVariable *const cv = CustomizationManager::findVariable(*customizationData, customization.variables);
            PaletteColorCustomizationVariable *const paletteVariable = dynamic_cast<PaletteColorCustomizationVariable *>(cv);
            if (paletteVariable)
                return paletteVariable->getValue();                                         // slot 7; the reference is not released (as in the original)
            customizationData->release();
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SharedImageDesignerManager::SkillMods ClientImageDesignerManager::getSkillModsForDesigner(NetworkId const &designerId)
{
    SharedImageDesignerManager::SkillMods skillMods;                                        // all zero

    if (!ms_installed)
        return skillMods;

    Object *const o = NetworkIdManager::getObjectById(designerId);
    ClientObject *const co = o ? o->asClientObject() : nullptr;
    CreatureObject *const designer = co ? co->asCreatureObject() : nullptr;
    if (designer)
    {
        skillMods.bodySkillMod = designer->getSkillModValue(SharedImageDesignerManager::cms_bodySkillModName);
        skillMods.faceSkillMod = designer->getSkillModValue(SharedImageDesignerManager::cms_faceSkillModName);
        skillMods.markingsSkillMod = designer->getSkillModValue(SharedImageDesignerManager::cms_markingsSkillModName);
        skillMods.hairSkillMod = designer->getSkillModValue(SharedImageDesignerManager::cms_hairSkillModName);
    }
    return skillMods;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
NetworkId ClientImageDesignerManager::getNextClientNetworkId()
{
    static int const lastAvailableClientNetworkId = 10000000;
    for (;;)
    {
        ++s_lastUsedNetworkId;
        if (!WorldSnapshot::isClientCached(s_lastUsedNetworkId))
        {
            NetworkId const candidate(static_cast<int64_t>(s_lastUsedNetworkId));
            if (!NetworkIdManager::getObjectById(candidate))
                return candidate;
        }
        if (s_lastUsedNetworkId >= lastAvailableClientNetworkId)
            s_lastUsedNetworkId = 0;
    }
}

void ClientImageDesignerManager::resetNextClientNetworkIdForTests()
{
    s_lastUsedNetworkId = 1;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CustomizationData *ClientImageDesignerManager::fetchCustomizationDataForCustomization(CreatureObject &creature, CustomizationManager::Customization const &customization)
{
    Object *objectToQuery = &creature;
    if (customization.isVarHairColor)                                                       // +0x53
    {
        ClientObject *const hair = creature.getObjectInSlot("hair");
        TangibleObject *const tangibleHair = hair ? hair->asTangibleObject() : nullptr;     // vtable +0x70
        if (!tangibleHair)
            return nullptr;
        objectToQuery = tangibleHair;
    }
    return TangibleCustomization::fetchCustomizationData(*objectToQuery);
}
