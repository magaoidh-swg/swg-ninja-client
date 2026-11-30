// CuiMenuInfoHelper.cpp -- see CuiMenuInfoHelper.h.
#include "CuiMenuInfoHelper.h"

#include "CuiMediatorHost.h"
#include "Fatal.h"
#include "Object.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIPopupMenu.h"
#include "UIRadialMenu.h"
#include "UIWidget.h"

#include <algorithm>
#include <cstdio>

namespace
{
    const UILowerString s_actualLabel("ActualLabel");
    const UILowerString s_serverNotify("ServerNotify");
    const UILowerString s_rootIndex("RootIndex");

    std::string itoaTen(int value)                             // the value as decimal text
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%d", value);
        return buf;
    }

    const float OutOfRangeOpacity = 0.5f;                      // the float 0x3f000000 stored when the out-of-range flag (0x4) is set

    CuiMenuInfoHelper::Services &menuServices() { return CuiMenuInfoHelper::services(); }
}

const UILowerString CuiMenuInfoHelper::DataProperties::ActualLabel = s_actualLabel;
const UILowerString CuiMenuInfoHelper::PROP_SERVER_NOTIFY = s_serverNotify;
const UILowerString CuiMenuInfoHelper::PROP_ROOT_INDEX = s_rootIndex;

CuiMenuInfoHelper::Services &CuiMenuInfoHelper::services()
{
    static Services s_services;
    return s_services;
}

void CuiMenuInfoHelper::resetServices()
{
    services() = Services();
}

CuiMenuInfoHelper::CuiMenuInfoHelper() : m_nextItemId(1) {}

CuiMenuInfoHelper::CuiMenuInfoHelper(const DataVector &dv) : m_dataVector(dv), m_nextItemId(1) {}

CuiMenuInfoHelper::CuiMenuInfoHelper(const CuiMenuInfoHelper &rhs) : m_dataVector(rhs.m_dataVector), m_nextItemId(rhs.m_nextItemId) {}

CuiMenuInfoHelper &CuiMenuInfoHelper::operator=(const CuiMenuInfoHelper &rhs)
{
    if (this != &rhs)
        m_dataVector = rhs.m_dataVector;
    m_nextItemId = rhs.m_nextItemId;
    return *this;
}

CuiMenuInfoHelper::~CuiMenuInfoHelper() {}

void CuiMenuInfoHelper::clear()
{
    m_dataVector.clear();
    m_nextItemId = 1;
}

void CuiMenuInfoHelper::makeLabels(const ObjectMenuRequestData &omrd, UIString &actualLabel, UIString &label, int gameObjectType, int rootIndex)
{
    if (omrd.m_label.empty())
    {
        if (omrd.m_menuItemType <= 66)
        {
            if (menuServices().getLocalizedLabel)
                actualLabel = menuServices().getLocalizedLabel(omrd.m_menuItemType, gameObjectType);
            else
                CuiMediatorHost::reportUnimplemented("CuiMenuInfoHelper::makeLabels: CuiMenuInfoTypes::getLocalizedLabel is not reconstructed");
        }
    }
    else if (menuServices().decodeString)
        actualLabel = menuServices().decodeString(omrd.m_label);
    else
    {
        CuiMediatorHost::reportUnimplemented("CuiMenuInfoHelper::makeLabels: StringId::decodeString is not installed; the label is used as is");
        actualLabel = omrd.m_label;
    }

    if (!actualLabel.empty())
    {
        if (rootIndex >= 0)
        {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%d) ", rootIndex);
            label = UIUnicode::narrowToWide(buf) + actualLabel;
        }
        else
            label = actualLabel;
    }
}

