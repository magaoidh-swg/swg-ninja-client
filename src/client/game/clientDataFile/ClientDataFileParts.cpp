// see ClientDataFileParts.h
// ClientDataFileParts.cpp -- InterpolatedSound, Breakpoint, DestructionSequence, GlowData, ContrailData, VehicleGroundEffectData, VehicleThrusterSoundData;
// the STLport instantiations of the original are replaced by the std types.
//
// Floating point: the degree conversion and |x| steps follow the x87 operation order of the original; every intermediate that stays
// on the x87 stack is modelled in double (the PC_53 convention).
#include "ClientDataFileParts.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "ClientDataFileExternals.h"
#include "ClientDataFileMath.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "Iff.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "RenderWorld.h"
#include "Tag.h"
#include "Transform.h"

#include <cmath>

namespace
{
    const Tag TAG_0000 = TAG(0,0,0,0);
    const Tag TAG_INFO = TAG(I,N,F,O);
    const Tag TAG_INF2 = TAG(I,N,F,2);
    const Tag TAG_BRKP = TAG(B,R,K,P);
    const Tag TAG_SPTL = TAG(S,P,T,L);
    const Tag TAG_SXPL = TAG(S,X,P,L);
    const Tag TAG_SEDF = TAG(S,E,D,F);
    const Tag TAG_ASNL = TAG(A,S,N,L);
    const Tag TAG_SDAS = TAG(S,D,A,S);
    const Tag TAG_SDOL = TAG(S,D,O,L);
    const Tag TAG_SDOE = TAG(S,D,O,E);

    Vector readVector(Iff &iff)                         // three floats
    {
        const float x = iff.read_float();
        const float y = iff.read_float();
        const float z = iff.read_float();
        return Vector(x, y, z);
    }

    VectorArgb readVectorArgb(Iff &iff)                 // four floats, a first
    {
        const float a = iff.read_float();
        const float r = iff.read_float();
        const float g = iff.read_float();
        const float b = iff.read_float();
        return VectorArgb(a, r, g, b);
    }

    // The retail Iff::enterForm / enterChunk with the "check the name" flag only returns false for a block that is not there; the next read then runs on the
    // wrong frame.  A mismatch is therefore a corrupt file: report it instead of reading garbage.
    void requireChunk(Iff &iff, Tag tag, const char *where)
    {
        if (!iff.enterChunk(tag))
            Fatal("ClientDataFile: %s: expected chunk %s", where, tagToString(tag).c_str());
    }
    void requireForm(Iff &iff, Tag tag, const char *where)
    {
        if (!iff.enterForm(tag))
            Fatal("ClientDataFile: %s: expected form %s", where, tagToString(tag).c_str());
    }

    // x| * pi * (1/180), the conversion of the Breakpoint normal delta
    float absDegreesToRadians(float degrees)
    {
        return ClientDataFileMath::degreesToRadians(std::fabs(degrees));
    }
}

// ======================================================================
// InterpolatedSound

InterpolatedSound::InterpolatedSound()
: m_hardpointName(),
  m_soundTemplateName(),
  m_volumeMin(0.0f),
  m_volumeMax(1.0f),
  m_pitchDeltaMin(0.0f),
  m_pitchDeltaMax(0.0f),
  m_interpolationRateUp(1.0f),
  m_interpolationRateDown(1.0f)
{
}

InterpolatedSound::~InterpolatedSound()
{
}

void InterpolatedSound::load(Iff &iff)
{
    requireChunk(iff, TAG_INFO, "InterpolatedSound");
    m_hardpointName = iff.read_string();
    m_soundTemplateName = iff.read_string();
    m_volumeMin = iff.read_float();
    m_volumeMax = iff.read_float();
    m_pitchDeltaMin = iff.read_float();
    m_pitchDeltaMax = iff.read_float();
    m_interpolationRateUp = iff.read_float();
    m_interpolationRateDown = iff.read_float();
    iff.exitChunk();
}

// ======================================================================
// Breakpoint

Breakpoint::Breakpoint()
: m_name(),
  m_dependency(),
  m_exclusion(),
  m_hardpointName(),
  m_point(0.0f, 0.0f, 0.0f),
  m_pointDelta(0.0f, 0.0f, 0.0f),
  m_normal(0.0f, 0.0f, 0.0f),
  m_normalDelta(0.0f, 0.0f, 0.0f),
  m_probability(0.0f)
{
}

Breakpoint::~Breakpoint()
{
}

