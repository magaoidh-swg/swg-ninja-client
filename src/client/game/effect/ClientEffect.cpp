// ClientEffect.cpp -- see ClientEffect.h.
#include "ClientEffect.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "CellProperty.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectTemplate.h"
#include "ClientWorld.h"
#include "Colors.h"
#include "Fatal.h"
#include "GameCamera.h"
#include "Light.h"
#include "MemoryBlockManagedObject.h"
#include "ParticleEffectAppearance.h"
#include "ParticleMath.h"
#include "RenderWorld.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const float cms_unsetScaleOverride = -1.0f;   // 0xbf800000 in the constructor

    // The attenuation block of a Light is not exposed by Light.h; the offsets are public constants (Light::OffsetAttenuation = 0x100), the original
    // constructor writes them directly: [0x40] constant, [0x41] linear, [0x42] quadratic.
    void setLightAttenuation(Light &light, float constant, float linear, float quadratic)
    {
        float *const attenuation = reinterpret_cast<float *>(reinterpret_cast<unsigned char *>(&light) + Light::OffsetAttenuation);
        attenuation[0] = constant;
        attenuation[1] = linear;
        attenuation[2] = quadratic;
    }

    // `(*(m_scaleOverride) == -1.0 || <= 0.0) ? (min <= max ? random in [min, max] : 1.0) : override` of both execute() functions
    float chooseScale(float scaleOverride, float minScale, float maxScale)
    {
        if (scaleOverride == cms_unsetScaleOverride || scaleOverride <= 0.0f)
        {
            float scale = 1.0f;
            if (minScale <= maxScale)
                scale = ParticleMath::randomRange(minScale, maxScale);
            return scale;
        }
        return scaleOverride;
    }

    Appearance *createEffectAppearance(const ClientEffectTemplate::CreateAppearanceFunc &func, bool useRenderEnableFlags, ParticleEffectAppearance *&particleEffectAppearance)
    {
        particleEffectAppearance = nullptr;
        if (!func.appearanceTemplate)
            return nullptr;
        Appearance *const appearance = func.appearanceTemplate->createAppearance();
        if (!appearance)
            return nullptr;
        appearance->useRenderEffectsFlag(useRenderEnableFlags);
        //-- turn off auto deletion of particle systems (the ClientEffectManager manages the lifetimes)
        particleEffectAppearance = ParticleEffectAppearance::asParticleEffectAppearance(appearance);
        if (particleEffectAppearance)
            particleEffectAppearance->setAutoDelete(false);
        return appearance;
    }

    void applyPlaybackRate(const ClientEffectTemplate::CreateAppearanceFunc &func, ParticleEffectAppearance *particleEffectAppearance)
    {
        if (func.minPlaybackRate <= func.maxPlaybackRate)
        {
            const float playbackRate = ParticleMath::randomRange(func.minPlaybackRate, func.maxPlaybackRate);
            if (particleEffectAppearance)
                particleEffectAppearance->setPlayBackRate(playbackRate);
        }
    }
}

// ======================================================================================================================================================
// ClientEffect

ClientEffect::ClientEffect(const ClientEffectTemplate *clientEffectTemplate) :
    m_clientEffectTemplate(clientEffectTemplate),
    m_scaleOverride(cms_unsetScaleOverride),
    m_useRenderEnableFlags(true)
{
    m_clientEffectTemplate->fetch();
}

ClientEffect::~ClientEffect()
{
    m_clientEffectTemplate->release();
}

void ClientEffect::setUniformScale(float scale) { m_scaleOverride = scale; }

void ClientEffect::setUseRenderEnableFlags(bool use) { m_useRenderEnableFlags = use; }

void ClientEffect::shakeCamera(const Vector &objectPosition_w, float falloff, float time, float magnitude, float frequency)
{
    ClientEffectExternals::Hooks &hooks = ClientEffectExternals::hooks();
    if (!hooks.getScreenShake())          // CuiPreferences::getScreenShake
        return;
    GameCamera *const camera = dynamic_cast<GameCamera *>(hooks.getCamera());   // Game::getCamera
    if (!camera)
        return;
    const Vector cameraPosition_w = camera->getTransform_o2w().getPosition_p();
    const float distanceSquared = cameraPosition_w.magnitudeBetweenSquared(objectPosition_w);
    const float falloffSquared = falloff * falloff;
    if (distanceSquared < falloffSquared)
    {
        const float ratio = 1.0f - distanceSquared / falloffSquared;
        camera->shake(Vector::unitX, time, ratio * magnitude, frequency);       // the original multiplies (1 - d / f^2) * magnitude
    }
}

void ClientEffect::playForceFeedbackEffect(const Vector &effectPosition, const Vector &playerPosition, const ForceFeedbackEffectTemplate *forceFeedbackTemplate, int iterations, float range) const
{
    if (effectPosition.magnitudeBetween(playerPosition) < range && forceFeedbackTemplate)
        ClientEffectExternals::hooks().playForceFeedbackTemplate(forceFeedbackTemplate, iterations);
}

