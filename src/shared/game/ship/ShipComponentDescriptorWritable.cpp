// ShipComponentDescriptorWritable.cpp -- see ShipComponentDescriptorWritable.h.
#include "ShipComponentDescriptorWritable.h"

ShipComponentDescriptorWritable::ComponentListChangedTransceiver &ShipComponentDescriptorWritable::getComponentListChangedTransceiver()
{
    static ComponentListChangedTransceiver s_transceiver;
    return s_transceiver;
}

ShipComponentDescriptorWritable::ComponentChangedTransceiver &ShipComponentDescriptorWritable::getComponentChangedTransceiver()
{
    static ComponentChangedTransceiver s_transceiver;
    return s_transceiver;
}

ShipComponentDescriptorWritable::ShipComponentDescriptorWritable(const CrcString &name, ShipComponentType::Type type, const CrcString &compatibility,
                                                                 const std::string &objectTemplateName, const std::string &sharedTemplateName)
    : ShipComponentDescriptor(name, type, compatibility, objectTemplateName, sharedTemplateName),
      m_objectTemplateName(objectTemplateName), m_sharedTemplateName(sharedTemplateName)
{
}

ShipComponentDescriptorWritable::~ShipComponentDescriptorWritable()
{
}

const std::string &ShipComponentDescriptorWritable::getObjectTemplateName() const
{
    return m_objectTemplateName;
}

const std::string &ShipComponentDescriptorWritable::getSharedTemplateName() const
{
    return m_sharedTemplateName;
}

bool ShipComponentDescriptorWritable::setObjectTemplateByName(const std::string &objectTemplateName, const std::string &sharedObjectTemplateName)
{
    const uint32_t crc = CrcString::normalizeAndCalculate(objectTemplateName.c_str());
    const uint32_t sharedCrc = CrcString::normalizeAndCalculate(sharedObjectTemplateName.c_str());
    if (!setObjectTemplateCrcs(crc, sharedCrc))
        return false;
    m_objectTemplateName = objectTemplateName;
    m_sharedTemplateName = sharedObjectTemplateName;
    notifyChanged();
    return true;
}

bool ShipComponentDescriptorWritable::setName(const std::string &name)
{
    if (!ShipComponentDescriptor::setName(name))
        return false;
    if (findShipComponentDescriptorByCrc(CrcString::normalizeAndCalculate(name.c_str())) != 0)
    {
        notifyChanged();
        getComponentListChangedTransceiver().emitMessage(true);
    }
    return true;
}

void ShipComponentDescriptorWritable::setCompatibility(const std::string &compat)
{
    ShipComponentDescriptor::setCompatibility(compat);
    notifyChanged();
}

void ShipComponentDescriptorWritable::notifyChanged()
{
    getComponentChangedTransceiver().emitMessage(*this);
}

void ShipComponentDescriptorWritable::removeShipComponentDescriptor()
{
    ShipComponentDescriptor::removeShipComponentDescriptor();
    getComponentListChangedTransceiver().emitMessage(true);
}

bool ShipComponentDescriptorWritable::addShipComponentDescriptor(bool checkValidity, bool strict)
{
    if (!ShipComponentDescriptor::addShipComponentDescriptor(checkValidity, strict))
        return false;
    getComponentListChangedTransceiver().emitMessage(true);
    return true;
}

void ShipComponentDescriptorWritable::setComponentType(ShipComponentType::Type type)
{
    ShipComponentDescriptor::setComponentType(type);
    getComponentListChangedTransceiver().emitMessage(true);
}
