// CuiMenuInfoHelper.h -- the client side menu description (a list of ObjectMenuRequestData) and its translation into the data sources the radial / popup menu
// widgets display.
#ifndef SWG_CLIENT_HUD_CUIMENUINFOHELPER_H
#define SWG_CLIENT_HUD_CUIMENUINFOHELPER_H

#include "CuiMenuInfoTypes.h"
#include "StringId.h"
#include "UILowerString.h"
#include "UIString.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Object;
class UIDataSource;
class UIDataSourceContainer;
class UIPopupMenu;
class UIRadialMenu;

// 0x2c bytes in the original: id, parent, menuItemType, flags, label (wstring), labelId (StringId)
struct ObjectMenuRequestData
{
    enum Flags
    {
        F_enabled = 0x01,
        F_serverNotify = 0x02,
        F_outOfRange = 0x04
    };

    ObjectMenuRequestData() : m_id(0), m_parent(0), m_menuItemType(0), m_flags(F_enabled) {}
    ObjectMenuRequestData(uint8_t id, uint8_t parent, uint8_t menuItemType, const UIString &label, bool enabled, bool serverNotify)
        : m_id(id), m_parent(parent), m_menuItemType(menuItemType), m_flags(0), m_label(label)
    {
        if (enabled)
            m_flags |= F_enabled;
        if (serverNotify)
            m_flags |= F_serverNotify;
    }

    bool isEnabled() const { return (m_flags & F_enabled) != 0; }
    bool isServerNotify() const { return (m_flags & F_serverNotify) != 0; }
    bool isOutOfRange() const { return (m_flags & F_outOfRange) != 0; }
    void setServerNotify(bool b) { m_flags = static_cast<uint8_t>(b ? (m_flags | F_serverNotify) : (m_flags & ~F_serverNotify)); }
    void setOutOfRange(bool b) { m_flags = static_cast<uint8_t>(b ? (m_flags | F_outOfRange) : (m_flags & ~F_outOfRange)); }

    // element equality as the std::vector compare of uses it: the four bytes and the label (the StringId is not compared)
    bool equalsClientData(const ObjectMenuRequestData &o) const
    {
        return m_id == o.m_id && m_parent == o.m_parent && m_menuItemType == o.m_menuItemType && m_flags == o.m_flags && m_label == o.m_label;
    }

    uint8_t m_id;               // +0
    uint8_t m_parent;           // +1
    uint8_t m_menuItemType;     // +2
    uint8_t m_flags;            // +3
    UIString m_label;           // +4
    StringId m_labelId;         // +0x10
};

class CuiMenuInfoHelper
{
public:
    typedef std::vector<ObjectMenuRequestData> DataVector;

    struct DataProperties
    {
        static const UILowerString ActualLabel;
    };
    static const UILowerString PROP_SERVER_NOTIFY;
    static const UILowerString PROP_ROOT_INDEX;

    struct Services
    {
        std::function<UIString(int type, int gameObjectType)> getLocalizedLabel;        // CuiMenuInfoTypes::getLocalizedLabel
        std::function<bool(int type, float &range)> getRangeForMenuType;                // RadialMenuManager::getRangeForMenuType
        std::function<UIString(const UIString &label)> decodeString;                    // StringId::decodeString ("@table:key" -> text)
    };
    static Services &services();
    static void resetServices();

    CuiMenuInfoHelper();
    explicit CuiMenuInfoHelper(const DataVector &dv);
    CuiMenuInfoHelper(const CuiMenuInfoHelper &rhs);
    CuiMenuInfoHelper &operator=(const CuiMenuInfoHelper &rhs);
    ~CuiMenuInfoHelper();

    void clear();
    const DataVector &getDataVector() const { return m_dataVector; }
    DataVector &getDataVector() { return m_dataVector; }
    int getNextItemId() const { return m_nextItemId; }

    int addRootMenu(Cui::MenuInfoTypes::Type type, int gameObjectType, bool serverNotify = false);
    int addRootMenu(Cui::MenuInfoTypes::Type type, const char *label);
    int addRootMenu(Cui::MenuInfoTypes::Type type, const UIString &label, bool serverNotify = false);
    int addSubMenu(int parent, Cui::MenuInfoTypes::Type type, int gameObjectType);
    int addSubMenu(int parent, Cui::MenuInfoTypes::Type type, const char *label);
    int addSubMenu(int parent, Cui::MenuInfoTypes::Type type, const UIString &label);

    const ObjectMenuRequestData *getDefault() const;
    const ObjectMenuRequestData *findDataByType(int type) const;
    void purgeLabels();
    bool updateRanges(float range, const Object &object);

    void updateRadialMenu(UIRadialMenu &radial, int gameObjectType);
    void updatePopupMenu(UIPopupMenu &popup, int gameObjectType);

    // the label of `omrd` as the user reads it (`actualLabel`) and as the menu shows it (`label`, numbered "%d) " when rootIndex >= 0)
    static void makeLabels(const ObjectMenuRequestData &omrd, UIString &actualLabel, UIString &label, int gameObjectType, int rootIndex);

private:
    int addMenuInternal(int parent, Cui::MenuInfoTypes::Type type, const UIString &label, bool serverNotify);
    void getChildItems(int parent, DataVector &dv) const;
    const ObjectMenuRequestData *findItem(int id) const;
    void populatePopupDataSourceContainer(UIDataSourceContainer &dsc, int id, bool putSelf, int gameObjectType);
    UIDataSource *addItemToDataSourceContainer(UIDataSourceContainer &dsc, const ObjectMenuRequestData &omrd, int gameObjectType);

    DataVector m_dataVector;     // +0 (a pointer to the vector in the original)
    int m_nextItemId;            // +4
};

#endif
