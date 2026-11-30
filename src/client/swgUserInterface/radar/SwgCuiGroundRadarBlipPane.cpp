// SwgCuiGroundRadarBlipPane.cpp -- see SwgCuiGroundRadarBlipPane.h.
#include "SwgCuiGroundRadarBlipPane.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "ClientWorld.h"
#include "Clock.h"
#include "Colors.h"
#include "CreatureObject.h"
#include "CuiGameColorManager.h"
#include "CuiWidgetGroundRadar.h"
#include "Game.h"
#include "GameObjectTypes.h"
#include "GroupObject.h"
#include "MathCommon.h"
#include "ShapeUtils.h"
#include "SwgCuiGroundRadarColors.h"
#include "SwgCuiGroundRadarWaypointPane.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "UICanvas.h"
#include "UIImage.h"
#include "UIManager.h"
#include "Watcher.h"
#include "X87Precision.h"
#include "clientGraphics/Graphics.h"
#include "ShaderTemplateList.h"

#include <cmath>
#include <map>
#include <vector>

namespace
{
    // ---- the constants of the translation unit ---------------------------------------------------------------------------------------------------------------------------
    // the float pi is 0x40490fdb (SharedMath::PI); pi / 2 is SharedMath::PI_OVER_2 (the float pi times 0.5)
    const float kTwoPi = 6.28318548f;                                 // PI_TIMES_2 (the float pi doubled)
    const float kInsideMarginFactor = 0.05f;                          // the share of the squared pane width kept free at the rim
    const float kOutsideRangeFraction = 0.9f;                         // where an out-of-range blip sits, as a share of the range

    // the tags of the object templates (SharedBuildingObjectTemplate, SharedCreatureObjectTemplate, SharedWaypointObjectTemplate)
    const unsigned int kTagBuilding = 0x53424f54u;                    // 'SBOT'
    const unsigned int kTagCreature = 0x53434f54u;                    // 'SCOT'
    const unsigned int kTagWaypoint = 0x53574159u;                    // 'SWAY'

    const unsigned int kGotMiscFurniture = GameObjectTypes::GOT_misc_furniture;
    const unsigned int kGotBuildingBase = GameObjectTypes::GOT_building;                         // GameObjectTypes::isTypeOf(got, 0x200)
    const unsigned int kGotCreatureDroidProbe = GameObjectTypes::GOT_creature_droid_probe;

    // ---- the process-wide state of the translation unit --------------------------------------------------------------------------------------------------------------
    typedef std::multimap<float, Watcher<ClientObject> > DistanceObjectMap;
    DistanceObjectMap s_cachedDistanceObjectMap;                       // the objects of the last search, ascending by (-distance + bias)

    struct ObjectScreen                                                // 0x1c bytes: Watcher (8), UIRect (16), UIColor (4)
    {
        ObjectScreen(const ClientObject &o, const UIRect &r, const UIColor &c) : object(const_cast<ClientObject *>(&o)), rect(r), color(c) {}
        Watcher<ClientObject> object;
        UIRect rect;
        UIColor color;
    };
    std::vector<ObjectScreen> s_objectsToScreen;                       // where the last frame drew the blips (the tooltip hit list)

    std::vector<Object *> s_foundObjects;                              // the scratch result of ClientWorld::findObjectsInRange
    float s_searchInterval = 0.0f;                                     // the random expire time of the search timer (1 .. 3 s)
    float s_searchTimer = 0.0f;                                        // the time since the last search
    const Range s_updateRangeInterval(1.0f, 3.0f);
    bool s_oneOverTwoPiReady = false;                                  // bit 0
    float s_oneOverTwoPi = 0.0f;                                       // 1.0f / computed at first use

    float oneOverTwoPi()
    {
        if (!s_oneOverTwoPiReady)
        {
            s_oneOverTwoPiReady = true;
            const X87::Rounder r;
            s_oneOverTwoPi = static_cast<float>(r(1.0 / static_cast<double>(kTwoPi)));
        }
        return s_oneOverTwoPi;
    }

