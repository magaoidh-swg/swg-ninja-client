// ShipComponentAttachmentManager.cpp -- see ShipComponentAttachmentManager.h.
#include "ShipComponentAttachmentManager.h"

#include "CrcStrings.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "ObjectTemplateList.h"
#include "ShipChassis.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentType.h"
#include "ShipDataHooks.h"
#include "UnicodeUtils.h"
#include "UtilityDiag.h"

#include <cstdio>
#include <map>

namespace
{
    typedef ShipComponentAttachmentManager::TemplateHardpointPairVector TemplateHardpointPairVector;
    typedef ShipComponentAttachmentManager::HardpointVector HardpointVector;

    // key of the three maps: chassis crc, component crc, chassis slot type
    class AttachmentKey
    {
    public:
        uint32_t chassisCrc;
        uint32_t componentCrc;
        int chassisSlotType;

        AttachmentKey() : chassisCrc(0), componentCrc(0), chassisSlotType(0) {}
        AttachmentKey(uint32_t _chassisCrc, uint32_t _componentCrc, int _chassisSlotType) : chassisCrc(_chassisCrc), componentCrc(_componentCrc), chassisSlotType(_chassisSlotType) {}

        bool operator<(const AttachmentKey &other) const
        {
            if (chassisCrc < other.chassisCrc)
                return true;
            if (chassisCrc == other.chassisCrc)
            {
                if (componentCrc < other.componentCrc)
                    return true;
                if (componentCrc == other.componentCrc)
                    return chassisSlotType < other.chassisSlotType;
            }
            return false;
        }
    };

    typedef std::map<AttachmentKey, TemplateHardpointPairVector> AttachmentMap;
    typedef std::map<AttachmentKey, float> ComponentHitRangeMap;
    typedef std::map<AttachmentKey, HardpointVector> ExtraHardpointsMap;

    AttachmentMap *s_attachmentMap = nullptr;
    ComponentHitRangeMap *s_componentHitRangeMap = nullptr;
    ExtraHardpointsMap *s_extraHardpointsMap = nullptr;
    const std::string s_attachmentTemplatePrefix("object/tangible/ship/attachment/");
    bool s_installed = false;
    ShipComponentAttachmentManager::TabCompiler s_tabCompiler = nullptr;

    void requireInstalled()
    {
        if (!s_attachmentMap)
            UtilityDiag::fatal("ShipComponentAttachmentManager not installed");
    }

    void emitChanged(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType)
    {
        ShipComponentAttachmentManager::getAttachmentsChangedTransceiver().emitMessage(
            ShipComponentAttachmentManager::Messages::AttachmentsChanged::Payload(chassisCrc, std::make_pair(componentCrc, chassisSlotType)));
    }
}

ShipComponentAttachmentManager::AttachmentsChangedTransceiver &ShipComponentAttachmentManager::getAttachmentsChangedTransceiver()
{
    static AttachmentsChangedTransceiver s_transceiver;
    return s_transceiver;
}

void ShipComponentAttachmentManager::setTabCompiler(TabCompiler compiler)
{
    s_tabCompiler = compiler;
}

void ShipComponentAttachmentManager::install()
{
    if (s_installed)
        return;
    s_attachmentMap = new AttachmentMap;
    s_componentHitRangeMap = new ComponentHitRangeMap;
    s_extraHardpointsMap = new ExtraHardpointsMap;
    load();
    ExitChain::add(ShipComponentAttachmentManager::remove, "ShipComponentAttachmentManager::remove");
    s_installed = true;
    // ShipComponentDescriptor::setName / ShipChassis::setName call the two update functions directly in the original
    ShipDataHooks::setComponentCrcUpdateHook(ShipComponentAttachmentManager::updateComponentCrc);
    ShipDataHooks::setChassisCrcUpdateHook(ShipComponentAttachmentManager::updateChassisCrc);
}

void ShipComponentAttachmentManager::remove()
{
    delete s_attachmentMap;
    s_attachmentMap = nullptr;
    delete s_componentHitRangeMap;
    s_componentHitRangeMap = nullptr;
    delete s_extraHardpointsMap;
    s_extraHardpointsMap = nullptr;
    s_installed = false;
    ShipDataHooks::setComponentCrcUpdateHook(nullptr);
    ShipDataHooks::setChassisCrcUpdateHook(nullptr);
}

