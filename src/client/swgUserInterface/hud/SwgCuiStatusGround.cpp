// SwgCuiStatusGround.cpp -- see SwgCuiStatusGround.h.
#include "SwgCuiStatusGround.h"

#include "ByteStream.h"
#include "CuiWorkspaceIcon.h"
#include "Fatal.h"
#include "MiscServerClientMessages.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    // the three status panels' attribute bars: the page names of the CodeData
    const char *const kBarPages[3] = { "pageH", "pageA", "pageM" };          // health, action, mind (setAttributes(0, 3, 6))

    std::vector<SwgCuiStatusGround *> s_instances;                    // the registry that onMfdStatusUpdate walks

    // the colour of the value text per attribute: health red, action green, mind blue, the rest white
    const UIColor s_attributeColors[SwgCuiHudServices::kNumAttributes] = {
        UIColor(255, 0, 0, 255), UIColor(255, 255, 255, 255), UIColor(255, 255, 255, 255), UIColor(0, 255, 0, 255), UIColor(255, 255, 255, 255),
        UIColor(255, 255, 255, 255), UIColor(0, 0, 255, 255), UIColor(255, 255, 255, 255), UIColor(255, 255, 255, 255) };
    const UIColor s_defaultBarColor(255, 123, 5, 255);

    UIString toUi(const char *s) { return UIUnicode::narrowToWide(s); }

    bool isActive(const CuiMediator *m) { return m && m->isActive(); }

    SwgCuiHudServices::Services &svc() { return SwgCuiHudServices::services(); }

    bool getTarget(const NetworkId &id, SwgCuiHudServices::TargetInfo &out)
    {
        if (!(id != NetworkId::cms_invalid))
            return false;
        if (!svc().describeTarget)
        {
            SwgCuiHudServices::unimplemented("SwgCuiStatusGround: CachedNetworkId::getObject / the target getters: describeTarget is not installed");
            return false;
        }
        return svc().describeTarget(id, out) && out.exists;
    }
}

const UIColor &SwgCuiStatusGround::getAttributeColor(int attribute)
{
    return attribute >= 0 && attribute < SwgCuiHudServices::kNumAttributes ? s_attributeColors[attribute] : s_defaultBarColor;
}