// ======================================================================================================================================================
// PositionClientEffect

PositionClientEffect::PositionClientEffect(const ClientEffectTemplate *clientEffectTemplate, const CellProperty *cell, const Vector &position, const Vector &up) :
    ClientEffect(clientEffectTemplate),
    m_cell(cell),
    m_position(position),
    m_up(up)
{
}

PositionClientEffect::~PositionClientEffect() {}

void PositionClientEffect::execute()
{
    ClientEffectExternals::Hooks &hooks = ClientEffectExternals::hooks();
    const ClientEffectTemplate &clientEffectTemplate = *m_clientEffectTemplate;

    const Vector position_w = (m_cell == CellProperty::getWorldCellProperty()) ? m_position : m_cell->getOwner().rotateTranslate_o2w(m_position);

    //-- create the appearances
    for (ClientEffectTemplate::CreateAppearanceList::const_iterator i = clientEffectTemplate.m_cpaFuncs.begin(); i != clientEffectTemplate.m_cpaFuncs.end(); ++i)
    {
        ParticleEffectAppearance *particleEffectAppearance = nullptr;
        Appearance *const appearance = createEffectAppearance(*i, m_useRenderEnableFlags, particleEffectAppearance);
        if (!appearance)
            continue;

        //-- create the object
        Object *const object = new MemoryBlockManagedObject();
        object->setAppearance(appearance);
        object->setParentCell(const_cast<CellProperty *>(m_cell));
        CellProperty::setPortalTransitionsEnabled(false);
        object->setPosition_p(m_position);
        CellProperty::setPortalTransitionsEnabled(true);
        RenderWorld::addObjectNotifications(*object);
        object->addNotification(ClientWorld::getIntangibleNotification());
        object->addToWorld();

        const float finalScale = chooseScale(m_scaleOverride, i->minScale, i->maxScale);
        appearance->setScale(Vector(finalScale, finalScale, finalScale));

        applyPlaybackRate(*i, particleEffectAppearance);

        //-- hand the particle system off to the manager, which controls its lifetime
        ClientEffectManager::addManagedParticleSystem(object, nullptr, CrcLowerString::getEmpty(), Transform::identity, i->timeInSeconds, i->softParticleTerminate);
    }

    //-- create the sounds
    for (ClientEffectTemplate::PlaySoundList::const_iterator i = clientEffectTemplate.m_psFuncs.begin(); i != clientEffectTemplate.m_psFuncs.end(); ++i)
        if (!i->soundTemplateName.empty())
            hooks.playSound(i->soundTemplateName.c_str(), position_w, m_cell);

    //-- create the lights
    for (ClientEffectTemplate::CreateLightList::const_iterator i = clientEffectTemplate.m_clFuncs.begin(); i != clientEffectTemplate.m_clFuncs.end(); ++i)
    {
        const PackedRgb color(i->r, i->g, i->b);
        Light *const light = new Light(Light::T_point, color.convert(1.0f));          // a point light (type 3), PackedRgb::convert
        setLightAttenuation(*light, i->constantAttenuation, i->linearAttenuation, i->quadraticAttenuation);
        light->setRange(i->range);
        light->setParentCell(const_cast<CellProperty *>(m_cell));
        CellProperty::setPortalTransitionsEnabled(false);
        light->setPosition_p(m_position);
        CellProperty::setPortalTransitionsEnabled(true);
        ClientWorld::addLight(light);

        //-- hand the light to the manager, which controls its lifetime
        ClientEffectManager::addManagedLight(light, nullptr, CrcLowerString::getEmpty(), Transform::identity, i->timeInSeconds);
    }

    //-- shake the camera (only the first shake is applied)
    if (!clientEffectTemplate.m_csFuncs.empty())
    {
        const ClientEffectTemplate::CameraShakeFunc &shake = clientEffectTemplate.m_csFuncs.front();
        shakeCamera(position_w, shake.falloffRadius, shake.timeInSeconds, shake.magnitudeInMeters, shake.frequencyInHz);
    }

    //-- play the force feedback effects
    Object *const player = hooks.getPlayerCreature();
    if (!player)
        return;
    Object *const ship = hooks.getPlayerPilotedShip();
    Object *const currentPlayerObject = ship ? ship : player;
    for (ClientEffectTemplate::ForceFeedbackList::const_iterator i = clientEffectTemplate.m_ffbFuncs.begin(); i != clientEffectTemplate.m_ffbFuncs.end(); ++i)
        playForceFeedbackEffect(position_w, currentPlayerObject->getTransform_o2w().getPosition_p(), i->forceFeedbackTemplate, i->iterations, i->range);
}

// ======================================================================================================================================================
// ObjectClientEffect

ObjectClientEffect::ObjectClientEffect(const ClientEffectTemplate *clientEffectTemplate, Object *object, const CrcLowerString &hardpoint) :
    ClientEffect(clientEffectTemplate),
    m_object(object),
    m_hardPoint(hardpoint),
    m_transform()
{
}