void Breakpoint::load(Iff &iff)
{
    requireChunk(iff, TAG_INFO, "Breakpoint");
    m_name = iff.read_string();
    m_dependency = iff.read_string();
    m_exclusion = iff.read_string();
    m_hardpointName = iff.read_string();
    m_point = readVector(iff);
    m_pointDelta = readVector(iff);
    m_pointDelta.x = std::fabs(m_pointDelta.x);
    m_pointDelta.y = std::fabs(m_pointDelta.y);
    m_pointDelta.z = std::fabs(m_pointDelta.z);
    m_normal = readVector(iff);
    if (m_hardpointName.empty())
        m_normal.normalize();                           // the failure is a DEBUG_FATAL that is compiled out
    m_normalDelta = readVector(iff);
    m_normalDelta.x = absDegreesToRadians(m_normalDelta.x);
    m_normalDelta.y = absDegreesToRadians(m_normalDelta.y);
    m_normalDelta.z = absDegreesToRadians(m_normalDelta.z);
    m_probability = iff.read_float();
    iff.exitChunk();
}

// ======================================================================
// DestructionSequence::DestructionChildObject

DestructionSequence::DestructionChildObject::DestructionChildObject()
: m_objectTemplateName(),
  m_appearanceTemplateName(),
  m_hardpointName(),
  m_objectTemplate(nullptr),
  m_appearanceTemplate(nullptr)
{
}

void DestructionSequence::DestructionChildObject::load(Iff &iff)
{
    m_objectTemplateName = iff.read_string();
    m_appearanceTemplateName = iff.read_string();
    m_hardpointName = iff.read_string();
}

void DestructionSequence::DestructionChildObject::preload()
{
    if (m_objectTemplateName.empty())
    {
        if (!m_appearanceTemplateName.empty())
        {
            m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_appearanceTemplateName.c_str());
            if (!m_appearanceTemplate)
                Warning("DestructionSequence::DestructionChildObject invalid child appearance [%s]\n", m_appearanceTemplateName.c_str());
        }
    }
    else
    {
        m_objectTemplate = ClientDataFileExternals::hooks().fetchObjectTemplate(m_objectTemplateName.c_str());
        if (!m_objectTemplate)
            Warning("DestructionSequence::DestructionChildObject invalid child object [%s]\n", m_objectTemplateName.c_str());
    }
}

void DestructionSequence::DestructionChildObject::unload()
{
    if (m_objectTemplate)
    {
        ClientDataFileExternals::hooks().releaseObjectTemplate(m_objectTemplate);
        m_objectTemplate = nullptr;
    }
    if (m_appearanceTemplate)
    {
        ClientDataFileExternals::hooks().releaseAppearanceTemplate(m_appearanceTemplate);
        m_appearanceTemplate = nullptr;
    }
}

void DestructionSequence::DestructionChildObject::apply(Object &parent) const
{
    Object *child = nullptr;
    if (m_objectTemplate)
        child = m_objectTemplate->createObject();               // vtable slot 6
    else if (m_appearanceTemplate)
    {
        child = new Object();
        child->setAppearance(m_appearanceTemplate->createAppearance());
    }
    else
        return;

    if (!child)
        return;

    RenderWorld::addObjectNotifications(*child);
    parent.addChildObject_o(child);

    if (!m_hardpointName.empty())
    {
        Appearance *const parentAppearance = parent.getAppearance();
        if (parentAppearance)
        {
            Transform transform;                                // identity
            if (parentAppearance->findHardpoint(ConstCharCrcString(m_hardpointName.c_str()), transform))
                child->setTransform_o2p(transform);
            else
                Warning("ClientDataFile::DestructionSequence invalid hardpoint [%s] for parent object [%s]", m_hardpointName.c_str(), parent.getDebugInformation().c_str());
        }
    }
}

// ======================================================================
// DestructionSequence::ClientEffectData / AmbientSoundData

DestructionSequence::ClientEffectData::ClientEffectData()
: m_clientEffectName(),
  m_clientEffectTemplate(nullptr),
  m_nominalSize(0.0f)
{
}

void DestructionSequence::ClientEffectData::load(Iff &iff)
{
    m_clientEffectName = iff.read_string();
    m_nominalSize = iff.read_float();
}

void DestructionSequence::ClientEffectData::preload()
{
    m_clientEffectTemplate = ClientDataFileExternals::hooks().fetchClientEffectTemplate(m_clientEffectName.c_str());   // ConstCharCrcLowerString
}

void DestructionSequence::ClientEffectData::unload()
{
    if (m_clientEffectTemplate)
    {
        ClientDataFileExternals::hooks().releaseClientEffectTemplate(m_clientEffectTemplate);
        m_clientEffectTemplate = nullptr;
    }
}

