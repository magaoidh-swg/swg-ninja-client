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
    SpaceHud::Host &h() { return SpaceHud::host(); }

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
        const bool wasVisible = widget->IsVisible();                            // +0x7c bit 0
        widget->SetVisible(visible);                                            // vtable +0xb4
        if (wasVisible == visible)
            return;
        if (UIBaseObject *const parent = widget->GetParent(TUIComposite))
            if (UIPage *const page = dynamic_cast<UIPage *>(parent))
                page->SetPackDirty(true);
    }

    // the clamp: `fcomp 0; test ah, 5; jp` -> below zero is 0, `fcomp 1; test ah, 0x41; jne` -> above one is 1 (a NaN passes through)
    double clamp01(double v)
    {
        if (v < 0.0)
            return 0.0;
        if (v > 1.0)
            return 1.0;
        return v;
    }

    // `call max; fcomp 0; test ah, 0x44; jnp`: the ratio is 0 only for a maximum equal to zero (a NaN maximum divides)
    float ratio(const X87::Rounder &q, float current, float maximum)
    {
        if (maximum == 0.0f)
            return 0.0f;
        return static_cast<float>(q(static_cast<double>(current) / static_cast<double>(maximum)));   // fdivr; fstp dword
    }

    UIString percentText(int value, const char *fmt)
    {
        char buffer[0x3f];
        std::snprintf(buffer, sizeof(buffer), fmt, value);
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
    getCodeDataObject(TUIPage, m_rebelImage, "rebelfactionimage", true);       // +0xe0
    getCodeDataObject(TUIWidget, m_canFollow, "canFollow", true);
    getCodeDataObject(TUIWidget, m_canMatch, "canMatch", true);                // +0xfc
    getCodeDataObject(TUIComposite, m_buttonBar, "buttonBar", true);

    // on the name, type, difficulty, component, shield, armour, system and chassis texts (in that order)
    static const int cs_clearOrder[8] = { T_name, T_type, T_difficulty, T_component, T_shield, T_armor, T_system, T_chassis };
    for (int i = 0; i < 8; ++i)
        clearText(m_texts[cs_clearOrder[i]]);
    setWidgetVisible(m_imperialImage, false);
    setWidgetVisible(m_rebelImage, false);
    setWidgetVisible(m_canFollow, false);
    setWidgetVisible(m_canMatch, false);

    // the condition widgets: the map +0x104 keys them by the TangibleObject condition bit (inserts the pair even for a missing widget)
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
    CuiWorkspaceIcon *const icon = new CuiWorkspaceIcon(this);                  // operator new(0x148)
    icon->SetName("ChatIcon");
    icon->SetSize(UISize(0x20, 0x20));                                          // vtable +0x78
    icon->SetBackgroundColor(UIColor(0, 0, 0, 0x32));                           // the alpha is kept
    icon->SetLocation(0, 0x100, false);
    setIcon(icon, icon);

    getPage().SetVisible(false);                                                // vtable +0xb4(0)

    // "ObjectViewer": a widget (0x0b) that is a CuiWidget3dObjectListViewer (dynamic_cast)
    UIWidget *viewer = nullptr;
    SpaceHudUtil::findOptional(*this, TUIWidget, "ObjectViewer", viewer);
    if (viewer && h().isObjectViewer(*viewer))
    {
        m_objectViewer = viewer;                                                // +0xe4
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
        h().setObjectViewerPaused(*m_objectViewer, false);
    setIsUpdating(true);
}

void SwgCuiStatusSpace::performDeactivate()
{
    setIsUpdating(false);
    if (m_objectViewer)
        h().setObjectViewerPaused(*m_objectViewer, true);
    setViewerObject(nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusSpace::setShowDistance(bool b)
{
    m_showDistance = b;
    m_lastNameUpdate = 0.0f;
}

void SwgCuiStatusSpace::setShow(bool, bool, bool)                               // mov ecx, [ecx+0x10]; push 1; call [eax+0xb4]; ret 0xc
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
    if (full != text->GetLocalText())                                           // compared with the text's local string (+0x114 .. +0x118)
        text->SetLocalText(full);
    m_lastNameUpdate = h().getElapsedTime();
}

void SwgCuiStatusSpace::setNamePrefix(const UIString &prefix)
{
    m_namePrefix = prefix;
    if (SpaceHud::ObjectHandle const object = m_target.isValid() ? h().findObject(m_target) : nullptr)
        setNameText(h().getLocalizedName(object));                              // vtable +0x40
}

double SwgCuiStatusSpace::computeDistance(const float player[3], const float target[3])
{
    const X87::Rounder q;
    // fld tz; fld ty; fld tx; fsub px; fstp dword dx; fsub py; fxch; fsub pz; (dz * dz + dy * dy) + dx * dx; fsqrt; fstp qword
    const double dx = static_cast<float>(q(static_cast<double>(target[0]) - static_cast<double>(player[0])));
    const double dy = q(static_cast<double>(target[1]) - static_cast<double>(player[1]));
    const double dz = q(static_cast<double>(target[2]) - static_cast<double>(player[2]));
    const X87::Ext sum = (q.e(dz) * dz + q.e(dy) * dy) + q.e(dx) * dx;
    return q.sqrt(sum).v;
}

void SwgCuiStatusSpace::updateName(SpaceHud::ObjectHandle object)
{
    SpaceHud::ObjectHandle const player = h().getPlayer();
    if (!player)
        return;
    if (!m_showDistance)
    {
        setNameText(h().getLocalizedName(object));                              // vtable +0x40
        return;
    }
    float playerPosition[3] = { 0.0f, 0.0f, 0.0f };
    float targetPosition[3] = { 0.0f, 0.0f, 0.0f };
    h().getPosition_w(player, playerPosition);                                 // getTransform_o2w (+0xc / +0x1c / +0x2c)
    h().getPosition_w(object, targetPosition);
    char buffer[0x80];
    std::snprintf(buffer, sizeof(buffer), "\\#ffffff(%.0fm)\\#. ", computeDistance(playerPosition, targetPosition));
    setNameText(UIUnicode::narrowToWide(buffer) + h().getLocalizedName(object));   // the distance comes first
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusSpace::setViewerObject(SpaceHud::ObjectHandle object)
{
    if (!m_objectViewer)
    {
        m_viewerObject = NetworkId::cms_invalid;
        return;
    }
    SpaceHud::ObjectHandle const current = m_viewerObject.isValid() ? h().findObject(m_viewerObject) : nullptr;
    if (current == object)
        return;
    m_viewerObject = object ? h().getNetworkId(object) : NetworkId::cms_invalid;
    h().setObjectViewerObject(*m_objectViewer, object, object != nullptr);     // the setup for a new object, then setObject
}

void SwgCuiStatusSpace::updateConditionWidgets(SpaceHud::ObjectHandle object)
{
    SpaceHud::ObjectHandle const ship = object ? h().asShip(object) : nullptr;  // vtable +0x74
    const bool playerShip = ship && h().isPlayerControlledShip(ship);
    setWidgetVisible(m_canFollow, playerShip);
    setWidgetVisible(m_canMatch, playerShip);
    const uint32_t condition = ship ? h().getCondition(ship) : 0;               // +0x38c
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
        const std::string mobileType = h().getSpaceMobileType(ship);
        if (mobileType.empty())
            SpaceHudUtil::clearText(*type);
        else
            type->SetText(h().localize("space/space_mobile_type", mobileType)); // StringId + localize -> SetText
    }
    if (UIText *const difficulty = m_texts[T_difficulty])
    {
        const std::string value = h().getSpaceDifficulty(ship);
        if (value.empty())
            SpaceHudUtil::clearText(*difficulty);
        else
            difficulty->SetText(h().localize("space/space_difficulty", value));
    }
    if (m_rebelImage)
        m_rebelImage->SetVisible(false);
    if (m_imperialImage)
        m_imperialImage->SetVisible(false);
    const std::string faction = h().getSpaceFaction(ship);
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
    SpaceHud::ObjectHandle const object = id.isValid() ? h().findObject(id) : nullptr;   // NetworkIdManager::getObjectById
    setTarget(object ? h().asTangible(object) : nullptr);                       // +0x44 -> +0x70 -> slot 13
}

void SwgCuiStatusSpace::setTarget(SpaceHud::ObjectHandle tangible)
{
    setViewerObject(tangible);
    SpaceHud::ObjectHandle ship = nullptr;
    if (tangible)
    {
        m_target = h().getNetworkId(tangible);
        ship = h().asShip(tangible);                                            // +0x74
        if (!ship)
            ship = h().getContainingShip(tangible);
    }
    else
        m_target = NetworkId::cms_invalid;
    setShipType(ship);
    if (m_buttonBar)
        m_buttonBar->SetPackDirty(true);
    update(1000.0f);                                                            // vtable +0x10 (0x447a0000)
}

void SwgCuiStatusSpace::updateTarget(SpaceHud::ObjectHandle tangible, int, int, float)   // the hit points are not shown in space
{
    if (m_texts[T_name])
    {
        const float now = h().getElapsedTime();
        const float interval = m_showDistance ? 0.25f : 0.5f;
        const X87::Rounder q;
        if (static_cast<double>(now) > q(static_cast<double>(interval) + static_cast<double>(m_lastNameUpdate)))   // fadd +0xb0; fcompp; test ah, 0x41; jne
        {
            updateName(tangible);                                               // vtable +0x48 (slot 18)
            m_lastNameUpdate = now;
        }
    }
    if (m_iconDifficulty)
    {
        if (h().isPlayerCharacter(tangible))
            m_iconDifficulty->SetVisible(false);
        else if (SpaceHud::ObjectHandle const creature = h().asCreature(tangible))   // vtable +0x5c
        {
            m_iconDifficulty->SetVisible(true);
            UIColor color = UIColor::white;
            h().getConColor(creature, color);
            m_iconDifficulty->SetColor(color, false);
        }
    }
    if (UIBaseObject *const parent = getPage().GetParent(TUIComposite))
        if (UIPage *const composite = dynamic_cast<UIPage *>(parent))
            composite->SetPackDirty(true);
}

void SwgCuiStatusSpace::updateHitPoints(SpaceHud::ObjectHandle tangible, float deltaTime)
{
    if (SpaceHud::ObjectHandle const ship = h().asShip(tangible))               // vtable +0x74
    {
        const int maximum = SpaceHudUtil::ftol(h().getMaximumChassisHitPoints(ship));         // __ftol
        const int current = SpaceHudUtil::ftol(h().getCurrentChassisHitPoints(ship));         // __ftol
        updateTarget(tangible, current, maximum, deltaTime);
        return;
    }
    // a tangible that is no ship: TangibleObject::getMaxHitPoints - getDamageTaken (not shown, see updateTarget)
    updateTarget(tangible, 0, 0, deltaTime);
}

void SwgCuiStatusSpace::computeShipValues(SpaceHud::ObjectHandle ship, int slot, ShipValues &out)   // the arithmetic
{
    const X87::Rounder q;
    const float shieldFront = ratio(q, h().getShieldHitpointsFrontCurrent(ship), h().getShieldHitpointsFrontMaximum(ship));        // [ebp-0x34]
    const float shieldBack = ratio(q, h().getShieldHitpointsBackCurrent(ship), h().getShieldHitpointsBackMaximum(ship));           // [ebp-0x2c]
    const float armorFront = ratio(q, h().getComponentArmorHitpointsCurrent(ship, SpaceHud::kSlotArmor0), h().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor0));   // [ebp-0x24]
    const float armorBack = ratio(q, h().getComponentArmorHitpointsCurrent(ship, SpaceHud::kSlotArmor1), h().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor1));    // [ebp-0x20]
    const float chassis = ratio(q, h().getCurrentChassisHitPoints(ship), h().getMaximumChassisHitPoints(ship));                    // [ebp-0x30]

    // the targeted component: its hit point and armour ratios weighted by their maxima
    const float hitPoints = h().getComponentHitpointsCurrent(ship, slot);       // [ebp-0x38]
    const float hitPointsMaximum = h().getComponentHitpointsMaximum(ship, slot);   // [ebp-0x3c]
    const float armor = h().getComponentArmorHitpointsCurrent(ship, slot);      // [ebp-0x10]
    const float armorMaximum = h().getComponentArmorHitpointsMaximum(ship, slot);  // st0
    const double armorRatio = armorMaximum != 0.0f ? q(static_cast<double>(armor) / armorMaximum) : 0.0;          // fld [ebp-0x10]; fdiv st(1) (kept in the register)
    const double hitPointsRatio = hitPointsMaximum != 0.0f ? q(static_cast<double>(hitPoints) / hitPointsMaximum) : 0.0;   // fld [ebp-0x38]; fdiv [ebp-0x3c]
    float component = 0.0f;                                                     // [ebp-0x10] = 0
    if (armorMaximum > 0.0f || hitPointsMaximum > 0.0f)
    {
        const double sum = q(q(armorRatio * armorMaximum) + q(hitPointsRatio * hitPointsMaximum));   // fmul st(2); fmul [ebp-0x3c]; faddp
        component = static_cast<float>(q(sum / q(static_cast<double>(armorMaximum) + hitPointsMaximum)));     // fadd [ebp-0x3c]; fdivp; fstp
    }

    const float shieldAverage = static_cast<float>(q(q(clamp01(shieldBack) + clamp01(shieldFront)) * 0.5));   // fadd st(1); fmul 0.5; fstp [ebp-0x38]
    const float armorAverage = static_cast<float>(q(q(clamp01(armorBack) + clamp01(armorFront)) * 0.5));      // fstp [ebp-0x34]

    // the system: every installed component but the two armour slots, the sums kept as floats
    float sum = 0.0f;
    float sumMaximum = 0.0f;
    for (int s = 0; s < SpaceHud::kNumSlots; ++s)
    {
        if (!h().isSlotInstalled(ship, s) || s == SpaceHud::kSlotArmor0 || s == SpaceHud::kSlotArmor1)
            continue;
        sum = static_cast<float>(q(static_cast<double>(h().getComponentHitpointsCurrent(ship, s)) + sum));        // fadd [ebp-0x24]; fstp
        sumMaximum = static_cast<float>(q(static_cast<double>(h().getComponentHitpointsMaximum(ship, s)) + sumMaximum));
    }
    float system = 0.0f;                                                        // [ebp-0x2c]
    if (sumMaximum > 0.0f)
        system = static_cast<float>(q(static_cast<double>(sum) / sumMaximum));  // fdiv; fst [ebp-0x2c] (the clamp loads the stored float back)

    out.shield = SpaceHudUtil::ftol(q(static_cast<double>(shieldAverage) * 100.0));     // fmul; __ftol
    out.armor = SpaceHudUtil::ftol(q(static_cast<double>(armorAverage) * 100.0));
    out.system = SpaceHudUtil::ftol(q(clamp01(system) * 100.0));
    out.chassis = SpaceHudUtil::ftol(q(clamp01(chassis) * 100.0));
    out.component = SpaceHudUtil::ftol(q(clamp01(component) * 100.0));

    // `fcomp 0; test ah, 0x41; jp`: a number when either maximum is above zero (or unordered)
    const float frontMaximum = h().getShieldHitpointsFrontMaximum(ship);
    const float backMaximum = h().getShieldHitpointsBackMaximum(ship);
    out.hasShield = !(frontMaximum <= 0.0f) || !(backMaximum <= 0.0f);
    const float armorFrontMaximum = h().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor0);
    const float armorBackMaximum = h().getComponentArmorHitpointsMaximum(ship, SpaceHud::kSlotArmor1);
    out.hasArmor = !(armorFrontMaximum <= 0.0f) || !(armorBackMaximum <= 0.0f);
    out.hasChassis = !(h().getMaximumChassisHitPoints(ship) <= 0.0f);
}

void SwgCuiStatusSpace::updateShipValues(SpaceHud::ObjectHandle ship)
{
    SpaceHud::ObjectHandle const creature = h().getPlayerCreature();
    if (!creature)
        return;
    const int slot = h().getLookAtTargetSlot(creature);
    const bool validSlot = h().isValidTargetableSlot(ship, slot);
    ShipValues values;
    computeShipValues(ship, slot, values);

    const UIString na = h().localize("ui_shipview", "na");                     // StringId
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
            text->SetLocalText(h().localize("ship_slot_n", h().getSlotName(slot)) + percentText(values.component, " %d%%"));
        else
            SpaceHudUtil::clearText(*text);
    }
}

void SwgCuiStatusSpace::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    SpaceHud::ObjectHandle const object = m_target.isValid() ? h().findObject(m_target) : nullptr;
    SpaceHud::ObjectHandle const tangible = object ? h().asTangible(object) : nullptr;                // +0x40 -> +0x6c
    if (tangible)
    {
        updateHitPoints(tangible, deltaTimeSecs);
        SpaceHud::ObjectHandle ship = h().asShip(tangible);                     // +0x74
        if (!ship)
            ship = h().getContainingShip(tangible);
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
