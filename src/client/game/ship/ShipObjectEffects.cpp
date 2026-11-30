// ShipObjectEffects.cpp -- see ShipObjectEffects.h.
#include "ShipObjectEffects.h"

#include "Appearance.h"
#include "ClientObject.h"
#include "DebugFlags.h"
#include "CreatureObject.h"
#include "Game.h"
#include "Transform.h"
#include "Fatal.h"
#include "ShipChassis.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentAttachmentManager.h"
#include "ShipObject.h"
#include "ShipObjectAttachments.h"
#include "ShipObjectExternals.h"
#include "TangibleObject.h"
#include "X87Precision.h"

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }

    ShipObjectEffects::Backend *s_backend = 0;
    bool s_effectsInstalled = false;
    bool s_showFlybySphere = false;                // "ClientGame/ShipObject" "showFlybySphere"
    bool s_useTargetAppearanceEffects = false;     // "ClientGame/ShipObject" "useTargetAppearanceEffects"

    const int kNoSlot = 0x70;   // ShipChassisSlotType::SCST_num_types

    // the default backend: every effect creating step logs UNIMPLEMENTED once and does nothing
    struct NullBackend : public ShipObjectEffects::Backend
    {
        virtual void initialize(ShipObject &) { ShipObjectExternals::unimplemented("ShipObjectEffects::initialize: fly by SoundTemplate of the chassis (SoundTemplateList::fetch)"); }
        virtual void updateComponentState(ShipObject &, TangibleObject &, int, float, float) { ShipObjectExternals::unimplemented("ShipObjectEffects::updateComponentState: engine damage effects"); }
        virtual void updateEngineEffects(ShipObject &, float, float, bool) { ShipObjectExternals::unimplemented("ShipObjectEffects::updateEngineEffects: thruster / booster effects and sounds"); }
        virtual void resetEngineEffects(ShipObject &, ClientObject &, int) { ShipObjectExternals::unimplemented("ShipObjectEffects::resetEngineEffects: thruster effect creation"); }
        virtual void removeThrusterEffects(ShipObject &) { ShipObjectExternals::unimplemented("ShipObjectEffects::removeThrusterEffects"); }
        virtual void removeBoosterEffect(ShipObject &) { ShipObjectExternals::unimplemented("ShipObjectEffects::removeBoosterEffect"); }
        virtual void resetContrails(ShipObject &) { ShipObjectExternals::unimplemented("ShipObjectEffects::resetContrails: swoosh contrails"); }
        virtual void updateFlybySounds(ShipObject &, float) { ShipObjectExternals::unimplemented("ShipObjectEffects::updateFlybySounds"); }
        virtual void updateGlowLists(ShipObject &) { ShipObjectExternals::unimplemented("ShipObjectEffects::updateGlowLists: engine / booster glow objects"); }
        virtual void releaseEffectsForSlot(ShipObject &, int) { ShipObjectExternals::unimplemented("ShipObjectEffects::releaseEffectsForSlot"); }
        virtual Object *createTargetAppearanceObject(ShipObject &, bool) { ShipObjectExternals::unimplemented("ShipObjectEffects: target appearance object (with its tables)"); return 0; }
        virtual Object *createTargetAcquiredObject(ShipObject &, bool) { ShipObjectExternals::unimplemented("ShipObjectEffects: target acquired appearance object (with its tables)"); return 0; }
        virtual bool createAcquiringEffect(ShipObject &) { ShipObjectExternals::unimplemented("ShipObjectEffects: target acquiring ClientEffect (with its tables)"); return false; }
        virtual void destroyAcquiringEffect(ShipObject &) {}
        virtual void playTargetAppearanceEffect(ShipObject &, bool, bool) { ShipObjectExternals::unimplemented("ShipObjectEffects: target on / off ClientEffect (with its tables)"); }
        virtual Object *createComponentBlip(ShipObject &, Object &, const Transform *, float) { ShipObjectExternals::unimplemented("ShipObjectEffects: component target blip"); return 0; }
        virtual void playTargetSound(ShipObject &, TargetSound sound)
        {
            ShipObjectExternals::unimplemented(sound == TS_targetOn ? "ShipTargetAppearanceManager target on sound"
                                               : sound == TS_acquiring ? "ShipTargetAppearanceManager target acquiring sound"
                                                                       : "ShipTargetAppearanceManager target acquired sound");
        }
    };

    ShipObjectEffects::Backend &backend()
    {
        static NullBackend nullBackend;
        return s_backend ? *s_backend : nullBackend;
    }

    void killWatched(ShipObjectEffects::ObjectWatcher &watcher)   // (**(vtable + 0x18))() on the watched object, then the watcher is nulled
    {
        Object *const object = watcher.getPointer();
        if (object)
        {
            object->kill();
            watcher = static_cast<Object *>(0);
        }
    }
}

