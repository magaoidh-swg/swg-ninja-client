// SwgCuiHudSpace.cpp -- see SwgCuiHudSpace.h.
#include "SwgCuiHudSpace.h"

#include "CuiDamageManager.h"
#include "CuiWorkspace.h"
#include "DebugFlags.h"
#include "ShipMessages.h"
#include "SpaceHudUtil.h"
#include "SwgCuiHudAction.h"
#include "SwgCuiHudActionSpace.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiHudWindowManagerSpace.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIEffector.h"
#include "UIPage.h"
#include "X87Precision.h"

namespace
{
    SpaceHud::Host &hudHost() { return SpaceHud::host(); }

    bool s_showReticle = true;
    bool s_drawStateDrivenWidgets = false;

    // The HUD owns the window manager through SwgCuiHud::WindowManager: the handle owns SwgCuiHudWindowManagerSpace and forwards the calls the HUD makes
    // (activate, deactivate, update(float), the per-frame update and OnMessage startChat).
    class SpaceWindowManagerHandle : public SwgCuiHud::WindowManager
    {
    public:
        explicit SpaceWindowManagerHandle(SwgCuiHudWindowManagerSpace *manager) : m_manager(manager) {}
        virtual ~SpaceWindowManagerHandle() { delete m_manager; }
        virtual void update() { m_manager->update(); }
        virtual void activate() { m_manager->activate(); }
        virtual void deactivate() { m_manager->deactivate(); }
        virtual void update(float deltaTimeSecs) { m_manager->update(deltaTimeSecs); }
        virtual void startChat(bool force) { m_manager->startChat(force); }
    private:
        SwgCuiHudWindowManagerSpace *m_manager;
    };

    // SwgCuiHudActionSpace with its base SwgCuiHudAction: the base registers its ids first, the space ids end in the base router
    class SpaceActionHandle : public SwgCuiHud::ActionHandler
    {
    public:
        SpaceActionHandle(SwgCuiHud &hud, SwgCuiHudWindowManagerSpace *manager) : m_base(&hud, manager), m_space(new SwgCuiHudActionSpace(manager)) { m_space->setBaseRouter(&m_base); }
        virtual ~SpaceActionHandle() { delete m_space; }
        SwgCuiHudActionSpace *getSpace() const { return m_space; }
    private:
        SwgCuiHudAction m_base;
        SwgCuiHudActionSpace *m_space;
    };

    typedef CuiDamageManager::Messages::ShipDamage ShipDamageIdentifier;
}

void SwgCuiHudSpace::setShowReticle(bool show) { s_showReticle = show; }
bool SwgCuiHudSpace::getShowReticle() { return s_showReticle; }
bool &SwgCuiHudSpace::getDrawStateDrivenWidgets() { return s_drawStateDrivenWidgets; }

