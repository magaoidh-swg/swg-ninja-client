// ShipChassisSlot.cpp -- see ShipChassisSlot.h.
#include "ShipChassisSlot.h"

#include "CrcStrings.h"
#include "UnicodeUtils.h"
#include "ShipComponentDescriptor.h"
#include "StringId.h"
#include "UtilityDiag.h"

#include <algorithm>

namespace
{
    struct LessCrcStringPointer
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }    // CrcString::operator<
    };

    void destroyAll(ShipChassisSlot::CompatibilityVector &v)
    {
        for (ShipChassisSlot::CompatibilityVector::iterator it = v.begin(); it != v.end(); ++it)
            delete *it;                                     // virtual dtor call with flags 1
        v.clear();
    }

    void copyCompatibilities(const ShipChassisSlot::CompatibilityVector &src, ShipChassisSlot::CompatibilityVector &dst)
    {
        destroyAll(dst);
        dst.reserve(src.size());
        for (ShipChassisSlot::CompatibilityVector::const_iterator it = src.begin(); it != src.end(); ++it)
            dst.push_back(new PersistentCrcString(**it));                           // PersistentCrcString(CrcString const&)
    }
}

ShipChassisSlot::ShipChassisSlot()
    : m_slotType(ShipChassisSlotType::SCST_num_types), m_compatibilities(new CompatibilityVector), m_hitWeight(1), m_targetable(false)
{
}

ShipChassisSlot::ShipChassisSlot(ShipChassisSlotType::Type slotType, const std::string &compatibilities, int hitWeight, bool targetable)
    : m_slotType(slotType), m_compatibilities(new CompatibilityVector), m_hitWeight(hitWeight), m_targetable(targetable)
{
    unpackCompatibilities(compatibilities);
}

ShipChassisSlot::ShipChassisSlot(const ShipChassisSlot &rhs)
    : m_slotType(rhs.m_slotType), m_compatibilities(new CompatibilityVector), m_hitWeight(rhs.m_hitWeight), m_targetable(rhs.m_targetable)
{
    copyCompatibilities(*rhs.m_compatibilities, *m_compatibilities);
}

ShipChassisSlot &ShipChassisSlot::operator=(const ShipChassisSlot &rhs)
{
    if (this != &rhs)
    {
        m_slotType = rhs.m_slotType;
        copyCompatibilities(*rhs.m_compatibilities, *m_compatibilities);
        m_hitWeight = rhs.m_hitWeight;
        m_targetable = rhs.m_targetable;
    }
    return *this;
}

ShipChassisSlot::~ShipChassisSlot()
{
    if (m_compatibilities)
    {
        destroyAll(*m_compatibilities);
        delete m_compatibilities;
        m_compatibilities = 0;
    }
}

void ShipChassisSlot::sortCompatibilities()
{
    std::sort(m_compatibilities->begin(), m_compatibilities->end(), LessCrcStringPointer());       // introsort + insertion sort
}

void ShipChassisSlot::unpackCompatibilities(const std::string &compatibilities)
{
    destroyAll(*m_compatibilities);

    // Unicode::getFirstToken with the delimiter set ", \n\r\t" (string); every token becomes a normalised
    // PersistentCrcString (ctor(char const*, bool) with applyNormalize == true).  Duplicates are kept.
    size_t pos = 0;
    size_t endpos = 0;
    std::string token;
    while (Unicode::getFirstToken(compatibilities, pos, endpos, token, ", \n\r\t"))
    {
        m_compatibilities->push_back(new PersistentCrcString(token.c_str(), true));
        if (endpos == std::string::npos)
            break;
        pos = endpos + 1;
    }
    sortCompatibilities();
}

std::string ShipChassisSlot::getCompatibilityString() const
{
    std::string result;
    for (CompatibilityVector::const_iterator it = m_compatibilities->begin(); it != m_compatibilities->end(); ++it)
    {
        result += (*it)->getString();
        result += ' ';                                                       // trailing separator after EVERY entry
    }
    return result;
}

Unicode::String ShipChassisSlot::getLocalizedSlotName() const
{
    return getLocalizedSlotInformation("ship_slot_n", "ship_slot_compatabilities_n");
}

Unicode::String ShipChassisSlot::getLocalizedSlotDescription() const
{
    return getLocalizedSlotInformation("ship_slot_d", "ship_slot_compatabilities_d");
}

Unicode::String ShipChassisSlot::getLocalizedSlotInformation(const std::string &stringTableGeneral, const std::string &stringTableSpecific) const
{
    const CompatibilityVector &compatibilities = *m_compatibilities;
    if (compatibilities.empty())
        return Unicode::String();

    const int type = static_cast<int>(m_slotType);
    if (type == static_cast<int>(ShipChassisSlotType::SCST_armor_0) || type == static_cast<int>(ShipChassisSlotType::SCST_armor_1) || compatibilities.size() > 1)
        return StringId(stringTableGeneral, ShipChassisSlotType::getNameFromType(m_slotType)).localize();

    return StringId(stringTableSpecific, compatibilities[0]->getString()).localize();
}

std::string ShipChassisSlot::getMatchingCompatibilityString(const ShipComponentDescriptor &descriptor) const
{
    if (!canAcceptComponent(descriptor))
        return std::string();
    return std::string(descriptor.getCompatibility().getString());
}

bool ShipChassisSlot::canAcceptComponent(const ShipComponentDescriptor &descriptor) const
{
    return canAcceptComponentType(static_cast<int>(descriptor.getComponentType())) && canAcceptCompatibility(descriptor.getCompatibility());
}

bool ShipChassisSlot::canAcceptComponentType(int shipComponentType) const
{
    if (shipComponentType > 10)
        return false;
    return ShipChassisSlotType::getComponentTypeForSlot(m_slotType) == shipComponentType;
}

bool ShipChassisSlot::canAcceptCompatibility(const CrcString &compatibility) const
{
    if (compatibility.isEmpty())
        return true;
    // lower_bound by CrcString::operator<, then "!(compatibility < *it)" => equal
    CompatibilityVector::const_iterator it = std::lower_bound(m_compatibilities->begin(), m_compatibilities->end(), &compatibility, LessCrcStringPointer());
    return it != m_compatibilities->end() && !(compatibility < **it);
}

void ShipChassisSlot::setCompatibilities(const std::string &compatibilities)
{
    unpackCompatibilities(compatibilities);
}

void ShipChassisSlot::removeCompatibility(const std::string &compat)
{
    const ConstCharCrcString probe(compat.c_str());
    for (CompatibilityVector::iterator it = m_compatibilities->begin(); it != m_compatibilities->end(); ++it)
    {
        if (**it == probe)
        {
            delete *it;
            m_compatibilities->erase(it);
            break;
        }
    }
}

void ShipChassisSlot::addCompatibility(const std::string &compat)
{
    const ConstCharCrcString probe(compat.c_str());
    CompatibilityVector::const_iterator it = std::lower_bound(m_compatibilities->begin(), m_compatibilities->end(), static_cast<const CrcString *>(&probe), LessCrcStringPointer());
    if (it != m_compatibilities->end() && !(probe < **it))
    {
        UtilityDiag::warning("ShipChassisSlot::addCompatibility attempt to add exising compatibility");
        return;
    }
    m_compatibilities->push_back(new PersistentCrcString(probe.getString(), probe.getCrc()));               // raw crc kept
    sortCompatibilities();
}
