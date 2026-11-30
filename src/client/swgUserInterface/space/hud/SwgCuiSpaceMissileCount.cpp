// SwgCuiSpaceMissileCount.cpp -- see SwgCuiSpaceMissileCount.h.
#include "SwgCuiSpaceMissileCount.h"

#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"

#include <cstdio>

namespace
{
    SpaceHud::Host &hudHost() { return SpaceHud::host(); }

    const char *const cs_names[3] = { "namemissilelaunch1", "namemissilelaunch2", "namecountermeasures" };
    const char *const cs_values[3] = { "valuem1", "valuem2", "valuecountermeasures" };
}

SwgCuiSpaceMissileCount::SwgCuiSpaceMissileCount(UIPage &page)
: CuiMediator("MissileCount", page)                                             // the debug name
{
    for (int i = 0; i < 3; ++i)
        m_names[i] = m_values[i] = nullptr;
    // the order of the lookups: name 1, value 1, name 2, value 2, countermeasure name, countermeasure value (each a UIText, type 0x23; Fatal when missing)
    getCodeDataObject(TUIText, m_names[0], cs_names[0], false);
    getCodeDataObject(TUIText, m_values[0], cs_values[0], false);
    getCodeDataObject(TUIText, m_names[1], cs_names[1], false);
    getCodeDataObject(TUIText, m_values[1], cs_values[1], false);
    getCodeDataObject(TUIText, m_names[2], cs_names[2], false);
    getCodeDataObject(TUIText, m_values[2], cs_values[2], false);
    // the six texts start hidden; the three values are pre-localized
    for (int i = 0; i < 3; ++i)
    {
        if (m_names[i])
            m_names[i]->SetVisible(false);
        if (m_values[i])
            m_values[i]->SetVisible(false);
    }
    for (int i = 0; i < 3; ++i)
        if (m_values[i])
            m_values[i]->SetPreLocalized(true);
    setIsUpdating(true);
}

SwgCuiSpaceMissileCount::~SwgCuiSpaceMissileCount()
{
    for (int i = 0; i < 3; ++i)
        m_names[i] = m_values[i] = nullptr;
    setIsUpdating(false);
}

void SwgCuiSpaceMissileCount::findLaunchers(SpaceHud::ObjectHandle ship, int &missile1, int &missile2, int &countermeasure)
{
    missile1 = missile2 = countermeasure = SpaceHud::kNumSlots;
    for (int slot = 0; slot < SpaceHud::kNumSlots; ++slot)
    {
        if (!hudHost().isSlotInstalled(ship, slot))
            continue;
        const uint32_t crc = hudHost().getComponentCrc(ship, slot);
        if (hudHost().isMissile(crc))
        {
            if (missile1 == SpaceHud::kNumSlots)
                missile1 = slot;
            else if (missile2 == SpaceHud::kNumSlots)
                missile2 = slot;
        }
        else if (hudHost().isCountermeasure(crc))
        {
            if (countermeasure == SpaceHud::kNumSlots)
                countermeasure = slot;
        }
    }
}

bool SwgCuiSpaceMissileCount::showLauncher(SpaceHud::ObjectHandle ship, UIText &name, UIText &value, int slot)
{
    if (slot == SpaceHud::kNumSlots)
    {
        name.SetVisible(false);
        value.SetVisible(false);
        return false;
    }
    name.SetVisible(true);
    value.SetVisible(true);
    const int ammunition = hudHost().getWeaponAmmoCurrent(ship, slot);          // the original keeps it in the static
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%d", ammunition);                    // the original: _itoa into the static buffer, base 10
    value.SetLocalText(UIUnicode::narrowToWide(buffer));
    return true;
}

void SwgCuiSpaceMissileCount::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    SpaceHud::ObjectHandle const ship = hudHost().getPlayerContainingShip();
    if (!ship)
        return;
    int missile1 = SpaceHud::kNumSlots;
    int missile2 = SpaceHud::kNumSlots;
    int countermeasure = SpaceHud::kNumSlots;
    findLaunchers(ship, missile1, missile2, countermeasure);
    const bool first = m_names[0] && m_values[0] && showLauncher(ship, *m_names[0], *m_values[0], missile1);
    const bool second = m_names[1] && m_values[1] && showLauncher(ship, *m_names[1], *m_values[1], missile2);
    const bool third = m_names[2] && m_values[2] && showLauncher(ship, *m_names[2], *m_values[2], countermeasure);
    const bool any = first || second || third;
    if (!isActive() && any)
    {
        activate();
        return;
    }
    if (isActive() && !any)
        deactivate();
}
