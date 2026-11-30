// SwgCuiSpaceRadarSphericalBlipPane.cpp -- see SwgCuiSpaceRadarSphericalBlipPane.h.
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceRadarSphericalBlipPane.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "ClientWorld.h"
#include "ConfigClientUserInterface.h"
#include "CreatureObject.h"
#include "CuiDamageManager.h"
#include "CuiGameColorManager.h"
#include "Game.h"
#include "GroupObject.h"
#include "Graphics.h"
#include "ShaderTemplateList.h"
#include "ShipObject.h"
#include "SpaceControlMessages.h"
#include "SpaceRadarBlip.h"
#include "SwgCuiGroundRadarColors.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "Transform.h"
#include "UICanvas.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <map>
#include <vector>

namespace
{
    const unsigned int kTagWaypoint = 0x53574159u;                    // 'SWAY'
    const unsigned int kGotShipCapital = 0x20000002u;
    const unsigned int kGotShipStation = 0x20000003u;

    UICanvas *s_maskCanvas = nullptr;                                 // UIManager::GetCanvas("uicanvas_filtered_clamped:ui_radar_mask")
    const char *const kMaskCanvasName = "uicanvas_filtered_clamped:ui_radar_mask";

    // ---- the statics of the translation unit ------------------------------------------------------------------------------------------------------------------------------
    float s_searchTimer = 0.0f;                                       // the update adds the frame time, the search resets it
    typedef std::map<NetworkId, bool> GroupMemberMap;
    GroupMemberMap s_groupMembers;                                    // the members of the player's group and their ships -> is the leader
    CachedNetworkId s_groupLeader;
    CachedNetworkId s_groupId;                                        // the player's group
    std::vector<CachedNetworkId> s_searchedObjects;                   // the ids of the last search
    std::vector<Object *> s_foundObjects;                             // a function static of Render, guard
    typedef std::map<float, CachedNetworkId> DrawListMap;
    DrawListMap s_drawList;                                           // ascending by key, the last entry draws last
}

const float SwgCuiSpaceRadarSpherical::BlipPane::BlinkTimer = 3.0f;               // 0x40400000 stored
const float SwgCuiSpaceRadarSpherical::BlipPane::MaxBlinkDuration = 15.0f;
const float SwgCuiSpaceRadarSpherical::BlipPane::BlinkInterval = 0.2f;            // 0x3e4ccccd stored at +0x124
const float SwgCuiSpaceRadarSpherical::BlipPane::SearchInterval = 0.5f;           // 0x3f000000 stored at by the static initialiser

UICanvas *SwgCuiSpaceRadarSpherical::BlipPane::getMaskCanvas() { return s_maskCanvas; }
float SwgCuiSpaceRadarSpherical::BlipPane::getSearchTimer() { return s_searchTimer; }
size_t SwgCuiSpaceRadarSpherical::BlipPane::getGroupMemberCount() { return s_groupMembers.size(); }
bool SwgCuiSpaceRadarSpherical::BlipPane::findGroupMember(const NetworkId &id, bool &isLeader)
{
    const GroupMemberMap::const_iterator i = s_groupMembers.find(id);
    if (i == s_groupMembers.end())
        return false;
    isLeader = i->second;
    return true;
}
size_t SwgCuiSpaceRadarSpherical::BlipPane::getSearchedObjectCount() { return s_searchedObjects.size(); }
size_t SwgCuiSpaceRadarSpherical::BlipPane::getDrawListCount() { return s_drawList.size(); }
void SwgCuiSpaceRadarSpherical::BlipPane::clearStaticStateForTest()
{
    s_searchTimer = 0.0f;
    s_groupMembers.clear();
    s_groupLeader = NetworkId::cms_invalid;
    s_groupId = NetworkId::cms_invalid;
    s_searchedObjects.clear();
    s_foundObjects.clear();
    s_drawList.clear();
}

SwgCuiSpaceRadarSpherical::BlipPane::BlipPane(UIImage &blipImage, UIImage &blipImageCorpse, UIImage &blipImageWaypoint, UIImage &blipImageStructure, UIImage &bracket,
                                              UIImage &blipImageGroup)
