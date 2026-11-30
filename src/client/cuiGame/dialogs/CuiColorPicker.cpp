// CuiColorPicker.cpp -- see CuiColorPicker.h.
#include "CuiColorPicker.h"

#include "ClientObject.h"
#include "CuiDialogsHost.h"
#include "CuiDialogsUtil.h"
#include "CuiManagersHost.h"
#include "Fatal.h"
#include "TangibleObject.h"
#include "UIButton.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIText.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
    // the properties of the page
    const char *const cs_autoSizePaletteCells = "AutoSizePaletteCells";
    const char *const cs_selectedIndex = "SelectedIndex";
    const char *const cs_targetNetworkId = "TargetNetworkId";
    const char *const cs_targetRangeMin = "TargetRangeMin";
    const char *const cs_targetRangeMax = "TargetRangeMax";
    const char *const cs_targetValue = "TargetValue";
    const char *const cs_targetVariable = "TargetVariable";

    UIString widen(const std::string &s) { return UIString(s.begin(), s.end()); }
}

CuiPaletteVariable *CuiColorPicker::findVariable(const NetworkId &object, const std::string &name, unsigned flags)
{
    CuiDialogsHost &host = CuiDialogsHost::get();
    bool found = false;
    CuiPaletteVariable *variable = host.findPaletteVariable(object, name, found);
    if (found)
        return variable;
    if ((flags & 1) != 0)
    {
        variable = host.findPaletteVariable(object, std::string("/shared_owner/") + name, found);
        if (found)
            return variable;
    }
    if ((flags & 2) != 0)
        variable = host.findPaletteVariable(object, std::string("/private/") + name, found);
    return variable;
}

CuiPaletteVariable *CuiColorPicker::findVariable(const Object &object, const std::string &name, unsigned flags)
{
    CuiDialogsHost &host = CuiDialogsHost::get();
    bool found = false;
    CuiPaletteVariable *variable = host.findPaletteVariable(object, name, found);
    if (found)
        return variable;
    if ((flags & 1) != 0)
    {
        variable = host.findPaletteVariable(object, std::string("/shared_owner/") + name, found);
        if (found)
            return variable;
    }
    if ((flags & 2) != 0)
        variable = host.findPaletteVariable(object, std::string("/private/") + name, found);
    return variable;
}

CuiColorPicker::CuiColorPicker(UIPage &page)
: CuiMediator("CuiColorPicker", page),
  UIEventCallback(),
  m_volumePage(nullptr),
  m_cancel(nullptr),
  m_revert(nullptr),
  m_sample(nullptr),
  m_originalIndex(0),
  m_rangeMin(0),
  m_rangeMax(0),
  m_palette(),
  m_target(),
  m_variable(),
  m_sampleElement(nullptr),
  m_related(),
  m_relatedObjects(),
  m_autoSize(false),
  m_text(nullptr),
  m_columns(0),
  m_autoColumns(false),
  m_changed(false),
  m_modified(false),
  m_lastWidth(0),
  m_lastHeight(0),
  m_mode(0)
{
    getCodeDataObject(TUIVolumePage, m_volumePage, "volumePage", false);
    getCodeDataObject(TUIButton, m_cancel, "buttonCancel", true);
    getCodeDataObject(TUIButton, m_revert, "buttonRevert", true);
    getCodeDataObject(TUIPage, m_sample, "pageSample", true);
    getCodeDataObject(TUIWidget, m_sampleElement, "sampleElement", true);
    UIBaseObject *const text = getCodeDataObject(getCodeData(), TUIWidget, "text", true);
    if (text && text->IsA(TUIWidget))
        m_text = dynamic_cast<UIText *>(text);
    if (UIPage *const volume = dynamic_cast<UIPage *>(m_volumePage))
        volume->Clear();                                                            // vtable +0xf0
    setState(MS_closeable);                                                         // states |= 4
}

CuiColorPicker::~CuiColorPicker()
{
    revert();
    layoutSwatches();
    m_originalIndex = 0;
    m_rangeMin = 0;
    m_rangeMax = 0;
    m_palette.reset();
    m_target = NetworkId();
    m_related.clear();
}