    // draws one blip image (or only computes its tooltip rectangle) at the widget space position `pos` (x / z).  `draw` false: no drawing, the canvas colour
    // stays modified; `scale` multiplies the size of the tooltip rectangle.
    void renderToCanvas(bool draw, float scale, const ClientObject &object, const UIWidget &thisPage, const CuiWidgetGroundRadar &groundRadar, UICanvas &canvas, const Vector &pos,
                        UIImage &blip, const UIColor &color, bool isWaypoint, bool isBracket, bool /*isTargetGroup*/, bool isRing)
    {
        const X87::Rounder r;
        const UIColor oldColor = canvas.GetColor();
        canvas.SetColor(color);                                        // the three colour bytes
        canvas.ModifyColor(blip.GetBackgroundTint());                  // (canvas channel * tint channel * 1/255) truncated

        // blipWidth: ratio * 3, then * 4 (waypoints, clamped 16 .. 24) or doubled (others, clamped 8 .. 12)
        const double ratio3 = r(groundRadar.getPixelsToWorldRatio() * 3.0);
        long blipWidth;
        if (isWaypoint)
        {
            blipWidth = UIFtol(r(ratio3 * 4.0));
            if (blipWidth <= 16)
                blipWidth = 16;
            else if (blipWidth >= 24)
                blipWidth = 24;
        }
        else
        {
            blipWidth = UIFtol(r(ratio3 + ratio3));
            if (blipWidth <= 8)
                blipWidth = 8;
            else if (blipWidth >= 12)
                blipWidth = 12;
        }
        if (isBracket)
            blipWidth += 2;
        if (isRing)
            blipWidth += 8;

        const UIPoint blipPos((thisPage.GetSize().x - blipWidth) / 2 + UIFtol(pos.x), (thisPage.GetSize().y - blipWidth) / 2 + UIFtol(pos.z));

        if (draw)
        {
            blip.SetSize(UISize(blipWidth, blipWidth));
            canvas.Translate(blipPos.x, blipPos.y);
            blip.Render(canvas);
            canvas.Translate(-blipPos.x, -blipPos.y);
            canvas.SetColor(oldColor);
        }

        if (!isBracket)
        {
            // the tooltip hit rectangle: the blip scaled by `scale`, centered on the blip position, in world coordinates
            const UIPoint savedLocation = blip.GetLocation();
            const long size = UIFtol(r(static_cast<double>(blipWidth) * static_cast<double>(scale)));
            blip.SetSize(UISize(size, size));
            blip.SetLocation(blipPos, true);
            const UIRect worldRect = blip.GetWorldRect();
            s_objectsToScreen.push_back(ObjectScreen(object, worldRect, color));
            blip.SetLocation(savedLocation, false);
        }
    }