void ShipComponentAttachmentManager::load()
{
    const ShipChassis::PersistentCrcStringVector &shipChassisNames = ShipChassis::getShipChassisCrcVector();
    for (ShipChassis::PersistentCrcStringVector::const_iterator it = shipChassisNames.begin(); it != shipChassisNames.end(); ++it)
    {
        const PersistentCrcString &name = *(*it);
        const std::string chassisFilename = std::string("datatables/space/ship_chassis_") + std::string(name.getString()) + std::string(".iff");

        Iff iff;
        if (!IffSource::open(chassisFilename, iff, true))
            continue;
        DataTable dt;
        dt.load(iff);

        const int numRows = dt.getNumRows();
        for (int row = 0; row < numRows; ++row)
        {
            const std::string &componentName = dt.getStringValue(0, row);
            if (componentName.empty())
                continue;

            const TemporaryCrcString componentCrcString(componentName.c_str(), true);
            const ShipComponentDescriptor *const shipComponentDescriptor = ShipComponentDescriptor::findShipComponentDescriptorByName(componentCrcString);
            if (!shipComponentDescriptor)
            {
                UtilityDiag::warning("ShipComponentAttachmentManager chassis [%s] specified invalid component [%s]", name.getString(), componentName.c_str());
                continue;
            }

            for (int slotTypeIndex = 0; slotTypeIndex < static_cast<int>(ShipChassisSlotType::SCST_num_types); ++slotTypeIndex)
            {
                const std::string &slotName = ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(slotTypeIndex));
                if (!dt.doesColumnExist(slotName))
                    continue;
                const std::string &attachments = dt.getStringValue(slotName, row);
                if (attachments.empty())
                    continue;

                const ShipComponentType::Type componentType =
                    static_cast<ShipComponentType::Type>(ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(slotTypeIndex)));
                const std::string &componentTypeName = ShipComponentType::getNameFromType(componentType);

                TemplateHardpointPairVector thpv;
                HardpointVector extraHardpoints;

                size_t pos = 0;
                std::string attachmentToken;
                while (pos != std::string::npos && Unicode::getFirstToken(attachments, pos, pos, attachmentToken, ","))
                {
                    attachmentToken = Unicode::getTrim(attachmentToken, " \n\r\t");
                    if (pos != std::string::npos)
                        ++pos;
                    if (attachmentToken.empty())
                        continue;

                    const size_t colonPos = attachmentToken.find(':');
                    if (colonPos == std::string::npos)
                    {
                        // a hardpoint used for targeting only, no object is attached to it
                        extraHardpoints.push_back(PersistentCrcString(attachmentToken.c_str(), true));
                    }
                    else
                    {
                        const std::string objectTemplateName =
                            s_attachmentTemplatePrefix + componentTypeName + std::string("/shared_") + attachmentToken.substr(0, colonPos) + std::string(".iff");
                        const ObjectTemplateList::ConstCharCrcString objectTemplateCrcString = ObjectTemplateList::lookUp(objectTemplateName.c_str());
                        if (objectTemplateCrcString.crc == 0)
                        {
                            UtilityDiag::warning("ShipComponentAttachmentManager chassis [%s] specified invalid object template [%s (%s)] for component [%s] slot [%s]",
                                                 name.getString(), objectTemplateName.c_str(), attachmentToken.c_str(), componentName.c_str(), slotName.c_str());
                        }
                        const std::string hardpointName = attachmentToken.substr(colonPos + 1);
                        thpv.push_back(TemplateHardpointPair(objectTemplateCrcString.crc, PersistentCrcString(hardpointName.c_str(), true)));
                    }
                }

                const AttachmentKey attachmentKey(name.getCrc(), shipComponentDescriptor->getCrc(), slotTypeIndex);
                s_attachmentMap->insert(std::make_pair(attachmentKey, thpv));
                if (!extraHardpoints.empty())
                    s_extraHardpointsMap->insert(std::make_pair(attachmentKey, extraHardpoints));

                if (dt.doesColumnExist(std::string("hit_range")))
                {
                    const float hitRange = dt.getFloatValue(std::string("hit_range"), row);
                    if (hitRange != 0.0f)
                        s_componentHitRangeMap->insert(std::make_pair(attachmentKey, hitRange));
                }
            }
        }
    }
}

