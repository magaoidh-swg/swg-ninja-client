// SwgCuiSpaceRadarSpherical2.cpp -- see SwgCuiSpaceRadarSpherical2.h.
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceRadarSpherical2.h"

#include "Game.h"
#include "ShipObject.h"
#include "SwgCuiSpaceRadarSpherical2BlipPane.h"
#include "UIColorEffector.h"
#include "UIEffector.h"
#include "UIEllipse.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cfloat>
#include <climits>
#include <initializer_list>

// the out-of-line definitions below name the class through this alias
using Radar = SwgCuiSpaceRadarSpherical2;

char const *const Radar::MediatorName = "SwgCuiSpaceRadarSpherical2";

namespace
{
    // the chassis slots the gauges read, as the pushes of the machine code give them
    int const cs_engineSlot = 1;
    int const cs_frontArmorSlot = 4;
    int const cs_backArmorSlot = 5;
    int const cs_capacitorSlot = 6;
    int const cs_boosterSlot = 7;

    // `fld x; fcomp FLT_MIN; test ah, 0x41; jne` -- a divisor counts only when it is above FLT_MIN (a NaN does not)
    bool usableDivisor(float value)
    {
        return value > FLT_MIN;
    }

    // value * efficiency kept on the FPU, divided by `maximum` when it is usable (0 otherwise), stored as a float.  The register
    // keeps the x87 exponent range (Rounder::full): a product beyond FLT_MAX or below FLT_MIN is not yet infinite or denormal, only the final fstp rounds
    // to a float (a second rounding for a denormal result).
    float efficiencyFraction(X87::Rounder const &fpu, float value, float efficiency, float maximum)
    {
        double const effective = fpu.full(static_cast<double>(value) * efficiency);
        if (!usableDivisor(maximum))
            return 0.0f;
        return static_cast<float>(fpu.full(effective / maximum));
    }
}

Radar::SwgCuiSpaceRadarSpherical2(UIPage &radarPage)
    : CuiMediator(MediatorName, radarPage),
      UIEventCallback(),
      m_blipPane(nullptr),
      m_pageSquare(nullptr),
      m_lastCoord(LONG_MIN, LONG_MIN),   // 0x80000000 twice, never read
      m_lastSize(0, 0),
      m_frontShields(new EllipseVector),
      m_backShields(new EllipseVector),
      m_frontArmor(new EllipseVector),
      m_backArmor(new EllipseVector),
      m_shieldOverDriveEffector(nullptr),
      m_shieldPage(nullptr),
      m_shieldEffectorEnabled(false),
      m_speedBarCurrent(nullptr),
      m_speedBarMax(nullptr),
      m_speedOverdrive(nullptr),
      m_speedBarBoost(nullptr),
      m_weaponCurrent(nullptr)
{
    getCodeDataObject(TUIPage, m_pageSquare, "square", false);

    // the four arrow images of the page are hidden; the waypoint arrow gets the waypoint colour first
    UIImage *arrows[4] = {};
    char const *const arrowNames[4] = { "arrow", "arrowWaypoint", "arrowBracket", "arrowGroup" };
    for (int i = 0; i < 4; ++i)
        getCodeDataObject(TUIImage, arrows[i], arrowNames[i], false);
    UIColorEffector *waypointColour = nullptr;
    getCodeDataObject(TUIColorEffector, waypointColour, "effectorWaypoint", false);
    arrows[1]->ExecuteEffector(*waypointColour);
    for (UIImage *const arrow : arrows)
        arrow->SetVisible(false);   // vtable +0xb4

    getPage().SetVisible(true);
    setLockedAspectRatio(UIFloatPoint::one);

    // the blip pane takes the place (and the pack settings) of the arrows' parent, which is hidden
    UIWidget *const placeholder = arrows[0]->GetParentWidget();
    placeholder->SetVisible(false);
    UIString packSetting;
    placeholder->GetProperty(UIWidget::PropertyName::PackSize, packSetting);
    placeholder->GetProperty(UIWidget::PropertyName::PackLocation, packSetting);

    UIImage *blipImages[6] = {};
    char const *const blipNames[6] = { "blipDefault", "blipCorpse", "blipWaypoint", "blipStructure", "blipBracket", "blipGroup" };
    for (int i = 0; i < 6; ++i)
        getCodeDataObject(TUIImage, blipImages[i], blipNames[i], false);
    blipImages[2]->ExecuteEffector(*waypointColour);

    m_blipPane = new BlipPane(*blipImages[0], *blipImages[1], *blipImages[2], *blipImages[3], *blipImages[4], *blipImages[5]);   // 0x130 bytes
    m_pageSquare->InsertChildAfter(m_blipPane, placeholder);                       // vtable +0xe8
    for (UILowerString const *setting : { &UIWidget::PropertyName::PackSize, &UIWidget::PropertyName::PackLocation })
    {
        placeholder->GetProperty(*setting, packSetting);
        m_blipPane->SetProperty(*setting, packSetting);                            // vtable +0x2c
    }
    m_blipPane->SetRect(placeholder->GetRect());                                   // vtable +0x74
    m_blipPane->Attach(nullptr);                                                   // vtable +0x10

    // the shield and armor arcs, left then right of each quarter
    struct Arc
    {
        char const *name;
        EllipseVector *into;
    };
    Arc const arcs[] = {
        { "shieldsFrontLeft", m_frontShields }, { "shieldsFrontRight", m_frontShields },
        { "shieldsBackLeft", m_backShields },   { "shieldsBackRight", m_backShields },
        { "armorFrontLeft", m_frontArmor },     { "armorFrontRight", m_frontArmor },
        { "armorBackLeft", m_backArmor },       { "armorBackRight", m_backArmor },
    };
    for (Arc const &arc : arcs)
    {
        UIEllipse *found = nullptr;
        getCodeDataObject(TUIEllipse, found, arc.name, false);
        arc.into->push_back(found);
    }

    getCodeDataObject(TUIEffector, m_shieldOverDriveEffector, "shieldOverDriveEffector", false);   // type 0x42
    getCodeDataObject(TUIPage, m_shieldPage, "shieldPage", false);

    registerMediatorObject(getPage(), true);
    registerMediatorObject(*m_shieldPage, true);

    getCodeDataObject(TUIEllipse, m_speedBarCurrent, "speedCurrent", false);
    getCodeDataObject(TUIEllipse, m_speedBarMax, "speedMax", false);
    getCodeDataObject(TUIEllipse, m_speedOverdrive, "speedOverdrive", false);
    getCodeDataObject(TUIEllipse, m_speedBarBoost, "speedBoost", false);
    getCodeDataObject(TUIEllipse, m_weaponCurrent, "weaponCurrent", false);
}