int CuiMenuInfoHelper::addMenuInternal(int parent, Cui::MenuInfoTypes::Type type, const UIString &label, bool serverNotify)
{
    if (type == Cui::MenuInfoTypes::UNKNOWN)
        return 0;

    // several CONVERSE_RESPONSE items are allowed
    if (type != Cui::MenuInfoTypes::CONVERSE_RESPONSE)
    {
        for (DataVector::const_iterator it = m_dataVector.begin(); it != m_dataVector.end(); ++it)
            if (it->m_menuItemType == static_cast<uint8_t>(type))
                return 0;
    }

    if (parent > 0)
    {
        bool found = false;
        for (DataVector::const_iterator it = m_dataVector.begin(); it != m_dataVector.end(); ++it)
            if (it->m_id == static_cast<uint8_t>(parent))
                found = true;
        if (!found)
            return 0;
    }

    ObjectMenuRequestData omrd;
    omrd.m_id = static_cast<uint8_t>(m_nextItemId);
    omrd.m_parent = static_cast<uint8_t>(parent);
    omrd.m_menuItemType = static_cast<uint8_t>(type);
    omrd.m_flags = ObjectMenuRequestData::F_enabled;
    omrd.m_label = label;
    omrd.setServerNotify(serverNotify);
    m_dataVector.push_back(omrd);
    return m_nextItemId++;
}

namespace
{
    UIString labelFor(Cui::MenuInfoTypes::Type type, int gameObjectType)       // CuiMenuInfoTypes::getLocalizedLabel
    {
        if (CuiMenuInfoHelper::services().getLocalizedLabel)
            return CuiMenuInfoHelper::services().getLocalizedLabel(static_cast<int>(type), gameObjectType);
        CuiMediatorHost::reportUnimplemented("CuiMenuInfoHelper::addRootMenu: CuiMenuInfoTypes::getLocalizedLabel is not reconstructed");
        return UIString();
    }
}

int CuiMenuInfoHelper::addRootMenu(Cui::MenuInfoTypes::Type type, int gameObjectType, bool serverNotify)
{
    return addMenuInternal(0, type, labelFor(type, gameObjectType), serverNotify);
}

int CuiMenuInfoHelper::addRootMenu(Cui::MenuInfoTypes::Type type, const char *label)
{
    return addMenuInternal(0, type, UIUnicode::narrowToWide(label), false);
}

int CuiMenuInfoHelper::addRootMenu(Cui::MenuInfoTypes::Type type, const UIString &label, bool serverNotify)
{
    return addMenuInternal(0, type, label, serverNotify);
}

int CuiMenuInfoHelper::addSubMenu(int parent, Cui::MenuInfoTypes::Type type, int gameObjectType)
{
    return addMenuInternal(parent, type, labelFor(type, gameObjectType), false);
}

int CuiMenuInfoHelper::addSubMenu(int parent, Cui::MenuInfoTypes::Type type, const char *label)
{
    return addMenuInternal(parent, type, UIUnicode::narrowToWide(label), false);
}

int CuiMenuInfoHelper::addSubMenu(int parent, Cui::MenuInfoTypes::Type type, const UIString &label)
{
    return addMenuInternal(parent, type, label, false);
}

const ObjectMenuRequestData *CuiMenuInfoHelper::getDefault() const
{
    return m_dataVector.empty() ? nullptr : &m_dataVector.front();
}

const ObjectMenuRequestData *CuiMenuInfoHelper::findDataByType(int type) const
{
    for (DataVector::const_iterator it = m_dataVector.begin(); it != m_dataVector.end(); ++it)
        if (it->m_menuItemType == static_cast<uint8_t>(type))
            return &*it;
    return nullptr;
}

const ObjectMenuRequestData *CuiMenuInfoHelper::findItem(int id) const
{
    for (DataVector::const_iterator it = m_dataVector.begin(); it != m_dataVector.end(); ++it)
        if (it->m_id == static_cast<uint8_t>(id))
            return &*it;
    return nullptr;
}

void CuiMenuInfoHelper::getChildItems(int parent, DataVector &dv) const
{
    for (DataVector::const_iterator it = m_dataVector.begin(); it != m_dataVector.end(); ++it)
        if (it->m_parent == static_cast<uint8_t>(parent))
            dv.push_back(*it);
}

void CuiMenuInfoHelper::purgeLabels()
{
    for (DataVector::iterator it = m_dataVector.begin(); it != m_dataVector.end(); ++it)
        it->m_label.clear();
}