void CuiColorPicker::performActivate()
{
    handleMediatorPropertiesChanged();
    setIsUpdating(true);
}

void CuiColorPicker::performDeactivate()
{
    setIsUpdating(false);
    if (m_cancel)
        m_cancel->RemoveCallback(this);
    if (m_revert)
        m_revert->RemoveCallback(this);
    m_volumePage->RemoveCallback(this);
    publishProperties();
    layoutSwatches();
}

void CuiColorPicker::OnButtonPressed(UIWidget *context)
{
    if (context == m_cancel || context == m_revert)
        revert();
}

void CuiColorPicker::OnVolumePageSelectionChanged(UIWidget *context)
{
    if (context == m_volumePage)
    {
        selectIndex(CuiDialogsHost::get().volumePageGetSelectedIndex(*m_volumePage));
        const bool changed = m_changed;
        m_changed = false;
        if (changed)
            m_modified = true;
    }
}

void CuiColorPicker::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    const UISize &size = getPage().GetSize();
    if (size.x != m_lastWidth || size.y != m_lastHeight)
        layoutGrid();
}

int CuiColorPicker::getCurrentIndex()
{
    if (m_target.getValue() != 0)
    {
        CuiPaletteVariable *const variable = findVariable(m_target, m_variable, 3);
        int index = -1;
        if (variable)
        {
            index = variable->getValue();                                           // vtable +0x1c
            delete variable;
        }
        return index;
    }
    if (m_mode == 1)
        return CuiDialogsHost::get().volumePageGetSelectedIndex(*m_volumePage);
    return -1;
}

void CuiColorPicker::applyColor(const NetworkId &object, int index, unsigned flags)
{
    CuiPaletteVariable *const variable = findVariable(object, m_variable, flags);
    if (variable)
    {
        if (variable->getValue() != index)
        {
            variable->setValue(index);                                              // vtable +0x20
            m_changed = true;
        }
        delete variable;
    }
    getPage().SetProperty(UILowerString(cs_selectedIndex), widen(CuiDialogsUtil::itoa10(index)));
}

void CuiColorPicker::applyColor(const Object &object, int index, unsigned flags)
{
    CuiPaletteVariable *const variable = findVariable(object, m_variable, flags);
    if (variable)
    {
        if (variable->getValue() != index)
        {
            variable->setValue(index);
            m_changed = true;
        }
        delete variable;
    }
    getPage().SetProperty(UILowerString(cs_selectedIndex), widen(CuiDialogsUtil::itoa10(index)));
}

void CuiColorPicker::selectIndex(int index)
{
    if (index < 0)
        return;
    if (m_target.getValue() == 0)
    {
        if (m_mode == 1)
            m_changed = true;
    }
    else
        applyColor(m_target, index, 3);
    for (size_t i = 0; i < m_related.size(); ++i)
        if (m_related[i].getValue() != 0)
            applyColor(m_related[i], index, 2);
    for (size_t i = 0; i < m_relatedObjects.size(); ++i)
        if (const Object *const object = m_relatedObjects[i].getPointer())
            applyColor(*object, index, 2);
    if (m_palette && m_sample && index < static_cast<int>(m_palette->size()))
        m_sample->SetBackgroundTint((*m_palette)[static_cast<size_t>(index)]);
    if (m_revert)
        m_revert->SetEnabled(m_originalIndex != index);
    getPage().SetProperty(UILowerString(cs_targetValue), widen(CuiDialogsUtil::itoa10(index)));
}

void CuiColorPicker::revert()
{
    selectIndex(m_originalIndex);
}

