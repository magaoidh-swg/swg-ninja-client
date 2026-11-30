// ShipChassis.cpp -- see ShipChassis.h.
#include "ShipChassis.h"

#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "ShipChassisSlot.h"
#include "ShipChassisWritable.h"
#include "ShipDataHooks.h"
#include "UtilityDiag.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace
{
    typedef std::map<PersistentCrcString, ShipChassis *> NameChassisMap;
    typedef std::map<uint32_t, const ShipChassis *> CrcChassisMap;

    NameChassisMap *s_nameChassisMap = 0;                               // owns the chassis objects
    CrcChassisMap s_crcChassisMap;
    ShipChassis::PersistentCrcStringVector *s_shipChassisNameVector = 0;
    bool s_installed = false;
    bool s_useWritableChassis = false;
    const char *const s_filename = "datatables/space/ship_chassis.iff";

    const int cs_numExplicitSlotTypes = static_cast<int>(ShipChassisSlotType::SCST_num_explicit_types);     // 0x14
    const int cs_noSlot = static_cast<int>(ShipChassisSlotType::SCST_num_types);                            // 0x70

    struct LessCrcStringPointer
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }
    };

    void requireInstalled()
    {
        if (!s_nameChassisMap)
            UtilityDiag::fatal("ShipChassis not installed");
    }
}

void ShipChassis::install()
{
    if (s_installed)
        return;

    s_nameChassisMap = new NameChassisMap;
    s_shipChassisNameVector = new PersistentCrcStringVector;
    s_installed = true;
    load();
    ExitChain::add(ShipChassis::remove, "ShipChassis::remove");
}

void ShipChassis::remove()
{
    if (s_nameChassisMap)
    {
        for (NameChassisMap::iterator it = s_nameChassisMap->begin(); it != s_nameChassisMap->end(); ++it)
            delete it->second;                                          // virtual deleting dtor
        s_nameChassisMap->clear();
        delete s_nameChassisMap;
        s_nameChassisMap = 0;
    }
    s_crcChassisMap.clear();
    if (s_shipChassisNameVector)
    {
        for (PersistentCrcStringVector::iterator it = s_shipChassisNameVector->begin(); it != s_shipChassisNameVector->end(); ++it)
            delete *it;
        s_shipChassisNameVector->clear();
        delete s_shipChassisNameVector;
        s_shipChassisNameVector = 0;
    }
    s_installed = false;
}

void ShipChassis::setUseWritableChassis(bool onlyUseThisForTools)
{
    s_useWritableChassis = onlyUseThisForTools;
}

const char *ShipChassis::getFilename()
{
    return s_filename;
}

void ShipChassis::load()
{
    Iff iff;
    if (!IffSource::open(s_filename, iff, true))
    {
        UtilityDiag::warning("Data file %s not available.", s_filename);
        return;
    }

    DataTable dt;
    dt.load(iff);

    const std::string colName("name");
    const std::string suffixHitWeight("_hitweight");
    const std::string suffixTargetable("_targetable");
    const std::string colFlyBySound("flyby_sound");
    const std::string colWingOpenSpeedFactor("wing_open_speed_factor");
    const std::string colHitSoundGroup("hit_sound_group");

    const int numRows = dt.getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        ShipChassis *chassis = 0;
        if (s_useWritableChassis)
            chassis = new ShipChassisWritable;
        else
            chassis = new ShipChassis;

        const TemporaryCrcString nameString(dt.getStringValue(colName, row).c_str(), true);
        chassis->setName(nameString);

        chassis->m_flybySound = dt.getStringValue(colFlyBySound, row);          // direct member assignment
        chassis->setWingOpenSpeedFactor(dt.getFloatValue(colWingOpenSpeedFactor, row));
        chassis->setHitSoundGroup(dt.getStringValue(colHitSoundGroup, row));

        for (int slotType = 0; slotType < cs_numExplicitSlotTypes; ++slotType)
        {
            const std::string &slotName = ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(slotType));
            const int colNumber = dt.findColumnNumber(slotName);
            if (colNumber < 0)
                continue;
            const std::string &compatibilities = dt.getStringValue(colNumber, row);
            if (compatibilities.empty())
                continue;

            const int hitWeight = dt.getIntValue(slotName + suffixHitWeight, row);
            const bool targetable = dt.getIntValue(slotName + suffixTargetable, row) == 1;

            const ShipChassisSlot slot(static_cast<ShipChassisSlotType::Type>(slotType), compatibilities, hitWeight, targetable);
            chassis->addSlot(slot);
            if (targetable)
                chassis->setSlotTargetable(static_cast<int>(slot.getSlotType()), true);
        }

        chassis->addChassis(false);
    }

    std::sort(s_shipChassisNameVector->begin(), s_shipChassisNameVector->end(), LessCrcStringPointer());
}

