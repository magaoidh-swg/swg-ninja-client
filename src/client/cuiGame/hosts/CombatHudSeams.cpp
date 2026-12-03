// CombatHudSeams.cpp -- see CombatHudSeams.h.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "CombatHudSeams.h"

#include "Appearance.h"
#include "Camera.h"
#include "CellProperty.h"
#include "ClientController.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "ClientWorld.h"
#include "CombatHudHost.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "CuiDragInfo.h"
#include "CuiChatBubbleManager.h"
#include "CuiIconManager.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiObjectTextManager.h"
#include "CuiTextManager.h"
#include "FlyTextHost.h"
#include "ExamineText.h"
#include "Game.h"
#include "GameObjectTypes.h"
#include "GroundScene.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "Object.h"
#include "Plane.h"
#include "ScreenHostsInternal.h"
#include "Sphere.h"
#include "SkeletalAppearance2.h"
#include "SwgCuiGroundRadarHost.h"
#include "TangibleObject.h"
#include "UIImage.h"
#include "Volume.h"
#include "WeaponObject.h"

#include <cstring>
#include <cstdint>

namespace
{
    // CuiManager::render: the player's skeletal appearance whose show mesh flag the pre render step forced on, and the value to put back
    SkeletalAppearance2 *s_uiMesh = nullptr;
    bool s_uiMeshWas = false;

    // the float tables of the original, written as their IEEE words so that nothing is rounded on the way in
    union FloatWord
    {
        uint32_t word;
        float value;
    };
    float floatFromBits(uint32_t word)
    {
        FloatWord w;
        w.word = word;
        return w.value;
    }

    Object *objectOf(CombatHud::ObjectId id) { return id == CombatHud::InvalidObjectId ? nullptr : NetworkIdManager::getObjectById(NetworkId(id)); }

    // on the GroundScene of Game (dynamic_cast with the RTTI)
    const Camera *s_testCamera = nullptr;
    const Camera *sceneCamera()
    {
        if (s_testCamera)
            return s_testCamera;
        const GroundScene *const scene = dynamic_cast<const GroundScene *>(Game::getScene());
        return scene ? dynamic_cast<const Camera *>(scene->getCurrentCamera()) : nullptr;
    }

    // hands the camera object to the draw code and reads its cell and position
    bool cameraFrame(CombatHud::CameraFrame &frame)
    {
        const Camera *const camera = sceneCamera();
        if (!camera)
            return false;
        const Transform &o2w = camera->getTransform_o2w();
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c)
                frame.matrix[r][c] = o2w.matrix[r][c];
        frame.valid = true;
        return true;
    }

    // the weapon value at a range as a fraction (hundredths), -10000 when the weapon has none
    double weaponValue(const WeaponObject &weapon, float range)
    {
        int value = 0;
        if (weapon.getRangeValue(range, value))
            return static_cast<double>(value) * static_cast<double>(0.01f);
        return -10000.0;
    }

    bool isRangedWeaponType(int type)
    {
        return type == GameObjectTypes::GOT_weapon_ranged_misc || type == GameObjectTypes::GOT_weapon_ranged_pistol ||
               type == GameObjectTypes::GOT_weapon_ranged_rifle || type == GameObjectTypes::GOT_weapon_ranged_carbine;
    }

    // speed against walk speed: running = above the walk speed, moving = above zero
    void movement(const CreatureObject &creature, const ClientController &controller, bool &running, bool &moving)
    {
        const float speed = controller.getTransformSendSpeed();
        const double walk = creature.getWalkSpeedExact(false);
        running = !(static_cast<double>(speed) <= walk);
        moving = !(speed <= 0.0f);
    }

    CombatHud::TargetCandidate candidateOf(CombatHud::ObjectId id)
    {
        CombatHud::TargetCandidate candidate;
        Object *const object = objectOf(id);
        if (!object)
            return candidate;
        candidate.id = object->getNetworkId().getValue();
        candidate.facts = CombatHud::getObjectFacts(id);
        const Object *const containedBy = ContainerInterface::getContainedByObject(static_cast<const Object &>(*object));
        candidate.inVisibleCell = containedBy == nullptr || containedBy == ContainerInterface::getParentCellOwner(*object);
        ClientObject *const clientObject = object->asClientObject();
        TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;
        if (tangible)
        {
            candidate.attackable = tangible->isAttackable();
            const std::vector<NetworkId> &defenders = tangible->getDefenders();
            candidate.primaryDefender = defenders.empty() ? CombatHud::InvalidObjectId : defenders.front().getValue();
        }
        const Vector position = object->getTransform_o2w().getPosition_p();
        candidate.position[0] = position.x;
        candidate.position[1] = position.y;
        candidate.position[2] = position.z;
        candidate.radius = object->getAppearanceSphereRadius();
        return candidate;
    }
}

