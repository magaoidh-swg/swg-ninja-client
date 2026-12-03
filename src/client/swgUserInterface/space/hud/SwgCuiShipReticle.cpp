// SwgCuiShipReticle.cpp -- see SwgCuiShipReticle.h.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "SwgCuiShipReticle.h"

#include "CuiArcGuage.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "DebugFlags.h"
#include "SpaceHudHost.h"
#include "UIImage.h"
#include "UIPage.h"
#include "X87Precision.h"

namespace
{
    bool s_disableReticleInThirdPerson = false;

    SpaceHud::Host &hudHost() { return SpaceHud::host(); }
}

bool &SwgCuiShipReticle::getDisableReticleInThirdPerson() { return s_disableReticleInThirdPerson; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiArcGuage *SwgCuiShipReticle::createGauge(const char *name)
{
    UIPage *page = nullptr;
    getCodeDataObject(TUIPage, page, name, false);
    if (!page)
        return nullptr;
    page->SetEnabled(true);
    CuiArcGuage *const gauge = new CuiArcGuage(*page);
    gauge->fetch();
    gauge->setStickyVisible(true);
    gauge->activate();
    return gauge;
}

SwgCuiShipReticle::SwgCuiShipReticle(UIPage &page)
: CuiMediator("SwgCuiShipReticle", page),
  m_speedGauge(nullptr),
  m_weaponGauge(nullptr),
  m_boosterGauge(nullptr),
  m_reticles(),
  m_currentReticle(nullptr)
{
    m_speedGauge = createGauge("SpeedGauge");
    if (m_speedGauge)
        m_speedGauge->setTextScale(10.0f);                                      // the speed text shows ten times the speed
    m_weaponGauge = createGauge("WeaponGauge");
    m_boosterGauge = createGauge("BoosterGauge");

    // "Reticles": every UIImage child is one reticle, in the page's child order
    UIPage *reticles = nullptr;
    getCodeDataObject(TUIPage, reticles, "Reticles", false);
    if (reticles)
    {
        UIBaseObject::UIObjectList children;
        reticles->GetChildren(children);
        for (UIBaseObject::UIObjectList::iterator i = children.begin(); i != children.end(); ++i)
            if (*i && (*i)->IsA(TUIImage))
                m_reticles.push_back(static_cast<UIImage *>(*i));
    }

    setReticle(hudHost().getReticleSelect());
    hudHost().connectReticleSelectChanged(this, [this]() { onReticleSelectChanged(); });    // Callback::attachReceiver
    registerMediatorObject(getPage(), true);
    DebugFlags::registerFlag(s_disableReticleInThirdPerson, "SwgClientUserInterface", "disableReticleInThirdPerson");
}

SwgCuiShipReticle::~SwgCuiShipReticle()
{
    hudHost().disconnectReticleSelectChanged(this);
    if (m_speedGauge)
        m_speedGauge->release();
    m_speedGauge = nullptr;
    if (m_weaponGauge)
        m_weaponGauge->release();
    m_weaponGauge = nullptr;
    if (m_boosterGauge)
        m_boosterGauge->release();
    m_boosterGauge = nullptr;
    m_currentReticle = nullptr;
    m_reticles.clear();
}

void SwgCuiShipReticle::performActivate() { setIsUpdating(true); }
void SwgCuiShipReticle::performDeactivate() { setIsUpdating(false); }

void SwgCuiShipReticle::onReticleSelectChanged()                                // in the original a method of the embedded callback receiver
{
    setReticle(hudHost().getReticleSelect());
}

void SwgCuiShipReticle::setReticleVisible(bool visible)
{
    if (m_currentReticle)
        m_currentReticle->SetVisible(visible);
}

void SwgCuiShipReticle::setReticle(int index)
{
    m_currentReticle = nullptr;
    if (m_reticles.empty())
        return;
    for (size_t i = 0; i < m_reticles.size(); ++i)
        if (m_reticles[i])
            m_reticles[i]->SetVisible(false);
    int chosen = static_cast<int>(m_reticles.size()) - 1;
    if (index < 0)
        chosen = 0;
    else if (index <= chosen)
        chosen = index;
    m_currentReticle = m_reticles[static_cast<size_t>(chosen)];
    if (m_currentReticle)
        m_currentReticle->SetVisible(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiShipReticle::update(float deltaTimeSecs)
{
    // the reticle page follows the screen centre (in space the centre follows the mouse while the pointer is captured)
    UIPoint center(0, 0);
    if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        ioWin->getScreenCenter(center);
    // improvement ([ClientImprovements] uiScale, UiScale.h): the centre is in window pixels, the page in interface pixels (100 %: the same)
    center = UIPoint(UiScale::toInterface(static_cast<int>(center.x)), UiScale::toInterface(static_cast<int>(center.y)));
    getPage().SetLocation(center, true);
    CuiMediator::update(deltaTimeSecs);

    // the flag hides the reticle while the free camera is on
    bool show = !(s_disableReticleInThirdPerson && hudHost().isFreeCameraActive());

    SpaceHud::ObjectHandle const ship = hudHost().getPlayerContainingShip();
    if (ship)
    {
        // a docking ship (TangibleObject condition 0x10000) shows no reticle
        show = show && (hudHost().getCondition(ship) & SpaceHud::kConditionDocking) == 0;

        const X87::Rounder q;
        // speed: maximum = engine efficiency * chassis speed modifier * engine maximum (each product stored as a float), the tick is the throttle
        const float efficiency = hudHost().getComponentEfficiencyGeneral(ship, SpaceHud::kSlotEngine);
        const float scaled = static_cast<float>(q(static_cast<double>(hudHost().getChassisSpeedMaximumModifier(ship)) * efficiency));
        const float speedMaximum = static_cast<float>(q(static_cast<double>(hudHost().getEngineSpeedMaximum(ship)) * scaled));
        if (m_speedGauge)
        {
            m_speedGauge->setMaxValue(speedMaximum);
            m_speedGauge->setValue(hudHost().getCurrentSpeed(ship));
            float throttle = 0.0f;
            float tick = 0.0f;
            if (hudHost().getThrottlePosition(ship, throttle))                 // dynamic_cast<PlayerShipController *>
                tick = static_cast<float>(q(static_cast<double>(throttle) * speedMaximum));
            m_speedGauge->setTickValue(tick);
        }

        // weapon capacitor (slot 6); a demolished capacitor shows an empty gauge
        if (m_weaponGauge)
        {
            if (!hudHost().isComponentDemolished(ship, SpaceHud::kSlotCapacitor))
            {
                m_weaponGauge->setMaxValue(hudHost().getCapacitorEnergyMaximum(ship));
                m_weaponGauge->setValue(hudHost().getCapacitorEnergyCurrent(ship));
                m_weaponGauge->setTickValue(hudHost().getCapacitorEnergyCurrent(ship));
            }
            else
            {
                m_weaponGauge->setMaxValue(0.0f);
                m_weaponGauge->setValue(0.0f);
                m_weaponGauge->setTickValue(0.0f);
            }
        }

        // booster (slot 7): the page shows only with a booster installed; the value is the energy scaled by the booster's efficiency
        if (m_boosterGauge)
        {
            m_boosterGauge->getPage().SetVisible(hudHost().isSlotInstalled(ship, SpaceHud::kSlotBooster));
            m_boosterGauge->setMaxValue(hudHost().getBoosterEnergyMaximum(ship));
            const float boosterEfficiency = hudHost().getComponentEfficiencyGeneral(ship, SpaceHud::kSlotBooster);
            m_boosterGauge->setValue(static_cast<float>(q(static_cast<double>(hudHost().getBoosterEnergyCurrent(ship)) * boosterEfficiency)));
            m_boosterGauge->setTickValue(hudHost().getBoosterEnergyCurrent(ship));
        }
    }
    getPage().SetVisible(show);
}
