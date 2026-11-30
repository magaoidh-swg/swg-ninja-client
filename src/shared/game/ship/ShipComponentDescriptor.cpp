// ShipComponentDescriptor.cpp -- see ShipComponentDescriptor.h.
#include "ShipComponentDescriptor.h"

#include "Crc.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "ShipComponentDescriptorWritable.h"
#include "ShipDataHooks.h"
#include "UtilityDiag.h"

#include <algorithm>
#include <cstdio>

namespace
{
    typedef std::map<uint32_t, const ShipComponentDescriptor *> CrcComponentMap;

    ShipComponentDescriptor::NameComponentMap *s_nameComponentMap = 0;      // owns the descriptors
    CrcComponentMap s_crcComponentMap;
    CrcComponentMap s_objectTemplateCrcComponentMap;
    CrcComponentMap s_sharedObjectTemplateCrcComponentMap;
    bool s_installed = false;
    bool s_useWritableComponentDescriptor = false;
    const char *const s_filename = "datatables/space/ship_components.iff";

    const ShipComponentDescriptor *findInCrcMap(const CrcComponentMap &map, uint32_t crc)
    {
        const CrcComponentMap::const_iterator it = map.find(crc);
        return it == map.end() ? 0 : it->second;
    }
}

void ShipComponentDescriptor::install()
{
    if (s_installed)
        return;

    s_nameComponentMap = new NameComponentMap;
    s_installed = true;
    load();
    ExitChain::add(ShipComponentDescriptor::remove, "ShipComponentDescriptor::remove");
}

void ShipComponentDescriptor::fetchSharedObjectTemplates()
{
    for (NameComponentMap::iterator it = s_nameComponentMap->begin(); it != s_nameComponentMap->end(); ++it)
        it->second->fetchSharedObjectTemplate();
}

void ShipComponentDescriptor::load()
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
    const std::string colComponentType("component_type");
    const std::string colCompatibility("compatibility");
    const std::string colObjectTemplate("object_template");
    const std::string colSharedObjectTemplate("shared_object_template");

    const int numRows = dt.getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        const std::string &name = dt.getStringValue(colName, row);
        const ShipComponentType::Type type = ShipComponentType::getTypeFromName(dt.getStringValue(colComponentType, row));
        const std::string &compatibility = dt.getStringValue(colCompatibility, row);
        const std::string &serverObjectTemplateName = dt.getStringValue(colObjectTemplate, row);
        const std::string &sharedTemplateName = dt.getStringValue(colSharedObjectTemplate, row);

        ShipComponentDescriptor *descriptor = 0;
        if (s_useWritableComponentDescriptor)
        {
            descriptor = new ShipComponentDescriptorWritable(TemporaryCrcString(name.c_str(), true), type, TemporaryCrcString(compatibility.c_str(), true),
                                                             serverObjectTemplateName, sharedTemplateName);
        }
        else
        {
            const uint32_t serverCrc = CrcString::normalizeAndCalculate(serverObjectTemplateName.c_str());
            const uint32_t sharedCrc = CrcString::normalizeAndCalculate(sharedTemplateName.c_str());
            descriptor = new ShipComponentDescriptor(TemporaryCrcString(name.c_str(), true), type, TemporaryCrcString(compatibility.c_str(), true),
                                                     serverCrc, sharedCrc);
        }

        if (!descriptor->addShipComponentDescriptor(true, false))
            UtilityDiag::warning("ShipComponentDescriptor error adding [%s]", name.c_str());
    }
}

bool ShipComponentDescriptor::save(const std::string &filename)
{
    std::string tabStr;
    tabStr += "name\tobject_template\tshared_object_template\tcomponent_type\tcompatibility\n";
    tabStr += "s\ts\ts\ts\ts\n";

    const StringVector componentNames = getComponentDescriptorNames();
    for (StringVector::const_iterator it = componentNames.begin(); it != componentNames.end(); ++it)
    {
        const ShipComponentDescriptor *descriptor = findShipComponentDescriptorByName(ConstCharCrcString(it->c_str()));
        tabStr += *it + "\t";
        tabStr += descriptor->getObjectTemplateName() + "\t";
        tabStr += descriptor->getSharedTemplateName() + "\t";
        tabStr += ShipComponentType::getNameFromType(descriptor->getComponentType()) + "\t";
        tabStr += descriptor->getCompatibility().getString();
        tabStr.push_back('\n');
    }

    bool result = false;
    std::FILE *file = std::fopen(filename.c_str(), "wb");                   // StdioFileFactory::createFile(name, "wb")
    if (!file)
    {
        UtilityDiag::warning("ShipComponentDescriptor failed to write file [%s]", filename.c_str());
    }
    else
    {
        const size_t written = std::fwrite(tabStr.data(), 1, tabStr.size(), file);
        result = written == tabStr.size();
        std::fclose(file);
    }
    return result;
}

