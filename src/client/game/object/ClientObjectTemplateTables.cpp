// ClientObjectTemplateTables.cpp -- see ClientObjectTemplateTables.h.
#include "ClientObjectTemplateTables.h"

#include "Appearance.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Iff.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "ObjectTemplateSupport.h"
#include "Transform.h"

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace
{
    typedef std::map<int, ClientObjectTemplateTables::Component> ComponentMap;

    ComponentMap *s_componentMap = 0;
    std::map<std::string, int> *s_weaponEffectIndexMap = 0;
    DataTable *s_weaponEffectDataTable = 0;
    bool s_exitChainComponent = false;
    bool s_exitChainWeapon = false;

    void removeComponentMap()
    {
        delete s_componentMap;
        s_componentMap = 0;
        s_exitChainComponent = false;
    }

    void removeWeaponTable()
    {
        delete s_weaponEffectIndexMap;
        s_weaponEffectIndexMap = 0;
        delete s_weaponEffectDataTable;
        s_weaponEffectDataTable = 0;
        s_exitChainWeapon = false;
    }

    bool openIff(const char *name, Iff &iff)
    {
        std::vector<uint8_t> bytes;
        if (!ObjectTemplateSupport::openFile(name, bytes))
            return false;
        iff.setData(bytes);
        return true;
    }
}

void ClientObjectTemplateTables::loadComponentMap()
{
    delete s_componentMap;
    s_componentMap = new ComponentMap;   // the map header is allocated before the file is opened
    Iff iff;
    if (openIff("datatables/crafting/component.iff", iff))
    {
        DataTable table;
        table.load(iff);
        const int rows = table.getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            const int crc = table.getIntValue(0, row);
            Component c;
            c.sharedObjectTemplateName = ObjectTemplateSupport::normalizeCrcString(table.getStringValue(1, row).c_str());   // PersistentCrcString(name, true)
            c.hardPointName = ObjectTemplateSupport::normalizeCrcString(table.getStringValue(2, row).c_str());
            (*s_componentMap)[crc] = c;   // a duplicate key is overwritten
        }
    }
    if (!s_exitChainComponent)
    {
        ExitChain::add(removeComponentMap, "ClientTangibleObjectTemplateNamespace::remove");
        s_exitChainComponent = true;
    }
}

void ClientObjectTemplateTables::loadWeaponEffectTable()
{
    delete s_weaponEffectIndexMap;
    s_weaponEffectIndexMap = new std::map<std::string, int>;
    Iff iff;
    if (openIff("datatables/weapon/weapon.iff", iff))
    {
        delete s_weaponEffectDataTable;
        s_weaponEffectDataTable = new DataTable;
        s_weaponEffectDataTable->load(iff);
        const int rows = s_weaponEffectDataTable->getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            const std::string &weaponEffect = s_weaponEffectDataTable->getStringValue(0, row);
            const int index = s_weaponEffectDataTable->getIntValue(1, row);
            (void)s_weaponEffectIndexMap->insert(std::make_pair(weaponEffect + std::to_string(index), row));   // _itoa(index, buffer, 10)
        }
    }
    if (!s_exitChainWeapon)
    {
        ExitChain::add(removeWeaponTable, "ClientWeaponObjectTemplateNamespace::remove");
        s_exitChainWeapon = true;
    }
}

void ClientObjectTemplateTables::clear()
{
    removeComponentMap();
    removeWeaponTable();
}

bool ClientObjectTemplateTables::findComponent(int componentCrc, Component &out)
{
    if (!s_componentMap)
        return false;
    const ComponentMap::const_iterator i = s_componentMap->find(componentCrc);
    if (i == s_componentMap->end())
        return false;
    out = i->second;
    return true;
}

int ClientObjectTemplateTables::getComponentCount() { return s_componentMap ? static_cast<int>(s_componentMap->size()) : 0; }

int ClientObjectTemplateTables::findWeaponEffectRow(const std::string &weaponEffect, int weaponEffectIndex)
{
    if (!s_weaponEffectIndexMap)
        return -1;
    const std::map<std::string, int>::const_iterator i = s_weaponEffectIndexMap->find(weaponEffect + std::to_string(weaponEffectIndex));
    return i == s_weaponEffectIndexMap->end() ? -1 : i->second;
}

bool ClientObjectTemplateTables::getWeaponEffectString(int row, int column, std::string &out)
{
    if (!s_weaponEffectDataTable || row < 0 || row >= s_weaponEffectDataTable->getNumRows() || column < 0 || column >= s_weaponEffectDataTable->getNumColumns())
        return false;
    out = s_weaponEffectDataTable->getStringValue(column, row);
    return true;
}

int ClientObjectTemplateTables::getWeaponEffectCount() { return s_weaponEffectIndexMap ? static_cast<int>(s_weaponEffectIndexMap->size()) : 0; }

void ClientObjectTemplateTables::applyComponents(Object &object, const std::set<int> &components)
{
    for (std::set<int>::const_iterator i = components.begin(); i != components.end(); ++i)
    {
        Component component;
        if (!findComponent(*i, component))
            continue;
        const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(component.sharedObjectTemplateName.c_str());
        if (!objectTemplate)
            continue;
        Object *const created = objectTemplate->createObject();   // vtable slot 6 (+0x18)
        if (created)
            ClientObjectExternals::hooks().renderWorldAddObjectNotifications(*created);
        objectTemplate->releaseReference();   // vtable slot 2 (+8)
        if (!created)
            continue;

        Transform transform;   // identity: 1,0,0,0 / 0,1,0,0 / 0,0,1,0
        if (const Appearance *const appearance = object.getAppearance())
            (void)appearance->findHardpoint(TemporaryCrcString(component.hardPointName.c_str(), true), transform);   // vtable +0x38 (slot 14)
        created->setTransform_o2p(transform);   // writes the 12 floats then positionAndRotationChanged(false, oldPosition) (vtable +0x58)
        if (ClientObject *const clientObject = created->asClientObject())
            clientObject->endBaselines();   // vtable +0x7c (slot 31)
        object.addChildObject_o(created);
    }
}