const UIColor &SwgCuiStatusGround::getDefaultBarColor() { return s_defaultBarColor; }
size_t SwgCuiStatusGround::getInstanceCount() { return s_instances.size(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiStatusGround::SwgCuiStatusGround(UIPage &page)
: SwgCuiMfdStatus("SwgCuiStatusGround", page),
  m_forceBar(nullptr),
  m_volumeStates(nullptr),
  m_sampleStateIcon(nullptr),
  m_nameText(nullptr),
  m_postureIcon(nullptr),
  m_showBars(true),
  m_showStates(true),
  m_showPosture(true),
  m_namePrefix(),
  m_lastNameUpdate(0.0f),
  m_showDistance(false),
  m_difficultyIcon(nullptr),
  m_lastName(),
  m_lastMfdStatus(nullptr),
  m_tefIcon(nullptr),
  m_drivingIcon(nullptr)
{
    m_bars[0] = m_bars[1] = m_bars[2] = nullptr;
    m_attributes[0] = m_attributes[1] = m_attributes[2] = 0;

    getCodeDataObject(TUIWidget, m_volumeStates, "volumeStates", true);             // the original looks it up as type 0x27 (UIVolumePage)
    getCodeDataObject(TUIImage, m_postureIcon, "iconPosture", true);
    getCodeDataObject(TUIImage, m_difficultyIcon, "iconDifficulty", true);
    if (m_volumeStates)
    {
        getCodeDataObject(TUIImage, m_sampleStateIcon, "sampleStateIcon", false);
        if (m_sampleStateIcon)
            m_sampleStateIcon->SetVisible(false);
    }
    getCodeDataObject(TUIText, m_nameText, "textName", true);
    if (m_nameText)
    {
        m_nameText->SetPreLocalized(true);
        m_nameText->SetLocalText(UIString());
    }

    for (int i = 0; i < 3; ++i)                                                     // the pages pageH / pageM / pageA (type 0x19) and a status bar mediator on each
    {
        UIPage *barPage = nullptr;
        getCodeDataObject(TUIPage, barPage, kBarPages[i], false);
        if (barPage)
        {
            m_bars[i] = new SwgCuiMfdStatusBar(*barPage, false);
            m_bars[i]->fetch();
            m_bars[i]->activate();
        }
    }
    UIPage *forcePage = nullptr;
    getCodeDataObject(TUIPage, forcePage, "pageF", true);
    if (forcePage)
    {
        m_forceBar = new SwgCuiMfdStatusBar(*forcePage, false);
        m_forceBar->fetch();
        m_forceBar->activate();
    }

    setAttributes(0, 3, 6);

    // the icon the workspace shows while the panel is iconified (named "ChatIcon" in the original, a copy of the chat window's code)
    CuiWorkspaceIcon *const icon = new CuiWorkspaceIcon(this);
    icon->SetName("ChatIcon");
    icon->SetSize(UISize(32, 32));
    icon->SetColor(UIColor(0, 0, 0, 0x32), false);                                  // the packed colour 0x32000000
    icon->SetLocation(0, 256, false);
    setIcon(icon, icon);

    s_instances.push_back(this);                                                    // the registry insert
    // vtable +0xf0 (slot 60, Clear) of the volume page (type 0x27): UIVolumePage::Clear (vtable; UIPage's own slot is), reached through
    // the virtual call below: the sample icons of the page
    // ("vs" of ui_ground_hud.inc holds seven Image children: cover, combat, peace ...) are removed, only the icons of the real states are added later.  Link() here
    // (the earlier reading) left every sample icon on screen as if all states were active.
    if (UIPage *const states = dynamic_cast<UIPage *>(m_volumeStates))
        states->Clear();
}

SwgCuiStatusGround::~SwgCuiStatusGround()
{
    for (int i = 0; i < 3; ++i)
    {
        if (m_bars[i])
        {
            m_bars[i]->release();
            m_bars[i] = nullptr;
        }
    }
    if (m_forceBar)
    {
        m_forceBar->release();
        m_forceBar = nullptr;
    }
    m_volumeStates = nullptr;
    m_postureIcon = nullptr;
    delete m_lastMfdStatus;                                                         // +0xf4, through its deleting destructor
    m_lastMfdStatus = nullptr;
    for (std::vector<SwgCuiStatusGround *>::iterator it = s_instances.begin(); it != s_instances.end();)
    {
        if (*it == this)
            it = s_instances.erase(it);
        else
            ++it;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusGround::performActivate()
{
    // the original subscribes updatePostureIcon's callback to CreatureObject::Messages::VisualPostureChanged, then refreshes the icon
    updatePostureIcon();
    setIsUpdating(true);
}

void SwgCuiStatusGround::performDeactivate()
{
    // the original removes the VisualPostureChanged callback again (walks the callback vector for the entry of this panel)
}

void SwgCuiStatusGround::onVisualPostureChanged(const NetworkId &id)
{
    if (m_target == id)
        updatePostureIcon();
}

void SwgCuiStatusGround::onMfdStatusUpdate(const ClientMfdStatusUpdateMessage &message)
{
    // the registry is keyed by the panels' target ids; a panel whose target is the message's source gets the message (vtable +0x50, slot 20)
    const NetworkId source(message.getSourceId());
    const std::vector<SwgCuiStatusGround *> copy = s_instances;
    for (size_t i = 0; i < copy.size(); ++i)
        if (copy[i]->m_target == source)
            copy[i]->handleMfdStatusUpdate(message);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusGround::setAttributes(int first, int second, int third)
{
    m_attributes[0] = first;
    m_attributes[1] = second;
    m_attributes[2] = third;
    updateBarColors();
}

void SwgCuiStatusGround::updateBarColors()
{
    SwgCuiHudServices::TargetInfo target;
    if (!getTarget(m_target, target))
        return;
    for (int i = 0; i < 3; ++i)
    {
        if (!m_bars[i])
            continue;
        m_bars[i]->setValueColor(target.objectType == SwgCuiHudServices::kCreatureObjectType ? getAttributeColor(m_attributes[i]) : getDefaultBarColor());
    }
}

void SwgCuiStatusGround::setShow(bool bars, bool states, bool posture)
{
    m_showBars = bars;
    m_showStates = states;
    m_showPosture = posture;
}

void SwgCuiStatusGround::setShowDistance(bool b)
{
    m_showDistance = b;
    m_lastNameUpdate = 0.0f;
}

void SwgCuiStatusGround::setNamePrefix(const UIString &prefix)
{
    m_namePrefix = prefix;
    SwgCuiHudServices::TargetInfo target;
    if (getTarget(m_target, target))
        setNameText(target.name);
}

void SwgCuiStatusGround::setLastName(const UIString &name)
{
    m_lastName = name;
}

void SwgCuiStatusGround::setNameText(const UIString &name)
{
    if (!m_nameText)
        return;
    const UIString text = m_namePrefix + name;
    if (text != m_nameText->GetLocalText())
        m_nameText->SetLocalText(text);
    m_lastNameUpdate = svc().getElapsedTime ? svc().getElapsedTime() : 0.0f;
}

void SwgCuiStatusGround::updateName(const SwgCuiHudServices::TargetInfo &target)
{
    if (!svc().getPlayerId || !(svc().getPlayerId() != NetworkId::cms_invalid))
        return;
    if (!m_showDistance)
        setNameText(target.name);
    else
    {
        char distance[64];
        std::snprintf(distance, sizeof(distance), "\\#ffffff(%.0fm)\\#.", static_cast<double>(target.distanceToPlayer));
        setNameText(target.name + toUi(distance));
    }
    if (target.name != m_lastName)
        m_lastName = target.name;                                                   // +0xe8
}

void SwgCuiStatusGround::updateDirectionArrow(const SwgCuiHudServices::TargetInfo &target)
{
    if (!m_directionArrow || !target.hasPosition)
        return;
    rotateDirectionArrow(target.x, target.z, target.playerX, target.playerZ, target.playerForwardX, target.playerForwardZ);
}

void SwgCuiStatusGround::rotateDirectionArrow(float targetX, float targetZ, float viewerX, float viewerZ, float forwardX, float forwardZ)
{
    // the viewer (Game::getCamera) is the camera object: the arrow turns by the angle between the direction to the target and the camera's forward
    // vector, in turns (divided by 2 pi) minus a quarter; the x87 computation runs in extended precision, here in double
    const double pi = 3.1415927410125732;
    const double toTarget = std::atan2(static_cast<double>(targetX) - static_cast<double>(viewerX), static_cast<double>(targetZ) - static_cast<double>(viewerZ));
    const double forward = std::atan2(static_cast<double>(forwardX), static_cast<double>(forwardZ));
    const double twoPi = pi + pi;
    m_directionArrow->SetRotation(static_cast<float>((toTarget - forward) / twoPi - 0.25));       // widget +0x4c
}

// slot 20: see the header.  The message is kept (+0xf4: packed and read back into the held copy, as the original does) so that can replay it every frame
// while the object does not resolve.
void SwgCuiStatusGround::handleMfdStatusUpdate(const ClientMfdStatusUpdateMessage &message)
{
    {
        const Archive::ByteStream packed = message.pack();                          // vtable +8
        Archive::ReadIterator ri = packed.begin();
        if (!m_lastMfdStatus)
            m_lastMfdStatus = new ClientMfdStatusUpdateMessage(ri);
        else
            m_lastMfdStatus->unpack(ri);                                            // vtable +0xc
    }
    const ClientMfdStatusUpdateMessage &held = *m_lastMfdStatus;

    const std::string sceneId = svc().getSceneId ? svc().getSceneId() : std::string();
    if (held.getSceneName() == sceneId)
    {
        const NetworkVector &location = held.getWorldCoordinates();                 // the Vector gives
        float viewerX = 0.0f, viewerZ = 0.0f, forwardX = 0.0f, forwardZ = 1.0f;
        if (m_directionArrow && svc().getViewerFrame && svc().getViewerFrame(viewerX, viewerZ, forwardX, forwardZ))
            rotateDirectionArrow(location.x, location.z, viewerX, viewerZ, forwardX, forwardZ);        // slot 22
        if (m_showDistance)                                                         // +0xe0
        {
            float px = 0.0f, py = 0.0f, pz = 0.0f;
            if (svc().getPlayerPosition && svc().getPlayerPosition(px, py, pz))      // Game::getPlayer
            {
                // the distance (coordinates - player, summed as (dz*dz + dy*dy) + dx*dx, then fsqrt) is computed under the game's 24 bit precision control: every step rounds to float
                const float dx = location.x - px;
                const float dy = location.y - py;
                const float dz = location.z - pz;
                const float distance = std::sqrt((dz * dz + dy * dy) + dx * dx);
                char buffer[128];
                std::snprintf(buffer, sizeof(buffer), "\\#ffffff  (%.0fm)\\#.", static_cast<double>(distance));      // format (fstp qword)
                setNameText(m_lastName + toUi(buffer));                             // virtual slot 16 with the last name (+0xe8) + the text
            }
        }
        if (m_directionArrow)
            m_directionArrow->SetVisible(true);                                     // vtable +0xb4(1)
    }
    else
    {
        // another scene: "<last name> (<planet name>)"; the planet name is StringId("planet_n", scene).localize
        const UIString planet = svc().getPlanetName ? svc().getPlanetName(held.getSceneName()) : toUi(held.getSceneName().c_str());
        setNameText(m_lastName + toUi(" (") + planet + toUi(")"));                  // slot 16
        if (m_directionArrow)
            m_directionArrow->SetVisible(false);                                    // vtable +0xb4(0)
    }
    if (m_directionArrow)
        m_directionArrow->SetColor(UIColor(0x60, 0x60, 0x60, 0xff), false);         // written by the static initialiser
}

void SwgCuiStatusGround::updateDirection(const SwgCuiHudServices::TargetInfo &target)
{
    if (!m_directionArrow)
        return;
    updateDirectionArrow(target);
    if (target.hasDifficultyColor)
        m_directionArrow->SetColor(target.difficultyColor, false);                  // the object's con colour
}

void SwgCuiStatusGround::updatePostureIcon()
{
    SwgCuiHudServices::TargetInfo target;
    if (!m_postureIcon || !getTarget(m_target, target) || target.objectType != SwgCuiHudServices::kCreatureObjectType)
        return;
    if (svc().postureIconPath && svc().setIconStyle)
        svc().setIconStyle(*m_postureIcon, svc().postureIconPath(target.posture));
    else
        SwgCuiHudServices::unimplemented("SwgCuiStatusGround::updatePostureIcon: UIManager image style lookup / posture icon prefix");
    if (svc().postureTooltip)
        m_postureIcon->SetLocalTooltip(svc().postureTooltip(target.posture));
}

void SwgCuiStatusGround::setTargetId(const NetworkId &id)
{
    if (m_target == id)
    {
        updateBarColors();
        updatePostureIcon();
        return;
    }
    m_target = id;                                                                  // the registry entry for the old id leaves, the new one joins
    SwgCuiHudServices::TargetInfo target;
    const bool found = getTarget(m_target, target);
    update(1000.0f);                                                                // push 0x447a0000; call [vtable + 0x10] (slot 4, update): the bars snap to the new values
    if (found)
        updateName(target);                                                         // slot 18
    else
        setNameText(UIString());
    updateBarColors();
    updatePostureIcon();
}

void SwgCuiStatusGround::setTarget(const NetworkId &id)
{
    setTargetId(id);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiStatusGround::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    SwgCuiHudServices::TargetInfo target;
    bool haveTarget = getTarget(m_target, target);
    bool haveTangible = false;
    bool haveCreature = false;
    bool arrowDrawn = false;
    const float now = svc().getElapsedTime ? svc().getElapsedTime() : 0.0f;

    if (haveTarget)
    {
        if (m_lastMfdStatus)                                                        // the object resolved, the server's last status update is stale
        {
            delete m_lastMfdStatus;
            m_lastMfdStatus = nullptr;
        }
        if (m_directionArrow)
            m_directionArrow->SetVisible(true);
        haveCreature = target.objectType == SwgCuiHudServices::kCreatureObjectType;
        haveTangible = !haveCreature && target.isTangible;
        if (haveCreature || haveTangible)
        {
            if (m_nameText)
            {
                const float interval = m_showDistance ? 0.5f : 5.0f;
                if (interval + m_lastNameUpdate < now)
                {
                    updateName(target);                                             // slot 18
                    m_lastNameUpdate = now;
                }
            }
            updateDirection(target);                                                // slot 23
            arrowDrawn = true;
        }
    }
    if (m_directionArrow && !arrowDrawn && !m_lastMfdStatus)
        m_directionArrow->SetVisible(false);

    if (!haveCreature)
    {
        if (haveTangible)
        {
            if (m_difficultyIcon)
                m_difficultyIcon->SetVisible(false);
            updateNonCreature(target, deltaTimeSecs);
            return;
        }
        if (m_lastMfdStatus)
        {
            handleMfdStatusUpdate(*m_lastMfdStatus);                                // vtable +0x50: the held update is replayed every frame
            return;
        }
        if (m_difficultyIcon)
            m_difficultyIcon->SetVisible(false);
        for (int i = 0; i < 3; ++i)
            if (m_bars[i])
                m_bars[i]->deactivate();
        if (m_postureIcon)
            m_postureIcon->SetVisible(false);
        if (m_volumeStates)
            m_volumeStates->SetVisible(false);
        if (m_forceBar)
            m_forceBar->deactivate();
        return;
    }

    if (target.isVehicle)                                                           // GameObjectTypes::isTypeOf(type, 0x10000)
    {
        updateNonCreature(target, deltaTimeSecs);
        if (m_difficultyIcon)
            m_difficultyIcon->SetVisible(false);
        return;
    }
    updateCreature(target, deltaTimeSecs);
}

void SwgCuiStatusGround::packContainer()
{
    if (m_bars[0])
        if (UIBaseObject *const parent = m_bars[0]->getPage().GetParent())
            if (UIPage *const container = dynamic_cast<UIPage *>(parent))
                container->SetPackDirty(true);
}

void SwgCuiStatusGround::updateNonCreature(const SwgCuiHudServices::TargetInfo &target, float deltaTime)
{
    // a ship or any other tangible: its hit points are one bar.  (The original asks vtable +0x78 for the ShipObject chassis values and falls back to the
    // tangible's hit point getters; the host supplies hitPoints / maxHitPoints either way.)
    updateSingleBar(target.hitPoints, target.maxHitPoints, deltaTime);
}

void SwgCuiStatusGround::updateSingleBar(int current, int max, float deltaTime)
{
    bool changed = false;
    if (m_postureIcon)
        m_postureIcon->SetVisible(false);
    if (m_volumeStates)
        m_volumeStates->SetVisible(false);
    SwgCuiMfdStatusBar *const first = m_bars[0];
    if (first)
    {
        if (!m_showBars)
            first->deactivate();
        else
        {
            changed = !first->isActive();
            if (changed)
                first->activate();
            first->setValue(max, max, max, current, deltaTime, 0);                  // the original passes (bar, max, (float)max, (float)max, current, dt, 0)
        }
    }
    for (int i = 1; i < 3; ++i)
    {
        if (m_bars[i] && m_bars[i]->isActive())
        {
            changed = true;
            m_bars[i]->deactivate();
        }
    }
    if (m_forceBar && m_forceBar->isActive())
        m_forceBar->deactivate();
    else if (!changed)
        return;
    packContainer();
}

UIWidget *SwgCuiStatusGround::findStateIcon(const std::string &stateKey) const
{
    return m_volumeStates ? dynamic_cast<UIWidget *>(m_volumeStates->GetChild(stateKey.c_str())) : nullptr;
}

bool SwgCuiStatusGround::updateStateIcon(const std::string &key, bool active, UIWidget *&previous)
{
    UIWidget *const existing = findStateIcon(key);                                  // vtable +0x4c GetChild(name)
    if (!active)
    {
        if (existing)
        {
            m_volumeStates->RemoveChild(existing);                                  // vtable +0x44
            m_stateIcons.erase(key);
            return true;
        }
        return false;
    }
    if (existing)
    {
        previous = existing;
        return false;
    }
    if (!m_sampleStateIcon)
        return false;
    UIWidget *const icon = dynamic_cast<UIWidget *>(m_sampleStateIcon->Clone());   // vtable +0x6c
    if (!icon)
        return false;
    icon->SetName(key);
    if (svc().stateIconPath && svc().setIconStyle)
        svc().setIconStyle(*icon, svc().stateIconPath(key));
    else
        SwgCuiHudServices::unimplemented("SwgCuiStatusGround::updateStateIcon: UIManager image style lookup / state icon prefix");
    UIPage *const container = dynamic_cast<UIPage *>(m_volumeStates);              // a UIVolumePage in the retail pages (derived from UIPage)
    if (!container)
        return false;
    if (!previous)
        container->InsertChildBefore(icon, nullptr);                                // vtable +0xe4
    else
        container->InsertChildAfter(icon, previous);                                // vtable +0xe8
    icon->Link();                                                                   // vtable +0x68
    icon->SetVisible(true);                                                         // vtable +0xb4(1)
    icon->SetEnabled(false);
    icon->SetEnabled(true);
    // the original also tints the icon with the "Color" property of its image style when the style was found; the style lookup is the
    // host's (setIconStyle), so the tint is applied there
    if (svc().stateText)
    {
        UIString tooltip = svc().stateText(key, false);
        tooltip.push_back(static_cast<UIChar>('\n'));
        tooltip += svc().stateText(key, true);
        icon->SetLocalTooltip(tooltip);
    }
    m_stateIcons[key] = icon;
    previous = icon;
    return true;
}

void SwgCuiStatusGround::updateCreature(const SwgCuiHudServices::TargetInfo &creature, float deltaTime)
{
    if (m_postureIcon)
        m_postureIcon->SetVisible(m_showPosture);

    const bool isPlayerCreature = creature.isPlayerControlled && creature.isThePlayer;
    int overallMax = 0;
    for (int i = 0; i < 3; ++i)
    {
        const int v = creature.maxAttributes[m_attributes[i]];
        if (v > overallMax)
            overallMax = v;
    }

    bool changed = false;
    for (int i = 0; i < 3; ++i)
    {
        SwgCuiMfdStatusBar *const bar = m_bars[i];
        if (!bar)
            continue;
        const int attribute = m_attributes[i];
        if (!m_showBars)
        {
            if (bar->isActive())
            {
                changed = true;
                bar->deactivate();
            }
        }
        else
        {
            if (!bar->isActive())
            {
                changed = true;
                bar->activate();
            }
            bar->setAttributeIndex(attribute);
            bar->setShowName(isPlayerCreature);
            bar->setValue(overallMax, creature.maxAttributes[attribute], creature.maxAttributes[attribute] - creature.wounds[attribute], creature.attributes[attribute], deltaTime, 0);
        }
    }

    if (m_forceBar)
    {
        if (isPlayerCreature && creature.hasPlayerObject && creature.maxForcePower > 0)
        {
            if (!m_forceBar->isActive())
            {
                changed = true;
                m_forceBar->activate();
            }
            m_forceBar->setValue(creature.maxForcePower, creature.maxForcePower, creature.maxForcePower, creature.forcePower, deltaTime, 0);
        }
        else if (m_forceBar->isActive())
        {
            changed = true;
            m_forceBar->deactivate();
        }
    }
    if (changed)
        packContainer();

    if (m_volumeStates)
    {
        m_volumeStates->SetVisible(m_showStates);
        if (m_showStates)
        {
            static const int kExcludedStates[3] = { 7, 8, 9 };
            bool layoutChanged = false;
            UIWidget *previous = nullptr;
            for (int state = 0; state < SwgCuiHudServices::kNumStates; ++state)
            {
                if (state == kExcludedStates[0] || state == kExcludedStates[1] || state == kExcludedStates[2])
                    continue;
                std::string key = svc().stateKey ? svc().stateKey(state) : std::string();
                if (key.empty())
                    continue;
                const bool has = creature.activeStates.count(state) != 0;
                if (!has)
                {
                    if (state == 0x1b)
                    {
                        const std::string driving = "driving";
                        UIWidget *unusedPrevious = nullptr;
                        if (updateStateIcon(driving, false, unusedPrevious))
                            layoutChanged = true;
                    }
                }
                else if (state == 0x1b && creature.onVehicle)
                    key = "driving";
                if (updateStateIcon(key, has, previous))
                    layoutChanged = true;
            }
            // the extra icons: the sneaking posture (posture 3) and the "tef" flag (pvp flag bit 3)
            const std::string postureIcon = svc().postureKey ? svc().postureKey(3) : std::string();
            if (!postureIcon.empty() && updateStateIcon(postureIcon, creature.posture == 3, previous))
                layoutChanged = true;
            if (updateStateIcon("tef", ((creature.pvpFlags >> 3) & 1) != 0, previous))
                layoutChanged = true;
            if (layoutChanged)
                m_volumeStates->Link();                                             // vtable +0x68
        }
    }

    if (m_difficultyIcon)
    {
        if (creature.isPlayerControlled)
            m_difficultyIcon->SetVisible(false);
        else
        {
            m_difficultyIcon->SetVisible(true);
            if (creature.hasDifficultyColor)
                m_difficultyIcon->SetColor(creature.difficultyColor, false);        // 0xbd..:(creature, &color, 0)
        }
    }
}
