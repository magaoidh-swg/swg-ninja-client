// see SpaceEnvironment.h.
#include "SpaceEnvironment.h"

#include "AppearanceTemplateList.h"
#include "Camera.h"
#include "CelestialObject.h"
#include "CellProperty.h"
#include "ClientSpaceTerrainAppearance.h"
#include "Colors.h"
#include "CrcStrings.h"
#include "Light.h"
#include "Object.h"
#include "PlanetAppearance.h"
#include "RenderWorld.h"
#include "ShaderPrimitiveSorter.h"
#include "SkyBox6SidedAppearance.h"
#include "SkyBoxAppearance.h"
#include "SpaceTerrainAppearanceTemplate.h"
#include "StarAppearance.h"
#include "Texture.h"
#include "TextureList.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>

namespace
{
    using Zone = SpaceTerrainAppearanceTemplate;

    float s_keptElapsedTime = 0.0f;

    // a light joins the world (vtable +8) and the render world's pre scene lights
    Light *publishLight(Light *light)
    {
        light->addToWorld();
        RenderWorld::addPreSceneLight(*light);
        return light;
    }

    // the sky objects are drawn by the render world before the scene; planets use the camera centred list instead
    Object *publishSkyObject(Object *object)
    {
        RenderWorld::addPreSceneObject(*object);
        return object;
    }

    // the ambient light: Light(T_ambient, solid black) named "ambient light", its diffuse colour the zone's ambient
    // colour (the inline +0xa4 .. +0xcc stores)
    Light *createAmbientLight(Zone const &zone)
    {
        Light *const ambient = new Light(Light::T_ambient, VectorArgb::solidBlack);   // operator new(0x128)
        ambient->setDebugName("ambient light");
        ambient->setDiffuseColor(zone.getAmbientColor());
        return publishLight(ambient);
    }

    // parallel light `index`: "parallel light %i" (into 128 bytes), diffuse and specular
    // colours, aimed along the zone's direction
    Light *createParallelLight(Zone const &zone, int index)
    {
        VectorArgb const &diffuse = zone.getParallelLightDiffuseColor(index);
        VectorArgb const &specular = zone.getParallelLightSpecularColor(index);
        Vector const &aim = zone.getParallelLightDirection_w(index);

        Light *const sun = new Light(Light::T_parallel, VectorArgb::solidBlack);
        char label[128];
        _snprintf(label, sizeof(label) - 1, "parallel light %i", index);
        label[sizeof(label) - 1] = '\0';
        sun->setDebugName(label);
        sun->setDiffuseColor(diffuse);
        sun->setSpecularColor(specular);
        // yaw_o / pitch_o skip a zero angle (fcomp 0.0; test ah, 0x44)
        sun->yaw_o(SpaceEnvironment::computeYaw(aim));
        sun->pitch_o(SpaceEnvironment::computePitch(aim));
        return publishLight(sun);
    }

    // the fog and the environment texture (TextureList::fetch;
    // the cell keeps its own reference) of the world cell
    void dressWorldCell(Zone const &zone)
    {
        bool const fog = zone.getFogEnabled();
        PackedArgb const &fogColour = zone.getFogColor();
        float const fogDensity = zone.getFogDensity();
        CellProperty *const world = CellProperty::getWorldCellProperty();
        world->setFogEnabled(fog);
        world->setFogColor(fogColour);
        world->setFogDensity(fogDensity);

        Texture const *const environment = TextureList::fetch(zone.getEnvironmentTextureName());
        CellProperty::getWorldCellProperty()->setEnvironmentTexture(environment);
        if (environment != nullptr)
            environment->release();
    }

    // the "skybox" Object (operator new(0xa0)) when the texture mask is not empty: a cube map texture (TextureList::fetch
    // on a SkyBoxAppearance(texture, 1.0f), or a SkyBox6SidedAppearance(mask)
    Object *createSkyBox(Zone const &zone)
    {
        bool const cubeMap = zone.getSkyBoxCubeMap();
        char const *const mask = zone.getSkyBoxTextureNameMask().getString();
        if (*mask == '\0')
            return nullptr;

        Object *const sky = new Object;
        sky->setDebugName("skybox");
        if (!cubeMap)
        {
            sky->setAppearance(new SkyBox6SidedAppearance(mask));
        }
        else
        {
            Texture const *const cube = TextureList::fetch(mask);
            sky->setAppearance(new SkyBoxAppearance(cube, 1.0f));
            if (cube != nullptr)
                cube->release();
        }
        return publishSkyObject(sky);
    }