: UIWidget(),
  m_blipImage(blipImage),
  m_blipImageCorpse(blipImageCorpse),
  m_blipImageWaypoint(blipImageWaypoint),
  m_blipImageStructure(blipImageStructure),
  m_blipImageGroup(blipImageGroup),
  m_blipImageTargetBracket(bracket),
  m_callback(new MessageDispatch::Callback),                                              // 0x10 bytes
  m_damagers(new DamagerMap),
  m_blinkInterval(BlinkInterval),
  m_blinkTime(0.0f),
  m_blinkEnabled(false)
{
    SetName("BlipPane");

    m_blipImage.Attach(nullptr);                                                          // vtable +0x10
    m_blipImageCorpse.Attach(nullptr);
    m_blipImageWaypoint.Attach(nullptr);
    m_blipImageStructure.Attach(nullptr);
    m_blipImageGroup.Attach(nullptr);
    m_blipImageTargetBracket.Attach(nullptr);

    m_blipImage.SetVisible(false);                                                        // vtable +0xb4
    m_blipImageCorpse.SetVisible(false);
    m_blipImageWaypoint.SetVisible(false);
    m_blipImageStructure.SetVisible(false);
    m_blipImageGroup.SetVisible(false);
    m_blipImageTargetBracket.SetVisible(false);

    s_maskCanvas = UIManager::gUIManager().GetCanvas(Unicode::narrowToWide(std::string(kMaskCanvasName)));

    m_callback->connect(*this, &BlipPane::onShipDamaged, static_cast<CuiDamageManager::Messages::ShipDamage *>(nullptr));
}

SwgCuiSpaceRadarSpherical::BlipPane::~BlipPane()
{
    // the receiver of the damage callback is found, deleted and removed first (the Callback destructor would delete it as well)
    m_callback->disconnect(*this, &BlipPane::onShipDamaged, static_cast<CuiDamageManager::Messages::ShipDamage *>(nullptr));

    m_blipImage.Detach(nullptr);                                                          // vtable +0x14
    m_blipImageCorpse.Detach(nullptr);
    m_blipImageWaypoint.Detach(nullptr);
    m_blipImageStructure.Detach(nullptr);
    m_blipImageGroup.Detach(nullptr);
    m_blipImageTargetBracket.Detach(nullptr);

    delete m_callback;                                                                    // vtable +0 (deleting)
    m_callback = nullptr;
    delete m_damagers;
    m_damagers = nullptr;
}

bool SwgCuiSpaceRadarSpherical::BlipPane::convertToWidgetSpace(const Object *ship, Vector &widgetPosition, bool abortOutOfRange, float &targetDistance) const
{
    return SpaceRadarBlip::convertToWidgetSpace(*this, ship, widgetPosition, abortOutOfRange, targetDistance);
}

void SwgCuiSpaceRadarSpherical::BlipPane::renderBlip(const Object *ship, UICanvas &canvas, const Vector &worldPos, float worldRadius, UIImage &blip, const UIColor &color,
                                                     bool allowWaypointArrow, bool isWaypoint, bool isBracket, bool isTargetGroup, bool isBlinking, bool isLargeShip) const
{
    SpaceRadarBlip::renderBlip(*this, m_blinkEnabled, ship, canvas, worldPos, worldRadius, blip, color, allowWaypointArrow, isWaypoint, isBracket, isTargetGroup, isBlinking,
                               isLargeShip);
}

