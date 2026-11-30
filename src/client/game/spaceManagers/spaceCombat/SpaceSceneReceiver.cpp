// SpaceSceneReceiver.cpp -- see SpaceSceneReceiver.h.
#include "SpaceSceneReceiver.h"

#include "Camera.h"
#include "ClientLoginMessages.h"
#include "ClientObject.h"
#include "Controller.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameNetwork.h"
#include "MissileManager.h"
#include "NebulaManagerClient.h"
#include "NetworkIdManager.h"
#include "PlayerShipController.h"
#include "ProjectileManager.h"
#include "ProsePackageManagerClient.h"
#include "ShipController.h"
#include "ShipMessages.h"
#include "ShipObject.h"
#include "SpaceCombatExternals.h"
#include "SpaceDeath.h"
#include "Transform.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    const char *const cs_names[SpaceSceneReceiver::B_count] =
    {
        "CreateProjectileMessage",
        "CreateNebulaLightningMessage",
        "CreateMissileMessage",
        "UpdateMissileMessage",
        "ShipUpdateTransformMessage",
        "DestroyShipComponentMessage",
        "DestroyShipMessage",
        "ShipUpdateTransformCollisionMessage",
        "DogfightTauntPlayerMessage",
        "HyperspaceMessage"
    };
    // the connect order
    const SpaceSceneReceiver::Branch cs_connectOrder[SpaceSceneReceiver::B_count] =
    {
        SpaceSceneReceiver::B_createProjectile, SpaceSceneReceiver::B_createNebulaLightning, SpaceSceneReceiver::B_createMissile, SpaceSceneReceiver::B_updateMissile,
        SpaceSceneReceiver::B_shipUpdateTransform, SpaceSceneReceiver::B_shipUpdateTransformCollision, SpaceSceneReceiver::B_destroyShipComponent,
        SpaceSceneReceiver::B_destroyShip, SpaceSceneReceiver::B_dogfightTaunt, SpaceSceneReceiver::B_hyperspace
    };

    const char *const cs_dogfightTauntAction = "dogfightTauntPlayer";   // the std::string

    // the DogfightTauntPlayerMessage value (AutoVariable vtable): the taunter, the prose out of band string and the appearance crc
    typedef std::pair<NetworkId, std::pair<Unicode::String, uint32_t> > DogfightTauntValue;

    float d_computeDeltaTimeInSeconds(uint32_t syncStampLong) { return GameNetwork::computeDeltaTimeInSeconds(syncStampLong); }
    Camera *d_getCurrentCamera() { return dynamic_cast<Camera *>(Game::getCamera()); }

    SpaceSceneReceiver::Services makeDefaults()
    {
        SpaceSceneReceiver::Services s;
        s.computeDeltaTimeInSeconds = &d_computeDeltaTimeInSeconds;
        s.getCurrentCamera = &d_getCurrentCamera;
        return s;
    }

    // the ShipObject of an object (vtable +0x78 on the ClientObject the original safe_casts to)
    ShipObject *asShip(Object *object)
    {
        ClientObject *const clientObject = object ? object->asClientObject() : 0;
        return clientObject ? clientObject->asShipObject() : 0;
    }
}

SpaceSceneReceiver::Services &SpaceSceneReceiver::services()
{
    static Services s_services = makeDefaults();
    return s_services;
}

void SpaceSceneReceiver::resetServices() { services() = makeDefaults(); }

const char *SpaceSceneReceiver::getMessageName(Branch branch) { return (branch >= 0 && branch < B_count) ? cs_names[branch] : ""; }

SpaceSceneReceiver::CreateMissileTransceiver &SpaceSceneReceiver::getCreateMissileTransceiver()
{
    static CreateMissileTransceiver s_transceiver;
    return s_transceiver;
}

SpaceSceneReceiver::SpaceSceneReceiver() : MessageDispatch::Receiver()
{
    for (int i = 0; i < B_count; ++i)
        m_handled[i] = 0;
    for (int i = 0; i < B_count; ++i)
        connectToMessage(cs_names[cs_connectOrder[i]]);
}

SpaceSceneReceiver::~SpaceSceneReceiver()
{
}

