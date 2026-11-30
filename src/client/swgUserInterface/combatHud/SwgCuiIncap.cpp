// SwgCuiIncap.cpp -- see SwgCuiIncap.h.
#include "SwgCuiIncap.h"

#include "CombatHudHost.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "UIWidget.h"

#include <cstdio>

SwgCuiIncap::SwgCuiIncap(UIPage &page)
: CuiMediator("SwgCuiIncap", page),
  m_text(nullptr),
  m_valueBar(nullptr),
  m_lastCount(-1),
  m_shown(1),
  m_elapsed(0.0f),
  m_total(0)
{
    getCodeDataObject(TUIText, m_text, "text", false);                          // type 0x23
    getCodeDataObject(TUIPage, m_valueBar, "valueBar", false);                  // type 0x19
    setIsUpdating(true);
    if (m_text)
        m_text->SetPreLocalized(true);
}

SwgCuiIncap::~SwgCuiIncap()
{
    setIsUpdating(false);
}

void SwgCuiIncap::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (!CombatHud::hasPlayerCreature())
        return;

    if (!CombatHud::isPlayerIncapacitated())                                    // posture 13
    {
        if (isActive())
            deactivate();
        return;
    }

    const int count = CombatHud::getPlayerIncapacitationCount();               // TangibleObject count (+0x378)
    int shown = count;
    if (!isActive())
    {
        m_total = count;
        m_elapsed = getInitialElapsed();
        activate(nullptr);
    }

    m_elapsed = deltaTimeSecs + m_elapsed;                                      // fld dt; fadd [esi+0x94]; fst [esi+0x94]
    if (m_lastCount == count)
    {
        const int remaining = count - static_cast<int>(m_elapsed);              // __ftol(elapsed)
        shown = remaining > 0 ? remaining : 0;
    }
    else
    {
        m_elapsed = 0.0f;
        m_lastCount = count;
    }

    if (shown == m_shown)
        return;

    if (m_total < shown)                                                        // the largest value seen is the bar's full scale
        m_total = shown;
    m_shown = shown;

    char buffer[128];
    _snprintf(buffer, sizeof(buffer), "Incapacitation Time: %d", shown);       // a literal, not a localized string
    buffer[sizeof(buffer) - 1] = 0;
    if (m_text)
        m_text->SetLocalText(UIUnicode::narrowToWide(buffer));

    const int bar = shown < m_total ? shown : m_total;
    if (m_valueBar)
    {
        UIWidget *const parent = m_valueBar->GetParentWidget();
        int width = 0;
        if (m_total != 0 && parent)
            width = (static_cast<int>(parent->GetSize().x) * bar) / m_total;    // imul / cdq / idiv (32 bit)
        m_valueBar->SetWidth(static_cast<UIScalar>(width));                     // vtable +0x7c
    }
}