bool ShipComponentAttachmentManager::save(const std::string &dsrcPath, const std::string &dataPath)
{
    bool retval = true;
    const ShipChassis::PersistentCrcStringVector &shipChassisNames = ShipChassis::getShipChassisCrcVector();
    for (ShipChassis::PersistentCrcStringVector::const_iterator it = shipChassisNames.begin(); it != shipChassisNames.end(); ++it)
    {
        const PersistentCrcString &chassisName = *(*it);
        const std::string chassisFilenameTab = dsrcPath + "/datatables/space/ship_chassis_" + chassisName.getString() + ".tab";
        const std::string chassisFilenameIff = dataPath + "/datatables/space/ship_chassis_" + chassisName.getString() + ".iff";
        retval = saveChassisInfo(chassisName.getString(), chassisFilenameTab, chassisFilenameIff) && retval;
    }
    return retval;
}

bool ShipComponentAttachmentManager::saveChassisInfo(const std::string &chassisName, const std::string &filenameTab, const std::string &filenameIff)
{
    const ShipChassis *const chassis = ShipChassis::findShipChassisByName(ConstCharCrcString(chassisName.c_str()));
    if (!chassis)
        return false;
    const uint32_t chassisCrc = chassis->getCrc();

    const ShipComponentDescriptor::StringVector componentNames = ShipComponentDescriptor::getComponentDescriptorNames();
    const int numTypes = static_cast<int>(ShipChassisSlotType::SCST_num_types);

    bool columnPresent[ShipChassisSlotType::SCST_num_types];
    for (int slot = 0; slot < numTypes; ++slot)
        columnPresent[slot] = false;

    for (ShipComponentDescriptor::StringVector::const_iterator it = componentNames.begin(); it != componentNames.end(); ++it)
    {
        const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorByName(ConstCharCrcString(it->c_str()));
        if (!descriptor)
            return false;
        const uint32_t componentCrc = descriptor->getCrc();
        for (int slot = 0; slot < numTypes; ++slot)
            if (!getAttachmentsForShip(chassisCrc, componentCrc, slot).empty())
                columnPresent[slot] = true;
    }

    // header: column names, column types
    std::string tabStr("component");
    for (int slot = 0; slot < numTypes; ++slot)
        if (columnPresent[slot])
        {
            tabStr.push_back('\t');
            tabStr += ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(slot));
        }
    tabStr.push_back('\n');
    tabStr += "s";
    for (int slot = 0; slot < numTypes; ++slot)
        if (columnPresent[slot])
            tabStr += "\ts";
    tabStr.push_back('\n');

    // data rows
    for (ShipComponentDescriptor::StringVector::const_iterator it = componentNames.begin(); it != componentNames.end(); ++it)
    {
        const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorByName(ConstCharCrcString(it->c_str()));
        if (!descriptor)
            return false;
        const uint32_t componentCrc = descriptor->getCrc();

        bool showThisRow = false;
        for (int slot = 0; slot < numTypes; ++slot)
            if (!getAttachmentsForShip(chassisCrc, componentCrc, slot).empty())
            {
                showThisRow = true;
                break;
            }
        if (!showThisRow)
            continue;

        tabStr += descriptor->getName().getString();
        for (int slot = 0; slot < numTypes; ++slot)
        {
            if (!columnPresent[slot])
                continue;
            const TemplateHardpointPairVector &thpv = getAttachmentsForShip(chassisCrc, componentCrc, slot);
            tabStr.push_back('\t');
            bool firstThp = true;
            for (TemplateHardpointPairVector::const_iterator tit = thpv.begin(); tit != thpv.end(); ++tit)
            {
                const uint32_t templateCrc = tit->first;
                const PersistentCrcString &hardpointName = tit->second;
                if (!firstThp)
                    tabStr.push_back(',');
                const ObjectTemplateList::ConstCharCrcString templateName = ObjectTemplateList::lookUp(templateCrc);
                std::string templateNameStr(templateName.text);
                if (templateNameStr.empty())
                {
                    UtilityDiag::warning("ShipComponentAttachmentManager::save could not resolve template crc [%d]", static_cast<int>(templateCrc));
                    continue;
                }
                firstThp = false;

                const std::string &componentTypeName = ShipComponentType::getNameFromType(
                    static_cast<ShipComponentType::Type>(ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(slot))));
                const std::string attachmentTemplatePrefix = s_attachmentTemplatePrefix + componentTypeName + std::string("/shared_");
                if (templateNameStr.find(attachmentTemplatePrefix) != 0)
                {
                    UtilityDiag::warning("Malformed template [%s], should start with [%s]", templateNameStr.c_str(), attachmentTemplatePrefix.c_str());
                    return false;
                }
                templateNameStr.erase(0, attachmentTemplatePrefix.size());
                if (templateNameStr.size() <= 4 || (templateNameStr.find(".iff") != templateNameStr.size() - 4))
                {
                    UtilityDiag::warning("Malformed template [%s], should end with [.iff]", templateNameStr.c_str());
                    return false;
                }
                templateNameStr.erase(templateNameStr.size() - 4, 4);
                tabStr += templateNameStr;
                tabStr.push_back(':');
                tabStr += hardpointName.getString();
            }
        }
        tabStr.push_back('\n');
    }
    tabStr.push_back('\n');

    bool retval = false;
    std::FILE *file = std::fopen(filenameTab.c_str(), "wb");   // StdioFileFactory::createFile(name, "wb")
    if (!file)
    {
        UtilityDiag::warning("ShipComponentDescriptor failed to write file [%s]", filenameTab.c_str());   // the string is shared with the descriptor
    }
    else
    {
        retval = std::fwrite(tabStr.data(), 1, tabStr.size(), file) == tabStr.size();
        std::fclose(file);
    }
    if (!retval)
        return false;

    // DataTableWriter::loadFromSpreadsheet(tab) + save(iff, true)
    if (s_tabCompiler)
    {
        if (s_tabCompiler(filenameTab.c_str(), filenameIff.c_str()))
            return true;
        UtilityDiag::warning("ShipComponentAttachmentManager failed to compile file [%s] to [%s]", filenameIff.c_str(), filenameTab.c_str());
        return false;
    }
    UtilityDiag::unimplemented("ShipComponentAttachmentManager::saveChassisInfo: DataTableWriter (.tab -> .iff compile) is not reconstructed");
    return false;
}