    // the "stars" Object with a StarAppearance(colour ramp, count, false) when the zone has stars
    Object *createStarField(Zone const &zone)
    {
        int const count = zone.getNumberOfStars();
        if (count <= 0)
            return nullptr;
        char const *const ramp = zone.getStarColorRampName().getString();
        Object *const stars = new Object;
        stars->setDebugName("stars");
        stars->setAppearance(new StarAppearance(ramp, count, false));   // operator new(0x168)
        return publishSkyObject(stars);
    }

    // celestial `index`: CelestialObject(back shader, back size, front shader, front size, true) at full alpha, aimed along its
    // direction
    Object *createCelestial(Zone const &zone, int index)
    {
        char const *const front = zone.getCelestialFrontShaderTemplateName(index).getString();
        float const frontSize = zone.getCelestialFrontSize(index);
        char const *const back = zone.getCelestialBackShaderTemplateName(index).getString();
        float const backSize = zone.getCelestialBackSize(index);
        Vector const &aim = zone.getCelestialDirection_w(index);

        CelestialObject *const body = new CelestialObject(back, backSize, front, frontSize, true);   // operator new(0xb8)
        body->setAlpha(1.0f);
        body->yaw_o(SpaceEnvironment::computeYaw(aim));
        body->pitch_o(SpaceEnvironment::computePitch(aim));
        return publishSkyObject(body);
    }

    // distant appearance `index` (a planet or moon): the template's appearance placed at its direction, turned by its
    // orientation, with the halo roll / scale of a PlanetAppearance (each when above 0), on the camera centred pre scene list
    Object *createDistantBody(Zone const &zone, int index)
    {
        char const *const appearanceName = zone.getDistantAppearanceTemplateName(index).getString();
        Vector const &where = zone.getDistantAppearanceDirection_w(index);
        Vector const &turn = zone.getDistantAppearanceOrientation_w(index);

        Object *const body = new Object;
        body->setAppearance(AppearanceTemplateList::createAppearance(appearanceName));
        body->setPosition_p(where);   // the translation floats, then positionChanged (vtable +0x50)
        body->yaw_o(turn.x);
        body->pitch_o(turn.y);
        body->roll_o(turn.z);

        // dynamic_cast<PlanetAppearance *>
        if (PlanetAppearance *const planet = dynamic_cast<PlanetAppearance *>(body->getAppearance()))
        {
            float const roll = zone.getPlanetHaloRoll(index);
            if (roll > 0.0f)
                planet->setHaloRoll(roll);
            float const scale = zone.getPlanetHaloScale(index);
            if (scale > 0.0f)
                planet->setHaloScale(scale);
        }

        RenderWorld::addPreSceneCameraObject(*body);
        return body;
    }

    // the destructor's tear down of one light / object: off the render world list, out of the world when it is in it, deleted
    void retireLight(Light *light)
    {
        RenderWorld::removePreSceneLight(*light);
        if (light->isInWorld())
            light->removeFromWorld();               // vtable +0xc
        delete light;
    }

    void retireObject(Object *object)
    {
        RenderWorld::removePreSceneObject(*object);   // either pre scene list
        if (object->isInWorld())
            object->removeFromWorld();
        delete object;
    }
}

// the yaw of a direction (and for a celestial) are fld x; fld z; fpatan; fst dword
float SpaceEnvironment::computeYaw(Vector const &direction)
{
    return X87::fpatanToFloat(direction.x, direction.z);
}

// the pitch: square and add on the FPU (z z + x x), take the root, then fpatan(-y, root).  The sequence is kept as the
// original's instructions so that every intermediate rounds to the precision control as it does there.
#if defined(_M_IX86)
__declspec(noinline) float SpaceEnvironment::computePitch(Vector const &direction)
{
    float const vx = direction.x;
    float const vy = direction.y;
    float const vz = direction.z;
    float pitch;
    __asm {
        fld dword ptr [vx]
        fld dword ptr [vz]
        fld st(0)
        fmul st(0), st(1)
        fld st(2)
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp st(2)
        fstp st(0)
        fsqrt
        fld dword ptr [vy]
        fchs
        fxch st(1)
        fpatan
        fstp dword ptr [pitch]
    }
    return pitch;
}
#else
float SpaceEnvironment::computePitch(Vector const &direction)
{
    double const dx = direction.x;
    double const dz = direction.z;
    double const across = std::sqrt(dz * dz + dx * dx);
    return static_cast<float>(std::atan2(-static_cast<double>(direction.y), across));
}
#endif

