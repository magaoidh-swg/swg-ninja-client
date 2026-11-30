// CuiShipInfo.cpp -- see CuiShipInfo.h.
#include "CuiShipInfo.h"

#include "SpaceHudUtil.h"
#include "UIComposite.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "X87Precision.h"

#include <cstdarg>
#include <cstdio>

namespace
{
    SpaceHud::Host &h() { return SpaceHud::host(); }

    const size_t cs_bufferSize = 0x400;                                         // the line buffer

    std::string format(const char *fmt, ...)
    {
        char buffer[cs_bufferSize];
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(buffer, sizeof(buffer), fmt, args);                      // _vsnprintf, the buffer is always terminated
        va_end(args);
        buffer[sizeof(buffer) - 1] = '\0';
        return std::string(buffer);
    }

    // the order the lines are cloned in and the order they are added to the composite (+0xac before +0xa4 / +0xa8)
    const CuiShipInfo::Line cs_cloneOrder[CuiShipInfo::L_count] = {
        CuiShipInfo::L_title, CuiShipInfo::L_hp, CuiShipInfo::L_armorFront, CuiShipInfo::L_armorBack, CuiShipInfo::L_shieldFront, CuiShipInfo::L_shieldBack,
        CuiShipInfo::L_capacitor, CuiShipInfo::L_ammo, CuiShipInfo::L_refire, CuiShipInfo::L_acquire };
    const CuiShipInfo::Line cs_addOrder[CuiShipInfo::L_count] = {
        CuiShipInfo::L_title, CuiShipInfo::L_hp, CuiShipInfo::L_armorFront, CuiShipInfo::L_armorBack, CuiShipInfo::L_shieldFront, CuiShipInfo::L_shieldBack,
        CuiShipInfo::L_capacitor, CuiShipInfo::L_acquire, CuiShipInfo::L_ammo, CuiShipInfo::L_refire };
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiShipInfo::CuiShipInfo(const char *mediatorName, UIPage &page)
: CuiMediator(mediatorName, page),
  m_composite(nullptr),
  m_sample(nullptr),
  m_refireCount(-1),                                                            // +0xb0
  m_ammoCount(-1)                                                               // +0xb4
{
    for (int i = 0; i < L_count; ++i)
        m_lines[i] = nullptr;
    getCodeDataObject(TUIComposite, m_composite, "comp", false);
    getCodeDataObject(TUIText, m_sample, "textSample", false);
    if (!m_sample)
        return;
    for (int i = 0; i < L_count; ++i)
        m_lines[cs_cloneOrder[i]] = cloneSampleLine();
    for (int i = 0; i < L_count; ++i)
        addLine(m_lines[cs_addOrder[i]]);
    m_sample->SetVisible(false);                                                // vtable +0xb4(0)
    setStickyVisible(true);
}

CuiShipInfo::~CuiShipInfo()
{
    m_composite = nullptr;
    for (int i = 0; i < L_count; ++i)
        m_lines[i] = nullptr;
    m_sample = nullptr;
}

UIText *CuiShipInfo::cloneSampleLine()
{
    UIText *const sample = getSample();
    if (!sample)
        return nullptr;
    UIText *const line = dynamic_cast<UIText *>(sample->DuplicateObject());     // vtable +0x6c
    if (!line)
        return nullptr;
    line->SetPreLocalized(true);
    line->SetVisible(true);                                                     // vtable +0xb4(1)
    return line;
}

void CuiShipInfo::addLine(UIText *line)
{
    if (m_composite && line)
        m_composite->AddChild(line);                                            // vtable +0x40
}

void CuiShipInfo::performActivate()
{
    if (m_composite)
        m_composite->Pack();                                                    // vtable +0xec
    setIsUpdating(true);
}

void CuiShipInfo::performDeactivate()
{
    setIsUpdating(false);
}

void CuiShipInfo::setLine(Line line, const std::string &text)
{
    if (m_lines[line])
        m_lines[line]->SetLocalText(UIUnicode::narrowToWide(text));
}

void CuiShipInfo::setVisible(bool visible)
{
    if (m_composite)
        m_composite->SetVisible(visible);                                       // vtable +0xb4
}

void CuiShipInfo::setTitle(const char *title, const char *name)
{
    if (name)
        setLine(L_title, format("%s: %s", title, name));
    else
        setLine(L_title, title);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
std::string CuiShipInfo::formatPair(const char *fmt, float current, float maximum)
{
    return format(fmt, static_cast<double>(current), static_cast<double>(maximum));   // fld dword; fstp qword (both)
}

std::string CuiShipInfo::formatAmmo(int weaponIndex, int current, int maximum)
{
    return format("AMMO [%2d]:         %3d / %3d", weaponIndex, current, maximum);
}

std::string CuiShipInfo::formatRefire(float remaining, float total)
{
    const X87::Rounder q;
    const float clamped = 0.0f < remaining ? remaining : 0.0f;                  // fld 0.0; fcomp rem; test ah, 5; jnp: rem only while 0 < rem
    double fraction = q(static_cast<double>(clamped) / static_cast<double>(total));   // fld rem; fdiv total
    if (fraction < 0.0)
        fraction = 0.0;
    else if (fraction > 1.0)
        fraction = 1.0;
    const int position = SpaceHudUtil::ftol(q(fraction * 10.0));               // fmul (10.0); __ftol
    return format("Refire: |%*s*%*s| %5.1f", position, "", 10 - position, "", static_cast<double>(clamped));
}

std::string CuiShipInfo::formatAcquire(bool acquiring, double secondsUntilAcquisition, int threats)
{
    // sete cl; dec cl; and cl, 0xe9; add cl, 0x6f: 'X' while acquiring, 'o' otherwise
    return format("ACQUIRE: -%c- %5.1f,  THRT: {%d}", acquiring ? 'X' : 'o', secondsUntilAcquisition, threats);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool CuiShipInfo::updateAmmo(SpaceHud::ObjectHandle ship)
{
    std::string text;                                                           // the function-local static, emptied first
    int count = 0;
    for (int slot = SpaceHud::kSlotFirstWeapon; slot < 0x6f; ++slot)            // esi = 0xc .. 0x6e
    {
        const uint32_t crc = h().getComponentCrc(ship, slot);
        if (crc == 0 || !h().isAmmoConsuming(crc))
            continue;
        if (m_lines[L_ammo])
            m_lines[L_ammo]->SetVisible(true);                                  // vtable +0xb4(1)
        const std::string line = formatAmmo(slot - SpaceHud::kSlotFirstWeapon, h().getWeaponAmmoCurrent(ship, slot), h().getWeaponAmmoMaximum(ship, slot));
        if (count > 0)
            text.push_back('\n');
        text += line;
        ++count;
    }
    const bool changed = count != m_ammoCount;
    m_ammoCount = count;
    setLine(L_ammo, text);
    if (m_lines[L_ammo])
        m_lines[L_ammo]->SetVisible(m_ammoCount > 0);
    return changed;
}

bool CuiShipInfo::updateRefire(SpaceHud::ObjectHandle ship)
{
    std::string text;                                                           // the function-local static
    int count = 0;
    for (int weapon = 0; weapon < 100; ++weapon)                                // ebx = 0 .. 0x63
    {
        if (!h().isSlotInstalled(ship, weapon + SpaceHud::kSlotFirstWeapon))
            continue;
        float remaining = 0.0f;
        float total = 0.0f;
        h().getWeaponRefireTimeRemaining(ship, weapon, remaining, total);       // weapon, &remaining, &total
        if (!(total > 0.0f))                                                    // fld total; fcomp 0.0; test ah, 0x41; jne
            continue;
        const std::string line = formatRefire(remaining, total);
        if (count > 0)
            text.push_back('\n');
        text += line;
        ++count;
    }
    const bool changed = count != m_refireCount;
    m_refireCount = count;
    setLine(L_refire, text);
    if (m_lines[L_refire])
        m_lines[L_refire]->SetVisible(m_refireCount > 0);
    return changed;
}

void CuiShipInfo::updateAcquire(SpaceHud::ObjectHandle ship)
{
    int threats = 0;
    const std::vector<SpaceHud::ObjectHandle> targeting = h().getShipsTargetingPlayer();
    for (size_t i = 0; i < targeting.size(); ++i)
        if (h().hasMissileTargetAcquisition(targeting[i]))
            ++threats;
    const bool acquiring = h().hasMissileTargetAcquisition(ship);
    const double seconds = h().getTimeUntilMissileTargetAcquisition(ship);      // fstp qword
    setLine(L_acquire, formatAcquire(acquiring, seconds, threats));
}

void CuiShipInfo::updateShip(SpaceHud::ObjectHandle ship)
{
    if (!ship)
    {
        setVisible(false);
        return;
    }
    setVisible(true);
    setLine(L_hp, formatPair("HP:           %7.2f / %7.2f", h().getCurrentChassisHitPoints(ship), h().getMaximumChassisHitPoints(ship)));
    setLine(L_armorFront, formatPair("ARMOR front:  %7.2f / %7.2f", h().getComponentArmorHitpointsCurrent(ship, SpaceHud::kSlotArmor0),
                                     h().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor0)));
    setLine(L_armorBack, formatPair("      back:   %7.2f / %7.2f", h().getComponentArmorHitpointsCurrent(ship, SpaceHud::kSlotArmor1),
                                    h().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor1)));

    static const Line cs_pilotOnly[6] = { L_shieldFront, L_shieldBack, L_capacitor, L_ammo, L_refire, L_acquire };
    if (h().getPilot(ship) != h().getPlayer())                                  // != Game::getPlayer
    {
        for (int i = 0; i < 6; ++i)
            if (m_lines[cs_pilotOnly[i]])
                m_lines[cs_pilotOnly[i]]->SetVisible(false);
        return;
    }
    for (int i = 0; i < 3; ++i)
        if (m_lines[cs_pilotOnly[i]])
            m_lines[cs_pilotOnly[i]]->SetVisible(true);
    setLine(L_shieldFront, formatPair("SHIELD front: %7.2f / %7.2f", h().getShieldHitpointsFrontCurrent(ship), h().getShieldHitpointsFrontMaximum(ship)));
    setLine(L_shieldBack, formatPair("       back:  %7.2f / %7.2f", h().getShieldHitpointsBackCurrent(ship), h().getShieldHitpointsBackMaximum(ship)));
    setLine(L_capacitor, formatPair("CAPACITOR:    %7.2f / %7.2f", h().getCapacitorEnergyCurrent(ship), h().getCapacitorEnergyMaximum(ship)));
    const bool ammoChanged = updateAmmo(ship);
    const bool refireChanged = updateRefire(ship);
    updateAcquire(ship);
    if (ammoChanged || refireChanged)
        if (m_composite)
            m_composite->Pack();                                                // vtable +0xec: the column is laid out again
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiShipSelfInfo::CuiShipSelfInfo(UIPage &page)
: CuiShipInfo("CuiShipSelfInfo", page)
{
}

void CuiShipSelfInfo::update(float)
{
    SpaceHud::ObjectHandle const creature = h().getPlayerCreature();
    if (!creature)
        return;
    SpaceHud::ObjectHandle ship = nullptr;
    if (h().getShipStation(creature) != 0)
        ship = h().getContainingShip(creature);
    const std::string name = UIUnicode::wideToNarrow(h().getObjectName(creature));
    setTitle("Current Ship Info", name.c_str());
    updateShip(ship);
}

CuiShipTargetInfo::CuiShipTargetInfo(UIPage &page)
: CuiShipInfo("CuiShipTargetInfo", page),
  m_component(nullptr)
{
    UIText *sample = nullptr;
    getCodeDataObject(TUIText, sample, "textSample", false);
    if (!sample)
        return;
    m_component = dynamic_cast<UIText *>(sample->DuplicateObject());            // vtable +0x6c
    if (!m_component)
        return;
    m_component->SetPreLocalized(true);
    m_component->SetVisible(true);
    addLine(m_component);                                                       // the composite's vtable +0x40
}

CuiShipTargetInfo::~CuiShipTargetInfo()
{
    m_component = nullptr;
}

void CuiShipTargetInfo::update(float)
{
    SpaceHud::ObjectHandle const creature = h().getPlayerCreature();
    if (!creature)
        return;
    SpaceHud::ObjectHandle ship = nullptr;
    const NetworkId target = h().getLookAtTarget(creature);                     // +0x598
    if (SpaceHud::ObjectHandle const object = target.isValid() ? h().findObject(target) : nullptr)
        ship = h().asShip(object);                                              // +0x40 -> +0x74
    SpaceHud::ObjectHandle const pilot = ship ? h().getPilot(ship) : nullptr;
    if (pilot)
    {
        const std::string name = UIUnicode::wideToNarrow(h().getLocalizedName(pilot));
        setTitle("Target Ship Info", name.c_str());
    }
    else
        setTitle("Target Ship Info", nullptr);
    updateShip(ship);

    if (h().getPlayerPilotedShip())
    {
        const int slot = h().getLookAtTargetSlot(creature);
        const std::string slotName = UIUnicode::wideToNarrow(h().localize("ship_slot_n", h().getSlotName(slot)));      // StringId("ship_slot_n").localize
        char buffer[0x400];
        std::snprintf(buffer, sizeof(buffer), "Targeted Component: %s", slotName.c_str());
        if (m_component)
            m_component->SetLocalText(UIUnicode::narrowToWide(buffer));
    }
}