void SwgCuiSpaceRadarSpherical::BlipPane::renderWorldObject(const Object *ship, UICanvas &canvas, const ClientObject &object, const NetworkId &lookAtTargetGroupId) const
{
    const unsigned int gameObjectType = static_cast<unsigned int>(object.getGameObjectType());
    const TangibleObject *const tangible = object.asTangibleObject();                              // vtable +0x6c
    const ClientWaypointObject *waypoint = nullptr;
    if (!tangible)
    {
        if (static_cast<unsigned int>(object.getObjectType()) != kTagWaypoint)
            return;
        waypoint = static_cast<const ClientWaypointObject *>(&object);
    }

    if (object.getNetworkId() == ship->getNetworkId())                                             // the ship itself is not drawn
        return;

    const X87::Rounder r;
    int type = 0;                                                                                  // [ebp-0x18]: the category of the object (2 / 3 for a group member)
    int nonTargetType = 0;                                                                         // ebx
    bool isTarget = false;                                                                         // [ebp-1]
    UIColor color(0, 0, 0, 0);                                                                     // [ebp-0xc]
    float maxRangeSquared = 0.0f;                                                                  // [ebp-0x14]
    UIImage *blip = nullptr;                                                                       // [ebp-8]
    bool isLargeShip = false;                                                                      // [ebp-0x1c]

    if (tangible)
    {
        type = static_cast<int>(SwgCuiGroundRadarColors::findTypeForObject(*tangible, false));
        nonTargetType = type;
        if (type == CuiGameColorManager::T_target || type == CuiGameColorManager::T_combatTarget)   // 11, 12
        {
            isTarget = true;
            nonTargetType = static_cast<int>(SwgCuiGroundRadarColors::findTypeForObject(*tangible, true));
        }

        if (tangible->getContainedBy() != nullptr)
            return;

        if (nonTargetType == CuiGameColorManager::T_corpse || nonTargetType == CuiGameColorManager::T_yourCorpse)       // 13, 14
            blip = &m_blipImageCorpse;                                                            // +0x108

        // the group members (and their ships) are drawn as group (2) or group leader (3)
        const GroupMemberMap::const_iterator groupMember = s_groupMembers.find(object.getNetworkId());
        if (groupMember != s_groupMembers.end())
        {
            nonTargetType = (groupMember->second ? 1 : 0) + CuiGameColorManager::T_group;
            type = nonTargetType;
        }

        color = CuiGameColorManager::getColorForType(static_cast<CuiGameColorManager::Type>(nonTargetType));
        // (range * 1.5f) squared, the product squared in the register
        const double scaled = r(static_cast<double>(Game::getSpaceRadarRange()) * 1.5);
        maxRangeSquared = static_cast<float>(r(scaled * scaled));
    }
    else if (waypoint)
    {
        maxRangeSquared = 16384.0f;                                                                // 0x46800000
        color = SwgCuiGroundRadarColors::convertColor(waypoint->getColorArgb());
    }

    if (!blip)
    {
        if (gameObjectType == kGotShipCapital || gameObjectType == kGotShipStation)
        {
            blip = &m_blipImageStructure;                                                         // +0x110
            isLargeShip = true;
        }
        else
        {
            if (lookAtTargetGroupId.isValid())
            {
                const CreatureObject *const creature = object.asCreatureObject();
                if (creature && creature->getGroup() == lookAtTargetGroupId)
                    blip = &m_blipImageGroup;                                                     // +0x114
            }
            if (!blip)
                blip = &m_blipImage;                                                              // +0x104
        }
    }

    // out of the range of this kind of object: (dz^2 + dy^2) + dx^2 with dx stored as a float
    const Vector objectPosition = object.getAppearanceSphereCenter_w();
    const Vector shipPosition = ship->getTransform_o2w().getPosition_p();
    const double dx = static_cast<float>(r(static_cast<double>(objectPosition.x) - shipPosition.x));
    const double dy = r(static_cast<double>(objectPosition.y) - shipPosition.y);
    const double dz = r(static_cast<double>(objectPosition.z) - shipPosition.z);
    const double distanceSquared = r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
    if (distanceSquared > static_cast<double>(maxRangeSquared))
        return;

    float sphereRadius = object.getAppearanceSphereRadius();
    if (nonTargetType == CuiGameColorManager::T_corpse)
        sphereRadius = static_cast<float>(r(static_cast<double>(sphereRadius) + sphereRadius));
    else if (nonTargetType == CuiGameColorManager::T_yourCorpse)
        sphereRadius = static_cast<float>(r(static_cast<double>(sphereRadius) * 3.0));

    // the target bracket (colour of the category) or the bracket of a mission critical object (the colour of a combat target)
    CreatureObject *const player = Game::getPlayerCreature();
    const bool missionCritical = player && player->isGroupMissionCriticalObject(object.getNetworkId());
    int bracketType = type;
    bool drawBracket = isTarget;
    if (!isTarget && missionCritical)
    {
        drawBracket = true;
        bracketType = CuiGameColorManager::T_combatTarget;                                        // 0xc
    }
    if (drawBracket)
        renderBlip(ship, canvas, objectPosition, sphereRadius, m_blipImageTargetBracket, CuiGameColorManager::getColorForType(static_cast<CuiGameColorManager::Type>(bracketType)), true,
                   waypoint != nullptr, true, false, false, isLargeShip);

    const bool isDamagerObject = isDamager(object.getNetworkId());
    renderBlip(ship, canvas, objectPosition, sphereRadius, *blip, color, true, waypoint != nullptr, false, blip == &m_blipImageGroup, isDamagerObject, isLargeShip);
}

