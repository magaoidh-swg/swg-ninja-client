// CollisionCallbacks.cpp -- see CollisionCallbacks.h.
#include "CollisionCallbacks.h"

#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientObject.h"
#include "CollisionCallbackManager.h"
#include "CrcStrings.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "ShipObject.h"
#include "SpaceManagersExternals.h"
#include "UtilityDiag.h"
#include "Vector.h"

namespace
{
    const ClientEffectTemplate *s_shipShipClientEffectTemplate = 0;
    const ClientEffectTemplate *s_shipObjectClientEffectTemplate = 0;
    bool s_ignoreCollision = false;
    bool s_isPlayingClientEffect = false;

    void playEffect(const ClientEffectTemplate *effectTemplate, const Vector &position_w)
    {
        // createClientEffect(world cell, position, up = (0,1,0)); execute (vtable +4); delete (vtable +0 with 1)
        ClientEffect *const clientEffect = effectTemplate->createClientEffect(CellProperty::getWorldCellProperty(), position_w, Vector::unitY);
        if (clientEffect)
        {
            clientEffect->execute();
            delete clientEffect;
        }
    }
}

void CollisionCallbacks::install()
{
    CollisionCallbackManager::install();
    CollisionCallbackManager::registerCanTestCollisionDetectionOnObjectThisFrame(&CollisionCallbacks::canTestCollisionDetectionOnObjectThisFrame);
    CollisionCallbackManager::registerConvertObjectToIndexFunction(&CollisionCallbacks::convertObjectToIndex);

    CollisionCallbackManager::registerNoHitFunction(&CollisionCallbacks::onNoHit, GOT_ship_fighter);

    CollisionCallbackManager::registerOnHitFunction(&CollisionCallbacks::onHitDoCollisionWithPOBShipElseDoVisualsOnly, GOT_ship_fighter, GOT_ship_fighter);
    CollisionCallbackManager::registerOnHitFunction(&CollisionCallbacks::onHitDoCollisionWith, GOT_ship_fighter, GOT_ship_capital);
    CollisionCallbackManager::registerOnHitFunction(&CollisionCallbacks::onHitDoCollisionWith, GOT_ship_fighter, GOT_ship_station);
    CollisionCallbackManager::registerOnHitFunction(&CollisionCallbacks::onHitDoCollisionWith, GOT_ship_fighter, GOT_ship_transport);
    CollisionCallbackManager::registerOnHitFunction(&CollisionCallbacks::onHitDoCollisionWith, GOT_ship_fighter, GOT_misc_asteroid);
    CollisionCallbackManager::registerOnHitFunction(&CollisionCallbacks::onHitDoCollisionWith, GOT_ship_fighter, GOT_ship_mining_asteroid_static);
    CollisionCallbackManager::registerOnHitFunction(&CollisionCallbacks::onHitDoCollisionWith, GOT_ship_fighter, GOT_ship_mining_asteroid_dynamic);

    s_shipShipClientEffectTemplate = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/space_collision.cef"));
    s_shipObjectClientEffectTemplate = ClientEffectTemplateList::fetch(CrcLowerString("clienteffect/space_collision.cef"));

    DebugFlags::registerFlag(s_ignoreCollision, "ClientGame/CollisionCallbacks", "ignoreCollision");
    ExitChain::add(&CollisionCallbacks::remove, "CollisionCallbacks");
}

void CollisionCallbacks::remove()
{
    if (s_shipShipClientEffectTemplate)
    {
        s_shipShipClientEffectTemplate->release();
        s_shipShipClientEffectTemplate = 0;
    }
    if (s_shipObjectClientEffectTemplate)
    {
        s_shipObjectClientEffectTemplate->release();
        s_shipObjectClientEffectTemplate = 0;
    }
    DebugFlags::unregisterFlag(s_ignoreCollision);
}

void CollisionCallbacks::setIgnoreCollision(bool value) { s_ignoreCollision = value; }

