// LightningAppearance.cpp -- see LightningAppearance.h.
//
// The arithmetic is float arithmetic in the association order of the x87 code (the retail client runs the x87 unit at 24 bit precision control, so every operation of the
// original rounds to a float).  The rendering half (the shader primitive and the vertex fill) is in LightningAppearanceRender.cpp.
#include "LightningAppearance.h"

#include "AlterResult.h"
#include "AppearanceTemplateList.h"
#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "LightningAppearanceTemplate.h"
#include "LightningBolt.h"
#include "LightningManager.h"
#include "Object.h"
#include "ParticleEffectAppearance.h"
#include "ParticleExternals.h"
#include "ParticleTransformMath.h"
#include "SetupClientParticle.h"
#include "ShaderPrimitiveSorter.h"
#include "Sphere.h"
#include "Fatal.h"

#include <cmath>
#include <cstdlib>

namespace
{
    VectorArgb s_globalColorModifier = VectorArgb::solidWhite;

    const float kStepLimit = 0.2f;
    const float kShapeTime = 0.083333336f;          // 1 / 12 s: how long a bolt keeps one random shape
    const float kSmoothing = 5.0f;

    // a Vector sum (a + b) per component
    inline Vector sum(const Vector &a, const Vector &b) { return Vector(a.x + b.x, a.y + b.y, a.z + b.z); }
}

LightningAppearance::Bolt::Bolt()
: m_active(false)
, m_large(false)
, m_shapeIndex(0)
, m_shapeTimer(0.0f)
, m_start(0.0f, 0.0f, 0.0f)
, m_end(0.0f, 0.0f, 0.0f)
, m_frame(0)
, m_frameTimer(0.0f)
, m_startObject()
, m_endObject()
{
    for (int i = 0; i < 100; ++i)
    {
        m_offsets[i] = Vector(0.0f, 0.0f, 0.0f);
        m_curve[i] = Vector(0.0f, 0.0f, 0.0f);
    }
}

// the start and end objects are deleted with the bolt
LightningAppearance::Bolt::~Bolt()
{
    delete m_startObject.getPointer();
    delete m_endObject.getPointer();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// statics

// the original's install is only the LightningManager; the template's factory registration is the seam of this reconstruction
namespace
{
    Appearance *createLightningAppearance(const LightningAppearanceTemplate *appearanceTemplate) { return new LightningAppearance(appearanceTemplate); }
}

void LightningAppearance::install()
{
    LightningManager::install();
    LightningAppearanceTemplate::setCreateAppearanceFunction(&createLightningAppearance);
}

void LightningAppearance::remove() { LightningManager::remove(); }

void LightningAppearance::setGlobalColorModifier(const VectorArgb &color) { s_globalColorModifier = color; }
const VectorArgb &LightningAppearance::getGlobalColorModifier() { return s_globalColorModifier; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// construction

LightningAppearance::LightningAppearance(const LightningAppearanceTemplate *lightningAppearanceTemplate)
: Appearance(lightningAppearanceTemplate)
, m_lightningAppearanceTemplate(lightningAppearanceTemplate)
, m_localShaderPrimitive(nullptr)
, m_age(0.0f)
, m_playBackRate(1.0f)
, m_paused(false)
, m_enabled(true)
, m_extent()
, m_accumulatedSmallerRadiusChanges(0)
, m_unBounded(false)
, m_dpvsObject(nullptr)
, m_currentCameraPosition_w(0.0f, 0.0f, 0.0f)
, m_boltCount(0)
, m_alteredOnce(false)
, m_soundId()
, m_colorModifier(VectorArgb::solidWhite)
, m_scrollU(0.0f)
, m_scrollV(0.0f)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this);

    // the extent starts as an empty box at the origin (the constructor stores the zero vector over both corners of the extent's box)
    m_extent.setBox(AxialBox(Vector::zero, Vector::zero));
    m_dpvsObject = ClientObjectDpvs::createObject(this, m_extent.getBox());   // RenderWorld::createObject
}

LightningAppearance::~LightningAppearance()
{
    delete m_localShaderPrimitive;
    m_localShaderPrimitive = nullptr;
    m_lightningAppearanceTemplate = nullptr;
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
}

