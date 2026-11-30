// ClientObjectTemplateTables.h -- the data tables the client object templates load at install time.
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTEMPLATETABLES_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTEMPLATETABLES_H

#include <set>
#include <string>

class Object;

namespace ClientObjectTemplateTables
{
    // the file system seam: returns false when the file does not exist.  Default: ObjectTemplateSupport::openFile (the owner of the VFS registers its opener there).
    void loadComponentMap();
    void loadWeaponEffectTable();
    void clear();

    // component table lookups (ClientTangibleObjectTemplate::applyComponents reads the map)
    struct Component
    {
        std::string sharedObjectTemplateName;
        std::string hardPointName;
    };
    bool findComponent(int componentCrc, Component &out);
    int getComponentCount();

    // crc that is in the component table the shared object template is fetched, an object is created, attached to the hardpoint transform of the parent's
    // appearance and endBaselines is called; it becomes a child object of `object`.
    void applyComponents(Object &object, const std::set<int> &components);

    // weapon effect table: row index of the weapon effect (weaponEffect name + decimal weaponEffectIndex), -1 when unknown
    int findWeaponEffectRow(const std::string &weaponEffect, int weaponEffectIndex);
    int getWeaponEffectCount();
    // the cell (column, row) of the weapon effect table (getStringValue); false when there is no table or the cell is out of range.
    // Used by ClientWeaponObjectTemplate::postLoad.
    bool getWeaponEffectString(int row, int column, std::string &out);
}

#endif