void ShipObjectEffects::setBackend(Backend *backend) { s_backend = backend; }
ShipObjectEffects::Backend *ShipObjectEffects::getBackend() { return s_backend; }
void ShipObjectEffects::setHideAllTargetEffects(bool hide) { s_useTargetAppearanceEffects = !hide; }
bool ShipObjectEffects::getUseTargetAppearanceEffects() { return s_useTargetAppearanceEffects; }

// The first construction runs: the debug flags showFlybySphere and useTargetAppearanceEffects are registered.
ShipObjectEffects::ShipObjectEffects(ShipObject &ship)
    : m_ship(&ship),
      m_contrails(new WatcherVector),
      m_targetAppearanceObject(),
      m_targetComponentAppearances(0),
      m_targetAppearanceActive(false),
      m_targetComponentSlot(kNoSlot),
      m_targetAppearanceUseParentOrientation(true),
      m_targetAppearanceSilhouetteDistance(1.0f),
      m_targetAcquiredAppearanceObject(),
      m_targetAcquiringEffectExists(false),
      m_targetAcquiringEffectTimer(1.0f)
{
    if (!s_effectsInstalled)
    {
        s_effectsInstalled = true;
        DebugFlags::registerFlag(s_showFlybySphere, "ClientGame/ShipObject", "showFlybySphere");
        DebugFlags::registerFlag(s_useTargetAppearanceEffects, "ClientGame/ShipObject", "useTargetAppearanceEffects");
    }
}

ShipObjectEffects::~ShipObjectEffects()
{
    if (m_ship)
        backend().destroy(*m_ship);   // the effect half's objects of (thrusters, booster sound, fly by template, contrail / glow lists)
    m_ship = 0;
    removeThrusterEffects();
    delete m_contrails;
    m_contrails = 0;
    delete m_targetComponentAppearances;
    m_targetComponentAppearances = 0;
    removeAllTargetingEffects();
}

void ShipObjectEffects::initialize() { backend().initialize(*m_ship); }

void ShipObjectEffects::updateComponentState(TangibleObject *tangibleObject, int chassisSlot, float oldDamageLevel, float currentDamageLevel)
{
    if (tangibleObject)
        backend().updateComponentState(*m_ship, *tangibleObject, chassisSlot, oldDamageLevel, currentDamageLevel);
}

// the engine throttle (current speed over the maximum engine speed times the chassis modifier and the engine efficiency, [0, 1]) drives the
// thruster effects; the effects themselves are the backend's business
void ShipObjectEffects::updateEngineEffects(float elapsedTime)
{
    const float speed = m_ship->getCurrentSpeed();
    const float efficiency = m_ship->getComponentEfficiencyGeneral(ShipChassisSlotType::SCST_engine);
    const float modifier = static_cast<float>(r(static_cast<double>(m_ship->getChassisSpeedMaximumModifier()) * static_cast<double>(efficiency)));
    const float maximum = static_cast<float>(r(static_cast<double>(m_ship->getEngineSpeedMaximum()) * static_cast<double>(modifier)));
    float throttle = 0.0f;
    if (maximum > 0.0f)
    {
        throttle = static_cast<float>(r(static_cast<double>(speed) / static_cast<double>(maximum)));
        if (throttle < 0.0f)
            throttle = 0.0f;
        else if (1.0f < throttle)
            throttle = 1.0f;
    }
    const bool engineOn = m_ship->isComponentFunctional(ShipChassisSlotType::SCST_engine);
    backend().updateEngineEffects(*m_ship, elapsedTime, throttle, engineOn);
}

