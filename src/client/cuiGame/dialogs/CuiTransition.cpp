// CuiTransition.cpp -- see CuiTransition.h.
#include "CuiTransition.h"

#include "CuiDialogsHost.h"
#include "CuiMediatorFactory.h"
#include "DebugFlags.h"
#include "Fatal.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <algorithm>

namespace
{
    bool s_transitionsEnabled = false;
    bool s_flagRegistered = false;

    void registerFlag()
    {
        if (!s_flagRegistered)
        {
            s_flagRegistered = true;
            DebugFlags::registerFlag(s_transitionsEnabled, "ClientUserInterface", "transitions");
        }
    }

    // the value "." in a sound property means "no sound" (the string)
    void readSound(const UIBaseObject &data, const char *name, std::string &out)
    {
        data.GetPropertyNarrow(UILowerString(name), out);
        if (out == ".")
            out.clear();
    }

    void readRect(const UIBaseObject &data, const char *name, int *out)
    {
        UIRect rect;
        if (data.GetPropertyRect(UILowerString(name), rect))
        {
            out[0] = rect.left;
            out[1] = rect.top;
            out[2] = rect.right;
            out[3] = rect.bottom;
        }
    }
}

CuiTransition *CuiTransition::ms_instance = nullptr;

CuiTransition::CuiTransition(UIPage &page)
: CuiMediator("CuiTransition", page),
  m_from(),
  m_to(),
  m_time(0.0f),
  m_noDoors(0),
  m_state(S_closing),
  m_doorLeft(nullptr),
  m_doorRight(nullptr),
  m_horizontalSpeed(1000.0f),                                       // 0x447a0000
  m_doors(),
  m_skipFrame(false),
  m_swapTimer(0.0f),
  m_soundStart(),
  m_soundLoop(),
  m_soundStopClose(),
  m_soundStopOpen()
{
    for (int i = 0; i < 4; ++i)
        m_leftMargin[i] = m_rightMargin[i] = 0;
    registerFlag();
    getCodeDataObject(TUIWidget, m_doorLeft, "doorLeft", false);
    getCodeDataObject(TUIWidget, m_doorRight, "doorRight", false);
    const UIBaseObject *const data = getCodeData();                 // CuiMediator +0x14
    if (data)
    {
        readRect(*data, "DoorLeftMargin", m_leftMargin);
        readRect(*data, "DoorRightMargin", m_rightMargin);
        data->GetPropertyFloat(UILowerString("HorizontalSpeed"), m_horizontalSpeed);
        readSound(*data, "soundStart", m_soundStart);
        readSound(*data, "soundLoop", m_soundLoop);
        readSound(*data, "soundStopClose", m_soundStopClose);
        readSound(*data, "soundStopOpen", m_soundStopOpen);
    }
    if (!ms_instance)
        ms_instance = this;
}

CuiTransition::~CuiTransition()
{
    m_doors.clear();
    if (ms_instance == this)
        ms_instance = nullptr;
}

void CuiTransition::performActivate()
{
    setIsUpdating(true);
    begin();
}

void CuiTransition::performDeactivate()
{
    setIsUpdating(false);
    m_from.clear();
    m_to.clear();
}

bool CuiTransition::isEnabled()
{
    registerFlag();
    return s_transitionsEnabled;
}

void CuiTransition::setEnabled(bool on)
{
    registerFlag();
    s_transitionsEnabled = on;
}

void CuiTransition::begin()
{
    m_state = S_closing;
    m_time = 0.0f;
    m_skipFrame = true;
    CuiDialogsHost::get().transitionNotify("begin: loop sound volume 0");
    if (!m_soundStart.empty())
        CuiDialogsHost::get().playSound(m_soundStart);
    if (!m_soundLoop.empty())
        CuiDialogsHost::get().playSound(m_soundLoop);
    m_doors.clear();
    if (m_noDoors != 0)
        return;

    m_doorLeft->SetVisible(true);                                   // vtable +0xb4
    m_doorRight->SetVisible(true);
    UIWidget *const parent = getPage().GetParentWidget();
    if (!parent)
        return;
    const int width = parent->GetWidth();
    m_doorLeft->SetLocation(m_leftMargin[0] - m_doorLeft->GetWidth(), m_doorLeft->GetLocation().y, false);
    m_doorRight->SetLocation(width - m_rightMargin[2], m_doorRight->GetLocation().y, false);

    Door left;
    left.widget = m_doorLeft;
    left.startX = m_doorLeft->GetLocation().x;
    left.startY = m_doorLeft->GetLocation().y;
    left.endX = (width / 2 - m_doorLeft->GetWidth()) - m_leftMargin[2];
    left.endY = m_doorLeft->GetLocation().y;
    left.done = false;
    Door right;
    right.widget = m_doorRight;
    right.startX = m_doorRight->GetLocation().x;
    right.startY = m_doorRight->GetLocation().y;
    right.endX = m_rightMargin[0] + width / 2;
    right.endY = m_doorRight->GetLocation().y;
    right.done = false;
    m_doors.push_back(left);
    m_doors.push_back(right);
}