void SwgCuiSpaceRadarSpherical::BlipPane::Render(UICanvas &canvas) const
{
    ShipObject *const ship = SpaceRadarServices::getPlayerContainingShip();
    if (!ship || !Game::getScene())
        return;

    // the group of the look-at target (when it is not the player's own group)
    NetworkId lookAtTargetGroupId;
    const CreatureObject *lookAtTarget = nullptr;
    if (const Object *const lookAtObject = ship->getPilotLookAtTarget().getObject())
        if (ClientObject *const lookAtClientObject = const_cast<Object *>(lookAtObject)->asClientObject())
            lookAtTarget = lookAtClientObject->asCreatureObject();

    // the members of the player's group, and their ships: true for the leader
    s_groupId = NetworkId::cms_invalid;
    s_groupLeader = NetworkId::cms_invalid;
    s_groupMembers.clear();
    CreatureObject *const player = Game::getPlayerCreature();
    if (player)
    {
        s_groupId = player->getGroup();
        if (const Object *const groupObject = s_groupId.getObject())
        {
            if (const GroupObject *const group = dynamic_cast<const GroupObject *>(groupObject))
            {
                s_groupLeader = group->getLeader();
                s_groupMembers[s_groupLeader.getNetworkId()] = true;
                s_groupMembers[CachedNetworkId(group->getShipFromMember(s_groupLeader.getNetworkId())).getNetworkId()] = true;
                const GroupObject::GroupMemberVector &members = group->getGroupMembers();
                for (GroupObject::GroupMemberVector::const_iterator m = members.begin(); m != members.end(); ++m)
                {
                    s_groupMembers[m->first] = s_groupLeader == m->first;
                    const CachedNetworkId memberShip(group->getShipFromMember(m->first));
                    if (s_groupMembers.find(memberShip.getNetworkId()) == s_groupMembers.end())
                        s_groupMembers[memberShip.getNetworkId()] = false;
                }
            }
        }
    }

    if (lookAtTarget)
    {
        lookAtTargetGroupId = lookAtTarget->getGroup().getNetworkId();
        if (lookAtTargetGroupId == s_groupId.getNetworkId())
            lookAtTargetGroupId = NetworkId::cms_invalid;
    }

    Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorStaticShader(), 0);
    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    canvas.SetOpacity(ConfigClientUserInterface::getHudOpacity());

    // the waypoints
    {
        std::vector<ClientWaypointObject *> waypoints;
        ClientWaypointObject::getActiveWaypoints(waypoints);
        for (std::vector<ClientWaypointObject *>::const_iterator it = waypoints.begin(); it != waypoints.end(); ++it)
        {
            const ClientWaypointObject *const waypoint = *it;
            if (!waypoint)
                continue;
            const UIColor color = SwgCuiGroundRadarColors::convertColor(waypoint->getColorArgb());
            renderBlip(ship, canvas, waypoint->getLocation(), 3.0f, m_blipImageWaypoint, color, true, true, false, false, false, false);     // +0x10c
        }
    }

    const X87::Rounder r;
    const Vector shipPosition = ship->getTransform_o2w().getPosition_p();
    s_drawList.clear();

    // the objects around the ship are searched again every half second (or while the last search found none)
    if (!(s_searchTimer < SearchInterval) || s_searchedObjects.empty())
    {
        s_searchTimer = 0.0f;
        s_foundObjects.clear();
        float maxRange = Game::getSpaceRadarRange();
        if (!(maxRange < 8192.0f))
            maxRange = 8192.0f;                                                                   // 0x46000000
        ClientWorld::findObjectsInRange(shipPosition, maxRange, s_foundObjects);
        s_searchedObjects.clear();
        for (std::vector<Object *>::const_iterator it = s_foundObjects.begin(); it != s_foundObjects.end(); ++it)
            if (ClientObject *const clientObject = dynamic_cast<ClientObject *>(*it))
                s_searchedObjects.push_back(CachedNetworkId(clientObject->getNetworkId()));
    }

    // the mission critical objects of the player sort last (FLT_MIN is above every negated distance); only the first one of a key is kept
    if (player)
    {
        const std::set<CreatureObject::NetworkIdPair> &critical = player->getMissionCriticalObjects();
        for (std::set<CreatureObject::NetworkIdPair>::const_iterator it = critical.begin(); it != critical.end(); ++it)
            s_drawList.insert(std::make_pair(FLT_MIN, CachedNetworkId(it->second)));              // FLT_MIN is 0x00800000
    }

    // the searched objects sorted by their negated squared distance; capital ships and stations go to the very front (drawn first)
    for (std::vector<CachedNetworkId>::const_iterator it = s_searchedObjects.begin(); it != s_searchedObjects.end(); ++it)
    {
        Object *const found = it->getObject();
        ClientObject *const clientObject = found ? found->asClientObject() : nullptr;             // vtable +0x40
        if (!clientObject || !clientObject->isActive() || !clientObject->getAppearance())         // the appearance is +0x28
            continue;
        if (static_cast<unsigned int>(clientObject->getObjectType()) == kTagWaypoint)
            continue;

        // -((dz^2 + dy^2) + dx^2) of (ship - object), dx stored as a float
        const Vector objectPosition = clientObject->getTransform_o2w().getPosition_p();
        const double dx = static_cast<float>(r(static_cast<double>(shipPosition.x) - objectPosition.x));
        const double dy = r(static_cast<double>(shipPosition.y) - objectPosition.y);
        const double dz = r(static_cast<double>(shipPosition.z) - objectPosition.z);
        float key = static_cast<float>(-r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)));
        const int gameObjectType = clientObject->getGameObjectType();
        if (gameObjectType == static_cast<int>(kGotShipCapital) || gameObjectType == static_cast<int>(kGotShipStation))
            key = -FLT_MAX;                                                                       // 0xff7fffff
        s_drawList.insert(std::make_pair(key, *it));
    }

    for (DrawListMap::const_iterator it = s_drawList.begin(); it != s_drawList.end(); ++it)
    {
        Object *const found = it->second.getObject();
        ClientObject *const clientObject = found ? found->asClientObject() : nullptr;
        if (clientObject && clientObject->isActive() && clientObject->getAppearance())
            renderWorldObject(ship, canvas, *clientObject, lookAtTargetGroupId);
    }
}