// only engine (component type 1) and booster (type 6) children get effects
void ShipObjectEffects::resetEngineEffects(ClientObject *child, int chassisSlot)
{
    const int type = ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot));
    if (child && (type == 1 || type == 6))
        backend().resetEngineEffects(*m_ship, *child, chassisSlot);
}

void ShipObjectEffects::removeThrusterEffects() { if (m_ship) backend().removeThrusterEffects(*m_ship); }
void ShipObjectEffects::removeBoosterEffect() { backend().removeBoosterEffect(*m_ship); }

void ShipObjectEffects::clearContrails()   // every contrail object is killed, the list emptied
{
    if (m_contrails)
    {
        for (WatcherVector::iterator i = m_contrails->begin(); i != m_contrails->end(); ++i)
            if (i->getPointer())
                i->getPointer()->kill();
        m_contrails->clear();
    }
}

void ShipObjectEffects::resetContrails() { backend().resetContrails(*m_ship); }
void ShipObjectEffects::updateFlybySounds(float elapsedTime) { backend().updateFlybySounds(*m_ship, elapsedTime); }
void ShipObjectEffects::updateGlowLists() { backend().updateGlowLists(*m_ship); }
void ShipObjectEffects::releaseEffectsForSlot(int chassisSlot) { backend().releaseEffectsForSlot(*m_ship, chassisSlot); }

// the target appearance object exists exactly while the target appearance is active
void ShipObjectEffects::setTargetAppearanceObjectActive(bool active)
{
    const bool wholeShip = m_targetComponentSlot == kNoSlot;
    if (!active)
    {
        killWatched(m_targetAppearanceObject);
    }
    else if (!m_targetAppearanceObject.getPointer())
    {
        Object *const object = backend().createTargetAppearanceObject(*m_ship, wholeShip);
        m_targetAppearanceObject = object;
        backend().getTargetAppearanceParameters(*m_ship, m_targetAppearanceSilhouetteDistance, m_targetAppearanceUseParentOrientation);   // +0x2c, +0x28
    }
}

void ShipObjectEffects::setTargetAppearanceActive(bool active)
{
    const bool wholeShip = m_targetComponentSlot == kNoSlot;
    if (m_targetAppearanceActive == active)
        return;
    setTargetAppearanceObjectActive(active);
    if (s_useTargetAppearanceEffects)
        backend().playTargetAppearanceEffect(*m_ship, active, wholeShip);
    if (active)
        backend().playTargetSound(*m_ship, Backend::TS_targetOn);   // not gated by the debug flag
    m_targetAppearanceActive = active;
}