bool CuiMenuInfoHelper::updateRanges(float range, const Object &object)
{
    bool changed = false;
    for (DataVector::iterator it = m_dataVector.begin(); it != m_dataVector.end(); ++it)
    {
        float limit = 0.0f;
        if (!menuServices().getRangeForMenuType)
        {
            CuiMediatorHost::reportUnimplemented("CuiMenuInfoHelper::updateRanges: RadialMenuManager::getRangeForMenuType is not reconstructed");
            return false;
        }
        if (!menuServices().getRangeForMenuType(it->m_menuItemType, limit))
            continue;
        if (range <= limit)
        {
            if (it->isOutOfRange())
            {
                it->setOutOfRange(false);
                changed = true;
            }
        }
        else if (!it->isOutOfRange())
        {
            if (object.isInWorld())
                it->setOutOfRange(true);
            changed = true;
        }
    }
    return changed;
}

UIDataSource *CuiMenuInfoHelper::addItemToDataSourceContainer(UIDataSourceContainer &dsc, const ObjectMenuRequestData &omrd, int gameObjectType)
{
    const std::string name = itoaTen(omrd.m_menuItemType);
    UIDataSource *ds = static_cast<UIDataSource *>(dsc.GetChild(name.c_str()));
    if (!ds)
    {
        ds = new UIDataSource;
        ds->SetName(name);
        dsc.AddChild(ds);
    }

    UIString actualLabel;
    UIString label;
    makeLabels(omrd, actualLabel, label, gameObjectType, -1);
    ds->SetProperty(UIPopupMenu::DataProperties::Text, label);
    ds->SetProperty(s_actualLabel, actualLabel);
    ds->SetPropertyBoolean(UIWidget::PropertyName::Enabled, omrd.isEnabled());
    ds->SetPropertyBoolean(s_serverNotify, omrd.isServerNotify());
    ds->SetPropertyFloat(UIWidget::PropertyName::Opacity, omrd.isOutOfRange() ? OutOfRangeOpacity : 1.0f);
    return ds;
}

void CuiMenuInfoHelper::populatePopupDataSourceContainer(UIDataSourceContainer &dsc, int id, bool putSelf, int gameObjectType)
{
    if (id != 0 && putSelf)
    {
        const ObjectMenuRequestData *const self = findItem(id);
        if (!self)
            Warning("No self?");
        else
            addItemToDataSourceContainer(dsc, *self, gameObjectType);
    }

    DataVector rootItems;
    getChildItems(id, rootItems);

    UIBaseObject::UIObjectVector objectsToMoveToBottom;
    for (DataVector::const_iterator it = rootItems.begin(); it != rootItems.end(); ++it)
    {
        const ObjectMenuRequestData &omrd = *it;
        UIDataSource *const ds = addItemToDataSourceContainer(dsc, omrd, gameObjectType);

        DataVector childItems;
        getChildItems(omrd.m_id, childItems);
        if (childItems.empty())
            continue;

        const std::string subName = itoaTen(omrd.m_menuItemType) + "_subMenu";
        ds->SetPropertyNarrow(UIPopupMenu::DataProperties::SubMenu, subName);

        UIDataSourceContainer *subDsc = static_cast<UIDataSourceContainer *>(dsc.GetChild(subName.c_str()));
        if (!subDsc)
        {
            subDsc = new UIDataSourceContainer;
            subDsc->SetName(subName);
            dsc.AddChild(subDsc);
        }
        else if (omrd.m_menuItemType == Cui::MenuInfoTypes::CONVERSE_RESPOND)
        {
            // the conversation responses are always repopulated; the server may not change this menu
            if (omrd.m_label.empty())
                continue;
            subDsc->Clear();
        }

        populatePopupDataSourceContainer(*subDsc, omrd.m_id, true, gameObjectType);
        objectsToMoveToBottom.push_back(subDsc);
    }

    for (UIBaseObject::UIObjectVector::const_iterator it = objectsToMoveToBottom.begin(); it != objectsToMoveToBottom.end(); ++it)
        dsc.MoveChild(*it, UIBaseObject::Bottom);
}

