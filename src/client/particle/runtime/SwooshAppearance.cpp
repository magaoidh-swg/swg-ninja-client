// SwooshAppearance.cpp -- see SwooshAppearance.h.
//
// The arithmetic is float arithmetic in the association order of the x87 code (the retail client runs the x87 unit at 24 bit precision control, so every operation of the
// original rounds to a float).  The rendering half (the shader
// primitive, the quad fill and the taper geometry) is SwooshAppearanceRender.cpp.
#include "SwooshAppearance.h"

#include "AlterResult.h"
#include "AppearanceTemplateList.h"
#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "ConfigClientParticle.h"
#include "Fatal.h"
#include "Object.h"
#include "ParticleEffectAppearance.h"
#include "ParticleExternals.h"
#include "ParticleMath.h"
#include "ParticleTransformMath.h"
#include "SetupClientParticle.h"
#include "ShaderPrimitiveSorter.h"
#include "Sphere.h"
#include "Transform.h"

#include <algorithm>
#include <cmath>

namespace
{
    VectorArgb s_globalColorModifier = VectorArgb::solidWhite;

    // the three absolute coordinate differences sorted ascending and weighted 0.25 / 0.34375 / 1.0 (the cheap length estimate of the swoosh sampler)
    inline float weightedLength(float a, float b, float c)
    {
        float small = a, middle = b, large = c;
        if (middle < small) std::swap(small, middle);
        if (large < small) std::swap(small, large);
        if (large < middle) std::swap(middle, large);
        return (small * 0.25f + middle * 0.34375f) + large;
    }

    inline float weightedDistance(const Vector &a, const Vector &b, float deltaTime)
    {
        return weightedLength(std::fabs(a.x - b.x), std::fabs(a.y - b.y), std::fabs(a.z - b.z)) * deltaTime;
    }

    Appearance *createSwooshAppearance(const SwooshAppearanceTemplate *appearanceTemplate) { return new SwooshAppearance(appearanceTemplate); }
}

// the template's factory (the reconstruction's seam for)
void SwooshAppearance::install() { SwooshAppearanceTemplate::setCreateAppearanceFunction(&createSwooshAppearance); }

void SwooshAppearance::setGlobalColorModifier(const VectorArgb &color) { s_globalColorModifier = color; }
const VectorArgb &SwooshAppearance::getGlobalColorModifier() { return s_globalColorModifier; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// construction

// the body the four constructors share
void SwooshAppearance::initialize(int mode)
{
    const SwooshAppearanceTemplate &t = *m_swooshAppearanceTemplate;
    m_extent.setBox(AxialBox(Vector::zero, Vector::zero));
    m_positions = new Position[t.getSamplePositionCount()];
    m_width = t.getWidth();
    m_stopIndex = t.getSamplePositionCount();
    m_sampleInterval = 1.0f / t.getSamplesPerSecond();
    m_sampleTimer = m_sampleInterval;
    m_maxPositions = t.getSamplePositionCount();
    m_mode = mode;
    m_localShaderPrimitive = new LocalShaderPrimitive(*this);
    m_dpvsObject = ClientObjectDpvs::createObject(this, ClientObjectDpvs::getEmptyModel());   // created with RenderWorld's infinite model
    ClientObjectDpvs::setProperty(m_dpvsObject, 0, false);
    useRenderEffectsFlag(true);
}

SwooshAppearance::SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate)
: Appearance(swooshAppearanceTemplate)
, m_swooshAppearanceTemplate(swooshAppearanceTemplate)
, m_localShaderPrimitive(nullptr)
, m_age(0.0f)
, m_extent()
, m_accumulatedSmallerRadiusChanges(0)
, m_unBounded(false)
, m_dpvsObject(nullptr)
, m_positions(nullptr)
, m_head(0)
, m_startObject()
, m_endObject()
, m_alteredOnce(false)
, m_soundId()
, m_colorModifier(VectorArgb::solidWhite)
, m_scroll(0.0f)
, m_sampleCount(0)
, m_textureFrame(0)
, m_width(0.0f)
, m_stopIndex(0)
, m_startHardpoint()
, m_endHardpoint()
, m_referenceObject()
, m_hardpointAppearance(nullptr)
, m_allowAutoDelete(true)
, m_speed(0.0f)
, m_visible(false)
, m_alpha(0.0f)
, m_deltaTime(0.0f)
, m_sampleInterval(0.0f)
, m_sampleTimer(0.0f)
, m_active(true)
, m_maxPositions(0)
, m_validSampleCount(0)
, m_mode(0)
{
    initialize(0);
}