SpaceEnvironment::SpaceEnvironment(ClientSpaceTerrainAppearance const &owner)
    : m_clientSpaceTerrainAppearance(owner),
      m_lightVector(new LightVector),                      // +0x08, operator new(0xc)
      m_parallelLightVector(new LightVector),              // +0x0c
      m_objectVector(new ObjectVector),                    // +0x10
      m_objectsToDisableForHyperspace(new ObjectVector)    // +0x14
{
    m_clearColor.r = 0;
    m_clearColor.g = 0;
    m_clearColor.b = 0;
    RenderWorld::setClearDepthAndStencilBeforeResolve(true);

    Zone const &zone = *owner.getSpaceTerrainAppearanceTemplate();   // appearance +4
    m_clearColor = zone.getClearColor();

    // the lights: the ambient one, then one per parallel light; the parallel ones are also kept apart
    m_lightVector->push_back(createAmbientLight(zone));
    int const parallelCount = zone.getNumberOfParallelLights();
    for (int index = 0; index < parallelCount; ++index)
    {
        Light *const sun = createParallelLight(zone, index);
        m_lightVector->push_back(sun);
        m_parallelLightVector->push_back(sun);
    }

    dressWorldCell(zone);

    // the sky: box, stars, the celestials, then the distant bodies, which hyperspace hides
    if (Object *const sky = createSkyBox(zone))
        m_objectVector->push_back(sky);
    if (Object *const stars = createStarField(zone))
        m_objectVector->push_back(stars);

    int const celestialCount = zone.getNumberOfCelestials();
    for (int index = 0; index < celestialCount; ++index)
        m_objectVector->push_back(createCelestial(zone, index));

    int const distantCount = zone.getNumberOfDistantAppearances();
    for (int index = 0; index < distantCount; ++index)
    {
        Object *const body = createDistantBody(zone, index);
        m_objectVector->push_back(body);
        m_objectsToDisableForHyperspace->push_back(body);
    }
}

// the lights, then the objects; the parallel list pointer is cleared (+0xc := 0)
SpaceEnvironment::~SpaceEnvironment()
{
    RenderWorld::setClearDepthAndStencilBeforeResolve(false);

    for (Light *const light : *m_lightVector)
        retireLight(light);
    delete m_lightVector;
    delete m_parallelLightVector;
    m_parallelLightVector = nullptr;

    for (Object *const object : *m_objectVector)
        retireObject(object);
    delete m_objectVector;
    delete m_objectsToDisableForHyperspace;
}

// Object::alter (vtable +0x10, its result dropped) for every sky object; the elapsed time is kept for render
void SpaceEnvironment::alter(float elapsedTime)
{
    for (Object *const object : *m_objectVector)
        object->alter(elapsedTime);
    s_keptElapsedTime = elapsedTime;
}

// every celestial (dynamic_cast) is updated with the kept time, the sorter's camera and
// its far plane (Camera +0xfc)
void SpaceEnvironment::render() const
{
    for (Object *const object : *m_objectVector)
    {
        CelestialObject *const body = dynamic_cast<CelestialObject *>(object);
        if (body == nullptr)
            continue;
        Camera const &viewer = ShaderPrimitiveSorter::getCurrentCamera();
        body->update(s_keptElapsedTime, viewer, viewer.getFarPlane());
    }
}

float SpaceEnvironment::getLastAlterTime() { return s_keptElapsedTime; }

void SpaceEnvironment::addEnvironmentObject(Object &object)
{
    m_objectVector->push_back(publishSkyObject(&object));
}

// Object::setActive(false) (vtable +0x30) on the distant bodies
void SpaceEnvironment::disableEnvironmentForHyperspace()
{
    for (Object *const body : *m_objectsToDisableForHyperspace)
    {
        if (body != nullptr)
            body->setActive(false);
    }
}