void *LightningAppearance::asLightningAppearance() { return this; }
const void *LightningAppearance::asLightningAppearance() const { return this; }
LightningAppearance *LightningAppearance::asLightningAppearance(Appearance *appearance)
{
    return appearance ? static_cast<LightningAppearance *>(appearance->asLightningAppearance()) : nullptr;
}
const LightningAppearance *LightningAppearance::asLightningAppearance(const Appearance *appearance)
{
    return appearance ? static_cast<const LightningAppearance *>(appearance->asLightningAppearance()) : nullptr;
}

const Sphere *LightningAppearance::getSphere() const { return &m_extent.getSphere(); }
const Extent *LightningAppearance::getExtent() const { return &m_extent; }
DPVS::Object *LightningAppearance::getDpvsObject() const { return m_dpvsObject; }        // mov eax, [ecx + 0xa4]

void LightningAppearance::setUnBounded(bool unBounded)
{
    m_unBounded = unBounded;
    ClientObjectDpvs::setProperty(m_dpvsObject, 7, unBounded);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// world

void LightningAppearance::addToWorld()
{
    Appearance::addToWorld();
    m_enabled = true;
    Object *const owner = getOwner();
    if (owner)
    {
        if (!ParticleExternals::audio().isSoundValid(m_soundId))
        {
            const std::string &path = m_lightningAppearanceTemplate->getSoundPath();
            if (!path.empty())
                m_soundId = ParticleExternals::audio().attachSound(path.c_str(), owner);
        }
    }
}

void LightningAppearance::removeFromWorld()
{
    Appearance::removeFromWorld();
    m_enabled = false;
    ParticleExternals::audio().stopSound(m_soundId, 1.0f);
    m_soundId.invalidate();
}

// the sort key of the shader primitive, then ShaderPrimitiveSorter::add (the vertex fill is renderGeometry in LightningAppearanceRender.cpp)
void LightningAppearance::render() const
{
    m_currentCameraPosition_w = ShaderPrimitiveSorter::getCurrentCameraPosition();
    if (m_localShaderPrimitive)
    {
        m_localShaderPrimitive->m_camera = ShaderPrimitiveSorter::hasCurrentCamera() ? &ShaderPrimitiveSorter::getCurrentCamera() : nullptr;
        m_localShaderPrimitive->m_object = getOwner();
        const Vector &center = m_extent.getSphere().getCenter();
        const float dx = center.x - m_currentCameraPosition_w.x;
        const float dy = center.y - m_currentCameraPosition_w.y;
        const float dz = center.z - m_currentCameraPosition_w.z;
        m_localShaderPrimitive->m_depthSquaredSortKey = (dz * dz + dy * dy) + dx * dx;
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// bolts

void LightningAppearance::setBolt(int index, const Vector &start, const Vector &end)
{
    if (static_cast<unsigned>(index) > 4u)
        index = 4;
    Bolt &bolt = m_bolts[index];

    if (!bolt.m_active)
    {
        bolt.m_active = true;
        ++m_boltCount;

        if (m_lightningAppearanceTemplate)
        {
            // the first `m_boltCount` bolts are large for the fraction `largeBoltPercent` of them
            const float percent = m_lightningAppearanceTemplate->getLargeBoltPercent();
            float running = 0.0f;
            for (int i = 0; i < m_boltCount; ++i)
            {
                m_bolts[i].m_large = (running < percent);
                running = 1.0f / static_cast<float>(m_boltCount) + running;
            }

            Object *const owner = getOwner();

            const std::string &startPath = m_lightningAppearanceTemplate->getStartAppearancePath();
            if (!startPath.empty() && !bolt.m_startObject.getPointer())
            {
                bolt.m_startObject = new MemoryBlockManagedObject;
                Appearance *const appearance = AppearanceTemplateList::createAppearance(startPath.c_str());
                if (appearance)
                    appearance->setScale(Vector(getScale().x, getScale().x, getScale().x));
                bolt.m_startObject->setAppearance(appearance);
                ParticleExternals::addRenderNotifications(*bolt.m_startObject);
                SetupClientParticle::addNotifications(*bolt.m_startObject);
                if (owner)
                    owner->addChildObject_o(bolt.m_startObject.getPointer());
            }

            const std::string &endPath = m_lightningAppearanceTemplate->getEndAppearancePath();
            if (!endPath.empty() && !bolt.m_endObject.getPointer())
            {
                bolt.m_endObject = new MemoryBlockManagedObject;
                Appearance *const appearance = AppearanceTemplateList::createAppearance(endPath.c_str());
                if (appearance)
                    appearance->setScale(Vector(getScale().x, getScale().x, getScale().x));
                bolt.m_endObject->setAppearance(appearance);
                ParticleExternals::addRenderNotifications(*bolt.m_endObject);
                SetupClientParticle::addNotifications(*bolt.m_endObject);
                if (owner)
                    owner->addChildObject_o(bolt.m_endObject.getPointer());
            }
        }
    }

    bolt.m_start = start;
    bolt.m_end = end;
}

// the mean of (start + first offset) over the active bolts
Vector LightningAppearance::getAverageStartPosition() const
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    int count = 0;
    for (int i = 0; i < m_boltCount; ++i)
    {
        const Bolt &bolt = m_bolts[i];
        if (bolt.m_active)
        {
            ++count;
            x = (bolt.m_start.x + bolt.m_offsets[0].x) + x;
            y = (bolt.m_start.y + bolt.m_offsets[0].y) + y;
            z = (bolt.m_start.z + bolt.m_offsets[0].z) + z;
        }
    }
    if (count > 0)
    {
        const float inverse = 1.0f / static_cast<float>(count);
        x = inverse * x;
        y = y * inverse;
        z = z * inverse;
    }
    return Vector(x, y, z);
}

// the mean of (end + last offset) over the active bolts
Vector LightningAppearance::getAverageEndPosition() const
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    int count = 0;
    for (int i = 0; i < m_boltCount; ++i)
    {
        const Bolt &bolt = m_bolts[i];
        if (bolt.m_active)
        {
            const int last = LightningBolt::getNumberOfPoints() - 1;
            ++count;
            x = (bolt.m_end.x + bolt.m_offsets[last].x) + x;
            y = y + (bolt.m_end.y + bolt.m_offsets[last].y);
            z = z + (bolt.m_offsets[last].z + bolt.m_end.z);
        }
    }
    if (count > 0)
    {
        const float inverse = 1.0f / static_cast<float>(count);
        x = x * inverse;
        y = y * inverse;
        z = z * inverse;
    }
    return Vector(x, y, z);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// alter

float LightningAppearance::alter(float deltaTime)
{
    if (!getRenderedThisFrame() && m_alteredOnce)
        return 0.0f;    // AlterResult::cms_alterNextFrame

    const float rateTime = m_playBackRate * deltaTime;
    if (!m_paused && !(rateTime <= 0.0f))
    {
        const Vector &scale = getScale();
        m_age = rateTime + m_age;

        LightningManager::alter(deltaTime);

        AxialBox box;

        // the shader scroll
        {
            const float scrolled = (m_lightningAppearanceTemplate->getLargeBoltShaderScrollSpeed() * scale.x) * deltaTime + m_scrollU;
            m_scrollU = scrolled;
            if (1.0f < scrolled)
                m_scrollU = scrolled - 1.0f;
            if (4096.0f < m_scrollU)
                m_scrollU = 0.0f;
        }
        {
            const float scrolled = (m_lightningAppearanceTemplate->getSmallBoltShaderScrollSpeed() * scale.x) * deltaTime + m_scrollV;
            m_scrollV = scrolled;
            if (1.0f < scrolled)
                m_scrollV = scrolled - 1.0f;
            if (4096.0f < m_scrollV)
                m_scrollV = 0.0f;
        }

        const ParticleTexture &texture = m_lightningAppearanceTemplate->getParticleTexture();
        const float framesPerSecond = texture.getFramesPerSecond();
        float frameDuration;
        if (framesPerSecond <= 1.0f)
            frameDuration = 1.0f;
        else
            frameDuration = 1.0f / framesPerSecond;

        for (int boltIndex = 0; boltIndex < 5; ++boltIndex)
        {
            Bolt &bolt = m_bolts[boltIndex];
            if (!bolt.m_active)
                continue;

            // the length of the bolt (the three axis extents sorted, weighted 1 / 0.34375 / 0.25) decides how strongly the shape is scaled
            float lengthScale;
            {
                const float dx = std::fabs(bolt.m_start.x - bolt.m_end.x);
                const float dy = std::fabs(bolt.m_start.y - bolt.m_end.y);
                const float dz = std::fabs(bolt.m_start.z - bolt.m_end.z);
                float small = dx;
                float middle = dy;
                if (!(middle >= small))
                {
                    const float swap = small;
                    small = middle;
                    middle = swap;
                }
                float large = dz;
                if (!(large >= small))
                {
                    const float swap = small;
                    small = large;
                    large = swap;
                }
                if (!(large >= middle))
                {
                    const float swap = middle;
                    middle = large;
                    large = swap;
                }
                lengthScale = 1.0f;
                const float length = large + (middle * 0.34375f + small * 0.25f);
                if (length < 15.0f)
                {
                    lengthScale = length * 0.06666667f;
                    if (lengthScale < 0.01f)
                        lengthScale = 0.01f;
                }
            }

            if (1.0f <= deltaTime)
            {
                // a long frame: the bolt is not animated, only its end points count
                box.add(bolt.m_start);
                box.add(bolt.m_end);
            }
            else
            {
                BoxExtent boltExtent;

                const LightningBolt *const shape = LightningManager::getBolt(bolt.m_shapeIndex);

                bolt.m_shapeTimer = deltaTime + bolt.m_shapeTimer;
                if (kShapeTime < bolt.m_shapeTimer)
                {
                    bolt.m_shapeTimer = bolt.m_shapeTimer - kShapeTime;
                    const int count = LightningManager::getBoltCount();
                    bolt.m_shapeIndex = std::rand() % count;
                }

                bolt.m_frameTimer = deltaTime + bolt.m_frameTimer;
                if (frameDuration < bolt.m_frameTimer)
                {
                    ++bolt.m_frame;
                    bolt.m_frameTimer = bolt.m_frameTimer - frameDuration;
                    if (texture.getFrameEnd() < bolt.m_frame)
                        bolt.m_frame = texture.getFrameStart();
                }

                const float arc = bolt.m_large ? m_lightningAppearanceTemplate->getLargeBoltArc() : m_lightningAppearanceTemplate->getSmallBoltArc();
                const float arcScaled = arc * scale.x;

                // the curve between the end points
                const int pointCount = LightningBolt::getNumberOfPoints();
                for (int j = 0; j < pointCount; ++j)
                {
                    const float t = static_cast<float>(j) / static_cast<float>(pointCount - 1);
                    bolt.m_curve[j] = LightningBolt::getCurvePoint(bolt.m_start, bolt.m_end, t, arcScaled);
                }

                const float chaos = bolt.m_large ? m_lightningAppearanceTemplate->getLargeBoltChaos() : m_lightningAppearanceTemplate->getSmallBoltChaos();

                // the offsets chase the shape in steps of at most 0.2 s
                for (float remaining = deltaTime; 0.0f < remaining;)
                {
                    float step = remaining;
                    if (kStepLimit <= remaining)
                        step = kStepLimit;

                    const WaveForm &amplitude = bolt.m_large ? m_lightningAppearanceTemplate->getLargeBoltAmplitude() : m_lightningAppearanceTemplate->getSmallBoltAmplitude();
                    WaveFormControlPointIter iter;
                    iter.reset(amplitude.getIteratorBegin());

                    const float inverseCount = 1.0f / static_cast<float>(pointCount);
                    for (int j = 0; j < pointCount; ++j)
                    {
                        const float percent = static_cast<float>(j) * inverseCount;
                        const float amp = (amplitude.getValue(iter, percent) * scale.x) * lengthScale;
                        const Vector &p = shape->getPoint(j);
                        Vector &offset = bolt.m_offsets[j];

                        const float tz = amp * p.z;
                        const float ty = amp * p.y;
                        const float tx = amp * p.x;
                        const float dz = tz - offset.z;
                        const float dy = ty - offset.y;
                        const float dx = tx - offset.x;
                        const float nz = (((dz * step) * kSmoothing) * chaos) + offset.z;
                        const float ny = (((dy * step) * kSmoothing) * chaos) + offset.y;
                        const float nx = (((dx * step) * kSmoothing) * chaos) + offset.x;
                        offset.x = nx;
                        offset.y = ny;
                        offset.z = nz;

                        boltExtent.updateMinAndMax(Vector(nx + bolt.m_curve[j].x, ny + bolt.m_curve[j].y, nz + bolt.m_curve[j].z));
                    }

                    remaining = remaining - step;
                }

                box.add(boltExtent.getBox());
            }
        }

        // the extent of the appearance and its DPVS test model
        if (m_boltCount > 0 && (!m_extent.getBox().contains(box) || ++m_accumulatedSmallerRadiusChanges > 16))
        {
            m_accumulatedSmallerRadiusChanges = 0;
            m_extent.setBox(box);

            const float hx = (box.getMax().x - box.getMin().x) * 0.5f;
            const float hy = (box.getMax().y - box.getMin().y) * 0.5f;
            const float hz = (box.getMax().z - box.getMin().z) * 0.5f;
            const float radiusSquared = (hz * hz + hy * hy) + hx * hx;
            const Vector center((box.getMax().x + box.getMin().x) * 0.5f, (box.getMax().y + box.getMin().y) * 0.5f, (box.getMax().z + box.getMin().z) * 0.5f);
            const float radius = static_cast<float>(std::sqrt(static_cast<double>(radiusSquared)));
            if (radius < 0.0f)
                WarningStrictFatal("Sphere has negative radius");

            const Sphere sphere(center, radius);
            const Sphere sphere_o = getOwner() ? getOwner()->rotateTranslate_w2o(sphere) : sphere;
            DPVS::Model *const model = ClientObjectDpvs::createSphereModel(sphere_o);
            ClientObjectDpvs::setTestModel(m_dpvsObject, model);
            ClientObjectDpvs::release(model);
        }

        // the start and end objects follow the bolts
        for (int boltIndex = 0; boltIndex < 5; ++boltIndex)
        {
            Bolt &bolt = m_bolts[boltIndex];
            if (!bolt.m_active)
                continue;

            const int last = LightningBolt::getNumberOfPoints() - 1;

            if (m_lightningAppearanceTemplate->getStartAppearanceCount() == LightningAppearanceTemplate::AC_onePerBolt)
            {
                Object *const object = bolt.m_startObject.getPointer();
                if (object)
                    ParticleMath::setPosition_w(*object, Vector(bolt.m_offsets[0].x + bolt.m_start.x, bolt.m_start.y + bolt.m_offsets[0].y, bolt.m_start.z + bolt.m_offsets[0].z));
            }
            else if (boltIndex == 0)
            {
                Object *const object = m_bolts[0].m_startObject.getPointer();
                if (object)
                    ParticleMath::setPosition_w(*object, getAverageStartPosition());
            }

            if (m_lightningAppearanceTemplate->getEndAppearanceCount() == LightningAppearanceTemplate::AC_onePerBolt)
            {
                Object *const object = bolt.m_endObject.getPointer();
                if (object)
                    ParticleMath::setPosition_w(*object, Vector(bolt.m_offsets[last].x + bolt.m_end.x, bolt.m_end.y + bolt.m_offsets[last].y, bolt.m_end.z + bolt.m_offsets[last].z));
            }
            else if (boltIndex == 0)
            {
                Object *const object = m_bolts[0].m_endObject.getPointer();
                if (object)
                    ParticleMath::setPosition_w(*object, getAverageEndPosition());
            }

            // the attached effects are scaled with the lightning and take its colour modifier
            if (Object *const startObject = bolt.m_startObject.getPointer())
            {
                if (Appearance *const appearance = startObject->getAppearance())
                {
                    appearance->setScale(Vector(scale.x, scale.x, scale.x));
                    if (ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(appearance))
                        effect->setColorModifier(m_colorModifier);
                }
            }
            if (Object *const endObject = bolt.m_endObject.getPointer())
            {
                if (Appearance *const appearance = endObject->getAppearance())
                {
                    appearance->setScale(Vector(scale.x, scale.x, scale.x));
                    if (ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(appearance))
                        effect->setColorModifier(m_colorModifier);
                }
            }
        }
    }

    m_alteredOnce = true;
    return isAlive() ? 0.0f : AlterResult::cms_kill;
}