void ShipComponentDescriptor::remove()
{
    if (s_nameComponentMap)
    {
        for (NameComponentMap::iterator it = s_nameComponentMap->begin(); it != s_nameComponentMap->end(); ++it)
            delete it->second;                                               // virtual deleting dtor, flags 1
        s_nameComponentMap->clear();
        delete s_nameComponentMap;
        s_nameComponentMap = 0;
    }
    s_crcComponentMap.clear();
    s_objectTemplateCrcComponentMap.clear();
    s_sharedObjectTemplateCrcComponentMap.clear();
    s_installed = false;
}

void ShipComponentDescriptor::setUseWritableComponentDescriptor(bool onlyUseThisForTools)
{
    s_useWritableComponentDescriptor = onlyUseThisForTools;
}

const char *ShipComponentDescriptor::getFilename()
{
    return s_filename;
}

ShipComponentDescriptor::ShipComponentDescriptor()
    : m_name(), m_componentType(ShipComponentType::SCT_num_types), m_compatibility(), m_objectTemplateCrc(0), m_sharedObjectTemplateCrc(0), m_sharedObjectTemplate(0)
{
}

ShipComponentDescriptor::ShipComponentDescriptor(const CrcString &name, ShipComponentType::Type type, const CrcString &compatibility,
                                                 uint32_t objectTemplateCrc, uint32_t sharedObjectTemplateCrc)
    : m_name(name), m_componentType(type), m_compatibility(compatibility), m_objectTemplateCrc(objectTemplateCrc),
      m_sharedObjectTemplateCrc(sharedObjectTemplateCrc), m_sharedObjectTemplate(0)
{
}

ShipComponentDescriptor::ShipComponentDescriptor(const CrcString &name, ShipComponentType::Type type, const CrcString &compatibility,
                                                 const std::string &objectTemplateName, const std::string &sharedTemplateName)
    : m_name(name), m_componentType(type), m_compatibility(compatibility),
      m_objectTemplateCrc(CrcString::normalizeAndCalculate(objectTemplateName.c_str())),
      m_sharedObjectTemplateCrc(CrcString::normalizeAndCalculate(sharedTemplateName.c_str())), m_sharedObjectTemplate(0)
{
}

ShipComponentDescriptor::~ShipComponentDescriptor()
{
    if (m_sharedObjectTemplate)
    {
        m_sharedObjectTemplate->releaseReference();
        m_sharedObjectTemplate = 0;
    }
}

void ShipComponentDescriptor::fetchSharedObjectTemplate()
{
    if (m_sharedObjectTemplate)
    {
        m_sharedObjectTemplate->releaseReference();
        m_sharedObjectTemplate = 0;
    }
    if (m_sharedObjectTemplateCrc != 0)
        m_sharedObjectTemplate = ObjectTemplateList::fetch(m_sharedObjectTemplateCrc);
}

const ShipComponentDescriptor *ShipComponentDescriptor::findShipComponentDescriptorByCrc(uint32_t componentCrc)
{
    return findInCrcMap(s_crcComponentMap, componentCrc);
}

const ShipComponentDescriptor *ShipComponentDescriptor::findShipComponentDescriptorByName(const CrcString &componentName)
{
    if (!s_nameComponentMap)
        UtilityDiag::fatal("ShipComponentDescriptor not installed");
    const NameComponentMap::const_iterator it = s_nameComponentMap->find(PersistentCrcString(componentName));
    return it == s_nameComponentMap->end() ? 0 : it->second;
}

const ShipComponentDescriptor *ShipComponentDescriptor::findShipComponentDescriptorByObjectTemplate(uint32_t objectTemplateCrc)
{
    return findInCrcMap(s_objectTemplateCrcComponentMap, objectTemplateCrc);
}

const ShipComponentDescriptor *ShipComponentDescriptor::findShipComponentDescriptorBySharedObjectTemplate(uint32_t sharedObjectTemplateCrc)
{
    return findInCrcMap(s_sharedObjectTemplateCrcComponentMap, sharedObjectTemplateCrc);
}

ShipComponentDescriptor::StringVector ShipComponentDescriptor::getComponentDescriptorNames()
{
    StringVector names;
    if (!s_nameComponentMap)
        UtilityDiag::fatal("ShipComponentDescriptor not installed");
    names.reserve(s_nameComponentMap->size());
    for (NameComponentMap::const_iterator it = s_nameComponentMap->begin(); it != s_nameComponentMap->end(); ++it)
        names.push_back(std::string(it->first.getString()));
    std::sort(names.begin(), names.end());
    return names;
}

const ShipComponentDescriptor::NameComponentMap &ShipComponentDescriptor::getNameComponentMap()
{
    if (!s_nameComponentMap)
        UtilityDiag::fatal("ShipComponentDescriptor not installed");
    return *s_nameComponentMap;
}