Radar::~SwgCuiSpaceRadarSpherical2()
{
    if (m_blipPane != nullptr)
    {
        m_blipPane->Detach(nullptr);   // vtable +0x14
        m_blipPane = nullptr;
    }
    m_pageSquare = nullptr;

    for (EllipseVector **arcs : { &m_frontShields, &m_backShields, &m_frontArmor, &m_backArmor })
    {
        delete *arcs;
        *arcs = nullptr;
    }

    m_shieldOverDriveEffector = nullptr;
    m_shieldPage = nullptr;
    m_speedBarCurrent = m_speedBarMax = m_speedOverdrive = m_speedBarBoost = m_weaponCurrent = nullptr;
}

void Radar::performActivate()
{
    setIsUpdating(true);
}

void Radar::performDeactivate()
{
    setIsUpdating(false);
    enableShieldEffector(false);
}

// the base update, the three gauges, the square re-fitted when the page size changed, the blips, then the four arcs of the ship
void Radar::update(float elapsed)
{
    CuiMediator::update(elapsed);
    updateSpeedGauge();
    updateShieldEffector();
    updateWeaponGauge();

    UISize const &now = getPage().GetSize();
    if (now.x != m_lastSize.x || now.y != m_lastSize.y)
    {
        // a square as large as the smaller side of its parent, centered, children re-packed
        UISize const &room = m_pageSquare->GetParentWidget()->GetSize();
        long const side = (room.y < room.x) ? room.y : room.x;
        m_pageSquare->SetSize(UISize(side, side));   // vtable +0x78
        m_pageSquare->Center();
        m_pageSquare->ForcePackChildren();
        m_lastSize = now;
    }

    if (m_blipPane != nullptr)
        m_blipPane->update(elapsed);

    ShipObject *const ship = SpaceRadarServices::getPlayerContainingShip();
    if (ship == nullptr)
        return;
    updateEllipseVector(m_frontShields, ship->getShieldHitpointsFrontCurrent(), ship->getShieldHitpointsFrontMaximum());
    updateEllipseVector(m_backShields, ship->getShieldHitpointsBackCurrent(), ship->getShieldHitpointsBackMaximum());
    updateEllipseVector(m_frontArmor, ship->getComponentArmorHitpointsCurrent(cs_frontArmorSlot), ship->getComponentArmorHitpointsMaximum(cs_frontArmorSlot));
    updateEllipseVector(m_backArmor, ship->getComponentArmorHitpointsCurrent(cs_backArmorSlot), ship->getComponentArmorHitpointsMaximum(cs_backArmorSlot));
}