SwooshAppearance::SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate, Object *referenceObject)
: Appearance(swooshAppearanceTemplate)
, m_swooshAppearanceTemplate(swooshAppearanceTemplate)
, m_localShaderPrimitive(nullptr)
, m_age(0.0f)
, m_extent()
, m_accumulatedSmallerRadiusChanges(0)
, m_unBounded(false)
, m_dpvsObject(nullptr)
, m_positions(nullptr)
, m_head(0)
, m_startObject()
, m_endObject()
, m_alteredOnce(false)
, m_soundId()
, m_colorModifier(VectorArgb::solidWhite)
, m_scroll(0.0f)
, m_sampleCount(0)
, m_textureFrame(0)
, m_width(0.0f)
, m_stopIndex(0)
, m_startHardpoint()
, m_endHardpoint()
, m_referenceObject()
, m_hardpointAppearance(nullptr)
, m_allowAutoDelete(true)
, m_speed(0.0f)
, m_visible(false)
, m_alpha(0.0f)
, m_deltaTime(0.0f)
, m_sampleInterval(0.0f)
, m_sampleTimer(0.0f)
, m_active(true)
, m_maxPositions(0)
, m_validSampleCount(0)
, m_mode(0)
{
    m_referenceObject = referenceObject;
    initialize(1);
}

SwooshAppearance::SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate, Appearance *appearance, const CrcString &hardpoint)
: Appearance(swooshAppearanceTemplate)
, m_swooshAppearanceTemplate(swooshAppearanceTemplate)
, m_localShaderPrimitive(nullptr)
, m_age(0.0f)
, m_extent()
, m_accumulatedSmallerRadiusChanges(0)
, m_unBounded(false)
, m_dpvsObject(nullptr)
, m_positions(nullptr)
, m_head(0)
, m_startObject()
, m_endObject()
, m_alteredOnce(false)
, m_soundId()
, m_colorModifier(VectorArgb::solidWhite)
, m_scroll(0.0f)
, m_sampleCount(0)
, m_textureFrame(0)
, m_width(0.0f)
, m_stopIndex(0)
, m_startHardpoint(hardpoint)
, m_endHardpoint()
, m_referenceObject()
, m_hardpointAppearance(appearance)
, m_allowAutoDelete(true)
, m_speed(0.0f)
, m_visible(false)
, m_alpha(0.0f)
, m_deltaTime(0.0f)
, m_sampleInterval(0.0f)
, m_sampleTimer(0.0f)
, m_active(true)
, m_maxPositions(0)
, m_validSampleCount(0)
, m_mode(0)
{
    initialize(2);
}

SwooshAppearance::SwooshAppearance(const SwooshAppearanceTemplate *swooshAppearanceTemplate, Appearance *appearance, const CrcString &startHardpoint,
                                   const CrcString &endHardpoint)
: Appearance(swooshAppearanceTemplate)
, m_swooshAppearanceTemplate(swooshAppearanceTemplate)
, m_localShaderPrimitive(nullptr)
, m_age(0.0f)
, m_extent()
, m_accumulatedSmallerRadiusChanges(0)
, m_unBounded(false)
, m_dpvsObject(nullptr)
, m_positions(nullptr)
, m_head(0)
, m_startObject()
, m_endObject()
, m_alteredOnce(false)
, m_soundId()
, m_colorModifier(VectorArgb::solidWhite)
, m_scroll(0.0f)
, m_sampleCount(0)
, m_textureFrame(0)
, m_width(0.0f)
, m_stopIndex(0)
, m_startHardpoint(startHardpoint)
, m_endHardpoint(endHardpoint)
, m_referenceObject()
, m_hardpointAppearance(appearance)
, m_allowAutoDelete(true)
, m_speed(0.0f)
, m_visible(false)
, m_alpha(0.0f)
, m_deltaTime(0.0f)
, m_sampleInterval(0.0f)
, m_sampleTimer(0.0f)
, m_active(true)
, m_maxPositions(0)
, m_validSampleCount(0)
, m_mode(0)
{
    initialize(3);
}