bool ShipComponentDescriptor::setName(const std::string &name)
{
    if (findShipComponentDescriptorByName(ConstCharCrcString(name.c_str())) != 0)
    {
        UtilityDiag::warning("ShipComponentDescriptor attempt to set name [%s] already exists", name.c_str());
        return false;
    }

    if (this == findShipComponentDescriptorByCrc(getCrc()))
    {
        const uint32_t newCrc = CrcString::normalizeAndCalculate(name.c_str());
        ShipDataHooks::updateComponentCrc(getCrc(), newCrc);
        removeShipComponentDescriptor();
        m_name.set(name.c_str(), true);
        if (!addShipComponentDescriptor(true, true))
            return false;
    }
    else
    {
        m_name.set(name.c_str(), true);
    }
    return true;
}

bool ShipComponentDescriptor::setObjectTemplateCrcs(uint32_t crc, uint32_t sharedCrc)
{
    const ShipComponentDescriptor *dupe = findShipComponentDescriptorByObjectTemplate(crc);
    if (dupe && this != dupe)
    {
        UtilityDiag::warning("ShipComponentDescriptor attempt to set ot crc [%s] already exists", dupe->getName().getString());
        return false;
    }

    dupe = findShipComponentDescriptorBySharedObjectTemplate(crc);
    if (dupe && this != dupe)
    {
        UtilityDiag::warning("ShipComponentDescriptor attempt to set shared ot crc [%s] already exists", dupe->getName().getString());
        return false;
    }

    if (this == findShipComponentDescriptorByCrc(getCrc()))
    {
        removeShipComponentDescriptor();
        m_objectTemplateCrc = crc;
        m_sharedObjectTemplateCrc = sharedCrc;
        if (!addShipComponentDescriptor(true, false))
            return false;
    }
    else
    {
        m_objectTemplateCrc = crc;
        m_sharedObjectTemplateCrc = sharedCrc;
    }

    fetchSharedObjectTemplate();
    return true;
}

void ShipComponentDescriptor::removeShipComponentDescriptor()
{
    s_nameComponentMap->erase(m_name);
    s_crcComponentMap.erase(getCrc());
    s_objectTemplateCrcComponentMap.erase(getObjectTemplateCrc());
    s_sharedObjectTemplateCrcComponentMap.erase(getSharedObjectTemplateCrc());
}

bool ShipComponentDescriptor::addShipComponentDescriptor(bool checkValidity, bool strict)
{
    if (checkValidity)
    {
        if (findShipComponentDescriptorByName(m_name) != 0)
        {
            UtilityDiag::warning("ShipComponentDescriptor::addShipComponentDescriptor name [%s] is already in map", m_name.getString());
            return false;
        }

        if (const ShipComponentDescriptor *other = findShipComponentDescriptorByCrc(getCrc()))
        {
            UtilityDiag::warning("ShipComponentDescriptor::addShipComponentDescriptor [%s] crc [0x%x] is already in map via [%s]",
                                 m_name.getString(), static_cast<unsigned>(getCrc()), other->getName().getString());
            return false;
        }

        if (m_objectTemplateCrc != 0)
        {
            if (const ShipComponentDescriptor *other = findShipComponentDescriptorByObjectTemplate(m_objectTemplateCrc))
            {
                UtilityDiag::warning("ShipComponentDescriptor::addShipComponentDescriptor [%s] server template [%s] [0x%x] is already in map via [%s]",
                                     m_name.getString(), getObjectTemplateName().c_str(), static_cast<unsigned>(m_objectTemplateCrc), other->getName().getString());
                if (strict)
                    return false;
            }
        }

        if (m_sharedObjectTemplateCrc != 0)
        {
            if (const ShipComponentDescriptor *other = findShipComponentDescriptorBySharedObjectTemplate(m_sharedObjectTemplateCrc))
            {
                UtilityDiag::warning("ShipComponentDescriptor::addShipComponentDescriptor [%s] shared template [%s] [0x%x] is already in map via [%s]",
                                     m_name.getString(), getSharedTemplateName().c_str(), static_cast<unsigned>(m_sharedObjectTemplateCrc), other->getName().getString());
                if (strict)
                    return false;
            }
        }
    }

    s_nameComponentMap->insert(std::make_pair(m_name, this));
    s_crcComponentMap.insert(std::make_pair(getCrc(), static_cast<const ShipComponentDescriptor *>(this)));
    s_objectTemplateCrcComponentMap.insert(std::make_pair(m_objectTemplateCrc, static_cast<const ShipComponentDescriptor *>(this)));
    s_sharedObjectTemplateCrcComponentMap.insert(std::make_pair(m_sharedObjectTemplateCrc, static_cast<const ShipComponentDescriptor *>(this)));
    return true;
}

const std::string &ShipComponentDescriptor::getObjectTemplateName() const
{
    static const std::string s_empty;
    return s_empty;
}

const std::string &ShipComponentDescriptor::getSharedTemplateName() const
{
    static const std::string s_empty;
    return s_empty;
}

void ShipComponentDescriptor::setCompatibility(const std::string &compat)
{
    m_compatibility.set(compat.c_str(), true);
}

void ShipComponentDescriptor::setComponentType(ShipComponentType::Type type)
{
    m_componentType = type;
}