bool ShipChassis::save(const std::string &filename)
{
    std::string tabStr;

    // column names
    tabStr += "name\t";
    tabStr += "flyby_sound\t";
    tabStr += "hit_sound_group\t";
    tabStr += "wing_open_speed_factor";
    for (int slot = 0; slot < cs_numExplicitSlotTypes; ++slot)
    {
        tabStr.push_back('\t');
        const std::string &slotName = ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(slot));
        tabStr += slotName + "\t";
        tabStr += slotName + "_hitweight\t";
        tabStr += slotName + "_targetable";
    }

    // column types
    tabStr.push_back('\n');
    tabStr += "s\t";
    tabStr += "s\t";
    tabStr += "s\t";
    tabStr += "f[1.0]";
    for (int slot = 0; slot < cs_numExplicitSlotTypes; ++slot)
    {
        tabStr.push_back('\t');
        tabStr += "s\t";
        tabStr += "i[10]\t";
        tabStr += "b[0]";
    }

    // data rows
    {
        StringVector chassisNames;
        getSortedNameList(chassisNames);

        for (StringVector::const_iterator it = chassisNames.begin(); it != chassisNames.end(); ++it)
        {
            const ShipChassis *chassis = findShipChassisByName(ConstCharCrcString(it->c_str()));

            tabStr.push_back('\n');
            tabStr += *it + "\t";
            tabStr += chassis->getFlyBySound() + "\t";
            tabStr += chassis->getHitSoundGroup() + "\t";
            char buf[128];
            std::snprintf(buf, sizeof(buf), "%2.2f", static_cast<double>(chassis->getWingOpenSpeedFactor()));
            tabStr += buf;

            for (int slotType = 0; slotType < cs_numExplicitSlotTypes; ++slotType)
            {
                tabStr.push_back('\t');
                const ShipChassisSlot *slot = chassis->getSlot(static_cast<ShipChassisSlotType::Type>(slotType));
                if (!slot)
                {
                    tabStr += "\t\t";
                    continue;
                }

                bool first = true;
                const ShipChassisSlot::CompatibilityVector &compatibilities = slot->getCompatibilities();
                for (ShipChassisSlot::CompatibilityVector::const_iterator c = compatibilities.begin(); c != compatibilities.end(); ++c)
                {
                    if (!first)
                        tabStr.push_back(' ');
                    first = false;
                    tabStr += std::string((*c)->getString());
                }

                tabStr.push_back('\t');
                if (slot->getHitWeight() != 10)
                    tabStr.push_back(static_cast<char>(10));            // the original appends the character 10 (a line feed), not the digits
                tabStr.push_back('\t');
                if (slot->isTargetable())
                    tabStr += "1";
            }
        }
    }
    tabStr.push_back('\n');

    bool result = false;
    std::FILE *file = std::fopen(filename.c_str(), "wb");               // StdioFileFactory::createFile(name, "wb")
    if (!file)
    {
        UtilityDiag::warning("ShipChassis failed to write file [%s]", filename.c_str());
    }
    else
    {
        result = std::fwrite(tabStr.data(), 1, tabStr.size(), file) == tabStr.size();
        std::fclose(file);
    }
    return result;
}

ShipChassis::ShipChassis()
    : m_name(), m_slots(new SlotVector), m_targetableSlots(new IntVector), m_flybySound(), m_wingOpenSpeedFactor(1.0f), m_hitSoundGroup()
{
}

ShipChassis::ShipChassis(const ShipChassis &rhs)
    : m_name(rhs.m_name), m_slots(new SlotVector(*rhs.m_slots)), m_targetableSlots(new IntVector(*rhs.m_targetableSlots)),
      m_flybySound(rhs.m_flybySound), m_wingOpenSpeedFactor(rhs.m_wingOpenSpeedFactor), m_hitSoundGroup(rhs.m_hitSoundGroup)
{
}

ShipChassis::~ShipChassis()
{
    delete m_slots;
    m_slots = 0;
    delete m_targetableSlots;
    m_targetableSlots = 0;
}

const ShipChassis *ShipChassis::findShipChassisByName(const CrcString &chassisName)
{
    requireInstalled();
    const NameChassisMap::const_iterator it = s_nameChassisMap->find(PersistentCrcString(chassisName));
    return it == s_nameChassisMap->end() ? 0 : it->second;
}