void CuiColorPicker::setTarget(const NetworkId &object, const std::string &variable, int rangeMin, int rangeMax)
{
    m_mode = 0;
    m_target = object;
    m_palette.reset();
    m_paletteName.clear();
    if (&variable != &m_variable)
        m_variable = variable;
    int variableMin = 0;
    int variableMax = 0;
    if (!m_variable.empty() && m_target.getValue() != 0)
    {
        if (rangeMax <= rangeMin)
            Warning("CuiColorPicker::setTarget invalid range for [%s] variable [%s] range [%d] to [%d]", m_target.getValueString().c_str(), m_variable.c_str(), rangeMin, rangeMax);
        CuiPaletteVariable *const found = findVariable(m_target, m_variable, 3);
        if (!found)
            Warning("color picker could not find variable [%s]", m_variable.c_str());
        else
        {
            std::shared_ptr<Palette> palette(new Palette);
            const int count = found->getPaletteEntryCount();
            for (int i = 0; i < count; ++i)
                palette->push_back(found->getPaletteEntry(i));
            m_palette = palette;
            m_paletteName = found->getPaletteName();
            m_originalIndex = found->getValue();
            found->getRange(variableMin, variableMax);                              // vtable +0x24
            delete found;
        }
    }
    m_rangeMin = std::max(variableMin, rangeMin);
    m_rangeMax = std::min(variableMax, rangeMax);
    publishProperties();
    m_related.clear();
    m_relatedObjects.clear();
    layoutSwatches();
    CuiDialogsHost::get().volumePageSetSelectedIndex(*m_volumePage, m_originalIndex);
    selectIndex(m_originalIndex);                                                   // before the scroll to the selection
}

void CuiColorPicker::setRelated(const std::vector<NetworkId> &related, bool select)
{
    m_relatedObjects.clear();
    if (&related != &m_related)
        m_related = related;
    const int index = CuiDialogsHost::get().volumePageGetSelectedIndex(*m_volumePage);
    if (select)
        selectIndex(index);
}

void CuiColorPicker::setRelatedObjects(const std::vector<Watcher<Object> > &related, bool select)
{
    m_related.clear();
    if (&related != &m_relatedObjects)
        m_relatedObjects = related;
    const int index = CuiDialogsHost::get().volumePageGetSelectedIndex(*m_volumePage);
    if (select)
        selectIndex(index);
}

void CuiColorPicker::setPalette(const std::shared_ptr<const Palette> &palette)
{
    m_mode = 1;
    m_palette = palette;
    m_paletteName.clear();
    if (m_autoColumns)
        m_columns = 0;
    m_autoSize = true;
    m_rangeMin = 0;
    m_rangeMax = palette ? static_cast<int>(palette->size()) : 0;
    publishProperties();
    m_related.clear();
    m_relatedObjects.clear();
    layoutSwatches();
    CuiDialogsHost::get().volumePageSetSelectedIndex(*m_volumePage, m_originalIndex);
}

void CuiColorPicker::setText(const Unicode::String &text)
{
    if (m_text)
        m_text->SetText(text);
    else
        Warning("Attempt to set text on CuiColorPicker with no text widget");
}

void CuiColorPicker::publishProperties()
{
    UIPage &page = getPage();
    page.SetPropertyNarrow(UILowerString(cs_targetVariable), m_variable);
    std::string idString;
    if (m_target.getValue() != 0)
        idString = m_target.getValueString();
    page.SetPropertyNarrow(UILowerString(cs_targetNetworkId), idString);
    page.SetPropertyInteger(UILowerString(cs_targetRangeMin), m_rangeMin);
    page.SetPropertyInteger(UILowerString(cs_targetRangeMax), m_rangeMax);
}

void CuiColorPicker::handleMediatorPropertiesChanged()
{
    UIPage &page = getPage();
    std::string idString;
    page.GetPropertyBoolean(UILowerString(cs_autoSizePaletteCells), m_autoSize);
    if (page.GetPropertyNarrow(UILowerString(cs_targetNetworkId), idString))
    {
        const NetworkId id(idString);
        ClientObject *const object = CuiManagersHost::get().findClientObject(id);
        m_target = dynamic_cast<TangibleObject *>(object) ? id : NetworkId();
    }
    else
        m_target = NetworkId();
    m_variable.clear();
    page.ForcePackChildren();
    page.GetPropertyNarrow(UILowerString(cs_targetVariable), m_variable);
    page.GetPropertyInteger(UILowerString(cs_targetRangeMin), m_rangeMin);
    m_rangeMin = std::max(0, m_rangeMin);
    page.GetPropertyInteger(UILowerString(cs_targetRangeMax), m_rangeMax);
    if (m_mode == 0)
        setTarget(m_target, m_variable, m_rangeMin, m_rangeMax);
    else if (m_mode == 1)
        setPalette(m_palette);
    if (m_cancel)
        m_cancel->AddCallback(this);
    if (m_revert)
        m_revert->AddCallback(this);
    m_volumePage->AddCallback(this);
    CuiDialogsHost::get().volumePageSetSelectedIndex(*m_volumePage, m_originalIndex);
    m_changed = false;
    m_modified = false;
    layoutGrid();
}