const ShipComponentAttachmentManager::TemplateHardpointPairVector &ShipComponentAttachmentManager::getAttachmentsForShip(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType)
{
    requireInstalled();
    AttachmentMap::const_iterator it = s_attachmentMap->find(AttachmentKey(chassisCrc, componentCrc, chassisSlotType));
    if (it != s_attachmentMap->end())
        return it->second;
    return (*s_attachmentMap)[AttachmentKey(0, 0, 0)];   // an empty entry is created on first use
}

bool ShipComponentAttachmentManager::getAttachmentsForShip(uint32_t chassisCrc, uint32_t componentCrc, const TemplateHardpointPairVector **thpVectors)
{
    requireInstalled();
    bool found = false;
    for (int i = 0; i < static_cast<int>(ShipChassisSlotType::SCST_num_types); ++i)
    {
        AttachmentMap::const_iterator it = s_attachmentMap->find(AttachmentKey(chassisCrc, componentCrc, i));
        if (it == s_attachmentMap->end() || it->second.empty())
            thpVectors[i] = nullptr;
        else
        {
            thpVectors[i] = &it->second;
            found = true;
        }
    }
    return found;
}

const ShipComponentAttachmentManager::HardpointVector &ShipComponentAttachmentManager::getExtraHardpointsForComponent(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType)
{
    requireInstalled();
    static const HardpointVector emptyHardpointVector;
    ExtraHardpointsMap::const_iterator it = s_extraHardpointsMap->find(AttachmentKey(chassisCrc, componentCrc, chassisSlotType));
    if (it != s_extraHardpointsMap->end())
        return it->second;
    return emptyHardpointVector;
}

float ShipComponentAttachmentManager::getComponentHitRange(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType)
{
    requireInstalled();
    ComponentHitRangeMap::const_iterator it = s_componentHitRangeMap->find(AttachmentKey(chassisCrc, componentCrc, chassisSlotType));
    if (it != s_componentHitRangeMap->end())
        return it->second;
    return -1.0f;
}

void ShipComponentAttachmentManager::setAttachmentsForShip(uint32_t chassisCrc, uint32_t componentCrc, int chassisSlotType, const TemplateHardpointPairVector &attachments)
{
    requireInstalled();
    const AttachmentKey key(chassisCrc, componentCrc, chassisSlotType);
    s_attachmentMap->erase(key);
    if (!attachments.empty())
        s_attachmentMap->insert(std::make_pair(key, attachments));
    emitChanged(chassisCrc, componentCrc, chassisSlotType);
}

const std::string &ShipComponentAttachmentManager::getAttachmentTemplatePrefix()
{
    return s_attachmentTemplatePrefix;
}