bool CollisionCallbacks::isPlayingClientEffect() { return s_isPlayingClientEffect; }
bool CollisionCallbacks::hasShipShipEffectTemplate() { return s_shipShipClientEffectTemplate != 0; }

bool CollisionCallbacks::canTestCollisionDetectionOnObjectThisFrame(Object *const object)
{
    return object == ShipObject::getPlayerPilotedShip();
}

int CollisionCallbacks::convertObjectToIndex(Object *const object)
{
    if (!object)
        UtilityDiag::fatal("CollisionCallbacksNamespace::convertObjectToIndex: object == NULL.");
    const ClientObject *const clientObject = object->asClientObject();
    if (clientObject)
        return clientObject->getGameObjectType();
    return GOT_none;
}

void CollisionCallbacks::onNoHit(Object *const object)
{
    if (s_ignoreCollision)
        return;
    if (ShipObject::getPlayerPilotedShip() == object)
        s_isPlayingClientEffect = false;
}

bool CollisionCallbacks::onHitDoVisualsOnly(Object *const object, Object *const wasHitByThisObject)
{
    if (s_ignoreCollision)
        return false;

    if (ShipObject::getPlayerPilotedShip() == object && !s_isPlayingClientEffect)
    {
        // the flash is at the middle of the two ships
        const Vector shipPosition_w = object->getTransform_o2w().getPosition_p();
        const Vector hitByPosition_w = wasHitByThisObject->getTransform_o2w().getPosition_p();
        const Vector effectPosition((hitByPosition_w.x + shipPosition_w.x) * 0.5f, (hitByPosition_w.y + shipPosition_w.y) * 0.5f, (hitByPosition_w.z + shipPosition_w.z) * 0.5f);
        if (s_shipShipClientEffectTemplate)
            playEffect(s_shipShipClientEffectTemplate, effectPosition);
        s_isPlayingClientEffect = true;
    }
    return true;
}

bool CollisionCallbacks::onHitDoCollisionWith(Object *const object, Object *const wasHitByThisObject)
{
    if (s_ignoreCollision)
        return false;
    if (ShipObject::getPlayerPilotedShip() != object)
        return false;

    CollisionCallbackManager::Result result;
    if (!CollisionCallbackManager::intersectAndReflect(object, wasHitByThisObject, result))
        return false;

    ShipObject *const ship = ShipObject::getPlayerPilotedShip();
    SpaceManagersExternals::hooks().shipControllerRespondToCollision(*ship, result.m_deltaToMoveBack_p, result.m_newReflection_p, result.m_normalOfSurface_p);

    if (!s_isPlayingClientEffect && s_shipObjectClientEffectTemplate)
        playEffect(s_shipObjectClientEffectTemplate, result.m_pointOfCollision_p);
    s_isPlayingClientEffect = true;
    return true;
}

bool CollisionCallbacks::onHitDoCollisionWithPOBShipElseDoVisualsOnly(Object *const object, Object *const wasHitByThisObject)
{
    if (wasHitByThisObject->getPortalProperty() != 0)
        return onHitDoCollisionWith(object, wasHitByThisObject);
    return onHitDoVisualsOnly(object, wasHitByThisObject);
}

bool CollisionCallbacks::onDoCollisionWithTerrain(Object *const object)
{
    if (s_ignoreCollision)
        return false;
    if (ShipObject::getPlayerPilotedShip() != object)
        return false;

    CollisionCallbackManager::Result result;
    if (!CollisionCallbackManager::intersectAndReflectWithTerrain(object, result))
        return false;

    ShipObject *const ship = ShipObject::getPlayerPilotedShip();
    SpaceManagersExternals::hooks().shipControllerRespondToCollision(*ship, result.m_deltaToMoveBack_p, result.m_newReflection_p, result.m_normalOfSurface_p);

    if (!s_isPlayingClientEffect && s_shipObjectClientEffectTemplate)
        playEffect(s_shipObjectClientEffectTemplate, result.m_pointOfCollision_p);
    s_isPlayingClientEffect = true;
    return true;
}
