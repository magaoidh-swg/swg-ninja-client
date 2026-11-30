// ShipComponentDescriptor.h -- one row of datatables/space/ship_components.iff: component name, type, compatibility tag and the
// server / shared object template crcs of the component object.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCOMPONENTDESCRIPTOR_H
#define SWG_SHARED_GAME_SHIP_SHIPCOMPONENTDESCRIPTOR_H

#include "CrcStrings.h"
#include "ShipComponentType.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ObjectTemplate;

class ShipComponentDescriptor
{
public:
    typedef std::vector<std::string> StringVector;
    typedef std::map<PersistentCrcString, ShipComponentDescriptor *> NameComponentMap;

    static void install();
    static void fetchSharedObjectTemplates();
    static void remove();
    static void load();
    static bool save(const std::string &filename);
    static const char *getFilename();
    static void setUseWritableComponentDescriptor(bool onlyUseThisForTools);

    static const ShipComponentDescriptor *findShipComponentDescriptorByCrc(uint32_t componentCrc);
    static const ShipComponentDescriptor *findShipComponentDescriptorByName(const CrcString &componentName);
    static const ShipComponentDescriptor *findShipComponentDescriptorByObjectTemplate(uint32_t objectTemplateCrc);
    static const ShipComponentDescriptor *findShipComponentDescriptorBySharedObjectTemplate(uint32_t sharedObjectTemplateCrc);

    const CrcString &getName() const { return m_name; }
    uint32_t getCrc() const { return m_name.getCrc(); }
    ShipComponentType::Type getComponentType() const { return m_componentType; }
    const CrcString &getCompatibility() const { return m_compatibility; }
    uint32_t getObjectTemplateCrc() const { return m_objectTemplateCrc; }
    uint32_t getSharedObjectTemplateCrc() const { return m_sharedObjectTemplateCrc; }
    const ObjectTemplate *getSharedObjectTemplate() const { return m_sharedObjectTemplate; }

    static StringVector getComponentDescriptorNames();
    static const NameComponentMap &getNameComponentMap();

protected:
    ShipComponentDescriptor(const CrcString &name, ShipComponentType::Type type, const CrcString &compatibility,
                            const std::string &objectTemplateName, const std::string &sharedTemplateName);
    virtual ~ShipComponentDescriptor();

    virtual bool setName(const std::string &name);
    virtual void removeShipComponentDescriptor();
    virtual bool addShipComponentDescriptor(bool checkValidity, bool strict);
    virtual const std::string &getObjectTemplateName() const;
    virtual const std::string &getSharedTemplateName() const;
    virtual void setCompatibility(const std::string &compat);
    virtual void setComponentType(ShipComponentType::Type type);

    bool setObjectTemplateCrcs(uint32_t crc, uint32_t sharedCrc);

private:
    ShipComponentDescriptor(const CrcString &name, ShipComponentType::Type type, const CrcString &compatibility,
                            uint32_t objectTemplateCrc, uint32_t sharedObjectTemplateCrc);
    ShipComponentDescriptor();
    ShipComponentDescriptor(const ShipComponentDescriptor &);
    ShipComponentDescriptor &operator=(const ShipComponentDescriptor &);

    void fetchSharedObjectTemplate();

    PersistentCrcString m_name;                     // +4
    ShipComponentType::Type m_componentType;        // +0x14
    PersistentCrcString m_compatibility;            // +0x18
    uint32_t m_objectTemplateCrc;                   // +0x28
    uint32_t m_sharedObjectTemplateCrc;             // +0x2c
    const ObjectTemplate *m_sharedObjectTemplate;   // +0x30
};

SWG_ORIGINAL_LAYOUT(sizeof(ShipComponentDescriptor) == 0x34, "ShipComponentDescriptor is 0x34 bytes (operator new(0x34))");

#endif