void ShipComponentAttachmentManager::updateComponentCrc(uint32_t oldComponentCrc, uint32_t newComponentCrc)
{
    if (oldComponentCrc == newComponentCrc)
        return;
    requireInstalled();
    for (AttachmentMap::iterator it = s_attachmentMap->begin(); it != s_attachmentMap->end();)
    {
        const AttachmentKey oldKey = it->first;
        if (oldKey.componentCrc == oldComponentCrc)
        {
            const AttachmentKey newKey(oldKey.chassisCrc, newComponentCrc, oldKey.chassisSlotType);
            // a new crc of zero deletes the component
            if (newKey.componentCrc != 0)
                (*s_attachmentMap)[newKey] = it->second;
            s_attachmentMap->erase(it++);
            emitChanged(newKey.chassisCrc, oldKey.componentCrc, newKey.chassisSlotType);
            if (newKey.componentCrc != 0)
                emitChanged(newKey.chassisCrc, newKey.componentCrc, newKey.chassisSlotType);
            continue;
        }
        ++it;
    }
}

void ShipComponentAttachmentManager::updateChassisCrc(uint32_t oldChassisCrc, uint32_t newChassisCrc)
{
    if (oldChassisCrc == newChassisCrc)
        return;
    requireInstalled();
    for (AttachmentMap::iterator it = s_attachmentMap->begin(); it != s_attachmentMap->end();)
    {
        const AttachmentKey oldKey = it->first;
        if (oldKey.chassisCrc == oldChassisCrc)
        {
            const AttachmentKey newKey(newChassisCrc, oldKey.componentCrc, oldKey.chassisSlotType);
            // a new crc of zero deletes the chassis
            if (newKey.chassisCrc != 0)
                (*s_attachmentMap)[newKey] = it->second;
            s_attachmentMap->erase(it++);
            emitChanged(oldKey.chassisCrc, newKey.componentCrc, newKey.chassisSlotType);
            if (newKey.chassisCrc != 0)
                emitChanged(newKey.chassisCrc, newKey.componentCrc, newKey.chassisSlotType);
            continue;
        }
        ++it;
    }
}

void ShipComponentAttachmentManager::copyAttachmentsForComponent(uint32_t oldComponentCrc, uint32_t newComponentCrc)
{
    if (oldComponentCrc == newComponentCrc)
    {
        UtilityDiag::warning("ShipComponentAttachmentManager::copyAttachmentsForComponent() cannot copy from self");
        return;
    }
    if (oldComponentCrc == 0 || newComponentCrc == 0)
    {
        UtilityDiag::warning("ShipComponentAttachmentManager::copyAttachmentsForComponent() cannot copy from/to zero");
        return;
    }
    requireInstalled();
    for (AttachmentMap::iterator it = s_attachmentMap->begin(); it != s_attachmentMap->end(); ++it)
    {
        const AttachmentKey oldKey = it->first;
        if (oldKey.componentCrc == oldComponentCrc)
        {
            const AttachmentKey newKey(oldKey.chassisCrc, newComponentCrc, oldKey.chassisSlotType);
            (*s_attachmentMap)[newKey] = it->second;
            emitChanged(newKey.chassisCrc, newKey.componentCrc, newKey.chassisSlotType);
        }
    }
}

void ShipComponentAttachmentManager::copyAttachmentsForChassis(uint32_t oldChassisCrc, uint32_t newChassisCrc)
{
    if (oldChassisCrc == newChassisCrc)
    {
        UtilityDiag::warning("ShipComponentAttachmentManager::copyAttachmentsForChassis() cannot copy from self");
        return;
    }
    if (oldChassisCrc == 0 || newChassisCrc == 0)
    {
        UtilityDiag::warning("ShipComponentAttachmentManager::copyAttachmentsForChassis() cannot copy from/to zero");
        return;
    }
    requireInstalled();
    for (AttachmentMap::iterator it = s_attachmentMap->begin(); it != s_attachmentMap->end(); ++it)
    {
        const AttachmentKey oldKey = it->first;
        if (oldKey.chassisCrc == oldChassisCrc)
        {
            const AttachmentKey newKey(newChassisCrc, oldKey.componentCrc, oldKey.chassisSlotType);
            (*s_attachmentMap)[newKey] = it->second;
            emitChanged(newKey.chassisCrc, newKey.componentCrc, newKey.chassisSlotType);
        }
    }
}
