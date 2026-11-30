// CuiPopupHelp.cpp -- see CuiPopupHelp.h.
#include "CuiPopupHelp.h"

#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiPopupHelpData.h"
#include "Fatal.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"

#include <algorithm>
#include <cstdio>
#include <vector>

const char *const CuiPopupHelp::MediatorName = "PopupHelp";
const char *const CuiPopupHelp::PagePath = "/craft.help";

namespace
{
    int s_popupHelpCount = 0;

    void executeScript(const UIString &script, UIPage &page)
    {
        if (!script.empty())
            UIManager::gUIManager().ExecuteScript(script, &page);
    }
}

int CuiPopupHelp::getPopupCount() { return s_popupHelpCount; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiPopupHelp::CuiPopupHelp(UIPage &page)
: CuiMediator("CuiPopupHelp", page),
  UIEventCallback(),
  m_buttonNext(nullptr),
  m_ptrSW(nullptr),
  m_ptrNW(nullptr),
  m_ptrNE(nullptr),
  m_ptrSE(nullptr),
  m_okNext(false),
  m_target(nullptr),
  m_desiredPosition(CuiPopupHelpData::DP_nw),
  m_parentMediator(nullptr),
  m_text(nullptr),
  m_scriptPost(),
  m_forceClose(false)
{
    ++s_popupHelpCount;
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "CuiPopupHelp_%d", s_popupHelpCount);
    setMediatorDebugName(buffer);

    getCodeDataObject(TUIText, m_text, "text", false);
    m_text->SetPreLocalized(true);

    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", true);                       // optional
    getCodeDataObject(TUIWidget, m_ptrSW, "ptrSW", false);
    getCodeDataObject(TUIWidget, m_ptrSE, "ptrSE", false);
    getCodeDataObject(TUIWidget, m_ptrNW, "ptrNW", false);
    getCodeDataObject(TUIWidget, m_ptrNE, "ptrNE", false);

    if (m_buttonNext)
        registerMediatorObject(*m_buttonNext, true);

    setState(MS_closeable);
}

CuiPopupHelp::~CuiPopupHelp()
{
    if (m_target)
        m_target->Detach(nullptr);                                  // vtable +0x14
    m_target = nullptr;
    m_parentMediator = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool CuiPopupHelp::setData(CuiMediator &parentMediator, const CuiPopupHelpData &data)
{
    m_parentMediator = &parentMediator;
    m_desiredPosition = static_cast<int>(data.desiredPosition);

    UIPage &parentPage = parentMediator.getPage();
    m_target = dynamic_cast<UIWidget *>(parentPage.GetObjectFromPath(data.widgetPath.c_str(), TUIWidget));
    if (m_target)
        m_target->Attach(nullptr);
    else
        Warning("CuiPopupHelp bad target [%s] for [%s]", data.widgetPath.c_str(), parentPage.GetFullPath().c_str());

    if (!data.scriptPre.empty())
        executeScript(data.scriptPre, parentPage);

    m_scriptPost = data.scriptPost;

    m_text->SetLocalText(data.localText);
    m_text->SetProperty(UIText::PropertyName::TextUnroll, UIString(u"true"));      // SetTextUnroll(true) (private; the property setter calls it)

    getPage().ForcePackChildren();

    UISize extent(0, 0);
    m_text->GetScrollExtent(extent);                                // vtable +0x8c
    const int textHeight = m_text->GetHeight();
    if (textHeight < extent.y)
        getPage().SetHeight(getPage().GetHeight() + (extent.y - textHeight));      // vtable +0x80
    return true;
}

void CuiPopupHelp::forceNext()
{
    m_okNext = true;
    activate();
    closeThroughWorkspace();
}

void CuiPopupHelp::performActivate()
{
    autoPosition();
    m_forceClose = false;
    setIsUpdating(true);
}

void CuiPopupHelp::performDeactivate()
{
    setIsUpdating(false);
}

bool CuiPopupHelp::close()
{
    if (!m_forceClose)
    {
        if (!hasState(MS_active))
            return true;
        if (m_parentMediator)
        {
            if (!m_scriptPost.empty())
                executeScript(m_scriptPost, m_parentMediator->getPage());
            m_parentMediator->onPopupHelpClose(*this, m_okNext);
        }
    }
    else
        m_forceClose = false;

    removeState(MS_openNextFrame);                                  // 0x800000
    return false;
}

void CuiPopupHelp::update(float)
{
}

void CuiPopupHelp::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonNext)
    {
        m_okNext = true;
        closeThroughWorkspace();
    }
}