// `fdiv; fstp dword` keeps the x87 exponent range before the store (a denormal quotient rounds twice, hence Rounder::full); an unusable
// divisor (not above FLT_MIN, NaN included) shows 0; below 0 shows 0 and above 1 shows 1 (a NaN quotient is passed on as it is)
void Radar::updateEllipseVector(EllipseVector *arcs, float amount, float capacity)
{
    float shown = 0.0f;
    if (usableDivisor(capacity))
    {
        X87::Rounder const fpu;
        shown = static_cast<float>(fpu.full(static_cast<double>(amount) / capacity));
        if (shown < 0.0f)
            shown = 0.0f;
        else if (shown > 1.0f)
            shown = 1.0f;
    }

    for (UIEllipse *const arc : *arcs)
    {
        if (arc != nullptr)
            arc->SetPercent(shown);
    }
}

// the over drive effector of the shield page runs while enabled (start, cancel); only a change does anything
void Radar::enableShieldEffector(bool enabled)
{
    if (m_shieldEffectorEnabled == enabled)
        return;
    m_shieldEffectorEnabled = enabled;
    if (!enabled)
    {
        m_shieldPage->CancelEffector(*m_shieldOverDriveEffector);
        return;
    }
    m_shieldPage->ExecuteEffector(*m_shieldOverDriveEffector);
}

// on while either shield (front first) has a positive maximum and holds more than it
void Radar::updateShieldEffector()
{
    ShipObject const *const ship = SpaceRadarServices::getPlayerContainingShip();
    bool overdriven = false;
    if (ship != nullptr)
    {
        bool const front = ship->getShieldHitpointsFrontMaximum() > 0.0f && ship->getShieldHitpointsFrontMaximum() < ship->getShieldHitpointsFrontCurrent();
        overdriven = front || (ship->getShieldHitpointsBackMaximum() > 0.0f && ship->getShieldHitpointsBackMaximum() < ship->getShieldHitpointsBackCurrent());
    }
    enableShieldEffector(overdriven);
}

// the speed arc spans the share of the overdrive arc the current arc covers (lengths); speed times the engine efficiency
// over the engine's top speed scales it.  The boost arc shows the booster energy times the booster efficiency over its maximum
void Radar::updateSpeedGauge()
{
    ShipObject const *const ship = SpaceRadarServices::getPlayerContainingShip();
    if (ship == nullptr)
    {
        m_speedBarCurrent->SetPercent(0.0f);
        m_speedBarBoost->SetPercent(0.0f);
        return;
    }

    X87::Rounder const fpu;
    float const overdriveArc = m_speedOverdrive->GetArcLength();
    float arcShare = 0.0f;
    if (usableDivisor(overdriveArc))
        arcShare = static_cast<float>(fpu.full(static_cast<double>(m_speedBarCurrent->GetArcLength()) / overdriveArc));

    float const topSpeed = ship->getEngineSpeedMaximum();
    float const engineEfficiency = ship->getComponentEfficiencyGeneral(cs_engineSlot);
    // the speed, its share and the scaled share stay in the register (x87 exponent range) until the store of the argument
    double const effectiveSpeed = fpu.full(static_cast<double>(ship->getCurrentSpeed()) * engineEfficiency);
    double const speedShare = usableDivisor(topSpeed) ? fpu.full(effectiveSpeed / topSpeed) : 0.0;
    m_speedBarCurrent->SetPercent(static_cast<float>(fpu.full(speedShare * arcShare)));

    float const boostCapacity = ship->getBoosterEnergyMaximum();
    float const boosterEfficiency = ship->getComponentEfficiencyGeneral(cs_boosterSlot);
    m_speedBarBoost->SetPercent(efficiencyFraction(fpu, ship->getBoosterEnergyCurrent(), boosterEfficiency, boostCapacity));
}

// the capacitor energy times the capacitor efficiency over its maximum
void Radar::updateWeaponGauge()
{
    ShipObject const *const ship = SpaceRadarServices::getPlayerContainingShip();
    if (ship == nullptr)
    {
        m_weaponCurrent->SetPercent(0.0f);
        return;
    }

    X87::Rounder const fpu;
    float const capacity = ship->getCapacitorEnergyMaximum();
    float const efficiency = ship->getComponentEfficiencyGeneral(cs_capacitorSlot);
    m_weaponCurrent->SetPercent(efficiencyFraction(fpu, ship->getCapacitorEnergyCurrent(), efficiency, capacity));
}