// the vector speed * (unitZ * elapsed) -- (x * elapsed) stored, (y * elapsed) and (z * elapsed) on the FPU stack, speed * (z * elapsed)
// stored, the other two products unrounded -- is rotated by the transform ((m_i0 * x + m_i1 * y) + m_i2 * z for z and y, (m01 * y + m02 * z) + m00 * x for x,
// every row stored as a float) and added to the position (v + position)
void SpaceSceneReceiver::advanceProjectileTransform(Transform &transform_p, float speed, float elapsed)
{
    const X87::Rounder r;
    const double ze = r(D(Vector::unitZ.z) * elapsed);
    const double ye = r(D(Vector::unitZ.y) * elapsed);
    const float xe = F(r(D(elapsed) * Vector::unitZ.x));
    const float zz = F(r(D(speed) * ze));
    const double yy = r(D(speed) * ye);
    const double xx = r(D(speed) * xe);
    const float(*m)[4] = transform_p.matrix;
    const float vz = F(r(r(r(D(m[2][0]) * xx) + r(D(m[2][1]) * yy)) + r(D(m[2][2]) * zz)));
    const float vy = F(r(r(r(D(m[1][0]) * xx) + r(D(m[1][1]) * yy)) + r(D(m[1][2]) * zz)));
    const float vx = F(r(r(r(D(m[0][1]) * yy) + r(D(m[0][2]) * zz)) + r(D(m[0][0]) * xx)));
    transform_p.matrix[0][3] = F(r(D(vx) + transform_p.matrix[0][3]));
    transform_p.matrix[1][3] = F(r(D(vy) + transform_p.matrix[1][3]));
    transform_p.matrix[2][3] = F(r(D(vz) + transform_p.matrix[2][3]));
}