void CuiPopupHelp::setForceClose(bool b)
{
    m_forceClose = b;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// The placement rule.  Integer arithmetic only (the target rectangle, the balloon size and the parent size are pixel values).
CuiPopupHelp::Placement CuiPopupHelp::computePlacement(int desiredPosition, const UISize &parentSize, const UISize &size, const UIRect &target)
{
    Placement result;
    result.fits = false;
    result.next = 0;
    result.rect = UIRect(0, 0, size.x, size.y);

    const int width = target.right - target.left;
    const int height = target.bottom - target.top;
    const int centerX = (target.left + target.right) / 2;
    const int centerY = (target.top + target.bottom) / 2;
    const int marginX = std::min(32, width / 4);                    // (w + (w >> 31 & 3)) >> 2: a quarter, rounded toward zero, at most 32
    const int marginY = std::min(32, height / 4);

    UIRect rect = result.rect;
    switch (desiredPosition)
    {
    case CuiPopupHelpData::DP_nw:
        {
            rect.left = target.left - size.x + marginX;
            rect.right = rect.left + size.x;
            rect.top = target.top - size.y + marginY;
            rect.bottom = rect.top + size.y;
            if (rect.left < 0)
            {
                rect.right -= rect.left;
                rect.left = 0;
            }
            if (rect.top < 0)
            {
                rect.bottom -= rect.top;
                rect.top = 0;
            }
            if (centerX < rect.right)
            {
                result.fits = false;
                result.next = centerY < rect.bottom ? 3 : 1;
            }
            else if (rect.bottom <= centerY)
            {
                result.fits = true;
                result.next = 0;
            }
            else
            {
                result.fits = false;
                result.next = 2;
            }
        }
        break;
    case CuiPopupHelpData::DP_ne:
        {
            rect.left = target.right - marginX;
            rect.right = rect.left + size.x;
            rect.top = target.top - size.y + marginY;
            rect.bottom = rect.top + size.y;
            if (parentSize.x < rect.right)
            {
                rect.left += parentSize.x - rect.right;
                rect.right = parentSize.x;
            }
            if (rect.top < 0)
            {
                rect.bottom -= rect.top;
                rect.top = 0;
            }
            if (rect.left < centerX)
            {
                result.fits = false;
                result.next = rect.bottom <= centerY ? 0 : 2;
            }
            else if (rect.bottom <= centerY)
            {
                result.fits = true;
                result.next = 1;
            }
            else
            {
                result.fits = false;
                result.next = 3;
            }
        }
        break;
    case CuiPopupHelpData::DP_sw:
        {
            rect.left = target.left - size.x + marginX;
            rect.right = rect.left + size.x;
            rect.top = target.top + height - marginY;
            rect.bottom = rect.top + size.y;
            if (rect.left < 0)
            {
                rect.right -= rect.left;
                rect.left = 0;
            }
            if (parentSize.y < rect.bottom)
            {
                rect.top += parentSize.y - rect.bottom;
                rect.bottom = parentSize.y;
            }
            if (centerX < rect.right)
            {
                result.fits = false;
                result.next = rect.top <= centerY ? 1 : 3;
            }
            else if (rect.top < centerY)
            {
                result.fits = false;
                result.next = 0;
            }
            else
            {
                result.fits = true;
                result.next = 2;
            }
        }
        break;
    case CuiPopupHelpData::DP_se:
        {
            rect.left = target.right - marginX;
            rect.right = rect.left + size.x;
            rect.top = target.bottom - marginY;
            rect.bottom = rect.top + size.y;
            if (parentSize.x < rect.right)
            {
                rect.left += parentSize.x - rect.right;
                rect.right = parentSize.x;
            }
            if (parentSize.y < rect.bottom)
            {
                rect.top += parentSize.y - rect.bottom;
                rect.bottom = parentSize.y;
            }
            if (rect.left < centerX)
            {
                result.fits = false;
                result.next = rect.top <= centerY ? 0 : 2;
            }
            else if (centerY <= rect.top)
            {
                result.fits = true;
                result.next = 3;
            }
            else
            {
                result.fits = false;
                result.next = 1;
            }
        }
        break;
    default:
        break;                                                      // not a corner: the rectangle stays (0, 0, size), nothing fits
    }
    result.rect = rect;
    return result;
}

std::pair<bool, int> CuiPopupHelp::autoPosition(int desiredPosition, bool force)
{
    if (!m_target)
        return std::make_pair(false, 0);

    UIWidget *const parent = getPage().GetParentWidget();
    if (!parent)
    {
        Warning("CuiPopupHelp attempt to autoPosition with no parent widget");
        return std::make_pair(false, 0);
    }

    const Placement placement = computePlacement(desiredPosition, parent->GetSize(), getPage().GetSize(), m_target->GetWorldRect());
    if (placement.fits || force)
    {
        getPage().SetRect(placement.rect);                          // vtable +0x74
        m_ptrSW->SetVisible(placement.next == 1);                   // vtable +0xb4
        m_ptrSE->SetVisible(placement.next == 0);
        m_ptrNW->SetVisible(placement.next == 3);
        m_ptrNE->SetVisible(placement.next == 2);
    }
    return std::make_pair(placement.fits, placement.next);
}

void CuiPopupHelp::autoPosition()
{
    if (!getPage().GetParentWidget() || !m_target)
        return;

    if (m_parentMediator)
        m_parentMediator->raisePopupHelp();

    // the function static vector (reserved to four entries): the corners other than the preferred one in index order, the preferred one last; the last entry is
    // tried first
    static std::vector<int> corners;
    corners.clear();
    corners.reserve(4);
    for (int i = 0; i < static_cast<int>(CuiPopupHelpData::DP_count); ++i)
        if (i != m_desiredPosition)
            corners.push_back(i);
    corners.push_back(m_desiredPosition);

    while (!corners.empty())
    {
        const int corner = corners.back();
        corners.pop_back();

        const std::pair<bool, int> outcome = autoPosition(corner, corners.empty());
        if (outcome.first || corners.empty())
            return;
        if (corners.back() == outcome.second)
            continue;

        // the corner the failed one pointed to is tried next
        std::vector<int>::iterator it = std::find(corners.begin(), corners.end(), outcome.second);
        if (it != corners.end())
        {
            const int next = *it;
            corners.erase(it);
            corners.push_back(next);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiPopupHelp::installHostSeams()
{
    CuiMediatorHost::Services &s = CuiMediatorHost::services();
    s.popupHelpSetData = [](CuiMediator &popup, CuiMediator &owner, UIBaseObject &data)
    {
        CuiPopupHelp *const help = dynamic_cast<CuiPopupHelp *>(&popup);
        UIData *const entry = dynamic_cast<UIData *>(&data);
        if (help && entry)
            help->setData(owner, CuiPopupHelpData(*entry));
    };
    s.popupHelpAutoPosition = [](CuiMediator &popup)
    {
        if (CuiPopupHelp *const help = dynamic_cast<CuiPopupHelp *>(&popup))
            help->autoPosition();
    };
    s.popupHelpSetForceClose = [](CuiMediator &popup, bool force)
    {
        if (CuiPopupHelp *const help = dynamic_cast<CuiPopupHelp *>(&popup))
            help->setForceClose(force);
    };
    // the check box of a page that starts / stops its balloons (CuiMediator::startPopupHelp, stopPopupHelp, onPopupHelpClose): UICheckbox::SetChecked
    if (!s.checkboxSetChecked)
        s.checkboxSetChecked = [](UIWidget &checkbox, bool checked, bool sendCallback)
        {
            if (UICheckbox *const box = dynamic_cast<UICheckbox *>(&checkbox))
                box->SetChecked(checked, sendCallback);
        };
}
