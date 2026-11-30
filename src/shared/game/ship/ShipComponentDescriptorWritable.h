// ShipComponentDescriptorWritable.h -- editor (tool) variant of ShipComponentDescriptor that remembers the template names and notifies
// listeners about every change.  Created by ShipComponentDescriptor::load when setUseWritableComponentDescriptor(true) was called.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCOMPONENTDESCRIPTORWRITABLE_H
#define SWG_SHARED_GAME_SHIP_SHIPCOMPONENTDESCRIPTORWRITABLE_H

#include "ShipComponentDescriptor.h"
#include "Transceiver.h"

class ShipComponentDescriptorWritable : public ShipComponentDescriptor
{
public:
    class Messages
    {
    public:
        struct ComponentListChanged;
        struct ComponentChanged
        {
            typedef ShipComponentDescriptorWritable Payload;
        };
    };

    typedef MessageDispatch::Transceiver<const bool &, Messages::ComponentListChanged> ComponentListChangedTransceiver;
    typedef MessageDispatch::Transceiver<const ShipComponentDescriptorWritable &, Messages::ComponentChanged> ComponentChangedTransceiver;

    static ComponentListChangedTransceiver &getComponentListChangedTransceiver();
    static ComponentChangedTransceiver &getComponentChangedTransceiver();

    ShipComponentDescriptorWritable(const CrcString &name, ShipComponentType::Type type, const CrcString &compatibility,
                                    const std::string &objectTemplateName, const std::string &sharedTemplateName);
    virtual ~ShipComponentDescriptorWritable();

    virtual const std::string &getObjectTemplateName() const;
    virtual const std::string &getSharedTemplateName() const;
    bool setObjectTemplateByName(const std::string &objectTemplateName, const std::string &sharedObjectTemplateName);
    virtual bool setName(const std::string &name);
    virtual void setCompatibility(const std::string &compat);
    virtual void removeShipComponentDescriptor();
    virtual bool addShipComponentDescriptor(bool checkValidity, bool strict);
    virtual void setComponentType(ShipComponentType::Type type);
    void notifyChanged();

private:
    ShipComponentDescriptorWritable(const ShipComponentDescriptorWritable &);
    ShipComponentDescriptorWritable &operator=(const ShipComponentDescriptorWritable &);

    std::string m_objectTemplateName;       // +0x34
    std::string m_sharedTemplateName;       // +0x40
};

#endif