int SwgCuiHudSpace::getStationHudKeyStation(int station)
{
    return station > 3 && station < 12 ? 4 : station;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiHudSpace::SwgCuiHudSpace(UIPage &page)
: SwgCuiHud(page),
  m_damagePage(nullptr),
  m_glowPage(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_stationElements(),
  m_buttonEject(nullptr),
  m_buttonExitStation(nullptr),
  m_trainerButton(nullptr),
  m_exitStationParent(nullptr),
  m_missileLockDuration(3.0f),
  m_missileLockTime(0.0f),
  m_missileLockOnYou(nullptr),
  m_missileLockOnYouDeformer(nullptr),
  m_spaceWindowManager(nullptr),
  m_spaceActionHandler(nullptr),
  m_shipDamageConnected(false)
{
    setPointerEnabled(false);                                                   // the space HUD does not pick objects under the pointer
    DebugFlags::registerFlag(s_drawStateDrivenWidgets, "ClientUserInterface", "drawHudSpaceStateDrivenWidgets");

    m_spaceWindowManager = new SwgCuiHudWindowManagerSpace(*this, *getWorkspace());
    setWindowManager(new SpaceWindowManagerHandle(m_spaceWindowManager));
    SpaceActionHandle *const actions = new SpaceActionHandle(*this, m_spaceWindowManager);
    m_spaceActionHandler = actions->getSpace();
    setActionHandler(actions);

    // ConfigClientGame: "ClientGame" / "hudDisabled" (default false)
    const SwgCuiHudServices::Services &services = SwgCuiHudServices::services();
    if (!services.getHudDisabled)
        SwgCuiHudServices::unimplemented("SwgCuiHudSpace: ConfigClientGame hudDisabled: getHudDisabled is not installed, the config default (false) is used");
    setInteractive(!(services.getHudDisabled && services.getHudDisabled()));

    // "DamagePage": hidden; a copy of it is inserted in front of it as the nebula glow page (pack size "1,1", white background and tint, opaque, hidden)
    getCodeDataObject(TUIPage, m_damagePage, "DamagePage", false);
    if (m_damagePage)
    {
        m_damagePage->SetVisible(false);
        m_glowPage = dynamic_cast<UIPage *>(m_damagePage->DuplicateObject());
        if (m_glowPage)
        {
            if (UIPage *const parent = dynamic_cast<UIPage *>(m_damagePage->GetParent()))
                parent->InsertChildBefore(m_glowPage, m_damagePage);
            m_glowPage->SetPropertyNarrow(UIWidget::PropertyName::PackSize, "1,1");
            m_glowPage->SetBackgroundTint(UIColor::white);
            m_glowPage->SetBackgroundColor(UIColor::white);
            m_glowPage->SetBackgroundOpacity(1.0f);
            m_glowPage->SetVisible(false);
        }
    }

    // datatables/space/ship_station_hud_elements.iff: the rows with an element name (multimap insert)
    std::vector<SpaceHud::StationHudElement> rows;
    if (hudHost().loadStationHudElements(rows))                                 // read through DataTableManager
        for (size_t i = 0; i < rows.size(); ++i)
            if (!rows[i].element.empty())
                m_stationElements.insert(std::make_pair(StationKey(rows[i].chassis, rows[i].station), StationElement(rows[i].element, rows[i].enabled)));

    getCodeDataObject(TUIButton, m_buttonEject, "buttonEject", false);
    if (m_buttonEject)
        m_buttonEject->SetVisible(false);
    getCodeDataObject(TUIButton, m_buttonExitStation, "buttonExitStation", false);
    if (m_buttonExitStation)
        m_buttonExitStation->SetVisible(false);
    getCodeDataObject(TUIButton, m_trainerButton, "trainerButton", false);
    if (m_trainerButton)
        m_trainerButton->SetVisible(false);
    if (m_buttonExitStation)
    {
        // the page the exit button sits in (GetParent(0x19)) is shown and linked; its pack flag is raised whenever a button changes
        m_exitStationParent = dynamic_cast<UIPage *>(m_buttonExitStation->GetParent(TUIPage));
        if (m_exitStationParent)
        {
            m_exitStationParent->SetVisible(true);
            m_exitStationParent->Link();
        }
    }

    getCodeDataObject(TUIPage, m_missileLockOnYou, "missileLockOnYou", false);
    if (m_missileLockOnYou)
        m_missileLockOnYou->SetVisible(false);
    getCodeDataObject(TUIEffector, m_missileLockOnYouDeformer, "missileLockOnYouDeformer", false);

    // the missile warning listens to every CreateMissileMessage (the OwnedTransceiver with the callback, listenForAny)
    m_callback->connect(*this, &SwgCuiHudSpace::onCreateMissile);
}

SwgCuiHudSpace::~SwgCuiHudSpace()
{
    m_damagePage = nullptr;
    m_glowPage = nullptr;
    m_stationElements.clear();
    m_buttonEject = nullptr;
    m_buttonExitStation = nullptr;
    m_trainerButton = nullptr;
    m_exitStationParent = nullptr;
    if (m_shipDamageConnected)
        m_callback->disconnect(*this, &SwgCuiHudSpace::onShipDamage, static_cast<ShipDamageIdentifier *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiHudSpace::onCreateMissile);           // the receiver is removed and deleted
    delete m_callback;
    m_callback = nullptr;
    m_spaceWindowManager = nullptr;                                             // owned by the handle SwgCuiHud deletes
    m_spaceActionHandler = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHudSpace::performActivate()
{
    SwgCuiHud::performActivate();
    if (!m_shipDamageConnected)
    {
        m_callback->connect(*this, &SwgCuiHudSpace::onShipDamage, static_cast<ShipDamageIdentifier *>(nullptr));
        m_shipDamageConnected = true;
    }

    // the HUD elements of the ship's chassis and the player's station: every page the table names is shown or hidden
    SpaceHud::ObjectHandle const ship = hudHost().getPlayerContainingShip();
    SpaceHud::ObjectHandle const creature = hudHost().getPlayerCreature();
    if (!ship || !creature)
        return;
    int station = hudHost().getShipStation(creature);
    if (station == 0)
        return;
    station = getStationHudKeyStation(station);
    const StationKey key(hudHost().getChassisType(ship), station);
    const std::pair<StationElements::const_iterator, StationElements::const_iterator> range = m_stationElements.equal_range(key);
    for (StationElements::const_iterator i = range.first; i != range.second; ++i)
    {
        UIPage *element = nullptr;
        getCodeDataObject(TUIPage, element, i->second.first.c_str(), true);
        if (element)
            element->SetVisible(i->second.second);
    }
}

void SwgCuiHudSpace::performDeactivate()
{
    SwgCuiHud::performDeactivate();
    if (m_shipDamageConnected)
    {
        m_callback->disconnect(*this, &SwgCuiHudSpace::onShipDamage, static_cast<ShipDamageIdentifier *>(nullptr));     // the receiver of this HUD
        m_shipDamageConnected = false;
    }
}

void SwgCuiHudSpace::onShipDamage(const ShipDamageMessage &message)
{
    if (!m_damagePage)
        return;
    // the client's own hits on the player's ship flash only in single player
    if (hudHost().isShipDamageLocalHit(message) && !hudHost().isSinglePlayer())
        return;
    m_damagePage->SetOpacity(1.0f);
    m_damagePage->SetVisible(true);
}

void SwgCuiHudSpace::onCreateMissile(const CreateMissileMessage &message)
{
    SpaceHud::ObjectHandle const ship = hudHost().getPlayerContainingShip();
    if (!ship)
        return;
    if (hudHost().getNetworkId(ship) != NetworkId(message.getTarget()))
        return;
    if (m_missileLockTime < m_missileLockDuration)
        return;
    m_missileLockTime = 0.0f;
    if (m_missileLockOnYou)
    {
        m_missileLockOnYou->SetVisible(true);
        if (m_missileLockOnYouDeformer)
        {
            m_missileLockOnYou->CancelEffector(*m_missileLockOnYouDeformer);
            m_missileLockOnYou->ExecuteEffector(*m_missileLockOnYouDeformer);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHudSpace::update(float deltaTimeSecs)
{
    SwgCuiHud::update(deltaTimeSecs);
    if (m_spaceWindowManager && getWindowManager())
        m_spaceWindowManager->setReticleVisible(s_showReticle);

    const X87::Rounder q;
    // the damage flash fades at 0.75 per second and hides below zero
    if (m_damagePage)
    {
        const double opacity = q(static_cast<double>(m_damagePage->GetOpacity()) - q(0.75 * static_cast<double>(deltaTimeSecs)));
        if (opacity < 0.0)
            m_damagePage->SetVisible(false);
        else
            m_damagePage->SetOpacity(static_cast<float>(opacity));
    }

    // the nebula glow: the camera hue of the nebula the camera is in (NebulaManagerClient) at a quarter of its alpha
    float hue[4] = { 0.0f, 0.0f, 0.0f, 0.0f };                                  // a, r, g, b
    hudHost().getNebulaCameraHue(hue);
    const UIColor color(static_cast<unsigned char>(SpaceHudUtil::ftol(q(static_cast<double>(hue[1]) * 255.0))),      // __ftol of each channel * 255.0f
                        static_cast<unsigned char>(SpaceHudUtil::ftol(q(static_cast<double>(hue[2]) * 255.0))),
                        static_cast<unsigned char>(SpaceHudUtil::ftol(q(static_cast<double>(hue[3]) * 255.0))),
                        static_cast<unsigned char>(SpaceHudUtil::ftol(q(static_cast<double>(hue[0]) * 255.0))));
    const double glowValue = q(static_cast<double>(hue[0]) * 0.25);
    const float glow = static_cast<float>(glowValue);
    if (m_glowPage)
    {
        if (glowValue < static_cast<double>(0.01f))                             // the register value is compared, not the float stored in glow (0.01f is)
            m_glowPage->SetVisible(false);
        else
        {
            m_glowPage->SetVisible(true);
            m_glowPage->SetColor(color, false);
            m_glowPage->SetOpacity(glow);
        }
    }

    // the state driven buttons: eject (the ship's condition bit 20), exit station (a pob ship and a station), trainer (bit 23 of the player's or the ship's condition)
    bool eject = false;
    bool exitStation = false;
    bool trainer = false;
    if (SpaceHud::ObjectHandle const creature = hudHost().getPlayerCreature())
    {
        trainer = (hudHost().getCondition(creature) & SpaceHud::kConditionInflightTutorial) != 0;
        if (SpaceHud::ObjectHandle const ship = hudHost().getPlayerContainingShip())
        {
            eject = (hudHost().getCondition(ship) & SpaceHud::kConditionEject) != 0;
            if (m_buttonEject && eject != m_buttonEject->IsVisible() && m_exitStationParent)
                m_exitStationParent->SetPackDirty(true);
            exitStation = hudHost().isPobShip(ship) && hudHost().getShipStation(creature) != 0;
            if (m_buttonExitStation && exitStation != m_buttonExitStation->IsVisible() && m_exitStationParent)
                m_exitStationParent->SetPackDirty(true);
            trainer = trainer || (hudHost().getCondition(ship) & SpaceHud::kConditionInflightTutorial) != 0;
        }
    }
    if (m_trainerButton && trainer != m_trainerButton->IsVisible() && m_exitStationParent)
        m_exitStationParent->SetPackDirty(true);
    if (!s_drawStateDrivenWidgets)
    {
        if (m_buttonExitStation)
            m_buttonExitStation->SetVisible(exitStation);
        if (m_buttonEject)
            m_buttonEject->SetVisible(eject);
        if (m_trainerButton)
            m_trainerButton->SetVisible(trainer);
    }
    else
    {
        if (m_buttonExitStation)
            m_buttonExitStation->SetVisible(true);
        if (m_buttonEject)
            m_buttonEject->SetVisible(true);
        if (m_trainerButton)
            m_trainerButton->SetVisible(true);
    }

    // the missile lock warning stays up for 3 seconds
    m_missileLockTime = static_cast<float>(q(static_cast<double>(deltaTimeSecs) + static_cast<double>(m_missileLockTime)));
    if (!(m_missileLockTime < m_missileLockDuration) && m_missileLockOnYou && m_missileLockOnYou->IsVisible())
    {
        m_missileLockOnYou->SetVisible(false);
        if (m_missileLockOnYouDeformer)
            m_missileLockOnYou->CancelEffector(*m_missileLockOnYouDeformer);
    }

    // the debug flag fakes a missile locked on the piloted ship every frame
    if (s_drawStateDrivenWidgets)
    {
        if (SpaceHud::ObjectHandle const ship = hudHost().getPlayerPilotedShip())
        {
            float position[3] = { 0.0f, 0.0f, 0.0f };
            hudHost().getPosition_w(ship, position);                           // the position of getTransform_o2w
            NetworkVector source;
            NetworkVector target;
            target.x = position[0];
            target.y = position[1];
            target.z = position[2];
            const int64_t shipId = hudHost().getNetworkId(ship).getValue();
            const CreateMissileMessage fake(0, shipId, shipId, source, target, 0, 0, 0, 0);
            onCreateMissile(fake);
        }
    }
}