// targets a component slot of a capital ship (the blips are attached at the hit range hardpoints of the component, else at its attached
// objects); any other slot, or a ship that is not a capital ship, removes the blips
void ShipObjectEffects::setTargetAppearanceSlot(int chassisSlot)
{
    ShipObject &ship = *m_ship;
    const int got = ship.getGameObjectType();
    if ((got == 0x20000002 || got == 0x20000003) && chassisSlot != kNoSlot)
    {
        if (m_targetComponentAppearances == 0 || chassisSlot != m_targetComponentSlot)
        {
            setTargetAppearanceSlot(kNoSlot);
            if (!m_targetComponentAppearances)
                m_targetComponentAppearances = new WatcherVector;
            if (m_targetComponentAppearances->empty())
            {
                bool created = false;
                const uint32_t componentCrc = ship.getComponentCrc(chassisSlot);
                const float hitRange = ShipComponentAttachmentManager::getComponentHitRange(ship.getChassisType(), componentCrc, chassisSlot);
                if (hitRange > 0.0f)
                {
                    const ShipComponentAttachmentManager::HardpointVector &extra =
                        ShipComponentAttachmentManager::getExtraHardpointsForComponent(ship.getChassisType(), componentCrc, chassisSlot);
                    for (ShipComponentAttachmentManager::HardpointVector::const_iterator i = extra.begin(); i != extra.end(); ++i)
                    {
                        Transform hardpointTransform;
                        Appearance *const appearance = ship.getAppearance();
                        if (!appearance || !appearance->findHardpoint(*i, hardpointTransform))
                        {
                            const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship.getChassisType());
                            Warning("ShipObject chassis [%s] has no hardpoint [%s] as specified in ShipComponentAttachmentManager", chassis ? chassis->getName().getString() : "INVALID!",
                                    i->getString());
                        }
                        else
                        {
                            Object *const blip = backend().createComponentBlip(ship, ship, &hardpointTransform, static_cast<float>(r(static_cast<double>(hitRange) * 0.25)));
                            if (blip)
                            {
                                m_targetComponentAppearances->push_back(ObjectWatcher(blip));
                                created = true;
                            }
                        }
                    }
                    if (created)
                    {
                        m_targetComponentSlot = chassisSlot;
                        return;
                    }
                }
                else
                    Warning("ShipObject invalid hit range [%f]", static_cast<double>(hitRange));

                // no hit range blips: one blip on every attached object of the component
                const ShipObjectAttachments::WatcherVector *const attached = ship.getShipObjectAttachments().getComponentAttachments(chassisSlot);
                if (attached)
                {
                    for (ShipObjectAttachments::WatcherVector::const_iterator i = attached->begin(); i != attached->end(); ++i)
                    {
                        Object *const parent = i->getPointer();
                        if (!parent)
                            continue;
                        const float scale = static_cast<float>(r(static_cast<double>(parent->getAppearanceSphereRadius()) * 0.25));
                        Object *const blip = backend().createComponentBlip(ship, *parent, 0, scale);
                        if (blip)
                            m_targetComponentAppearances->push_back(ObjectWatcher(blip));
                    }
                }
            }
        }
    }
    else if (m_targetComponentAppearances)
    {
        for (WatcherVector::iterator i = m_targetComponentAppearances->begin(); i != m_targetComponentAppearances->end(); ++i)
            if (i->getPointer())
                i->getPointer()->kill();
        m_targetComponentAppearances->clear();
    }
    m_targetComponentSlot = chassisSlot;
}

// the missile acquiring effect (a ClientEffect on the ship) is created when the previous countdown has run out; the countdown length is
// the acquisition time of the missile
void ShipObjectEffects::setTargetAcquiringActive(bool active, float acquisitionTime)
{
    if (active)
    {
        if (m_targetAcquiringEffectTimer.isExpired() && !m_targetAcquiringEffectExists && m_targetComponentSlot == kNoSlot)
        {
            if (backend().createAcquiringEffect(*m_ship))
            {
                m_targetAcquiringEffectExists = true;
                m_targetAcquiringEffectTimer.setElapsedTime(0.0f);
            }
        }
        backend().playTargetSound(*m_ship, Backend::TS_acquiring);   // on every call with active
        m_targetAcquiringEffectTimer.setExpireTime(acquisitionTime);
        return;
    }
    if (m_targetAcquiringEffectExists)
    {
        backend().destroyAcquiringEffect(*m_ship);
        m_targetAcquiringEffectExists = false;
    }
}