void CuiTransition::ready(const std::string &name)
{
    if (!isEnabled())
        return;
    if (name == m_to)
    {
        if (!m_soundStart.empty())
            CuiDialogsHost::get().playSound(m_soundStart);
        if (!m_soundLoop.empty())
            CuiDialogsHost::get().playSound(m_soundLoop);
        m_state = S_opening;
        m_time = 0.0f;
        m_skipFrame = true;
        for (size_t i = 0; i < m_doors.size(); ++i)
            m_doors[i].done = false;
        return;
    }
    if (!m_to.empty())
        Warning("CuiTransition bad transition ready attempt for [%s], expected [%s]", name.c_str(), m_to.c_str());
}

void CuiTransition::readyStatic(const std::string &name)
{
    if (ms_instance)
        ms_instance->ready(name);
}

void CuiTransition::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (m_skipFrame)
    {
        m_skipFrame = false;
        return;
    }

    if (m_state == S_swapping)
    {
        if (m_swapTimer > 0.0f)
        {
            m_swapTimer -= deltaTimeSecs;
            if (m_swapTimer <= 0.0f)
            {
                CuiMediatorFactory::deactivate(m_from.c_str(), true);
                CuiMediatorFactory::activate(m_to.c_str(), nullptr, true);
            }
        }
        return;
    }

    // x87: fld dt; fadd [time]; fst [time]; the UNROUNDED sum stays on the stack (fld st(0)) and feeds both the step n = (int)(sum * speed) and
    // the new time sum - n / speed (fild n; fdiv speed; fsubr st, st(1); fstp [time])
    const double sum = static_cast<double>(deltaTimeSecs) + static_cast<double>(m_time);
    m_time = static_cast<float>(sum);
    const int step = static_cast<int>(sum * static_cast<double>(m_horizontalSpeed));
    if (step <= 0)
        return;
    m_time = static_cast<float>(sum - static_cast<double>(step) / static_cast<double>(m_horizontalSpeed));

    bool allSettled = true;                                          // [ebp-0xd]
    for (size_t i = 0; i < m_doors.size(); ++i)
    {
        Door &door = m_doors[i];
        if (door.done)
            continue;
        allSettled = false;
        int x = door.widget->GetLocation().x;
        int y = door.widget->GetLocation().y;
        const int targetX = (m_state == S_closing) ? door.endX : door.startX;
        const int targetY = (m_state == S_closing) ? door.endY : door.startY;
        if (x < targetX)
            x = std::min(targetX, x + step);
        else if (x > targetX)
            x = std::max(targetX, x - step);
        if (y < targetY)
            y = std::min(targetY, y + step);
        else if (y > targetX)                                        // sic: the original compares the y of the door with the TARGET X
            y = std::max(targetY, y - step);
        door.widget->SetLocation(UIPoint(x, y), false);
        door.done = (x == targetX) && (y == targetY);
    }
    if (!allSettled)
        return;

    if (m_state == S_closing)
    {
        m_state = S_swapping;
        CuiDialogsHost::get().transitionNotify("closed: loop sound volume 0");
        if (!m_soundStopClose.empty())
            CuiDialogsHost::get().playSound(m_soundStopClose);
        m_swapTimer = 0.1f;                                          // 0x3dcccccd
        m_skipFrame = true;
        return;
    }
    CuiDialogsHost::get().transitionNotify("opened: loop sound volume 0.5");
    if (!m_soundStopOpen.empty())
        CuiDialogsHost::get().playSound(m_soundStopOpen);
    deactivate();
}

void CuiTransition::start(const std::string &from, const std::string &to)
{
    if (isEnabled())
    {
        CuiTransition *const transition = dynamic_cast<CuiTransition *>(CuiMediatorFactory::activate("Transition", nullptr, true));
        if (!transition)
            return;
        transition->setFrom(from);
        transition->setTo(to);
        transition->begin();
        return;
    }
    CuiMediatorFactory::activate(to.c_str(), nullptr, true);
    CuiMediatorFactory::deactivate(from.c_str(), true);
}

bool CuiTransition::isTransitioning()
{
    if (!isEnabled())
        return false;
    CuiMediator *const mediator = CuiMediatorFactory::get("Transition", false);
    return mediator && mediator->isActive();
}