const ShipChassis *ShipChassis::findShipChassisByCrc(uint32_t chassisCrc)
{
    const CrcChassisMap::const_iterator it = s_crcChassisMap.find(chassisCrc);
    return it == s_crcChassisMap.end() ? 0 : it->second;
}

void ShipChassis::addSlot(const ShipChassisSlot &slot)
{
    m_slots->push_back(slot);
}

void ShipChassis::removeSlot(int chassisSlotType)
{
    for (SlotVector::iterator it = m_slots->begin(); it != m_slots->end(); ++it)
    {
        if (static_cast<int>(it->getSlotType()) == chassisSlotType)
        {
            m_slots->erase(it);
            break;
        }
    }
    setSlotTargetable(chassisSlotType, false);                          // virtual slot [3]
}

void ShipChassis::setSlotTargetable(int chassisSlotType, bool targetable)
{
    if (!targetable)
    {
        m_targetableSlots->erase(std::remove(m_targetableSlots->begin(), m_targetableSlots->end(), chassisSlotType), m_targetableSlots->end());
        return;
    }

    if (getSlot(static_cast<ShipChassisSlotType::Type>(chassisSlotType)) == 0)
    {
        UtilityDiag::warning("ShipChassis cannot set non existant slot [%d] targetable", chassisSlotType);
        return;
    }
    if (std::find(m_targetableSlots->begin(), m_targetableSlots->end(), chassisSlotType) == m_targetableSlots->end())
        m_targetableSlots->push_back(chassisSlotType);
}

const ShipChassisSlot *ShipChassis::getSlot(ShipChassisSlotType::Type shipChassisSlotType) const
{
    return const_cast<ShipChassis *>(this)->getSlot(shipChassisSlotType);
}

ShipChassisSlot *ShipChassis::getSlot(ShipChassisSlotType::Type shipChassisSlotType)
{
    for (SlotVector::iterator it = m_slots->begin(); it != m_slots->end(); ++it)
        if (it->getSlotType() == shipChassisSlotType)
            return &*it;
    return 0;
}

ShipChassisSlotType::Type ShipChassis::getPreviousTargetableSlot(uint32_t chassisCrc, ShipChassisSlotType::Type currentlyTargetedSlotType)
{
    const ShipChassis *chassis = findShipChassisByCrc(chassisCrc);
    if (chassis)
        return chassis->getPreviousTargetableSlot(currentlyTargetedSlotType);
    return ShipChassisSlotType::SCST_num_types;
}

ShipChassisSlotType::Type ShipChassis::getPreviousTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const
{
    const IntVector &v = *m_targetableSlots;
    if (v.empty())
        return ShipChassisSlotType::SCST_num_types;
    if (currentlyTargetedSlotType == ShipChassisSlotType::SCST_num_types)
        return static_cast<ShipChassisSlotType::Type>(v.back());
    if (v.front() == static_cast<int>(currentlyTargetedSlotType))
        return ShipChassisSlotType::SCST_num_types;
    for (IntVector::const_iterator it = v.begin(); it != v.end(); ++it)
        if (*it == static_cast<int>(currentlyTargetedSlotType))
            return static_cast<ShipChassisSlotType::Type>(*(it - 1));
    return ShipChassisSlotType::SCST_num_types;
}

ShipChassisSlotType::Type ShipChassis::getNextTargetableSlot(uint32_t chassisCrc, ShipChassisSlotType::Type currentlyTargetedSlotType)
{
    // Faithful to the original, including its quirk: for a slot that is found (and is not the last one) the SAME slot type is returned
    int result = cs_noSlot;
    const ShipChassis *chassis = findShipChassisByCrc(chassisCrc);
    if (chassis)
    {
        const IntVector &v = *chassis->m_targetableSlots;
        if (!v.empty())
        {
            if (currentlyTargetedSlotType == ShipChassisSlotType::SCST_num_types)
                return static_cast<ShipChassisSlotType::Type>(v.front());
            result = v.front();
            for (IntVector::const_iterator it = v.begin(); it != v.end();)
            {
                const int slotType = *it;
                ++it;
                if (slotType == static_cast<int>(currentlyTargetedSlotType))
                {
                    if (it == v.end())
                        return ShipChassisSlotType::SCST_num_types;
                    return static_cast<ShipChassisSlotType::Type>(slotType);
                }
            }
        }
    }
    return static_cast<ShipChassisSlotType::Type>(result);
}

