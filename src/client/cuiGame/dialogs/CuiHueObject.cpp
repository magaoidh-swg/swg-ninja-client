// CuiHueObject.cpp -- see CuiHueObject.h.
#include "CuiHueObject.h"

#include "Fatal.h"
#include "CuiColorPicker.h"
#include "CuiDialogsHost.h"
#include "CuiDialogsUtil.h"
#include "UIButton.h"
#include "UIDataSourceContainer.h"
#include "UILowerString.h"
#include "UIPage.h"


namespace
{
    const char *const cs_autoSizePaletteCells = "AutoSizePaletteCells";
    const char *const cs_targetNetworkId = "TargetNetworkId";
    const char *const cs_targetRange = "TargetRange";
    const char *const cs_targetValue = "TargetValue";
    const char *const cs_targetVariable = "TargetVariable";
    const char *const cs_columns = "columns";

    std::map<std::string, int> s_columnsTable;

    UIString widen(const std::string &s) { return UIString(s.begin(), s.end()); }
}

CuiHueObject::CuiHueObject(UIPage &page)
: CuiMediator("CuiHueObject", page),
  UIEventCallback(),
  m_volumePage(nullptr),
  m_cancel(nullptr),
  m_revert(nullptr),
  m_originalIndex(0),
  m_count(0),
  m_target(),
  m_variable(),
  m_related(),
  m_autoSize(false),
  m_columns(0),
  m_autoColumns(false),
  m_a(0),
  m_b(0)
{
    getCodeDataObject(TUIVolumePage, m_volumePage, "volume1.volume", false);
    getCodeDataObject(TUIButton, m_cancel, "btnCancel", true);
    getCodeDataObject(TUIButton, m_revert, "btnRevert", true);
    page.GetPropertyBoolean(UILowerString(cs_autoSizePaletteCells), m_autoSize);
}

CuiHueObject::~CuiHueObject()
{
    layoutSwatches();
    m_originalIndex = 0;
    m_count = 0;
    m_related.clear();
}

void CuiHueObject::performActivate()
{
    UIPage &page = getPage();
    std::string idString;
    if (page.GetPropertyNarrow(UILowerString(cs_targetNetworkId), idString))
        m_target = NetworkId(idString);
    else
        m_target = NetworkId();
    m_variable.clear();
    page.GetPropertyNarrow(UILowerString(cs_targetVariable), m_variable);
    page.GetPropertyInteger(UILowerString(cs_targetRange), m_count);
    setTarget(m_target, m_a, m_b);
    if (m_cancel)
        m_cancel->AddCallback(this);
    if (m_revert)
        m_revert->AddCallback(this);
    m_volumePage->AddCallback(this);
    CuiDialogsHost::get().volumePageSetSelectedIndex(*m_volumePage, m_originalIndex);
}

void CuiHueObject::performDeactivate()
{
    if (m_cancel)
        m_cancel->RemoveCallback(this);
    if (m_revert)
        m_revert->RemoveCallback(this);
    m_volumePage->RemoveCallback(this);
    m_target = NetworkId::cms_invalid;
    UIPage &page = getPage();
    page.SetProperty(UILowerString(cs_targetVariable), widen(m_variable));
    page.SetProperty(UILowerString(cs_targetNetworkId), widen(m_target.getValueString()));
    page.SetProperty(UILowerString(cs_targetRange), widen(CuiDialogsUtil::itoa10(m_count)));
    layoutSwatches();
}

void CuiHueObject::OnButtonPressed(UIWidget *context)
{
    if (context == m_cancel || context == m_revert)
        revert();
}

void CuiHueObject::OnVolumePageSelectionChanged(UIWidget *context)
{
    if (context == m_volumePage)
        selectIndex(CuiDialogsHost::get().volumePageGetSelectedIndex(*m_volumePage));
}

void CuiHueObject::setTarget(const NetworkId &object, int a, int b)
{
    m_target = object;
    m_a = a;
    m_b = b;
}

void CuiHueObject::setRelated(const std::vector<NetworkId> &related)
{
    if (&related != &m_related)
        m_related = related;
}

int CuiHueObject::getCurrentIndex()
{
    if (m_target.getValue() == 0)
        return -1;
    CuiPaletteVariable *const variable = CuiColorPicker::findVariable(m_target, m_variable, 3);
    if (!variable)
        return -1;
    const int index = variable->getValue();
    delete variable;
    return index;
}

void CuiHueObject::applyColor(const NetworkId &object, int index, unsigned flags)
{
    CuiPaletteVariable *const variable = CuiColorPicker::findVariable(object, m_variable, flags);
    if (variable)
    {
        variable->setValue(index);                                                  // vtable +0x20 (no check for a change)
        delete variable;
    }
}

void CuiHueObject::selectIndex(int index)
{
    if (index < 0)
        return;
    if (m_target.getValue() != 0)
        applyColor(m_target, index, 3);
    for (size_t i = 0; i < m_related.size(); ++i)
        if (m_related[i].getValue() != 0)
            applyColor(m_related[i], index, 2);
    if (m_revert)
        m_revert->SetEnabled(m_originalIndex != index);
    getPage().SetProperty(UILowerString(cs_targetValue), widen(CuiDialogsUtil::itoa10(index)));
}

void CuiHueObject::revert()
{
    selectIndex(m_originalIndex);
}

// The palette pointer at +0x9c is only ever released in this build (nothing stores one), so the first branch of the original is the only one that can run: the
// volume page is emptied.  The grid layout that follows a stored palette is unreachable and not reconstructed.
void CuiHueObject::layoutSwatches()
{
    if (UIPage *const volume = dynamic_cast<UIPage *>(m_volumePage))
        volume->Clear();                                                            // vtable +0xf0
}

void CuiHueObject::buildColumnsTable(const UIDataSourceContainer &container)
{
    s_columnsTable.clear();
    UIBaseObject::UIObjectList children;
    container.GetChildren(children);                                                // the node list at +0x34
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIBaseObject *const child = *it;
        int columns = 0;
        if (!child->GetPropertyInteger(UILowerString(cs_columns), columns))
            Warning("No property found for %s", child->GetName().c_str());
        s_columnsTable[child->GetName()] = columns;
    }
}

const std::map<std::string, int> &CuiHueObject::getColumnsTable() { return s_columnsTable; }

CuiHueObject *CuiHueObject::create(UIPage &root)
{
    UIBaseObject *const found = root.GetObjectFromPath("/script.hueobject", TUIPage);
    if (!found)
        return nullptr;
    UIPage *const page = dynamic_cast<UIPage *>(found->DuplicateObject());                // vtable +0x6c
    if (!page)
        return nullptr;
    root.AddChild(page);                                                                  // vtable +0x40
    root.MoveChild(page, UIBaseObject::Top);                                              // vtable +100 with 2
    page->Link();                                                                         // vtable +0x68
    page->SetLocation(UIPoint(0, 0), false);
    return new CuiHueObject(*page);
}