void CombatHudSeams::setCameraForTest(const Camera *camera) { s_testCamera = camera; }

// ---- the tables ---------------------------------------------------------------------------------------------------------------------------------------
const float CombatHudSeams::kShooterRanged[9] = {
    floatFromBits(0x00000000), floatFromBits(0xbd75c28f), floatFromBits(0xbe4ccccd),
    floatFromBits(0xbe99999a), floatFromBits(0x3e19999a), floatFromBits(0x00000000),
    floatFromBits(0x3e99999a), floatFromBits(0xbdcccccd), floatFromBits(0xbdcccccd)
};
const float CombatHudSeams::kShooterOther[9] = {
    floatFromBits(0x00000000), floatFromBits(0xbe4ccccd), floatFromBits(0xbf000000),
    floatFromBits(0xbe19999a), floatFromBits(0x3dcccccd), floatFromBits(0x00000000),
    floatFromBits(0xbe99999a), floatFromBits(0xbecccccd), floatFromBits(0xbdcccccd)
};
const float CombatHudSeams::kTargetRanged[9] = {
    floatFromBits(0x3dcccccd), floatFromBits(0xbd4ccccd), floatFromBits(0xbd4ccccd),
    floatFromBits(0xbe19999a), floatFromBits(0x3d4ccccd), floatFromBits(0x00000000),
    floatFromBits(0xbe19999a), floatFromBits(0xbd4ccccd), floatFromBits(0x3dcccccd)
};
const float CombatHudSeams::kTargetOther[9] = {
    floatFromBits(0x00000000), floatFromBits(0x3d4ccccd), floatFromBits(0x3d4ccccd),
    floatFromBits(0x3dcccccd), floatFromBits(0x3dcccccd), floatFromBits(0x00000000),
    floatFromBits(0x3e99999a), floatFromBits(0x3ee66666), floatFromBits(0x3ecccccd)
};

namespace
{
    // returns its value on the x87 stack (float10): the flying base + entry sum is not rounded to a float before the caller adds it; double holds the
    // sum of two floats exactly
    double postureModifierExact(unsigned char posture, const float *table, bool running, bool moving)
    {
        switch (posture)
        {
        case 0:
        case 4:
        case 6:
        case 11:
        case 12:
        {
            const double base = posture == 6 ? static_cast<double>(table[8]) : 0.0;
            if (running)
                return base + static_cast<double>(table[3]);
            if (moving)
                return base + static_cast<double>(table[2]);
            return base + static_cast<double>(table[0]);
        }
        default:
            return static_cast<double>(CombatHudSeams::postureModifier(posture, table, running, moving));
        }
    }
}

float CombatHudSeams::postureModifier(unsigned char posture, const float *table, bool running, bool moving)
{
    switch (posture)
    {
    case 0:    // upright
    case 4:    // blocking
    case 6:    // flying
    case 11:   // ridingCreature
    case 12:   // knockedDown
    {
        float base = 0.0f;
        if (posture == 6)
            base = table[8];
        if (running)
            return base + table[3];
        if (moving)
            return base + table[2];
        return base + table[0];
    }
    case 1:    // crouched
    case 5:    // climbing
    case 8:    // sitting
    case 10:   // drivingVehicle
        return moving ? table[5] : table[4];
    case 2:    // prone
    case 7:    // lyingDown
        return moving ? table[7] : table[6];
    case 3:    // sneaking
        return table[1];
    default:
        return 0.0f;
    }
}