ShipChassisSlotType::Type ShipChassis::getNextTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const
{
    const IntVector &v = *m_targetableSlots;
    if (v.empty())
        return ShipChassisSlotType::SCST_num_types;
    if (currentlyTargetedSlotType == ShipChassisSlotType::SCST_num_types)
        return static_cast<ShipChassisSlotType::Type>(v.front());
    if (v.back() == static_cast<int>(currentlyTargetedSlotType))
        return ShipChassisSlotType::SCST_num_types;
    for (IntVector::const_iterator it = v.end(); it != v.begin(); --it)
        if (*(it - 1) == static_cast<int>(currentlyTargetedSlotType))
            return static_cast<ShipChassisSlotType::Type>(*it);
    return ShipChassisSlotType::SCST_num_types;
}

bool ShipChassis::isSlotTargetable(int chassisSlotType) const
{
    return std::find(m_targetableSlots->begin(), m_targetableSlots->end(), chassisSlotType) != m_targetableSlots->end();
}

bool ShipChassis::isSlotTargetable(uint32_t chassisCrc, ShipChassisSlotType::Type shipChassisSlotType)
{
    const ShipChassis *chassis = findShipChassisByCrc(chassisCrc);
    return chassis ? chassis->isSlotTargetable(static_cast<int>(shipChassisSlotType)) : false;
}

ShipChassisSlotType::Type ShipChassis::getSlotPowerPriority(int slotIndex) const
{
    if (slotIndex < 0 || slotIndex > 0x6f)
        return ShipChassisSlotType::SCST_num_types;
    return static_cast<ShipChassisSlotType::Type>(slotIndex);
}

const ShipChassis::PersistentCrcStringVector &ShipChassis::getShipChassisCrcVector()
{
    requireInstalled();
    return *s_shipChassisNameVector;
}

ShipChassis::StringVector &ShipChassis::getSortedNameList(StringVector &chassisNames)
{
    const PersistentCrcStringVector &names = getShipChassisCrcVector();
    chassisNames.reserve(names.size());
    for (PersistentCrcStringVector::const_iterator it = names.begin(); it != names.end(); ++it)
        chassisNames.push_back(std::string((*it)->getString()));
    std::sort(chassisNames.begin(), chassisNames.end());
    return chassisNames;
}

void ShipChassis::setFlybySound(const std::string &flybySound)
{
    m_flybySound = flybySound;
}

void ShipChassis::setWingOpenSpeedFactor(float wingOpenSpeedFactor)
{
    m_wingOpenSpeedFactor = wingOpenSpeedFactor;
}

void ShipChassis::setHitSoundGroup(const std::string &hitSoundGroup)
{
    m_hitSoundGroup = hitSoundGroup;
}

bool ShipChassis::addChassis(bool doSort)
{
    if (doSort && findShipChassisByCrc(getCrc()) != 0)
    {
        UtilityDiag::warning("ShipChassis attempt to add multiple [%s] chassis", m_name.getString());
        return false;
    }

    s_nameChassisMap->insert(std::make_pair(m_name, this));
    s_crcChassisMap.insert(std::make_pair(getCrc(), static_cast<const ShipChassis *>(this)));
    s_shipChassisNameVector->push_back(new PersistentCrcString(m_name));

    if (doSort)
        std::sort(s_shipChassisNameVector->begin(), s_shipChassisNameVector->end(), LessCrcStringPointer());
    return true;
}

bool ShipChassis::removeChassis()
{
    if (s_nameChassisMap->find(m_name) == s_nameChassisMap->end() || s_crcChassisMap.find(getCrc()) == s_crcChassisMap.end())
        return false;

    s_nameChassisMap->erase(m_name);
    s_crcChassisMap.erase(getCrc());
    for (PersistentCrcStringVector::iterator it = s_shipChassisNameVector->begin(); it != s_shipChassisNameVector->end(); ++it)
    {
        if ((*it)->getCrc() == getCrc())
        {
            delete *it;             // the original only drops the pointer (leaks the string); freeing it has no observable effect
            s_shipChassisNameVector->erase(it);
            break;
        }
    }
    return true;
}

bool ShipChassis::setName(const CrcString &name)
{
    if (findShipChassisByName(name) != 0)
    {
        UtilityDiag::warning("ShipChassis attempt to set name [%s] already exists", name.getString());
        return false;
    }

    if (this == findShipChassisByCrc(getCrc()))
    {
        ShipDataHooks::updateChassisCrc(m_name.getCrc(), name.getCrc());
        if (!removeChassis())
            return false;
        m_name.CrcString::set(name);
        if (!addChassis(true))
            return false;
    }
    else
    {
        m_name.CrcString::set(name);
    }
    return true;
}