void CuiMenuInfoHelper::updatePopupMenu(UIPopupMenu &popup, int gameObjectType)
{
    UIDataSourceContainer *dsc = popup.GetDataSourceContainer();
    if (!dsc)
    {
        dsc = new UIDataSourceContainer;
        dsc->SetName("CuiMenuInfoHelperDataSourceContainer");
        popup.SetDataSourceContainer(dsc);
    }
    populatePopupDataSourceContainer(*dsc, 0, false, gameObjectType);
    popup.RecreateButtons();
}

void CuiMenuInfoHelper::updateRadialMenu(UIRadialMenu &radial, int gameObjectType)
{
    UIDataSource *ds = radial.GetDataSource();
    if (!ds)
    {
        ds = new UIDataSource;
        ds->SetName("CuiMenuInfoHelperDataSource");
        radial.SetDataSource(ds);
    }

    DataVector rootItems;
    getChildItems(0, rootItems);

    UIString label;
    UIString actualLabel;
    int rootIndex = 1;
    for (DataVector::const_iterator it = rootItems.begin(); it != rootItems.end(); ++it, ++rootIndex)
    {
        const ObjectMenuRequestData &omrd = *it;
        const std::string dataName = itoaTen(omrd.m_menuItemType);

        UIData *data = static_cast<UIData *>(ds->GetChild(dataName.c_str()));
        int actualRootIndex = 0;
        if (!data)
        {
            data = new UIData;
            data->SetName(dataName);
            ds->AddChild(data);
            data->SetPropertyInteger(s_rootIndex, rootIndex);
            actualRootIndex = rootIndex;
        }
        else
            data->GetPropertyInteger(s_rootIndex, actualRootIndex);

        label.clear();
        actualLabel.clear();
        makeLabels(omrd, actualLabel, label, gameObjectType, actualRootIndex);
        data->SetProperty(UIPopupMenu::DataProperties::Text, label);
        data->SetProperty(s_actualLabel, actualLabel);
        data->SetPropertyBoolean(UIWidget::PropertyName::Enabled, omrd.isEnabled());
        data->SetPropertyBoolean(s_serverNotify, omrd.isServerNotify());
        data->SetPropertyFloat(UIWidget::PropertyName::Opacity, omrd.isOutOfRange() ? OutOfRangeOpacity : 1.0f);

        DataVector childItems;
        getChildItems(omrd.m_id, childItems);
        if (childItems.empty())
            continue;

        UIDataSourceContainer *const popupDataSource = radial.GetPopupDataSourceContainer(dataName, true);
        if (!popupDataSource)
            continue;

        if (omrd.m_menuItemType == Cui::MenuInfoTypes::CONVERSE_RESPOND)
        {
            // the server may not change the conversation menu
            if (omrd.m_label.empty())
                continue;
            popupDataSource->Clear();
        }

        size_t childIndex = 0;
        for (DataVector::const_iterator cit = childItems.begin(); cit != childItems.end(); ++cit, ++childIndex)
        {
            const ObjectMenuRequestData &child = *cit;
            std::string childName;
            if (child.m_menuItemType != Cui::MenuInfoTypes::CONVERSE_RESPONSE || omrd.m_menuItemType != Cui::MenuInfoTypes::CONVERSE_RESPOND)
                childName = itoaTen(child.m_menuItemType);
            else
            {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "%d %d", child.m_menuItemType, static_cast<int>(childIndex));
                childName = buf;
            }

            UIDataSource *const dataSource = UIRadialMenu::AddPopupDataSourceItem(popupDataSource, childName, child.m_label, child.isEnabled(), 1.0f);
            if (!dataSource)
                continue;
            dataSource->SetPropertyBoolean(UIWidget::PropertyName::Enabled, child.isEnabled());
            dataSource->SetPropertyBoolean(s_serverNotify, child.isServerNotify());
            dataSource->SetPropertyFloat(UIWidget::PropertyName::Opacity, omrd.isOutOfRange() ? OutOfRangeOpacity : 1.0f);

            if (child.m_label.empty() && child.m_menuItemType < 67)
            {
                label.clear();
                actualLabel.clear();
                makeLabels(child, actualLabel, label, gameObjectType, -1);
                dataSource->SetProperty(UIPopupMenu::DataProperties::Text, label);
                dataSource->SetProperty(s_actualLabel, actualLabel);
            }
        }
    }
}