bool CombatHudSeams::getTargetAccuracy(const CreatureObject &shooter, const Object *target, float distance, float &accuracy)
{
    return getTargetAccuracy(shooter, shooter.getCurrentWeapon(), target, distance, accuracy);
}

bool CombatHudSeams::getTargetAccuracy(const CreatureObject &shooter, const WeaponObject *weapon, const Object *target, float distance, float &accuracy)
{
    const float range = distance <= 0.0f ? 0.0f : distance;
    // no controller (+0x2c == 0): `mov al, 0xb0` -- the function reports success without writing the estimate
    if (!shooter.getController())
        return true;
    const ClientController *const controller = dynamic_cast<const ClientController *>(shooter.getController());
    if (!controller)
        return false;

    double estimate = 0.35f;
    if (shooter.hasState(3))   // aiming
        estimate = static_cast<double>(static_cast<float>(estimate + 0.25));

    bool ranged = false;
    if (weapon)
    {
        ranged = isRangedWeaponType(weapon->getGameObjectType());
        const double value = weaponValue(*weapon, range);
        if (value <= -10000.0)
            return false;
        estimate = static_cast<double>(static_cast<float>(value + estimate));
    }

    bool running = false, moving = false;
    movement(shooter, *controller, running, moving);
    estimate = static_cast<double>(static_cast<float>(postureModifierExact(shooter.getVisualPosture(), ranged ? kShooterRanged : kShooterOther, running, moving) + estimate));

    if (const CreatureObject *const targetCreature = target ? dynamic_cast<const CreatureObject *>(target) : nullptr)
        if (const ClientController *const targetController = dynamic_cast<const ClientController *>(targetCreature->getController()))
        {
            movement(*targetCreature, *targetController, running, moving);
            estimate = static_cast<double>(static_cast<float>(postureModifierExact(targetCreature->getVisualPosture(), ranged ? kTargetRanged : kTargetOther, running, moving) + estimate));
        }

    float result = static_cast<float>(estimate);
    if (result <= 0.0f)
        result = 0.0f;
    if (1.0f <= result)
        result = 1.0f;
    accuracy = result;
    return true;
}

