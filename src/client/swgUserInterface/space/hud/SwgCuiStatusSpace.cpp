// SwgCuiStatusSpace.cpp -- see SwgCuiStatusSpace.h.
#include "SwgCuiStatusSpace.h"

#include "CuiWorkspaceIcon.h"
#include "SpaceHudUtil.h"
#include "UIComposite.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    SpaceHud::Host &hudHost() { return SpaceHud::host(); }

    const char *const cs_textNames[8] = { "targetName", "targetType", "targetDifficulty", "shieldPercent", "armorPercent", "systemPercent", "chassisPercent",
                                          "targetComponent" };

    // UIText::Clear of an optional text
    void clearText(UIText *text)
    {
        if (text)
            SpaceHudUtil::clearText(*text);
    }

    // shows / hides an optional widget; when its visibility changed the composite it sits in (GetParent(0x11)) is packed again
    void setWidgetVisible(UIWidget *widget, bool visible)
    {
        if (!widget)
            return;
        const bool wasVisible = widget->IsVisible();
        widget->SetVisible(visible);
        if (wasVisible == visible)
            return;
        if (UIBaseObject *const parent = widget->GetParent(TUIComposite))
            if (UIPage *const page = dynamic_cast<UIPage *>(parent))
                page->SetPackDirty(true);
    }

    // the clamp: below zero is 0, above one is 1 (a NaN passes through)
    double clamp01(double v)
    {
        if (v < 0.0)
            return 0.0;
        if (v > 1.0)
            return 1.0;
        return v;
    }

    // the ratio is 0 only for a maximum equal to zero (a NaN maximum still divides)
    float ratio(const X87::Rounder &q, float current, float maximum)
    {
        if (maximum == 0.0f)
            return 0.0f;
        return static_cast<float>(q(static_cast<double>(current) / static_cast<double>(maximum)));
    }

    UIString percentText(int value, const char *fmt)
    {
        char buffer[63];
        std::snprintf(buffer, sizeof(buffer), fmt, value);                      // the formats "%d%%" and " %d%%"
        return UIUnicode::narrowToWide(buffer);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiStatusSpace::SwgCuiStatusSpace(UIPage &page)
: SwgCuiMfdStatus("SwgCuiStatusSpace", page),
  m_namePrefix(),
  m_lastNameUpdate(0.0f),
  m_showDistance(false),
  m_iconDifficulty(nullptr),
  m_imperialImage(nullptr),
  m_rebelImage(nullptr),
  m_objectViewer(nullptr),
  m_viewerObject(),
  m_canFollow(nullptr),
  m_canMatch(nullptr),
  m_buttonBar(nullptr),
  m_conditionWidgets()
{
    for (int i = 0; i < T_count; ++i)
        m_texts[i] = nullptr;

    getCodeDataObject(TUIImage, m_iconDifficulty, "iconDifficulty", true);
    for (int i = 0; i < T_count; ++i)
        getCodeDataObject(TUIText, m_texts[i], cs_textNames[i], true);
    getCodeDataObject(TUIPage, m_imperialImage, "imperialfactionimage", true);
    getCodeDataObject(TUIPage, m_rebelImage, "rebelfactionimage", true);
    getCodeDataObject(TUIWidget, m_canFollow, "canFollow", true);
    getCodeDataObject(TUIWidget, m_canMatch, "canMatch", true);
    getCodeDataObject(TUIComposite, m_buttonBar, "buttonBar", true);

    // the name, type, difficulty, component, shield, armour, system and chassis texts are cleared (in that order)
    static const int cs_clearOrder[8] = { T_name, T_type, T_difficulty, T_component, T_shield, T_armor, T_system, T_chassis };
    for (int i = 0; i < 8; ++i)
        clearText(m_texts[cs_clearOrder[i]]);
    setWidgetVisible(m_imperialImage, false);
    setWidgetVisible(m_rebelImage, false);
    setWidgetVisible(m_canFollow, false);
    setWidgetVisible(m_canMatch, false);

    // the condition widgets, keyed by the TangibleObject condition bit (inserts the pair even for a missing widget)
    static const struct { const char *name; int condition; } cs_conditions[3] = {
        { "canCom", SpaceHud::kConditionCommable }, { "canDock", SpaceHud::kConditionDockable }, { "canInspect", SpaceHud::kConditionInspectable } };
    for (int i = 0; i < 3; ++i)
    {
        UIWidget *widget = nullptr;
        getCodeDataObject(TUIWidget, widget, cs_conditions[i].name, true);
        m_conditionWidgets.insert(std::make_pair(cs_conditions[i].condition, widget));
        setWidgetVisible(widget, false);
    }

    // the icon the workspace shows while the panel is iconified (named "ChatIcon" like the ground panel's)
    CuiWorkspaceIcon *const icon = new CuiWorkspaceIcon(this);
    icon->SetName("ChatIcon");
    icon->SetSize(UISize(32, 32));
    icon->SetBackgroundColor(UIColor(0, 0, 0, 50));                             // the packed colour 0x32000000: black, alpha 50
    icon->SetLocation(0, 256, false);
    setIcon(icon, icon);

    getPage().SetVisible(false);

    // "ObjectViewer": a widget that is a CuiWidget3dObjectListViewer (dynamic_cast)
    UIWidget *viewer = nullptr;
    SpaceHudUtil::findOptional(*this, TUIWidget, "ObjectViewer", viewer);
    if (viewer && hudHost().isObjectViewer(*viewer))
    {
        m_objectViewer = viewer;
        registerMediatorObject(*viewer, true);
    }
}

SwgCuiStatusSpace::~SwgCuiStatusSpace()
{
    m_iconDifficulty = nullptr;
    for (int i = 0; i < T_count; ++i)
        m_texts[i] = nullptr;
    m_imperialImage = nullptr;
    m_rebelImage = nullptr;
    setViewerObject(nullptr);
    m_objectViewer = nullptr;
    m_viewerObject = NetworkId::cms_invalid;
    m_canFollow = nullptr;
    m_canMatch = nullptr;
    m_buttonBar = nullptr;
    m_conditionWidgets.clear();
}

void SwgCuiStatusSpace::performActivate()
{
    if (m_iconDifficulty)
        m_iconDifficulty->SetVisible(false);
    if (m_objectViewer)
        hudHost().setObjectViewerPaused(*m_objectViewer, false);
    setIsUpdating(true);
}

void SwgCuiStatusSpace::performDeactivate()
{
    setIsUpdating(false);
    if (m_objectViewer)
        hudHost().setObjectViewerPaused(*m_objectViewer, true);
    setViewerObject(nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusSpace::setShowDistance(bool b)
{
    m_showDistance = b;
    m_lastNameUpdate = 0.0f;
}

void SwgCuiStatusSpace::setShow(bool, bool, bool)                               // shows the page whatever the three arguments are
{
    getPage().SetVisible(true);
}

void SwgCuiStatusSpace::setNameText(const UIString &name)
{
    UIText *const text = m_texts[T_name];
    if (!text)
        return;
    text->SetVisible(true);
    const UIString full = m_namePrefix + name;
    if (full != text->GetLocalText())
        text->SetLocalText(full);
    m_lastNameUpdate = hudHost().getElapsedTime();
}

void SwgCuiStatusSpace::setNamePrefix(const UIString &prefix)
{
    m_namePrefix = prefix;
    if (SpaceHud::ObjectHandle const object = m_target.isValid() ? hudHost().findObject(m_target) : nullptr)
        setNameText(hudHost().getLocalizedName(object));
}

double SwgCuiStatusSpace::computeDistance(const float player[3], const float target[3])
{
    const X87::Rounder q;
    // as in the original, dx is stored as a float before it is squared while dy and dz are not; the sum is (dz * dz + dy * dy) + dx * dx
    const double dx = static_cast<float>(q(static_cast<double>(target[0]) - static_cast<double>(player[0])));
    const double dy = q(static_cast<double>(target[1]) - static_cast<double>(player[1]));
    const double dz = q(static_cast<double>(target[2]) - static_cast<double>(player[2]));
    const X87::Ext sum = (q.e(dz) * dz + q.e(dy) * dy) + q.e(dx) * dx;
    return q.sqrt(sum).v;
}

void SwgCuiStatusSpace::updateName(SpaceHud::ObjectHandle object)
{
    SpaceHud::ObjectHandle const player = hudHost().getPlayer();
    if (!player)
        return;
    if (!m_showDistance)
    {
        setNameText(hudHost().getLocalizedName(object));
        return;
    }
    float playerPosition[3] = { 0.0f, 0.0f, 0.0f };
    float targetPosition[3] = { 0.0f, 0.0f, 0.0f };
    hudHost().getPosition_w(player, playerPosition);                           // getTransform_o2w
    hudHost().getPosition_w(object, targetPosition);
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "\\#ffffff(%.0fm)\\#. ", computeDistance(playerPosition, targetPosition));
    setNameText(UIUnicode::narrowToWide(buffer) + hudHost().getLocalizedName(object));  // the distance comes first
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusSpace::setViewerObject(SpaceHud::ObjectHandle object)
{
    if (!m_objectViewer)
    {
        m_viewerObject = NetworkId::cms_invalid;
        return;
    }
    SpaceHud::ObjectHandle const current = m_viewerObject.isValid() ? hudHost().findObject(m_viewerObject) : nullptr;
    if (current == object)
        return;
    m_viewerObject = object ? hudHost().getNetworkId(object) : NetworkId::cms_invalid;
    hudHost().setObjectViewerObject(*m_objectViewer, object, object != nullptr);  // the setup for a new object, then setObject
}

void SwgCuiStatusSpace::updateConditionWidgets(SpaceHud::ObjectHandle object)
{
    SpaceHud::ObjectHandle const ship = object ? hudHost().asShip(object) : nullptr;
    const bool playerShip = ship && hudHost().isPlayerControlledShip(ship);
    setWidgetVisible(m_canFollow, playerShip);
    setWidgetVisible(m_canMatch, playerShip);
    const uint32_t condition = ship ? hudHost().getCondition(ship) : 0;
    for (std::map<int, UIWidget *>::const_iterator i = m_conditionWidgets.begin(); i != m_conditionWidgets.end(); ++i)
        setWidgetVisible(i->second, ship && (static_cast<uint32_t>(i->first) & condition) != 0);
}

void SwgCuiStatusSpace::setShipType(SpaceHud::ObjectHandle ship)
{
    if (!ship)
    {
        clearText(m_texts[T_type]);
        clearText(m_texts[T_difficulty]);
        if (m_rebelImage)
            m_rebelImage->SetVisible(false);
        if (m_imperialImage)
            m_imperialImage->SetVisible(false);
        return;
    }
    if (UIText *const type = m_texts[T_type])
    {
        const std::string mobileType = hudHost().getSpaceMobileType(ship);
        if (mobileType.empty())
            SpaceHudUtil::clearText(*type);
        else
            type->SetText(hudHost().localize("space/space_mobile_type", mobileType));
    }
    if (UIText *const difficulty = m_texts[T_difficulty])
    {
        const std::string value = hudHost().getSpaceDifficulty(ship);
        if (value.empty())
            SpaceHudUtil::clearText(*difficulty);
        else
            difficulty->SetText(hudHost().localize("space/space_difficulty", value));
    }
    if (m_rebelImage)
        m_rebelImage->SetVisible(false);
    if (m_imperialImage)
        m_imperialImage->SetVisible(false);
    const std::string faction = hudHost().getSpaceFaction(ship);
    UIPage *image = nullptr;
    if (faction == "rebel")
        image = m_rebelImage;
    else if (faction == "imperial")
        image = m_imperialImage;
    if (image)
        image->SetVisible(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusSpace::setTargetId(const NetworkId &id)
{
    SpaceHud::ObjectHandle const object = id.isValid() ? hudHost().findObject(id) : nullptr;  // NetworkIdManager::getObjectById
    setTarget(object ? hudHost().asTangible(object) : nullptr);
}

void SwgCuiStatusSpace::setTarget(SpaceHud::ObjectHandle tangible)
{
    setViewerObject(tangible);
    SpaceHud::ObjectHandle ship = nullptr;
    if (tangible)
    {
        m_target = hudHost().getNetworkId(tangible);
        ship = hudHost().asShip(tangible);
        if (!ship)
            ship = hudHost().getContainingShip(tangible);
    }
    else
        m_target = NetworkId::cms_invalid;
    setShipType(ship);
    if (m_buttonBar)
        m_buttonBar->SetPackDirty(true);
    update(1000.0f);                                                            // 0x447a0000
}

void SwgCuiStatusSpace::updateTarget(SpaceHud::ObjectHandle tangible, int, int, float)   // the hit points are not shown in space
{
    if (m_texts[T_name])
    {
        const float now = hudHost().getElapsedTime();
        const float interval = m_showDistance ? 0.25f : 0.5f;
        const X87::Rounder q;
        if (static_cast<double>(now) > q(static_cast<double>(interval) + static_cast<double>(m_lastNameUpdate)))
        {
            updateName(tangible);
            m_lastNameUpdate = now;
        }
    }
    if (m_iconDifficulty)
    {
        if (hudHost().isPlayerCharacter(tangible))
            m_iconDifficulty->SetVisible(false);
        else if (SpaceHud::ObjectHandle const creature = hudHost().asCreature(tangible))
        {
            m_iconDifficulty->SetVisible(true);
            UIColor color = UIColor::white;
            hudHost().getConColor(creature, color);
            m_iconDifficulty->SetColor(color, false);
        }
    }
    if (UIBaseObject *const parent = getPage().GetParent(TUIComposite))
        if (UIPage *const composite = dynamic_cast<UIPage *>(parent))
            composite->SetPackDirty(true);
}

void SwgCuiStatusSpace::updateHitPoints(SpaceHud::ObjectHandle tangible, float deltaTime)
{
    if (SpaceHud::ObjectHandle const ship = hudHost().asShip(tangible))
    {
        const int maximum = SpaceHudUtil::ftol(hudHost().getMaximumChassisHitPoints(ship));
        const int current = SpaceHudUtil::ftol(hudHost().getCurrentChassisHitPoints(ship));
        updateTarget(tangible, current, maximum, deltaTime);
        return;
    }
    // a tangible that is no ship: TangibleObject::getMaxHitPoints - getDamageTaken (not shown, see updateTarget)
    updateTarget(tangible, 0, 0, deltaTime);
}

void SwgCuiStatusSpace::computeShipValues(SpaceHud::ObjectHandle ship, int slot, ShipValues &out)   // the arithmetic
{
    const X87::Rounder q;
    const float shieldFront = ratio(q, hudHost().getShieldHitpointsFrontCurrent(ship), hudHost().getShieldHitpointsFrontMaximum(ship));
    const float shieldBack = ratio(q, hudHost().getShieldHitpointsBackCurrent(ship), hudHost().getShieldHitpointsBackMaximum(ship));
    const float armorFront = ratio(q, hudHost().getComponentArmorHitpointsCurrent(ship, SpaceHud::kSlotArmor0), hudHost().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor0));
    const float armorBack = ratio(q, hudHost().getComponentArmorHitpointsCurrent(ship, SpaceHud::kSlotArmor1), hudHost().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor1));
    const float chassis = ratio(q, hudHost().getCurrentChassisHitPoints(ship), hudHost().getMaximumChassisHitPoints(ship));

    // the targeted component: its hit point and armour ratios weighted by their maxima
    const float hitPoints = hudHost().getComponentHitpointsCurrent(ship, slot);
    const float hitPointsMaximum = hudHost().getComponentHitpointsMaximum(ship, slot);
    const float armor = hudHost().getComponentArmorHitpointsCurrent(ship, slot);
    const float armorMaximum = hudHost().getComponentArmorHitpointsMaximum(ship, slot);
    const double armorRatio = armorMaximum != 0.0f ? q(static_cast<double>(armor) / armorMaximum) : 0.0;          // kept at register precision (not rounded to float)
    const double hitPointsRatio = hitPointsMaximum != 0.0f ? q(static_cast<double>(hitPoints) / hitPointsMaximum) : 0.0;
    float component = 0.0f;
    if (armorMaximum > 0.0f || hitPointsMaximum > 0.0f)
    {
        const double sum = q(q(armorRatio * armorMaximum) + q(hitPointsRatio * hitPointsMaximum));
        component = static_cast<float>(q(sum / q(static_cast<double>(armorMaximum) + hitPointsMaximum)));
    }

    const float shieldAverage = static_cast<float>(q(q(clamp01(shieldBack) + clamp01(shieldFront)) * 0.5));
    const float armorAverage = static_cast<float>(q(q(clamp01(armorBack) + clamp01(armorFront)) * 0.5));

    // the system: every installed component but the two armour slots, the sums kept as floats
    float sum = 0.0f;
    float sumMaximum = 0.0f;
    for (int s = 0; s < SpaceHud::kNumSlots; ++s)
    {
        if (!hudHost().isSlotInstalled(ship, s) || s == SpaceHud::kSlotArmor0 || s == SpaceHud::kSlotArmor1)
            continue;
        sum = static_cast<float>(q(static_cast<double>(hudHost().getComponentHitpointsCurrent(ship, s)) + sum));
        sumMaximum = static_cast<float>(q(static_cast<double>(hudHost().getComponentHitpointsMaximum(ship, s)) + sumMaximum));
    }
    float system = 0.0f;
    if (sumMaximum > 0.0f)
        system = static_cast<float>(q(static_cast<double>(sum) / sumMaximum));  // stored as a float; the clamp below reads the stored float back

    out.shield = SpaceHudUtil::ftol(q(static_cast<double>(shieldAverage) * 100.0));
    out.armor = SpaceHudUtil::ftol(q(static_cast<double>(armorAverage) * 100.0));
    out.system = SpaceHudUtil::ftol(q(clamp01(system) * 100.0));
    out.chassis = SpaceHudUtil::ftol(q(clamp01(chassis) * 100.0));
    out.component = SpaceHudUtil::ftol(q(clamp01(component) * 100.0));

    // a percentage is shown when either maximum is above zero (or is a NaN)
    const float frontMaximum = hudHost().getShieldHitpointsFrontMaximum(ship);
    const float backMaximum = hudHost().getShieldHitpointsBackMaximum(ship);
    out.hasShield = !(frontMaximum <= 0.0f) || !(backMaximum <= 0.0f);
    const float armorFrontMaximum = hudHost().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor0);
    const float armorBackMaximum = hudHost().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor1);
    out.hasArmor = !(armorFrontMaximum <= 0.0f) || !(armorBackMaximum <= 0.0f);
    out.hasChassis = !(hudHost().getMaximumChassisHitPoints(ship) <= 0.0f);
}

void SwgCuiStatusSpace::updateShipValues(SpaceHud::ObjectHandle ship)
{
    SpaceHud::ObjectHandle const creature = hudHost().getPlayerCreature();
    if (!creature)
        return;
    const int slot = hudHost().getLookAtTargetSlot(creature);
    const bool validSlot = hudHost().isValidTargetableSlot(ship, slot);
    ShipValues values;
    computeShipValues(ship, slot, values);

    const UIString na = hudHost().localize("ui_shipview", "na");               // StringId
    if (UIText *const text = m_texts[T_shield])
        text->SetLocalText(values.hasShield ? percentText(values.shield, "%d%%") : na);
    if (UIText *const text = m_texts[T_armor])
        text->SetLocalText(values.hasArmor ? percentText(values.armor, "%d%%") : na);
    if (UIText *const text = m_texts[T_system])
        text->SetLocalText(percentText(values.system, "%d%%"));
    if (UIText *const text = m_texts[T_chassis])
        text->SetLocalText(values.hasChassis ? percentText(values.chassis, "%d%%") : na);
    if (UIText *const text = m_texts[T_component])
    {
        if (slot != SpaceHud::kNumSlots && validSlot)
            text->SetLocalText(hudHost().localize("ship_slot_n", hudHost().getSlotName(slot)) + percentText(values.component, " %d%%"));
        else
            SpaceHudUtil::clearText(*text);
    }
}

void SwgCuiStatusSpace::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    SpaceHud::ObjectHandle const object = m_target.isValid() ? hudHost().findObject(m_target) : nullptr;
    SpaceHud::ObjectHandle const tangible = object ? hudHost().asTangible(object) : nullptr;
    if (tangible)
    {
        updateHitPoints(tangible, deltaTimeSecs);
        SpaceHud::ObjectHandle ship = hudHost().asShip(tangible);
        if (!ship)
            ship = hudHost().getContainingShip(tangible);
        if (ship)
        {
            updateConditionWidgets(ship);
            updateShipValues(ship);
            return;
        }
        updateConditionWidgets(tangible);
        return;
    }
    setViewerObject(nullptr);
    setShipType(nullptr);
    if (m_iconDifficulty)
        m_iconDifficulty->SetVisible(false);
}