void SpaceSceneReceiver::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
    if (!envelope)
        return;
    try
    {
        // ---- CreateProjectileMessage --------------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_createProjectile]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const CreateProjectileMessage createProjectile(ri);
            ++m_handled[B_createProjectile];
            ShipObject *const ship = ShipObject::findShipByShipId(createProjectile.getShipId());
            if (!ship)
                return;
            const float elapsed = services().computeDeltaTimeInSeconds(createProjectile.getSyncStampLong());
            const int weaponIndex = createProjectile.getWeaponIndex();
            const float speed = ship->getWeaponProjectileSpeed(weaponIndex);
            const float timeToLive = ship->computeWeaponProjectileTimeToLive(weaponIndex);
            Transform transform_p = createProjectile.getTransform_p();
            advanceProjectileTransform(transform_p, speed, elapsed);
            const X87::Rounder r;
            const double expireTime = r(D(timeToLive) - elapsed);                                  // fsub; fst [ttl]; fcomp 0; test ah, 0x41; jne
            if (expireTime > 0.0)
                ProjectileManager::createServerProjectile(ship, weaponIndex, createProjectile.getProjectileIndex(), transform_p, speed, F(expireTime));
            return;
        }

        // ---- CreateNebulaLightningMessage ---------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_createNebulaLightning]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const CreateNebulaLightningMessage lightning(ri);
            ++m_handled[B_createNebulaLightning];
            NebulaManagerClient::enqueueLightning(lightning.getNebulaLightningData());
            return;
        }

        // ---- CreateMissileMessage -----------------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_createMissile]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const CreateMissileMessage createMissile(ri);
            ++m_handled[B_createMissile];
            const NetworkId source(createMissile.getSource());
            const NetworkId target(createMissile.getTarget());
            const NetworkVector &sourceLocation = createMissile.getSourceLocation();
            const NetworkVector &targetLocation = createMissile.getTargetLocation();
            MissileManager::addMissile(createMissile.getMissileId(), source, target, Vector(sourceLocation.x, sourceLocation.y, sourceLocation.z),
                                       Vector(targetLocation.x, targetLocation.y, targetLocation.z), createMissile.getImpactTime(), createMissile.getMissileTypeId(),
                                       createMissile.getWeaponId(), createMissile.getTargetComponent());
            if (ShipObject *const targetShip = asShip(NetworkIdManager::getObjectById(target)))       // vtable +0x78
                targetShip->onCreateMissileMessage(target);
            getCreateMissileTransceiver().emitMessage(createMissile);                              // the inlined emit
            return;
        }

        // ---- UpdateMissileMessage -----------------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_updateMissile]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const UpdateMissileMessage updateMissile(ri);
            ++m_handled[B_updateMissile];
            switch (updateMissile.getUpdateType())
            {
            case UpdateMissileMessage::UT_miss:
                MissileManager::onServerMissileMissedTarget(updateMissile.getMissileId());
                break;
            case UpdateMissileMessage::UT_hit:
                MissileManager::onServerMissileHitTarget(updateMissile.getMissileId());
                break;
            case UpdateMissileMessage::UT_countermeasured:
                MissileManager::onServerMissileCountermeasured(updateMissile.getMissileId(), updateMissile.getCountermeasureType());
                break;
            case UpdateMissileMessage::UT_countermeasureFailed:
                MissileManager::onServerMissileCountermeasureFailed(NetworkId(updateMissile.getShipId()), updateMissile.getCountermeasureType());
                break;
            default:                                                                               // ja: nothing
                break;
            }
            return;
        }

        // ---- ShipUpdateTransformMessage -----------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_shipUpdateTransform]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ShipUpdateTransformMessage shipUpdateTransform(ri);
            ++m_handled[B_shipUpdateTransform];
            ShipObject *const ship = ShipObject::findShipByShipId(shipUpdateTransform.getShipId());
            if (!ship)
                return;
            if (ShipController *const controller = ShipController::fromController(ship->getController()))   // +0x2c
                controller->receiveTransform(shipUpdateTransform);                                 // vtable +0x34 (slot 13)
            return;
        }

        // ---- DestroyShipComponentMessage ----------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_destroyShipComponent]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const DestroyShipComponentMessage destroyComponent(ri);
            ++m_handled[B_destroyShipComponent];
            if (ShipObject *const ship = asShip(NetworkIdManager::getObjectById(NetworkId(destroyComponent.getShipId()))))
                ship->handleComponentDestruction(destroyComponent.getChassisSlot(), destroyComponent.getSeverity(), true);
            return;
        }

        // ---- DestroyShipMessage -------------------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_destroyShip]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const DestroyShipMessage destroyShip(ri);
            ++m_handled[B_destroyShip];
            ShipObject *const ship = asShip(NetworkIdManager::getObjectById(NetworkId(destroyShip.getShipId())));
            if (!ship)
                return;
            ShipObject *const playerShip = ShipObject::getPlayerContainingShip();
            if (ship != playerShip)
                ship->startShipDestructionSequence(destroyShip.getSeverity());
            else
                static_cast<void>(new SpaceDeath(services().getCurrentCamera(), playerShip, destroyShip.getSeverity(), false));   // 0xf0 bytes (the window owns itself)
            return;
        }

        // ---- ShipUpdateTransformCollisionMessage --------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_shipUpdateTransformCollision]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ShipUpdateTransformCollisionMessage collision(ri);
            ++m_handled[B_shipUpdateTransformCollision];
            Object *const object = NetworkIdManager::getObjectById(NetworkId(collision.getNetworkId()));
            if (!object || object != static_cast<Object *>(ShipObject::getPlayerPilotedShip()))
                return;
            if (PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(object->getController()))   // +0x2c (safe_cast in the original)
                controller->receiveTransform(collision);
            return;
        }

        // ---- DogfightTauntPlayerMessage -----------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_dogfightTaunt]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const GenericValueTypeMessage<DogfightTauntValue> taunt("", ri);                      // the inline GenericValueTypeMessage(ReadIterator) (name "")
            ++m_handled[B_dogfightTaunt];
            const DogfightTauntValue &value = taunt.getValue();
            char buffer[16];
            _itoa(static_cast<int>(value.second.second), buffer, 10);                             // _itoa, radix 10: the crc as a signed decimal
            const std::string crcString = std::string(buffer) + " ";
            Unicode::String prose;
            ProsePackageManagerClient::appendAllProsePackages(value.second.first, prose, -1, -1);
            Unicode::String parameters = Unicode::narrowToWide(value.first.getValueString() + " ");
            parameters += Unicode::narrowToWide(crcString);
            parameters += prose;
            SpaceCombatExternals::hooks().performAction(cs_dogfightTauntAction, parameters);
            return;
        }

        // ---- HyperspaceMessage --------------------------------------------------------------------------------------------------------------------
        if (message.isType(cs_names[B_hyperspace]))
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const HyperspaceMessage hyperspace(ri);
            ++m_handled[B_hyperspace];
            Object *const object = NetworkIdManager::getObjectById(NetworkId(hyperspace.getOwnerId()));
            if (!object || object == static_cast<Object *>(ShipObject::getPlayerContainingShip()))
                return;
            if (ShipObject *const ship = asShip(object))
                ship->onLeaveByHyperspace();                                                       // the original calls it on the object without a type test
            return;
        }
    }
    catch (const Archive::ReadException &)
    {
        // the original's message constructors throw out of the dispatch; a malformed message is dropped here
    }
}