DestructionSequence::AmbientSoundData::AmbientSoundData()
: m_soundTemplateName(),
  m_soundTemplate(nullptr),
  m_distanceFactor(0.0f)
{
}

void DestructionSequence::AmbientSoundData::load(Iff &iff)
{
    m_soundTemplateName = iff.read_string();
    m_distanceFactor = iff.read_float();
}

void DestructionSequence::AmbientSoundData::preload()
{
    m_soundTemplate = ClientDataFileExternals::hooks().fetchSoundTemplate(m_soundTemplateName.c_str());
}

void DestructionSequence::AmbientSoundData::unload()
{
    if (m_soundTemplate)
    {
        ClientDataFileExternals::hooks().releaseSoundTemplate(m_soundTemplate);
        m_soundTemplate = nullptr;
    }
}

// ======================================================================
// DestructionSequence

DestructionSequence::DestructionSequence()
: m_sequenceTimeLength(0.0f),
  m_clientEffectSplit(),
  m_clientEffectFinale()
{
}

DestructionSequence::~DestructionSequence()
{
    unload();
}

void DestructionSequence::preload()
{
    m_clientEffectSplit.preload();
    m_clientEffectFinale.preload();
    for (size_t i = 0; i < m_sequenceExplosions.size(); ++i)
        m_sequenceExplosions[i].preload();
    for (size_t i = 0; i < m_ambientSounds.size(); ++i)
        m_ambientSounds[i].preload();
    for (size_t i = 0; i < m_destructionChildObjects.size(); ++i)
        m_destructionChildObjects[i].preload();
}

void DestructionSequence::unload()
{
    m_clientEffectSplit.unload();
    m_clientEffectFinale.unload();
    for (size_t i = 0; i < m_sequenceExplosions.size(); ++i)
        m_sequenceExplosions[i].unload();
    for (size_t i = 0; i < m_ambientSounds.size(); ++i)
        m_ambientSounds[i].unload();
    for (size_t i = 0; i < m_destructionChildObjects.size(); ++i)
        m_destructionChildObjects[i].unload();
}

void DestructionSequence::load(Iff &iff)
{
    requireChunk(iff, TAG_INFO, "DestructionSequence");
    m_sequenceTimeLength = iff.read_float();
    m_clientEffectSplit.load(iff);
    m_clientEffectFinale.load(iff);
    iff.exitChunk();

    requireForm(iff, TAG_SPTL, "DestructionSequence");
    while (iff.enterForm(TAG_BRKP))
    {
        Breakpoint breakpoint;
        breakpoint.load(iff);
        m_breakpoints.push_back(breakpoint);
        iff.exitForm();
    }
    iff.exitForm();

    requireForm(iff, TAG_SXPL, "DestructionSequence");
    while (iff.enterChunk(TAG_SEDF))
    {
        ClientEffectData clientEffectData;
        clientEffectData.load(iff);
        m_sequenceExplosions.push_back(clientEffectData);
        iff.exitChunk();
    }
    iff.exitForm();

    requireForm(iff, TAG_ASNL, "DestructionSequence");
    while (iff.enterChunk(TAG_SDAS))
    {
        AmbientSoundData ambientSoundData;
        ambientSoundData.load(iff);
        m_ambientSounds.push_back(ambientSoundData);
        iff.exitChunk();
    }
    iff.exitForm();

    if (iff.enterForm(TAG_SDOL))
    {
        while (iff.enterChunk(TAG_SDOE))
        {
            DestructionChildObject destructionChildObject;
            destructionChildObject.load(iff);
            m_destructionChildObjects.push_back(destructionChildObject);
            iff.exitChunk();
        }
        iff.exitForm();
    }
}

void DestructionSequence::applyChildObjects(Object &parent) const
{
    for (size_t i = 0; i < m_destructionChildObjects.size(); ++i)
        m_destructionChildObjects[i].apply(parent);
}

// ======================================================================
// GlowData

GlowData::GlowData()
: m_name(),
  m_hardpointName(),
  m_shaderTemplateNameFront(),
  m_shaderTemplateNameBack(),
  m_color(VectorArgb::solidWhite),
  m_scaleMin(0.0f),
  m_scaleMaxFront(0.0f),
  m_scaleMaxBack(0.0f),
  m_position(0.0f, 0.0f, 0.0f),
  m_shaderTemplateFront(nullptr),
  m_shaderTemplateBack(nullptr)
{
}