void SwgCuiSpaceRadarSpherical::BlipPane::onShipDamaged(const ShipDamageMessage &message)
{
    damagerAdd(message.attacker);                                                                 // the attacker of the message
}

void SwgCuiSpaceRadarSpherical::BlipPane::damagerAdd(const NetworkId &attacker)
{
    DamagerMap::iterator found = m_damagers->find(attacker);
    if (found == m_damagers->end())
    {
        (*m_damagers)[attacker] = BlinkTimer;
        return;
    }
    float time = found->second + BlinkTimer;
    if (time < 0.0f)
        time = 0.0f;
    else if (MaxBlinkDuration < time)
        time = MaxBlinkDuration;
    found->second = time;
}

void SwgCuiSpaceRadarSpherical::BlipPane::update(float deltaSeconds)
{
    for (DamagerMap::iterator i = m_damagers->begin(); i != m_damagers->end();)
    {
        i->second -= deltaSeconds;
        if (0.0f <= i->second)
            ++i;
        else
            m_damagers->erase(i++);
    }

    m_blinkTime += deltaSeconds;
    if (m_blinkInterval <= m_blinkTime)
    {
        m_blinkTime = 0.0f;
        m_blinkEnabled = !m_blinkEnabled;
    }

    const X87::Rounder r;
    s_searchTimer = static_cast<float>(r(static_cast<double>(s_searchTimer) + deltaSeconds));
}

bool SwgCuiSpaceRadarSpherical::BlipPane::isDamager(const NetworkId &id) const
{
    return m_damagers->find(id) != m_damagers->end();
}
