// SwgCuiSpaceRadarSpherical2BlipPane.cpp -- see SwgCuiSpaceRadarSpherical2BlipPane.h.
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceRadarSpherical2BlipPane.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "ClientWorld.h"
#include "CreatureObject.h"
#include "CuiDamageManager.h"
#include "CuiGameColorManager.h"
#include "Game.h"
#include "GameObjectTypes.h"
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

#include <cmath>
#include <map>
#include <vector>

namespace
{
    // the tags of the object templates (SharedBuildingObjectTemplate, SharedWaypointObjectTemplate)
    const unsigned int kTagBuilding = 0x53424f54u;                    // 'SBOT'
    const unsigned int kTagWaypoint = 0x53574159u;                    // 'SWAY'

    const unsigned int kGotMiscFurniture = 0x200b;
    const unsigned int kGotBuildingBase = 0x200;                      // GameObjectTypes::isTypeOf(got, 0x200)
    const unsigned int kGotCreatureDroidProbe = 0x403;                // 1027
    const unsigned int kGotShipCapital = 0x20000002u;
    const unsigned int kGotShipStation = 0x20000003u;
    const unsigned int kGotShipMiningAsteroidStatic = 0x20000005u;

    UICanvas *s_maskCanvas = nullptr;                                 // UIManager::GetCanvas("uicanvas_filtered_clamped:ui_radar_mask")
    const char *const kMaskCanvasName = "uicanvas_filtered_clamped:ui_radar_mask";

    // the objects of a search and their sort keys: statics of Render
    std::vector<Object *> s_foundObjects;
}

const float SwgCuiSpaceRadarSpherical2::BlipPane::BlinkTimer = 3.0f;               // 0x40400000 stored
const float SwgCuiSpaceRadarSpherical2::BlipPane::MaxBlinkDuration = 15.0f;
const float SwgCuiSpaceRadarSpherical2::BlipPane::BlinkInterval = 0.2f;            // 0x3e4ccccd stored at +0x124

UICanvas *SwgCuiSpaceRadarSpherical2::BlipPane::getMaskCanvas() { return s_maskCanvas; }

SwgCuiSpaceRadarSpherical2::BlipPane::BlipPane(UIImage &blipImage, UIImage &blipImageCorpse, UIImage &blipImageWaypoint, UIImage &blipImageStructure, UIImage &bracket,
                                               UIImage &blipImageGroup)
: UIWidget(),
  m_blipImage(blipImage),
  m_blipImageCorpse(blipImageCorpse),
  m_blipImageWaypoint(blipImageWaypoint),
  m_blipImageStructure(blipImageStructure),
  m_blipImageGroup(blipImageGroup),
  m_blipImageTargetBracket(bracket),
  m_callback(new MessageDispatch::Callback),                                              // 0x10 bytes
  m_damagers(new DamagerMap),                                                             // 0xc byte map header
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