SwooshAppearance::~SwooshAppearance()
{
    delete m_localShaderPrimitive;
    m_localShaderPrimitive = nullptr;
    m_swooshAppearanceTemplate = nullptr;
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
    delete m_startObject.getPointer();
    delete m_endObject.getPointer();
    delete[] m_positions;
    m_positions = nullptr;
}

void *SwooshAppearance::asSwooshAppearance() { return this; }
const void *SwooshAppearance::asSwooshAppearance() const { return this; }
SwooshAppearance *SwooshAppearance::asSwooshAppearance(Appearance *appearance)
{
    return appearance ? static_cast<SwooshAppearance *>(appearance->asSwooshAppearance()) : nullptr;
}
const SwooshAppearance *SwooshAppearance::asSwooshAppearance(const Appearance *appearance)
{
    return appearance ? static_cast<const SwooshAppearance *>(appearance->asSwooshAppearance()) : nullptr;
}

const Sphere *SwooshAppearance::getSphere() const { return &m_extent.getSphere(); }
const Extent *SwooshAppearance::getExtent() const { return &m_extent; }
DPVS::Object *SwooshAppearance::getDpvsObject() const { return m_dpvsObject; }
bool SwooshAppearance::realIsAlive() const { return m_allowAutoDelete ? m_active : true; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// state

void SwooshAppearance::restart()
{
    m_age = 0.0f;
    m_accumulatedSmallerRadiusChanges = 0;
    m_head = 0;
    m_scroll = 0.0f;
    m_sampleCount = 0;
    m_sampleTimer = 0.0f;
    m_validSampleCount = 0;
    m_stopIndex = m_swooshAppearanceTemplate->getSamplePositionCount();
}

void SwooshAppearance::setUnBounded(bool unBounded)
{
    m_unBounded = unBounded;
    ClientObjectDpvs::setProperty(m_dpvsObject, 7, unBounded);
}

void SwooshAppearance::setReferenceObject(Object *referenceObject)
{
    m_mode = 1;
    m_referenceObject = referenceObject;
}

// stop sampling; the swoosh then runs out
void SwooshAppearance::kill()
{
    if (m_allowAutoDelete && m_stopIndex == m_maxPositions)
    {
        m_stopIndex = m_head;
        if (Object *const start = m_startObject.getPointer())
            if (ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(start->getAppearance()))
                effect->setEnabled(false);
        if (Object *const end = m_endObject.getPointer())
            if (ParticleEffectAppearance *const effect = ParticleEffectAppearance::asParticleEffectAppearance(end->getAppearance()))
                effect->setEnabled(false);
    }
}

// the k-th newest sample (0 = the one at the head), wrapping inside the stored samples
unsigned SwooshAppearance::getSampleIndex(unsigned k) const
{
    if (m_sampleCount != 0)
        return ((m_head - k) + m_sampleCount) % m_sampleCount;
    return 0;
}

float SwooshAppearance::calculateFadeAlpha(float alpha, float percent, SwooshAppearanceTemplate::FadeAlpha mode)
{
    float value;
    switch (static_cast<unsigned>(mode))
    {
        default:
            value = alpha;
            break;
        case 1:
            value = alpha - (1.0f - percent * 4.0f) * alpha;
            break;
        case 2:
            value = alpha - (1.0f - percent * 3.0f) * alpha;
            break;
        case 3:
            value = alpha - (1.0f - (percent + percent)) * alpha;
            break;
        case 4:
            value = alpha - (1.0f - percent) * alpha;
            break;
        case 5:
            value = alpha - (1.0f - percent * percent) * alpha;
            break;
        case 6: case 7: case 8: case 9: case 10:
        {
            float power = percent;
            if (mode == 10) power = percent * percent;
            if (mode >= 9) power = power * percent;
            if (mode >= 8) power = power * percent;
            if (mode >= 7) power = power * percent;
            value = alpha - (1.0f - power * percent * percent) * alpha;
            break;
        }
    }
    if (value < 0.0f)
        return 0.0f;
    if (alpha < value)
        value = alpha;
    return value;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// world

void SwooshAppearance::addToWorld()
{
    Appearance::addToWorld();
    Object *const owner = getOwner();
    if (owner)
    {
        if (!ParticleExternals::audio().isSoundValid(m_soundId))
        {
            const std::string &path = m_swooshAppearanceTemplate->getSoundPath();
            if (!path.empty())
                m_soundId = ParticleExternals::audio().attachSound(path.c_str(), owner);
        }
    }
}

void SwooshAppearance::removeFromWorld()
{
    Appearance::removeFromWorld();
    ParticleExternals::audio().stopSound(m_soundId, 1.0f);
    m_soundId.invalidate();
}

// the distance cull, then the sort key of the shader primitive and ShaderPrimitiveSorter::add (the quad fill is renderGeometry in SwooshAppearanceRender.cpp)
void SwooshAppearance::render() const
{
    if (!m_visible)
        return;

    const Vector camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
    const BoxExtent &extent = m_extent;
    const float minX = extent.getLeft(), minY = extent.getBottom(), minZ = extent.getBack();
    const float maxX = extent.getRight(), maxY = extent.getTop(), maxZ = extent.getFront();
    const float centerZ = (minZ - maxZ) * 0.5f + minZ;
    const float centerX = (minX - maxX) * 0.5f + minX;
    const float centerY = (minY - maxY) * 0.5f + minY;
    const float cull = ConfigClientParticle::getSwooshCullDistance();
    const float dx = camera.x - centerX;
    const float dy = camera.y - centerY;
    const float dz = camera.z - centerZ;
    if (cull * cull < (dz * dz + dy * dy) + dx * dx)
        m_visible = false;

    if (m_visible)
    {
        m_localShaderPrimitive->m_camera = ShaderPrimitiveSorter::hasCurrentCamera() ? &ShaderPrimitiveSorter::getCurrentCamera() : nullptr;
        m_localShaderPrimitive->m_object = getOwner();
        const Vector &center = extent.getSphere().getCenter();
        const float sx = center.x - camera.x;
        const float sy = center.y - camera.y;
        const float sz = center.z - camera.z;
        m_localShaderPrimitive->m_depthSquaredSortKey = (sz * sz + sy * sy) + sx * sx;
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// sampling

// two points move (the top and the bottom of a blade)
void SwooshAppearance::addSamples(const Vector &top, const Vector &bottom)
{
    if (m_sampleInterval <= m_sampleTimer)
    {
        const float limit = static_cast<float>(m_maxPositions) * m_sampleInterval;
        if (limit < m_sampleTimer)
            m_sampleTimer = limit;

        int n = 0;
        if (m_sampleInterval <= m_sampleTimer)
        {
            do
            {
                if (m_sampleCount == 0)
                    m_speed = 0.0f;
                else
                {
                    const Position &previous = m_positions[m_head];
                    const float topLength = weightedDistance(top, previous.m_top, m_deltaTime);
                    float bottomLength = weightedDistance(bottom, previous.m_bottom, m_deltaTime);
                    if (bottomLength < topLength)
                        bottomLength = topLength;
                    m_speed = bottomLength;
                }
                if (m_mode == 0)
                    m_mode = 3;

                Position &position = m_positions[m_head];
                position.m_valid = n < 1;
                position.m_top = top;
                position.m_middle = Vector::zero;
                position.m_bottom = bottom;

                const unsigned count = m_sampleCount;
                if (count != 0)
                {
                    ++m_head;
                    if (m_maxPositions <= m_head)
                        m_head = 0;
                }
                if (count < m_maxPositions)
                    m_sampleCount = count + 1;
                m_sampleTimer = m_sampleTimer - m_sampleInterval;
                ++n;
            } while (m_sampleInterval <= m_sampleTimer);
        }
    }

    Position &head = m_positions[m_head];
    head.m_top = top;
    head.m_middle = Vector::zero;
    head.m_bottom = bottom;
    head.m_valid = true;
}

// one point moves
void SwooshAppearance::addSamples(const Vector &point)
{
    if (m_sampleInterval <= m_sampleTimer)
    {
        const float limit = static_cast<float>(m_maxPositions) * m_sampleInterval;
        if (limit < m_sampleTimer)
            m_sampleTimer = limit;

        int n = 0;
        if (m_sampleInterval <= m_sampleTimer)
        {
            do
            {
                if (m_sampleCount == 0)
                    m_speed = 0.0f;
                else
                    m_speed = weightedDistance(point, m_positions[m_head].m_middle, m_deltaTime);

                Position &position = m_positions[m_head];
                position.m_valid = n < 1;
                position.m_middle = point;

                const unsigned count = m_sampleCount;
                if (count != 0)
                {
                    ++m_head;
                    if (m_maxPositions <= m_head)
                        m_head = 0;
                }
                if (count < m_maxPositions)
                    m_sampleCount = count + 1;
                ++n;
                m_sampleTimer = m_sampleTimer - m_sampleInterval;
            } while (m_sampleInterval <= m_sampleTimer);
        }
    }

    Position &head = m_positions[m_head];
    head.m_middle = point;
    head.m_valid = true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// alter

// the child objects that carry the start / end appearances of the template
Object *SwooshAppearance::createChildObject(const std::string &path)
{
    MemoryBlockManagedObject *const object = new MemoryBlockManagedObject;
    Appearance *const appearance = AppearanceTemplateList::createAppearance(path.c_str());
    object->setAppearance(appearance);
    ParticleExternals::addRenderNotifications(*object);
    SetupClientParticle::addNotifications(*object);
    if (getOwner())
        getOwner()->addChildObject_o(object);
    return object;
}

float SwooshAppearance::alter(float deltaTime)
{
    m_sampleTimer = deltaTime + m_sampleTimer;
    const bool notPositive = deltaTime <= 0.0f;
    m_deltaTime = deltaTime;

    if (!m_startObject.getPointer() && !m_swooshAppearanceTemplate->getStartAppearancePath().empty())
        m_startObject = static_cast<MemoryBlockManagedObject *>(createChildObject(m_swooshAppearanceTemplate->getStartAppearancePath()));
    if (!m_endObject.getPointer() && !m_swooshAppearanceTemplate->getEndAppearancePath().empty())
        m_endObject = static_cast<MemoryBlockManagedObject *>(createChildObject(m_swooshAppearanceTemplate->getEndAppearancePath()));

    // the start object sits on the newest sample, in the owner's frame
    if (m_startObject.getPointer() && m_sampleCount != 0)
    {
        const Transform &o2w = getOwner()->getTransform_o2w();
        const Vector top = ParticleMath::rotateTranslateP2L_429520(o2w, m_positions[m_head].m_top);
        const Transform &o2w2 = getOwner()->getTransform_o2w();
        const Vector bottom = ParticleMath::rotateTranslateP2L_429520(o2w2, m_positions[m_head].m_bottom);

        Vector position;
        switch (static_cast<int>(m_swooshAppearanceTemplate->getStartAppearancePosition()))
        {
            case 0:
                position = top;
                break;
            case 2:
                position = bottom;
                break;
            case 3:
            {
                const float dx = top.x - bottom.x;
                const float dy = top.y - bottom.y;
                const float dz = top.z - bottom.z;
                const float fraction = ParticleMath::randomUnit();
                const float ry = dy * fraction;
                const float rz = dz * fraction;
                position = Vector(top.x - dx * fraction, top.y - ry, top.z - rz);
                break;
            }
            default:
            {
                const float halfX = (top.x - bottom.x) * 0.5f;
                position = Vector(top.x - halfX, top.y - (top.y - bottom.y) * 0.5f, top.z - (top.z - bottom.z) * 0.5f);
                break;
            }
        }
        m_startObject->setPosition_p(position);
    }

    // the end object sits on the oldest sample (the first one while the ring fills up)
    if (m_endObject.getPointer() && m_sampleCount != 0)
    {
        unsigned index = 0;
        if (m_maxPositions <= m_sampleCount)
            index = (m_head + 1) % m_maxPositions;

        const Transform &o2w = getOwner()->getTransform_o2w();
        const Vector top = ParticleMath::rotateTranslateP2L_429520(o2w, m_positions[index].m_top);
        const Transform &o2w2 = getOwner()->getTransform_o2w();
        const Vector bottom = ParticleMath::rotateTranslateP2L_429520(o2w2, m_positions[index].m_bottom);

        switch (static_cast<int>(m_swooshAppearanceTemplate->getEndAppearancePosition()))
        {
            case 0:
                ParticleMath::setPosition_w(*m_endObject.getPointer(), top);
                break;
            case 2:
                m_endObject->setPosition_p(bottom);
                break;
            case 3:
            {
                const float dx = top.x - bottom.x;
                const float dy = top.y - bottom.y;
                const float dz = top.z - bottom.z;
                const float fraction = ParticleMath::randomUnit();
                const float ry = dy * fraction;
                const float rz = dz * fraction;
                m_endObject->setPosition_p(Vector(top.x - dx * fraction, top.y - ry, top.z - rz));
                break;
            }
            default:
            {
                const float halfX = (top.x - bottom.x) * 0.5f;
                m_endObject->setPosition_p(Vector(top.x - halfX, top.y - (top.y - bottom.y) * 0.5f, top.z - (top.z - bottom.z) * 0.5f));
                break;
            }
        }
    }

    if (!notPositive)
    {
        m_scroll = m_swooshAppearanceTemplate->getShaderScrollSpeed() * deltaTime + m_scroll;

        if (!m_active)
        {
            m_speed = m_speed * 0.75f;
        }
        else
        {
            const unsigned stopIndex = m_stopIndex;
            if (stopIndex != m_maxPositions)
            {
                // the swoosh is running out: it keeps repeating the sample it stopped at
                if (m_mode > 0)
                {
                    if (m_mode < 3)
                        addSamples(m_positions[stopIndex].m_middle);
                    else if (m_mode == 3)
                        addSamples(m_positions[stopIndex].m_top, m_positions[stopIndex].m_bottom);
                }
                if (m_stopIndex == m_head)
                    m_active = false;
                m_speed = m_speed * 0.75f;
            }
            else
            {
                Object *const referenceObject = m_referenceObject.getPointer();
                if (!referenceObject && m_mode == 1)
                {
                    kill();
                    m_speed = m_speed * 0.75f;
                }
                else if (m_sampleCount != 0 || m_mode == 2 || m_mode == 3 || m_mode == 1)
                {
                    m_age = deltaTime + m_age;
                    if (!referenceObject)
                    {
                        if (m_hardpointAppearance)
                        {
                            if (!m_startHardpoint.isEmpty())
                            {
                                Transform hardpoint;
                                m_hardpointAppearance->findHardpoint(m_startHardpoint, hardpoint);
                                const Vector local(hardpoint.matrix[0][3], hardpoint.matrix[1][3], hardpoint.matrix[2][3]);
                                const Vector first = ParticleMath::rotateTranslateL2P_53dda0(m_hardpointAppearance->getOwner()->getTransform_o2w(), local);
                                if (m_endHardpoint.isEmpty())
                                    addSamples(first);
                                else
                                {
                                    Transform hardpoint2;
                                    m_hardpointAppearance->findHardpoint(m_endHardpoint, hardpoint2);
                                    const Vector local2(hardpoint2.matrix[0][3], hardpoint2.matrix[1][3], hardpoint2.matrix[2][3]);
                                    const Vector second = ParticleMath::rotateTranslateL2P_53dda0(m_hardpointAppearance->getOwner()->getTransform_o2w(), local2);
                                    addSamples(first, second);
                                }
                            }
                        }
                    }
                    else
                    {
                        const Transform &t = referenceObject->getTransform_o2w();
                        addSamples(Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]));
                    }
                }
            }
        }

        // the DPVS object is only visible with at least two samples; its extent follows the samples
        if (m_sampleCount < 2)
            ClientObjectDpvs::setProperty(m_dpvsObject, 0, false);
        else
        {
            ClientObjectDpvs::setProperty(m_dpvsObject, 0, true);
            AxialBox box;
            if (isSinglePointMode())
            {
                for (unsigned i = 0; i < m_sampleCount; ++i)
                    box.add(m_positions[i].m_middle);
            }
            else if (m_mode == 3)
            {
                for (unsigned i = 0; i < m_sampleCount; ++i)
                {
                    box.add(m_positions[i].m_top);
                    box.add(m_positions[i].m_bottom);
                }
            }
            else
                box = AxialBox(Vector::zero, Vector::zero);

            if (!m_extent.getBox().contains(box) || ++m_accumulatedSmallerRadiusChanges > 16)
            {
                m_accumulatedSmallerRadiusChanges = 0;
                m_extent.setBox(box);

                const float hx = (box.getMax().x - box.getMin().x) * 0.5f;
                const float hy = (box.getMax().y - box.getMin().y) * 0.5f;
                const float hz = (box.getMax().z - box.getMin().z) * 0.5f;
                const Vector center((box.getMax().x + box.getMin().x) * 0.5f, (box.getMax().y + box.getMin().y) * 0.5f, (box.getMax().z + box.getMin().z) * 0.5f);
                const float radius = static_cast<float>(std::sqrt(static_cast<double>((hy * hy + hz * hz) + hx * hx)));
                if (radius < 0.0f)
                    WarningStrictFatal("Sphere has negative radius");

                const Sphere sphere(center, radius);
                const Sphere sphere_o = getOwner() ? getOwner()->rotateTranslate_w2o(sphere) : sphere;
                DPVS::Model *const model = ClientObjectDpvs::createSphereModel(sphere_o);
                ClientObjectDpvs::setTestModel(m_dpvsObject, model);
                ClientObjectDpvs::release(model);
            }
        }
    }

    // the valid samples are counted and (for the single point modes) chained from the newest to the oldest
    m_validSampleCount = 0;
    unsigned previous = 0xffffffffu;
    for (unsigned k = 0; k < m_sampleCount; ++k)
    {
        const unsigned index = getSampleIndex(k);
        unsigned next = previous;
        if (m_positions[index].m_valid)
        {
            ++m_validSampleCount;
            if (isSinglePointMode())
            {
                next = index;
                if (previous != 0xffffffffu)
                    m_positions[previous].m_next = index;
            }
        }
        previous = next;
    }

    // visibility and alpha from the speed of the trail
    if ((m_validSampleCount < 2 || 0.0f < m_width) && m_validSampleCount < 3)
        m_visible = false;
    else
    {
        const float noVisibility = SwooshAppearanceTemplate::getNoVisibilitySpeed();
        if (noVisibility > m_speed)
            m_alpha = 0.0f;
        else
        {
            const float fullVisibility = SwooshAppearanceTemplate::getFullVisibilitySpeed();
            if (fullVisibility < m_speed)
                m_alpha = 1.0f;
            else
            {
                const float range = fullVisibility - noVisibility;
                if (range <= 0.0f)
                    m_alpha = 1.0f;
                else
                {
                    float t = (m_speed - noVisibility) / range;
                    if (t >= 0.0f)
                    {
                        if (t > 1.0f)
                            t = 1.0f;
                    }
                    else
                        t = 0.0f;
                    m_alpha = t;
                }
            }
        }
        m_visible = 0.0f < m_alpha;
    }

    m_alteredOnce = true;
    return isAlive() ? 0.0f : AlterResult::cms_kill;
}
