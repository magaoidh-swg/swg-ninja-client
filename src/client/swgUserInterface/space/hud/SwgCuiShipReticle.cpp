// SwgCuiShipReticle.cpp -- see SwgCuiShipReticle.h.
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

    SpaceHud::Host &h() { return SpaceHud::host(); }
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
    CuiArcGuage *const gauge = new CuiArcGuage(*page);                          // operator new(0xb4)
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

    // "Reticles": every UIImage child (IsA 0x16) is one reticle, in the page's child order (vtable +0x50 GetChildren into a list)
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

    setReticle(h().getReticleSelect());                                         // this, CuiPreferences::getReticleSelect
    h().connectReticleSelectChanged(this, [this]() { onReticleSelectChanged(); });          // Callback::attachReceiver(this + 0x84)
    registerMediatorObject(getPage(), true);
    DebugFlags::registerFlag(s_disableReticleInThirdPerson, "SwgClientUserInterface", "disableReticleInThirdPerson");
}

SwgCuiShipReticle::~SwgCuiShipReticle()
{
    h().disconnectReticleSelectChanged(this);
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
    m_reticles.clear();                                                         // the heap vector +0x94 is freed
}

void SwgCuiShipReticle::performActivate() { setIsUpdating(true); }
void SwgCuiShipReticle::performDeactivate() { setIsUpdating(false); }

void SwgCuiShipReticle::onReticleSelectChanged()                                // this = the receiver at +0x84
{
    setReticle(h().getReticleSelect());
}

void SwgCuiShipReticle::setReticleVisible(bool visible)
{
    if (m_currentReticle)
        m_currentReticle->SetVisible(visible);                                  // vtable +0xb4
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
    getPage().SetLocation(center, true);
    CuiMediator::update(deltaTimeSecs);

    // the flag hides the reticle while the free camera is on
    bool show = !(s_disableReticleInThirdPerson && h().isFreeCameraActive());

    SpaceHud::ObjectHandle const ship = h().getPlayerContainingShip();
    if (ship)
    {
        // a docking ship (TangibleObject condition 0x10000, the byte +0x38e bit 0) shows no reticle
        show = show && (h().getCondition(ship) & SpaceHud::kConditionDocking) == 0;

        const X87::Rounder q;
        // speed: maximum = engine efficiency * chassis speed modifier * engine maximum (each product stored as a float), the tick is the throttle
        const float efficiency = h().getComponentEfficiencyGeneral(ship, SpaceHud::kSlotEngine);                          // stored as a float
        const float scaled = static_cast<float>(q(static_cast<double>(h().getChassisSpeedMaximumModifier(ship)) * efficiency));   // fmul; fstp
        const float speedMaximum = static_cast<float>(q(static_cast<double>(h().getEngineSpeedMaximum(ship)) * scaled));     // fmul; fstp
        if (m_speedGauge)
        {
            m_speedGauge->setMaxValue(speedMaximum);
            m_speedGauge->setValue(h().getCurrentSpeed(ship));
            float throttle = 0.0f;
            float tick = 0.0f;
            if (h().getThrottlePosition(ship, throttle))                       // dynamic_cast<PlayerShipController *>
                tick = static_cast<float>(q(static_cast<double>(throttle) * speedMaximum));                                   // fmul [ebp-4]
            m_speedGauge->setTickValue(tick);
        }

        // weapon capacitor (slot 6); a demolished capacitor shows an empty gauge
        if (m_weaponGauge)
        {
            if (!h().isComponentDemolished(ship, SpaceHud::kSlotCapacitor))
            {
                m_weaponGauge->setMaxValue(h().getCapacitorEnergyMaximum(ship));
                m_weaponGauge->setValue(h().getCapacitorEnergyCurrent(ship));
                m_weaponGauge->setTickValue(h().getCapacitorEnergyCurrent(ship));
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
            m_boosterGauge->getPage().SetVisible(h().isSlotInstalled(ship, SpaceHud::kSlotBooster));                 // page vtable +0xb4
            m_boosterGauge->setMaxValue(h().getBoosterEnergyMaximum(ship));
            const float boosterEfficiency = h().getComponentEfficiencyGeneral(ship, SpaceHud::kSlotBooster);          // stored as a float
            m_boosterGauge->setValue(static_cast<float>(q(static_cast<double>(h().getBoosterEnergyCurrent(ship)) * boosterEfficiency)));   // fmul
            m_boosterGauge->setTickValue(h().getBoosterEnergyCurrent(ship));
        }
    }
    getPage().SetVisible(show);                                                 // vtable +0xb4
}