    UIColor lookupBlipColor(const VectorArgb &argb)
    {
        return SwgCuiGroundRadarColors::convertColor(argb);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

SwgCuiGroundRadar::BlipPane::BlipPane(const CuiWidgetGroundRadar &groundRadar, UIImage &blip, UIImage &blipCorpse, UIImage &blipWaypoint, UIImage &blipStructure,
                                      UIImage &bracket, UIImage &blipGroup, UIImage &blipRing, WaypointPane &waypointPane, bool conMode)
: UIWidget(),
  m_groundRadar(groundRadar),
  m_blipImage(blip),
  m_blipImageCorpse(blipCorpse),
  m_blipImageWaypoint(blipWaypoint),
  m_blipImageStructure(blipStructure),
  m_blipImageGroup(blipGroup),
  m_blipImageRing(blipRing),
  m_blipImageTargetBracket(bracket),
  m_waypointPane(waypointPane),
  m_cosAngle(0.0f),
  m_sinAngle(0.0f),
  m_conMode(conMode)
{
    SetName("BlipPane");

    m_blipImage.Attach(nullptr);
    m_blipImageCorpse.Attach(nullptr);
    m_blipImageWaypoint.Attach(nullptr);
    m_blipImageStructure.Attach(nullptr);
    m_blipImageGroup.Attach(nullptr);
    m_blipImageTargetBracket.Attach(nullptr);
    m_blipImageRing.Attach(nullptr);
    m_waypointPane.Attach(nullptr);

    m_blipImage.SetVisible(false);
    m_blipImageCorpse.SetVisible(false);
    m_blipImageWaypoint.SetVisible(false);
    m_blipImageStructure.SetVisible(false);
    m_blipImageGroup.SetVisible(false);
    m_blipImageTargetBracket.SetVisible(false);
    m_blipImageRing.SetVisible(false);

    // the mask canvas the (unreferenced) outline renderer would use; looked up once as the original does
    UIManager::gUIManager().GetCanvas(UIUnicode::narrowToWide("uicanvas_filtered_clamped:ui_radar_mask"));
}

SwgCuiGroundRadar::BlipPane::~BlipPane()
{
    m_blipImage.Detach(nullptr);
    m_blipImageCorpse.Detach(nullptr);
    m_blipImageWaypoint.Detach(nullptr);
    m_blipImageStructure.Detach(nullptr);
    m_blipImageGroup.Detach(nullptr);
    m_blipImageTargetBracket.Detach(nullptr);
    m_blipImageRing.Detach(nullptr);
    m_waypointPane.Detach(nullptr);
}

bool SwgCuiGroundRadar::BlipPane::convertToWidgetSpace(const Vector &radarCenter, float &x, float &y, bool abortOutOfRange) const
{
    const X87::Rounder r;
    const float ratio = static_cast<float>(m_groundRadar.getPixelsToWorldRatio());                 // stored as a float
    float tx = static_cast<float>(r(static_cast<double>(x) - static_cast<double>(radarCenter.x)));
    float ty = 0.0f;
    float tz = static_cast<float>(r(static_cast<double>(y) - static_cast<double>(radarCenter.z)));
    const float ratioSquared = static_cast<float>(r(static_cast<double>(ratio) * static_cast<double>(ratio)));

    const double range = m_groundRadar.getRadarRange();
    // screen distance squared: (tz*tz + tx*tx) * ratio^2, kept at x87 precision
    const double screenDistanceSquared = r(r(r(static_cast<double>(tz) * tz) + r(static_cast<double>(tx) * tx)) * static_cast<double>(ratioSquared));
    // the maximum: ratio^2 * range * range - width^2 * 0.05
    const double width = GetSize().x;
    const double maximum = r(r(r(static_cast<double>(ratioSquared) * range) * range) - r(r(width * width) * static_cast<double>(kInsideMarginFactor)));

    // the object is inside when screenDistanceSquared < maximum (an unordered compare counts as inside)
    const bool outside = screenDistanceSquared >= maximum;
    if (outside)
    {
        if (abortOutOfRange)
        {
            x = tx;
            y = tz;
            return false;
        }
        Vector v(tx, ty, tz);
        v.normalize();
        tx = v.x;
        ty = v.y;
        tz = v.z;
        // sqrt(range * range) * 0.9
        const double scale = r(r(std::sqrt(r(range * range))) * static_cast<double>(kOutsideRangeFraction));
        tx = static_cast<float>(r(static_cast<double>(tx) * scale));
        tz = static_cast<float>(r(scale * static_cast<double>(tz)));
    }

    const double a = r(static_cast<double>(tx) * ratio);
    const double b = r(static_cast<double>(tz) * ratio);
    x = static_cast<float>(r(r(a * m_cosAngle) - r(b * m_sinAngle)));
    y = static_cast<float>(r((-r(a * m_sinAngle)) - r(b * m_cosAngle)));
    return true;
}

void SwgCuiGroundRadar::BlipPane::renderBlip(ClientObject const &object, UICanvas &canvas, const Vector &worldPos, float /*worldRadius*/, UIImage &blip, const UIColor &color,
                                             bool allowWaypointArrow, bool isWaypoint, bool isBracket, bool isTargetGroup, bool isRing) const
{
    Vector pos(worldPos);
    const Vector &center = m_groundRadar.getRadarWorldCenter();
    if (convertToWidgetSpace(center, pos.x, pos.z, true))
    {
        renderToCanvas(true, 1.0f, object, *this, m_groundRadar, canvas, pos, blip, color, isWaypoint, isBracket, isTargetGroup, isRing);
        return;
    }
    if (!allowWaypointArrow)
        return;

    // outside the circle: pos is now (x, z) relative to the radar center.  The arrow: angle in turns around the pane, squared distance beyond the range
    const X87::Rounder r;
    const double range = m_groundRadar.getRadarRange();
    const double sumYZ = r(r(static_cast<double>(pos.y) * pos.y) + r(static_cast<double>(pos.z) * pos.z));
    const float distance = static_cast<float>(r(r(sumYZ + r(static_cast<double>(pos.x) * pos.x)) - r(range * range)));
    // atan2(z, x); (pi/2 - theta) - radar angle; * 1/(2 pi)
    const double theta = std::atan2(static_cast<double>(pos.z), static_cast<double>(pos.x));
    const double quarter = r(static_cast<double>(SharedMath::PI_OVER_2) - theta);
    const double relative = r(quarter - static_cast<double>(m_groundRadar.getAngle()));
    const float angle = static_cast<float>(r(relative * static_cast<double>(oneOverTwoPi())));

    m_waypointPane.addWaypoint(WaypointPane::Info(color, angle, distance, isWaypoint, isBracket, isTargetGroup));

    Vector tooltipPos(worldPos);
    convertToWidgetSpace(center, tooltipPos.x, tooltipPos.z, false);
    renderToCanvas(false, 3.0f, object, *this, m_groundRadar, canvas, tooltipPos, m_blipImageTargetBracket, color, isWaypoint, isBracket, isTargetGroup, isRing);
}

void SwgCuiGroundRadar::BlipPane::renderWorldObject(UICanvas &canvas, const ClientObject &object, const NetworkId &lookAtTargetGroupId) const
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;

    const unsigned int gameObjectType = static_cast<unsigned int>(object.getGameObjectType());
    if (gameObjectType == kGotMiscFurniture)
        return;
    if (GameObjectTypes::isTypeOf(gameObjectType, kGotBuildingBase))
        return;
    const unsigned int objectType = static_cast<unsigned int>(object.getObjectType());
    if (objectType == kTagBuilding)
        return;

    const TangibleObject *const tangible = object.asTangibleObject();
    const ClientWaypointObject *waypoint = nullptr;
    if (!tangible)
    {
        if (objectType != kTagWaypoint)
            return;
        waypoint = static_cast<const ClientWaypointObject *>(&object);
    }

    const X87::Rounder r;
    float maxRangeSquared = 0.0f;
    const float radarRange = m_groundRadar.getRadarRange();
    UIColor color;
    UIImage *blip = nullptr;
    CuiGameColorManager::Type type = CuiGameColorManager::T_default;
    CuiGameColorManager::Type nonTargetType = CuiGameColorManager::T_default;
    const TangibleObject *rider = nullptr;                                                          // a creature

    if (tangible)
    {
        type = SwgCuiGroundRadarColors::findTypeForObject(*tangible, false);
        if (type == CuiGameColorManager::T_npc && !SwgCuiGroundRadarHost::getShowRadarNPCs())
            return;
        nonTargetType = type;
        if (type == CuiGameColorManager::T_target || type == CuiGameColorManager::T_combatTarget)
            nonTargetType = SwgCuiGroundRadarColors::findTypeForObject(*tangible, true);
        if (type != CuiGameColorManager::T_target && type != CuiGameColorManager::T_corpse && type != CuiGameColorManager::T_yourCorpse &&
            type != CuiGameColorManager::T_group && type != CuiGameColorManager::T_groupLeader && type != CuiGameColorManager::T_combatTarget &&
            gameObjectType != kGotCreatureDroidProbe)
        {
            if (tangible->hasCondition(TangibleObject::C_invulnerable))                           // (condition >> 8) & 1
                return;
            if (!tangible->isTargettable())
                return;
        }

        if (nonTargetType == CuiGameColorManager::T_corpse || nonTargetType == CuiGameColorManager::T_yourCorpse)
            blip = &m_blipImageCorpse;
        color = CuiGameColorManager::getColorForType(nonTargetType);
        float rangeMod = static_cast<float>(CuiGameColorManager::getRangeModForType(nonTargetType));
        const float rangeModOfType = CuiGameColorManager::getRangeModForType(type);
        if (!(rangeMod > rangeModOfType))
            rangeMod = rangeModOfType;                       // the larger of the two range modifiers, with the comparison written as the original makes it
        if (gameObjectType == kGotCreatureDroidProbe)
            rangeMod = 1000.0f;                                                                   // 0x447a0000

        if (const CreatureObject *const creature = tangible->asCreatureObject())
        {
            rider = creature->getRider();
            if (rider)
            {
                const CuiGameColorManager::Type riderType = SwgCuiGroundRadarColors::findTypeForObject(*rider, false);
                const float riderRangeMod = CuiGameColorManager::getRangeModForType(riderType);
                // the current value stays only when riderRangeMod < rangeMod; an unordered compare takes the rider's
                if (!(riderRangeMod < rangeMod))
                    rangeMod = riderRangeMod;
            }
        }
        // (rangeMod * radarRange * 1.5f) squared: the product is squared at x87 precision, not stored as a float first
        const double scaled = r(r(static_cast<double>(rangeMod) * static_cast<double>(radarRange)) * 1.5);
        maxRangeSquared = static_cast<float>(r(scaled * scaled));
    }
    else if (waypoint)
    {
        maxRangeSquared = 16384.0f;                                                               // 0x46800000
        color = lookupBlipColor(SwgCuiGroundRadarHost::getWaypointColor(*waypoint));
    }

    if (!blip)
    {
        if (objectType != kTagCreature)
            blip = &m_blipImageStructure;
        else
        {
            const CreatureObject *const creature = object.asCreatureObject();
            if (lookAtTargetGroupId.isValid() && creature && creature->getGroup() == lookAtTargetGroupId)
                blip = &m_blipImageGroup;
            if (!blip)
                blip = &m_blipImage;
        }
    }

    // out of the search range of this kind of object
    const Vector objectPosition = object.getAppearanceSphereCenter_w();
    const Vector &playerPosition = player->getTransform_o2w().getPosition_p();
    // dx is stored as a float ([ebp-0x1c]) and reloaded, dy and dz stay in registers; the sum is (dz^2 + dy^2) + dx^2
    const double dx = static_cast<float>(r(static_cast<double>(objectPosition.x) - playerPosition.x));
    const double dy = r(static_cast<double>(objectPosition.y) - playerPosition.y);
    const double dz = r(static_cast<double>(objectPosition.z) - playerPosition.z);
    const double distanceSquared = r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
    if (static_cast<double>(maxRangeSquared) < distanceSquared)
        return;

    float sphereRadius = object.getAppearanceSphereRadius();
    if (nonTargetType == CuiGameColorManager::T_corpse)
        sphereRadius = static_cast<float>(r(static_cast<double>(sphereRadius) + sphereRadius));
    else if (nonTargetType == CuiGameColorManager::T_yourCorpse)
        sphereRadius = static_cast<float>(r(static_cast<double>(sphereRadius) * 3.0));

    if (type == CuiGameColorManager::T_target || type == CuiGameColorManager::T_combatTarget)
    {
        // the target bracket in the colour of the target category
        renderBlip(object, canvas, objectPosition, sphereRadius, m_blipImageTargetBracket, CuiGameColorManager::getColorForType(type), true, waypoint != nullptr, true, false, false);
    }
    else if (getConMode() && tangible && tangible->isTargettable())
    {
        const CreatureObject *const creature = tangible->asCreatureObject();
        if (creature && !creature->isPlayerOrAttackerFlagged() && (type == CuiGameColorManager::T_attackable || type == CuiGameColorManager::T_canAttackYou))
        {
            UIColor conColor;
            SwgCuiGroundRadarHost::getConColor(*creature, conColor);
            renderBlip(object, canvas, objectPosition, sphereRadius, m_blipImageRing, conColor, false, false, false, false, true);
        }
    }

    const bool drawWaypointArrow = waypoint != nullptr || SwgCuiGroundRadarHost::getShowGameObjectArrowsOnRadar();
    renderBlip(object, canvas, objectPosition, sphereRadius, *blip, color, drawWaypointArrow, waypoint != nullptr, false, blip == &m_blipImageGroup, false);

    if (rider)
        renderWorldObject(canvas, *rider, lookAtTargetGroupId);
}

void SwgCuiGroundRadar::BlipPane::resetSearchCache() const
{
    s_searchInterval = RangeUtils::random(s_updateRangeInterval);
    s_searchTimer = 0.0f;
}

void SwgCuiGroundRadar::BlipPane::Render(UICanvas &canvas) const
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player || !Game::getScene())
        return;

    // the group the look-at target belongs to (when it is not the player's own group), the leader of the player's group
    NetworkId lookAtTargetGroupId;
    const CreatureObject *lookAtCreature = nullptr;
    if (const Object *const lookAtObject = player->getLookAtTarget().getObject())
        if (const ClientObject *const lookAtClientObject = const_cast<Object *>(lookAtObject)->asClientObject())
            lookAtCreature = lookAtClientObject->asCreatureObject();
    NetworkId playerGroupLeaderId;
    if (const Object *const groupObject = player->getGroup().getObject())
        if (const GroupObject *const group = dynamic_cast<const GroupObject *>(groupObject))
            playerGroupLeaderId = group->getLeader();
    if (lookAtCreature)
    {
        lookAtTargetGroupId = lookAtCreature->getGroup().getNetworkId();
        if (lookAtTargetGroupId == player->getGroup().getNetworkId())
            lookAtTargetGroupId = NetworkId::cms_invalid;
    }

    m_waypointPane.clearWaypoints();

    // the cosine and sine of the radar angle, stored as floats
    m_cosAngle = static_cast<float>(std::cos(static_cast<double>(m_groundRadar.getAngle())));
    m_sinAngle = static_cast<float>(std::sin(static_cast<double>(m_groundRadar.getAngle())));

    Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorStaticShader(), 0);
    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    canvas.SetOpacity(0.8f);                                                                       // 0x3f4ccccd, an alpha of 0xcc

    const Vector radarCenter = m_groundRadar.getRadarWorldCenter();
    const X87::Rounder r;

    // the periodic search for the objects near the radar center
    // the timer is stored as a float but the x87 sum is compared; less or unordered (NaN) skips the search
    const double timerSum = r(static_cast<double>(Clock::frameTime()) + static_cast<double>(s_searchTimer));
    s_searchTimer = static_cast<float>(timerSum);
    if (!(timerSum < static_cast<double>(s_searchInterval)) && timerSum == timerSum)
    {
        resetSearchCache();
        s_cachedDistanceObjectMap.clear();

        const float maxRange = static_cast<float>(r.mul(m_groundRadar.getRadarRange(), 1.5));
        s_foundObjects.clear();
        ClientWorld::findObjectsInRange(radarCenter, maxRange, s_foundObjects);

        for (std::vector<Object *>::const_iterator it = s_foundObjects.begin(); it != s_foundObjects.end(); ++it)
        {
            ClientObject *const clientObject = dynamic_cast<ClientObject *>(*it);
            if (!clientObject || !clientObject->isActive() || !clientObject->getAppearance())
                continue;
            if (static_cast<unsigned int>(clientObject->getObjectType()) == kTagWaypoint)          // waypoints are drawn from the waypoint list
                continue;

            const Vector position = clientObject->findPosition_w();
            const double ddx = r(static_cast<double>(radarCenter.x) - position.x);
            const double ddy = r(static_cast<double>(radarCenter.y) - position.y);
            const double ddz = r(static_cast<double>(radarCenter.z) - position.z);
            // the sort key: (dz^2 + dy^2) + dx^2, negated, stored as a float
            float key = static_cast<float>(-r(r(r(ddz * ddz) + r(ddy * ddy)) + r(ddx * ddx)));
            const CreatureObject *const creature = clientObject->asCreatureObject();
            if (clientObject == static_cast<const ClientObject *>(player))
                key = static_cast<float>(r(static_cast<double>(key) + 10000.0));
            else if (clientObject == static_cast<const ClientObject *>(lookAtCreature))
                key = static_cast<float>(r(static_cast<double>(key) + 9000.0));
            else if (clientObject->getNetworkId() == playerGroupLeaderId)
                key = static_cast<float>(r(static_cast<double>(key) + 8500.0));
            else if (!creature)
                key = static_cast<float>(r(static_cast<double>(key) - 16384.0));
            else if (player->getGroup().isValid() && creature->getGroup() == player->getGroup().getNetworkId())
                key = static_cast<float>(r(static_cast<double>(key) + 8000.0));
            else if ((creature->getPvpFlags() & 2u) != 0)
                key = static_cast<float>(r(static_cast<double>(key) + 7000.0));
            else if (creature->isPlayerOrAttackerFlagged())
                key = static_cast<float>(r(static_cast<double>(key) + 6000.0));
            s_cachedDistanceObjectMap.insert(std::make_pair(key, Watcher<ClientObject>(clientObject)));
        }
    }

    s_objectsToScreen.clear();                                                                     // the tooltip list of the last frame

    // the waypoints
    std::vector<const ClientWaypointObject *> waypoints;
    SwgCuiGroundRadarHost::getActiveWaypoints(waypoints);
    for (std::vector<const ClientWaypointObject *>::const_iterator it = waypoints.begin(); it != waypoints.end(); ++it)
    {
        const ClientWaypointObject *const waypoint = *it;
        if (!waypoint)
            continue;
        const UIColor color = lookupBlipColor(SwgCuiGroundRadarHost::getWaypointColor(*waypoint));
        if (waypoint->getNetworkId().isValid())
            renderBlip(*waypoint, canvas, waypoint->getLocation(), 3.0f, m_blipImageWaypoint, color, true, true, false, false, false);
    }

    // the objects, farthest first
    for (DistanceObjectMap::const_iterator it = s_cachedDistanceObjectMap.begin(); it != s_cachedDistanceObjectMap.end(); ++it)
        if (const ClientObject *const object = it->second.getPointer())
            renderWorldObject(canvas, *object, lookAtTargetGroupId);
}

const ClientObject *SwgCuiGroundRadar::BlipPane::getToolTipObjectAtPoint(const UIPoint &point, UIColor &color) const
{
    for (std::vector<ObjectScreen>::const_iterator it = s_objectsToScreen.begin(); it != s_objectsToScreen.end(); ++it)
    {
        if (it->rect.left <= point.x && point.x <= it->rect.right && it->rect.top <= point.y && point.y <= it->rect.bottom && it->object.getPointer())
        {
            color = it->color;
            return it->object.getPointer();
        }
    }
    return nullptr;
}

size_t SwgCuiGroundRadar::BlipPane::getCachedObjectCount() { return s_cachedDistanceObjectMap.size(); }
size_t SwgCuiGroundRadar::BlipPane::getTooltipEntryCount() { return s_objectsToScreen.size(); }

void SwgCuiGroundRadar::BlipPane::clearStaticStateForTest()
{
    s_cachedDistanceObjectMap.clear();
    s_objectsToScreen.clear();
    s_foundObjects.clear();
    s_searchInterval = 0.0f;
    s_searchTimer = 0.0f;
}