// the acquired appearance object exists exactly while the target is acquired
void ShipObjectEffects::setTargetAcquiredActive(bool active)
{
    if (!active)
    {
        killWatched(m_targetAcquiredAppearanceObject);
        return;
    }
    if (!m_targetAcquiredAppearanceObject.getPointer())
    {
        Object *const object = backend().createTargetAcquiredObject(*m_ship, m_targetComponentSlot == kNoSlot);
        m_targetAcquiredAppearanceObject = object;
    }
    backend().playTargetSound(*m_ship, Backend::TS_acquired);   // also when the object already exists
}

// the target appearance, the acquiring effect and the acquired appearance are all switched off
void ShipObjectEffects::removeAllTargetingEffects()
{
    setTargetAppearanceObjectActive(false);
    setTargetAcquiringActive(false, 0.0f);
    setTargetAcquiredActive(false);
}

// while the ship was drawn this frame the target appearance object stands at the ship's intercept point, moved the silhouette distance towards the player
// (towards the point itself when the player sits on it), facing the player unless it keeps the ship's orientation; the acquired object stands at the intercept point.
// The countdown of the acquiring effect runs on the frame time.
void ShipObjectEffects::updateTargetAppearance(float elapsedTime)
{
    const Appearance *const appearance = m_ship->getAppearance();                                  // +0x28
    if (appearance && appearance->getRenderedThisFrame())
    {
        const Vector intercept_w = ShipObject::getTargetInterceptPosition_w(0.0f, *m_ship);
        Object *const target = m_targetAppearanceObject.getPointer();                               // +0x18
        const Object *const player = Game::getPlayerCreature();
        if (target && player)
        {
            const Transform &playerTransform = player->getTransform_o2w();
            const Vector playerPosition(playerTransform.matrix[0][3], playerTransform.matrix[1][3], playerTransform.matrix[2][3]);   // +0xc / +0x1c / +0x2c
            Vector toward(static_cast<float>(r(static_cast<double>(intercept_w.x) - playerPosition.x)), static_cast<float>(r(static_cast<double>(intercept_w.y) - playerPosition.y)),
                          static_cast<float>(r(static_cast<double>(intercept_w.z) - playerPosition.z)));
            Vector position = intercept_w;
            if (toward.normalize())
            {
                const double s = m_targetAppearanceSilhouetteDistance;                             // +0x2c
                const float y = static_cast<float>(r(static_cast<double>(toward.y) * s));            // stored
                const float z = static_cast<float>(r(static_cast<double>(toward.z) * s));            // stored
                position = Vector(static_cast<float>(r(static_cast<double>(intercept_w.x) + r(static_cast<double>(toward.x) * s))),
                                  static_cast<float>(r(static_cast<double>(intercept_w.y) + y)), static_cast<float>(r(static_cast<double>(intercept_w.z) + z)));
            }
            if (const Object *const parent = target->getAttachedTo())                               // +0x34
                position = parent->getTransform_o2w().rotateTranslate_p2l(position);
            target->setPosition_p(position);
            if (!m_targetAppearanceUseParentOrientation)                                            // +0x28
            {
                Transform transform = target->getTransform_o2p();                                   // the rotation reset, the cache flag, rotationChanged (+0x54)
                transform.resetRotate_l2p();
                target->setTransform_o2p(transform);
                target->lookAt_w(playerPosition);
            }
        }
        if (Object *const acquired = m_targetAcquiredAppearanceObject.getPointer())                 // +0x34
        {
            if (const Object *const parent = acquired->getAttachedTo())
                acquired->setPosition_p(parent->getTransform_o2w().rotateTranslate_p2l(intercept_w));   // positionChanged (+0x50)
            else
                acquired->setPosition_p(intercept_w);
        }
    }
    m_targetAcquiringEffectTimer.setElapsedTime(static_cast<float>(r(static_cast<double>(elapsedTime) + static_cast<double>(m_targetAcquiringEffectTimer.getElapsedTime()))));
}