ObjectClientEffect::ObjectClientEffect(const ClientEffectTemplate *clientEffectTemplate, Object *object, const Transform &transform) :
    ClientEffect(clientEffectTemplate),
    m_object(object),
    m_hardPoint(CrcLowerString::getEmpty()),
    m_transform(transform)
{
}

ObjectClientEffect::~ObjectClientEffect() {}

void ObjectClientEffect::execute()
{
    ClientEffectExternals::Hooks &hooks = ClientEffectExternals::hooks();
    const ClientEffectTemplate &clientEffectTemplate = *m_clientEffectTemplate;

    //-- determine the hardpoint transform if needed
    Transform hardpointToObjectTransform;
    const char *const hardpointString = m_hardPoint.getString();
    const bool hardpointNameValid = hardpointString && *hardpointString;
    if (!hardpointNameValid)
    {
        hardpointToObjectTransform = m_transform;
    }
    else
    {
        //-- don't show the effect if it was called on a missing hardpoint
        const Appearance *const objectAppearance = m_object->getAppearance();
        if (!objectAppearance)
            return;
        if (!objectAppearance->findHardpoint(m_hardPoint, hardpointToObjectTransform))
            return;
    }

    //-- shake the camera (only the first shake is applied)
    if (!clientEffectTemplate.m_csFuncs.empty())
    {
        const ClientEffectTemplate::CameraShakeFunc &shake = clientEffectTemplate.m_csFuncs.front();
        shakeCamera(m_object->getTransform_o2w().getPosition_p(), shake.falloffRadius, shake.timeInSeconds, shake.magnitudeInMeters, shake.frequencyInHz);
    }

    //-- create the appearances
    for (ClientEffectTemplate::CreateAppearanceList::const_iterator i = clientEffectTemplate.m_cpaFuncs.begin(); i != clientEffectTemplate.m_cpaFuncs.end(); ++i)
    {
        ParticleEffectAppearance *particleEffectAppearance = nullptr;
        Appearance *const appearance = createEffectAppearance(*i, m_useRenderEnableFlags, particleEffectAppearance);
        if (!appearance)
            continue;

        //-- create the object
        Object *const object = new MemoryBlockManagedObject();
        object->setAppearance(appearance);
        RenderWorld::addObjectNotifications(*object);
        object->attachToObject_w(m_object, true);
        object->setTransform_o2p(hardpointToObjectTransform);

        const float finalScale = chooseScale(m_scaleOverride, i->minScale, i->maxScale);
        appearance->setScale(Vector(finalScale, finalScale, finalScale));

        applyPlaybackRate(*i, particleEffectAppearance);

        //-- hand the particle system off to the manager, which controls its lifetime
        ClientEffectManager::addManagedParticleSystem(object, m_object, m_hardPoint, m_transform, i->timeInSeconds, i->softParticleTerminate);
    }

    //-- create the sounds
    for (ClientEffectTemplate::PlaySoundList::const_iterator i = clientEffectTemplate.m_psFuncs.begin(); i != clientEffectTemplate.m_psFuncs.end(); ++i)
    {
        if (i->soundTemplateName.empty())
            continue;
        hooks.attachSound(i->soundTemplateName.c_str(), *m_object, hardpointNameValid ? hardpointString : nullptr);
    }

    //-- create the lights
    for (ClientEffectTemplate::CreateLightList::const_iterator i = clientEffectTemplate.m_clFuncs.begin(); i != clientEffectTemplate.m_clFuncs.end(); ++i)
    {
        const PackedRgb color(i->r, i->g, i->b);
        Light *const light = new Light(Light::T_point, color.convert(1.0f));
        setLightAttenuation(*light, i->constantAttenuation, i->linearAttenuation, i->quadraticAttenuation);
        light->setRange(i->range);
        light->attachToObject_w(m_object, true);
        light->setTransform_o2p(hardpointToObjectTransform);

        //-- hand the light to the manager, which controls its lifetime
        ClientEffectManager::addManagedLight(light, m_object, m_hardPoint, m_transform, i->timeInSeconds);
    }

    //-- play the force feedback effects
    Object *const player = hooks.getPlayerCreature();
    if (!player)
        return;
    Object *const ship = hooks.getPlayerPilotedShip();
    Object *const currentPlayerObject = ship ? ship : player;
    for (ClientEffectTemplate::ForceFeedbackList::const_iterator i = clientEffectTemplate.m_ffbFuncs.begin(); i != clientEffectTemplate.m_ffbFuncs.end(); ++i)
        playForceFeedbackEffect(m_object->getTransform_o2w().getPosition_p(), currentPlayerObject->getTransform_o2w().getPosition_p(), i->forceFeedbackTemplate, i->iterations, i->range);
}

SWG_ORIGINAL_LAYOUT(sizeof(ClientEffect) == 0x10, "ClientEffect is 0x10 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(PositionClientEffect) == 0x2c, "PositionClientEffect is 0x2c bytes (MemoryBlockManager element size)");
SWG_ORIGINAL_LAYOUT(sizeof(ObjectClientEffect) == 0x48, "ObjectClientEffect is 0x48 bytes (MemoryBlockManager element size)");