GlowData::~GlowData()
{
    if (m_shaderTemplateFront)
        ClientDataFileExternals::hooks().releaseShaderTemplate(m_shaderTemplateFront);
    if (m_shaderTemplateBack)
        ClientDataFileExternals::hooks().releaseShaderTemplate(m_shaderTemplateBack);
}

void GlowData::load(Iff &iff)
{
    requireChunk(iff, TAG_INFO, "GlowData");
    m_name = iff.read_string();
    m_hardpointName = iff.read_string();
    m_shaderTemplateNameFront = iff.read_string();
    m_shaderTemplateNameBack = iff.read_string();
    m_color = readVectorArgb(iff);
    m_scaleMin = iff.read_float();
    m_scaleMaxFront = iff.read_float();
    m_scaleMaxBack = iff.read_float();
    if (!m_shaderTemplateNameFront.empty())
        m_shaderTemplateFront = ClientDataFileExternals::hooks().fetchShaderTemplate(m_shaderTemplateNameFront.c_str());
    if (!m_shaderTemplateNameBack.empty())
        m_shaderTemplateBack = ClientDataFileExternals::hooks().fetchShaderTemplate(m_shaderTemplateNameBack.c_str());
    iff.exitChunk();

    if (iff.enterChunk(TAG_INF2))
    {
        m_position = readVector(iff);
        iff.exitChunk();
    }
}

Appearance *GlowData::createAppearance() const
{
    return ClientDataFileExternals::hooks().createGlowAppearance(*this);
}

// ======================================================================
// ContrailData

ContrailData::ContrailData()
: m_name(),
  m_hardpointName0(),
  m_hardpointName1(),
  m_swooshAppearanceName(),
  m_overrideName(),
  m_width(0.0f),
  m_swooshAppearanceTemplate(nullptr)
{
}

ContrailData::~ContrailData()
{
    if (m_swooshAppearanceTemplate)
    {
        ClientDataFileExternals::hooks().releaseAppearanceTemplate(m_swooshAppearanceTemplate);
        m_swooshAppearanceTemplate = nullptr;
    }
}

void ContrailData::load(Iff &iff)
{
    if (iff.getCurrentName() != TAG_0000)
    {
        Warning("ClientDataFile_ContrailData invalid version [%s]", tagToString(iff.getCurrentName()).c_str());   // the file is left unread
        return;
    }
    load_0000(iff);
}

void ContrailData::load_0000(Iff &iff)
{
    requireForm(iff, TAG_0000, "ContrailData");
    requireChunk(iff, TAG_INFO, "ContrailData");
    m_name = iff.read_string();
    m_hardpointName0 = iff.read_string();
    m_hardpointName1 = iff.read_string();
    m_swooshAppearanceName = iff.read_string();
    m_overrideName = iff.read_string();
    m_width = iff.read_float();
    if (!m_swooshAppearanceName.empty())
        m_swooshAppearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_swooshAppearanceName.c_str());
    iff.exitChunk();
    iff.exitForm();
}

// ======================================================================
// VehicleGroundEffectData

VehicleGroundEffectData::VehicleGroundEffectData()
: m_soundTemplateName(),
  m_isWaterEffect(false),
  m_hardpointName(),
  m_appearanceTemplateName(),
  m_appearanceTemplate(nullptr)
{
}

VehicleGroundEffectData::~VehicleGroundEffectData()
{
    if (m_appearanceTemplate)
    {
        ClientDataFileExternals::hooks().releaseAppearanceTemplate(m_appearanceTemplate);
        m_appearanceTemplate = nullptr;
    }
}

void VehicleGroundEffectData::load(Iff &iff)
{
    requireChunk(iff, TAG_INFO, "VehicleGroundEffectData");
    m_isWaterEffect = iff.read_uint8() != 0;
    m_soundTemplateName = iff.read_string();
    m_hardpointName = iff.read_string();
    m_appearanceTemplateName = iff.read_string();
    if (!m_appearanceTemplateName.empty())
        m_appearanceTemplate = ClientDataFileExternals::hooks().fetchAppearanceTemplate(m_appearanceTemplateName.c_str());
    iff.exitChunk();
}

// ======================================================================
// VehicleThrusterSoundData

void VehicleThrusterSoundData::load(Iff &iff)
{
    m_hardpointName = iff.read_string();
    m_idle = iff.read_string();
    m_accel = iff.read_string();
    m_decel = iff.read_string();
    m_run = iff.read_string();
    m_damageIdle = iff.read_string();
    m_damageAccel = iff.read_string();
    m_damageDecel = iff.read_string();
    m_damageRun = iff.read_string();
}