SwgCuiSpaceRadarSpherical2::BlipPane::~BlipPane()
{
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

bool SwgCuiSpaceRadarSpherical2::BlipPane::convertToWidgetSpace(const Object *ship, Vector &widgetPosition, bool abortOutOfRange, float &targetDistance) const
{
    return SpaceRadarBlip::convertToWidgetSpace(*this, ship, widgetPosition, abortOutOfRange, targetDistance);
}

void SwgCuiSpaceRadarSpherical2::BlipPane::renderBlip(const Object *ship, UICanvas &canvas, const Vector &worldPos, float worldRadius, UIImage &blip, const UIColor &color,
                                                      bool allowWaypointArrow, bool isWaypoint, bool isBracket, bool isTargetGroup, bool isBlinking, bool isLargeShip) const
{
    SpaceRadarBlip::renderBlip(*this, m_blinkEnabled, ship, canvas, worldPos, worldRadius, blip, color, allowWaypointArrow, isWaypoint, isBracket, isTargetGroup, isBlinking,
                               isLargeShip);
}

void SwgCuiSpaceRadarSpherical2::BlipPane::renderWorldObject(const Object *ship, UICanvas &canvas, const ClientObject &object, const NetworkId &lookAtTargetGroupId) const
{
    const unsigned int gameObjectType = static_cast<unsigned int>(object.getGameObjectType());
    if (gameObjectType == kGotMiscFurniture)
        return;
    if (GameObjectTypes::isTypeOf(gameObjectType, kGotBuildingBase))
        return;
    const unsigned int objectType = static_cast<unsigned int>(object.getObjectType());
    if (objectType == kTagBuilding)
        return;

    const TangibleObject *const tangible = object.asTangibleObject();  // vtable +0x6c
    const ClientWaypointObject *waypoint = nullptr;
    if (!tangible)
    {
        if (objectType != kTagWaypoint)
            return;
        waypoint = static_cast<const ClientWaypointObject *>(&object);
    }

    if (object.getNetworkId() == ship->getNetworkId())                                             // the ship itself is not drawn
        return;

    const X87::Rounder r;
    CuiGameColorManager::Type type = CuiGameColorManager::T_default;                               // fVar16
    CuiGameColorManager::Type nonTargetType = CuiGameColorManager::T_default;                      // fVar15
    UIColor color(0, 0, 0, 0);                                                                     // local_14
    float maxRangeSquared = 0.0f;                                                                  // local_8
    UIImage *blip = nullptr;                                                                       // local_10
    const CreatureObject *rider = nullptr;                                                         // local_24
    bool isLargeShip = false;                                                                      // the low byte of local_20

    if (!tangible)
    {
        if (waypoint)
        {
            maxRangeSquared = 16384.0f;                                                            // 0x46800000
            color = SwgCuiGroundRadarColors::convertColor(waypoint->getColorArgb());
        }
    }
    else
    {
        type = SwgCuiGroundRadarColors::findTypeForObject(*tangible, false);
        nonTargetType = type;
        if (type == CuiGameColorManager::T_target || type == CuiGameColorManager::T_combatTarget)   // 11, 12
            nonTargetType = SwgCuiGroundRadarColors::findTypeForObject(*tangible, true);

        if (tangible->getContainedBy() != nullptr)
            return;

        if (type != CuiGameColorManager::T_target && type != CuiGameColorManager::T_corpse && type != CuiGameColorManager::T_yourCorpse &&
            type != CuiGameColorManager::T_group && type != CuiGameColorManager::T_groupLeader && type != CuiGameColorManager::T_combatTarget &&
            gameObjectType != kGotCreatureDroidProbe)
        {
            if (tangible->hasCondition(TangibleObject::C_invulnerable))                           // (condition >> 8) & 1
                return;
            if (!tangible->isTargettable())                                                       // vtable +0x84
                return;
        }

        if (nonTargetType == CuiGameColorManager::T_corpse || nonTargetType == CuiGameColorManager::T_yourCorpse)       // 13, 14
            blip = &m_blipImageCorpse;                                                            // +0x108
        color = CuiGameColorManager::getColorForType(nonTargetType);

        const float nonTargetRange = CuiGameColorManager::getRangeModForType(nonTargetType);
        const float typeRange = CuiGameColorManager::getRangeModForType(type);
        float rangeMod = nonTargetRange <= typeRange ? typeRange : nonTargetRange;
        if (gameObjectType == kGotCreatureDroidProbe)
            rangeMod = 1000.0f;

        if (const CreatureObject *const creature = tangible->asCreatureObject())     // vtable +0x5c
        {
            rider = creature->getRider();
            if (rider)
            {
                const CuiGameColorManager::Type riderType = SwgCuiGroundRadarColors::findTypeForObject(*rider, false);
                const float riderRangeMod = CuiGameColorManager::getRangeModForType(riderType);
                rangeMod = rangeMod <= riderRangeMod ? riderRangeMod : rangeMod;
            }
        }
        // (range * rangeMod * 1.5f) squared, the product squared in the register
        const double scaled = r(r(static_cast<double>(Game::getSpaceRadarRange()) * rangeMod) * 1.5);
        maxRangeSquared = static_cast<float>(r(scaled * scaled));
    }

    if (!blip)
    {
        if (gameObjectType == kGotShipCapital || gameObjectType == kGotShipStation || gameObjectType == kGotShipMiningAsteroidStatic)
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

    // out of the search range of this kind of object: (dz^2 + dy^2) + dx^2 with dx stored as a float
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
    else if (nonTargetType == CuiGameColorManager::T_yourCorpse || static_cast<unsigned int>(nonTargetType) == kGotShipMiningAsteroidStatic)
        sphereRadius = static_cast<float>(r(static_cast<double>(sphereRadius) * 3.0));

    if (type == CuiGameColorManager::T_target || type == CuiGameColorManager::T_combatTarget)
    {
        // the target bracket in the colour of the target category
        renderBlip(ship, canvas, objectPosition, sphereRadius, m_blipImageTargetBracket, CuiGameColorManager::getColorForType(type), true, waypoint != nullptr, true, false, false,
                   isLargeShip);
    }

    const bool isDamagerObject = isDamager(object.getNetworkId());
    renderBlip(ship, canvas, objectPosition, sphereRadius, *blip, color, true, waypoint != nullptr, false, blip == &m_blipImageGroup, isDamagerObject, isLargeShip);

    if (rider)
        renderWorldObject(ship, canvas, *rider, lookAtTargetGroupId);
}

void SwgCuiSpaceRadarSpherical2::BlipPane::Render(UICanvas &canvas) const
{
    ShipObject *const ship = SpaceRadarServices::getPlayerContainingShip();
    if (!ship || !Game::getScene())
        return;

    // the group of the look-at target (when it is not the player's own group), the leader of the player's group
    NetworkId lookAtTargetGroupId;
    const CreatureObject *lookAtTarget = nullptr;
    if (const Object *const lookAtObject = ship->getPilotLookAtTarget().getObject())
        if (ClientObject *const lookAtClientObject = const_cast<Object *>(lookAtObject)->asClientObject())
            lookAtTarget = lookAtClientObject->asCreatureObject();

    CachedNetworkId playerGroupId;
    NetworkId playerGroupLeaderId;
    CreatureObject *const player = Game::getPlayerCreature();
    if (player)
    {
        playerGroupId = player->getGroup();
        if (const Object *const groupObject = playerGroupId.getObject())
            if (const GroupObject *const group = dynamic_cast<const GroupObject *>(groupObject))
                playerGroupLeaderId = group->getLeader();
    }
    if (lookAtTarget)
    {
        lookAtTargetGroupId = lookAtTarget->getGroup().getNetworkId();
        if (lookAtTargetGroupId == playerGroupId.getNetworkId())
            lookAtTargetGroupId = NetworkId::cms_invalid;
    }

    Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorStaticShader(), 0);
    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    canvas.SetOpacity(0.8f);                                                                      // +0x78 = 0x3f4ccccd, alpha 0xcc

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
    typedef std::map<float, const ClientObject *> DistanceObjectMap;                              // 0x18 byte nodes, insert
    DistanceObjectMap distanceObjects;

    float maxRange = Game::getSpaceRadarRange();
    if (8192.0f <= maxRange)
        maxRange = 8192.0f;                                                                       // 0x46000000
    s_foundObjects.clear();
    ClientWorld::findObjectsInRange(shipPosition, maxRange, s_foundObjects);

    for (std::vector<Object *>::const_iterator it = s_foundObjects.begin(); it != s_foundObjects.end(); ++it)
    {
        ClientObject *const clientObject = dynamic_cast<ClientObject *>(*it);
        if (!clientObject || !clientObject->isActive() || !clientObject->getAppearance())        // the appearance is +0x28
            continue;
        if (static_cast<unsigned int>(clientObject->getObjectType()) == kTagWaypoint)             // waypoints are drawn from the waypoint list
            continue;

        // the sort key is the negated squared distance: -((dz^2 + dy^2) + dx^2)
        const Vector position = clientObject->findPosition_w();
        const double ddx = r(static_cast<double>(shipPosition.x) - position.x);
        const double ddy = r(static_cast<double>(shipPosition.y) - position.y);
        const double ddz = r(static_cast<double>(shipPosition.z) - position.z);
        float key = static_cast<float>(-r(r(r(ddz * ddz) + r(ddy * ddy)) + r(ddx * ddx)));

        const CreatureObject *const creature = clientObject->asCreatureObject();
        if (clientObject == static_cast<const ClientObject *>(ship))
            key = 10000.0f;                                                                       // 0x461c4000
        else if (clientObject == static_cast<const ClientObject *>(lookAtTarget))
            key = 9000.0f;                                                                        // 0x460ca000
        else if (clientObject->getNetworkId() == playerGroupLeaderId)
            key = 8500.0f;                                                                        // 0x4604d000
        else if (!creature)
            key = static_cast<float>(r(static_cast<double>(key) - 16384.0));                      // bias non creatures below the creatures
        else if (playerGroupId.isValid() && creature->getGroup() == playerGroupId.getNetworkId())
            key = 8000.0f;                                                                        // 0x45fa0000
        else if ((creature->getPvpFlags() & 2u) != 0)                                             // vtable +0xa0
            key = 7000.0f;                                                                        // 0x45dac000
        else if (creature->isPlayerOrAttackerFlagged())
            key = 6000.0f;                                                                        // 0x45bb8000

        distanceObjects.insert(std::make_pair(key, static_cast<const ClientObject *>(clientObject)));
        renderWorldObject(ship, canvas, *clientObject, lookAtTargetGroupId);
    }

    for (DistanceObjectMap::const_iterator it = distanceObjects.begin(); it != distanceObjects.end(); ++it)
        renderWorldObject(ship, canvas, *it->second, lookAtTargetGroupId);
}

void SwgCuiSpaceRadarSpherical2::BlipPane::onShipDamaged(const ShipDamageMessage &message)
{
    damagerAdd(message.attacker);                                                                 // the attacker of the message
}

void SwgCuiSpaceRadarSpherical2::BlipPane::damagerAdd(const NetworkId &attacker)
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

void SwgCuiSpaceRadarSpherical2::BlipPane::update(float deltaSeconds)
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
}

bool SwgCuiSpaceRadarSpherical2::BlipPane::isDamager(const NetworkId &id) const
{
    return m_damagers->find(id) != m_damagers->end();
}