void CuiColorPicker::layoutSwatches()
{
    CuiDialogsHost &host = CuiDialogsHost::get();
    UIPage *const volume = dynamic_cast<UIPage *>(m_volumePage);
    if (!m_palette)
    {
        if (volume)
            volume->Clear();                                                        // vtable +0xf0
        return;
    }
    const int entries = static_cast<int>(m_palette->size());
    m_rangeMax = std::min(m_rangeMax, entries);
    std::vector<UIWidget *> items;
    host.volumePageGetItems(*m_volumePage, items);                                  // vtable +0x50
    const int existing = static_cast<int>(items.size());
    int used = 0;
    for (int index = m_rangeMin; index < m_rangeMax; ++index)
    {
        UIWidget *widget = nullptr;
        if (used < existing)
            widget = items[static_cast<size_t>(used)];
        else if (!m_sampleElement)
        {
            widget = new UIButton;
            if (volume)
                volume->AddChild(widget);                                           // vtable +0x40
        }
        else
        {
            widget = dynamic_cast<UIWidget *>(m_sampleElement->DuplicateObject()); // vtable +0x6c
            if (volume && widget)
                volume->AddChild(widget);
        }
        if (!widget)
            continue;
        char name[64];
        std::snprintf(name, sizeof(name), "%d", index);
        widget->SetName(std::string(name));
        widget->SetGetsInput(true);
        widget->SetBackgroundOpacity(1.0f);
        widget->SetBackgroundColor(UIColor::white);
        widget->SetEnabled(true);
        widget->SetGetsInput(true);
        widget->SetVisible(true);                                                   // vtable +0xb4
        widget->SetBackgroundTint((*m_palette)[static_cast<size_t>(index)]);
        ++used;
    }
    if (used < existing && volume)
        for (int i = used; i < existing; ++i)
            volume->RemoveChild(items[static_cast<size_t>(i)]);                     // vtable +0x44
    layoutGrid();
    host.volumePageUpdateLayout(*m_volumePage);                                     // vtable +0x68
}

void CuiColorPicker::layoutGrid()
{
    if (!m_autoSize || !m_palette)
        return;
    m_lastWidth = getPage().GetSize().x;
    m_lastHeight = getPage().GetSize().y;
    const int span = std::min(m_rangeMax - m_rangeMin, static_cast<int>(m_palette->size()));
    if (span == 0)
        return;
    getPage().ForcePackChildren();
    const int width = m_volumePage->GetSize().x;
    const int height = m_volumePage->GetSize().y;
    if (width == 0 || height == 0)
        return;
    int cellWidth = 0;
    int cellHeight = 0;
    int count = span;
    if (m_columns == 0)
    {
        // fild / fidiv / fsqrt, then the CRT ceil (round-up control word 0x1b3f) and __ftol: a page wider than tall with few entries still gets one row
        const int rows = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(height * count) / static_cast<double>(width))));
        count = (rows - 1 + count) / rows;
        if (count != 0)
            cellWidth = width / count;
        if (rows != 0)
            cellHeight = height / rows;
    }
    else
    {
        count = (m_columns - 1 + count) / m_columns;
        cellWidth = width / m_columns;
        if (count != 0)
            cellHeight = height / count;
    }
    CuiDialogsHost::get().volumePageSetCellSize(*m_volumePage, UISize(cellWidth, cellHeight));
    CuiDialogsHost::get().volumePageSetCellPadding(*m_volumePage, UISize(0, 0));
}