// ---- the bindings -------------------------------------------------------------------------------------------------------------------------------------
void CombatHudSeams::install()
{
    CombatHud::Services &s = CombatHud::services();
    if (!s.getTargetingCamera)
        s.getTargetingCamera = [](CombatHud::CameraFrame &frame) { return cameraFrame(frame); };                      // GroundScene::getCurrentCamera
    if (!s.getTargetScreenCenter)
        s.getTargetScreenCenter = [](int &x, int &y) {
            UIPoint center(0, 0);
            if (CuiIoWin *const ioWin = CuiManager::getIoWin())
                ioWin->getScreenCenter(center);
            // improvement ([ClientImprovements] uiScale, UiScale.h): the io window's centre is in window pixels, the combat HUD places pages with it (100 %: the same)
            x = UiScale::toInterface(static_cast<int>(center.x));
            y = UiScale::toInterface(static_cast<int>(center.y));
        };
    if (!s.findObjectsInSphere)
        s.findObjectsInSphere = [](const float center[3], float radius, std::vector<CombatHud::ObjectId> &out) {
            ClientWorld::ObjectVector objects;
            ClientWorld::findObjectsInRange(Vector(center[0], center[1], center[2]), radius, objects);
            for (size_t i = 0; i < objects.size(); ++i)
                if (objects[i] && objects[i]->getNetworkId() != NetworkId::cms_invalid)
                    out.push_back(objects[i]->getNetworkId().getValue());
        };
    if (!s.getTargetCandidate)
        s.getTargetCandidate = &candidateOf;
    if (!s.isTargetSeenFromCamera)
        s.isTargetSeenFromCamera = [](CombatHud::ObjectId id) -> bool {                                                // camera position, camera cell, target, &factor
            const Camera *const camera = sceneCamera();
            const Object *const target = objectOf(id);
            if (!camera || !target)
                return false;
            float timeFactor = 1.0f;
            return CuiObjectTextManager::canSee(camera->getTransform_o2w().getPosition_p(), static_cast<const void *>(camera->getParentCell()), target, timeFactor);
        };
    if (!s.projectTargetToScreen)
        s.projectTargetToScreen = [](CombatHud::ObjectId id, int &x, int &y) -> bool {
            const Camera *const camera = sceneCamera();
            const Object *const target = objectOf(id);
            if (!camera || !target)
                return false;
            long px = 0, py = 0;
            if (!CuiObjectTextManager::getObjectHeadPoint(target, camera, 0.0f, px, py))
                return false;
            x = static_cast<int>(px);
            y = static_cast<int>(py);
            return true;
        };
    if (!s.getTargetTextHeight)
        s.getTargetTextHeight = [](CombatHud::ObjectId id) { return CuiObjectTextManager::getObjectHeadPointOffset(id, nullptr); };
    if (!s.setTargetTextHeight)
        s.setTargetTextHeight = [](CombatHud::ObjectId id, int height) { CuiObjectTextManager::setObjectHeadPointOffset(id, height); };
    if (!s.getTargetAccuracy)
        s.getTargetAccuracy = [](CombatHud::ObjectId target, float distance, float &accuracy) -> bool {
            const CreatureObject *const shooter = Game::getPlayerCreature();
            return shooter && CombatHudSeams::getTargetAccuracy(*shooter, objectOf(target), distance, accuracy);
        };
    if (!s.isSphereInView)
        s.isSphereInView = [](const float center[3], float radius) -> bool {
            const Camera *const camera = sceneCamera();
            return camera && camera->testVisibility_w(Sphere(Vector(center[0], center[1], center[2]), radius));
        };
    if (!s.getTargetSphere)
        s.getTargetSphere = [](CombatHud::ObjectId id, float center[3], float &radius) -> bool {
            const Object *const object = objectOf(id);
            if (!object)
                return false;
            const Vector c = object->getAppearanceSphereCenter_w();
            center[0] = c.x;
            center[1] = c.y;
            center[2] = c.z;
            radius = object->getAppearanceSphereRadius();
            return true;
        };
    if (!s.getCameraClipPlanes)
        s.getCameraClipPlanes = [](std::vector<CombatHud::ClipPlane> &out) {                                           // camera object +0x170: the frustum volume in camera space
            out.clear();
            const Camera *const camera = sceneCamera();
            if (!camera)
                return;
            const Volume &volume = camera->getFrustumVolume();
            for (int i = 0; i < volume.getNumberOfPlanes(); ++i)
            {
                const Plane &plane = volume.getPlane(i);
                CombatHud::ClipPlane clip;
                clip.a = plane.getNormal().x;
                clip.b = plane.getNormal().y;
                clip.c = plane.getNormal().z;
                clip.d = plane.getD();
                out.push_back(clip);
            }
        };
    if (!s.getWaypoints)
        s.getWaypoints = [](std::vector<CombatHud::WaypointInfo> &out) {
            out.clear();
            std::vector<ClientWaypointObject *> waypoints;
            ClientWaypointObject::getActiveWaypoints(waypoints);
            for (size_t i = 0; i < waypoints.size(); ++i)
            {
                const ClientWaypointObject *const waypoint = waypoints[i];
                CombatHud::WaypointInfo info;
                info.present = true;
                const ClientWaypointObject *const world = waypoint->getWorldObject();
                info.hasPlanetRecord = world != nullptr;
                // on the appearance (+0x28) of the world object: the arrow object was drawn this frame
                info.planetIsWorld = world && world->getAppearance() && world->getAppearance()->getRenderedThisFrame();
                const Vector &position = waypoint->getLocation();
                info.position[0] = position.x;
                info.position[1] = position.y;
                info.position[2] = position.z;
                const VectorArgb color = waypoint->getColorArgb();
                info.colorArgb[0] = color.a;
                info.colorArgb[1] = color.r;
                info.colorArgb[2] = color.g;
                info.colorArgb[3] = color.b;
                out.push_back(info);
            }
        };
    if (!s.setCommandIcon)
        s.setCommandIcon = [](UIImage &image, const std::string &commandName) {
            CuiDragInfo info;
            info.type = CuiDragInfoTypes::CDIT_command;
            info.str = commandName;
            image.SetStyle(CuiIconManager::findIconImageStyle(info));
        };

    // NetworkScene::drawHud -> CuiObjectTextManager::drawObjectLabels: the names over the heads, drawn after the scene
    if (!NetworkScene::getDrawHudFunction())
        NetworkScene::setDrawHudFunction([](Object *camera) { CuiObjectTextManager::drawObjectLabels(camera); });

    // CuiManager::render: before UIManager::Render the text manager draws its queue, clears it and the chat bubbles go on top of it
    // forces the show mesh flag (+0x64) of the player's skeletal appearance on first and puts it back at the very end (setPostRenderStep)
    // the avatar and paperdoll widgets draw the player, which a first person view has hidden
    CuiManager::setPreRenderStep([](UICanvas &canvas) {
        if (s_uiMesh == nullptr)
        {
            if (Object *const player = Game::getPlayer())
                if (Appearance *const appearance = player->getAppearance())    // player +0x28
                    if (SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()))
                    {
                        s_uiMesh = skeletal;
                        s_uiMeshWas = skeletal->getShowMesh();
                        skeletal->setShowMesh(true);
                    }
        }
        CuiTextManager::render(canvas);
        CuiTextManager::resetQueue();
        if (Object *const camera = Game::getCamera())
            CuiChatBubbleManager::render(canvas, camera);
    });
    CuiManager::setPostRenderStep([](UICanvas &) {
        if (s_uiMesh)
        {
            s_uiMesh->setShowMesh(s_uiMeshWas);
            s_uiMesh = nullptr;
        }
    });
    FlyTextHost::install();                                                    // ClientController::handleMessage case 0x1bd

    // the ground radar's waypoint list and colours (SwgCuiGroundRadarBlipPane)
    SwgCuiGroundRadarHost::Services &radar = SwgCuiGroundRadarHost::services();
    if (!radar.getActiveWaypoints)
        radar.getActiveWaypoints = [](std::vector<const ClientWaypointObject *> &out) {
            out.clear();
            std::vector<ClientWaypointObject *> waypoints;
            ClientWaypointObject::getActiveWaypoints(waypoints);
            for (size_t i = 0; i < waypoints.size(); ++i)
                out.push_back(waypoints[i]);
        };
    if (!radar.getWaypointColor)
        radar.getWaypointColor = [](const ClientWaypointObject &waypoint) { return waypoint.getColorArgb(); };

    // the radar tooltip text.  SwgCuiGroundRadar::getTooltip calls ObjectAttributeManager::formatDescription(id, header, description, attributes, 1): the
    // minimal attribute list is built too but the radar only shows the header and the description
    if (!radar.formatObjectDescription)
        radar.formatObjectDescription = [](const NetworkId &id, UIString &header, UIString &description, UIString &attributes) -> bool {
            Unicode::String h, d, a;
            const bool ok = ExamineText::formatDescription(id, h, d, a, true);
            header.assign(h.begin(), h.end());
            description.assign(d.begin(), d.end());
            attributes.assign(a.begin(), a.end());
            return ok;
        };
}

void ScreenHostsInternal::installCombatHudSeams() { CombatHudSeams::install(); }
