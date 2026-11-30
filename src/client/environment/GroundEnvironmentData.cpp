// GroundEnvironmentData.cpp -- see GroundEnvironmentData.h.
#include "GroundEnvironmentData.h"

#include "Iff.h"
#include "IffSource.h"
#include "MathCommon.h"
#include "Tag.h"

namespace
{
    const Tag TAG_ENVM = TAG(E, N, V, M);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_NSKY = TAG(N, S, K, Y);
    const Tag TAG_STAR = TAG(S, T, A, R);
    const Tag TAG_SUN = TAG_STR("SUN ");
    const Tag TAG_SSUN = TAG(S, S, U, N);
    const Tag TAG_MOON = TAG(M, O, O, N);
    const Tag TAG_SMOO = TAG(S, M, O, O);
    const Tag TAG_CELS = TAG(C, E, L, S);

    const float ms_oneEightieth = 1.0f / 180.0f;

    float degreesToRadians(float degrees)
    {
        return SharedMath::PI * degrees * ms_oneEightieth;
    }

    void skipCurrentBlock(Iff &iff)
    {
        if (iff.isCurrentForm())
        {
            iff.enterForm();
            iff.exitForm();
        }
        else
        {
            iff.enterChunk();
            iff.exitChunk();
        }
    }
}

GroundEnvironmentData::CelestialData::CelestialData() :
    m_shaderTemplateName(),
    m_size(0.0f),
    m_glowShaderTemplateName(),
    m_glowSize(0.0f),
    m_yaw(0.0f),
    m_pitch(0.0f),
    m_pitchDirection(0.0f),
    m_cycleTime(0.0f),
    m_currentTime(0.0f)
{
}

GroundEnvironmentData::GroundEnvironmentData() :
    m_nightShaderTemplateName(),
    m_starColorRampFileName(),
    m_numberOfStars(0),
    m_sunShaderTemplateName(),
    m_sunSize(0.0f),
    m_sunGlowShaderTemplateName(),
    m_sunGlowSize(0.0f),
    m_supplementalSunShaderTemplateName(),
    m_supplementalSunSize(0.0f),
    m_supplementalSunGlowShaderTemplateName(),
    m_supplementalSunGlowSize(0.0f),
    m_supplementalSunYaw(0.0f),
    m_supplementalSunPitch(0.0f),
    m_moonShaderTemplateName(),
    m_moonSize(0.0f),
    m_moonGlowShaderTemplateName(),
    m_moonGlowSize(0.0f),
    m_supplementalMoonShaderTemplateName(),
    m_supplementalMoonSize(0.0f),
    m_supplementalMoonGlowShaderTemplateName(),
    m_supplementalMoonGlowSize(0.0f),
    m_supplementalMoonYaw(0.0f),
    m_supplementalMoonPitch(0.0f),
    m_celestialDataList()
{
}

bool GroundEnvironmentData::load(const char *fileName)
{
    Iff iff;
    if (!IffSource::open(fileName, iff, true))
        return false;
    if (!iff.isCurrentForm() || iff.getCurrentName() != TAG_ENVM)
        return false;
    iff.enterForm(TAG_ENVM);
    if (iff.getCurrentName() != TAG_0000)
        return false;
    load_0000(iff);
    iff.exitForm();
    return true;
}

void GroundEnvironmentData::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    while (!iff.atEndOfForm())
    {
        const Tag name = iff.getCurrentName();
        if (!iff.isCurrentChunk())
        {
            skipCurrentBlock(iff);
            continue;
        }

        if (name == TAG_NSKY)
        {
            iff.enterChunk(TAG_NSKY);
            m_nightShaderTemplateName = iff.read_string();
            iff.exitChunk();
        }
        else if (name == TAG_STAR)
        {
            iff.enterChunk(TAG_STAR);
            m_starColorRampFileName = iff.read_string();
            m_numberOfStars = iff.read_int32();
            iff.exitChunk();
        }
        else if (name == TAG_SUN)
        {
            iff.enterChunk(TAG_SUN);
            m_sunShaderTemplateName = iff.read_string();
            m_sunSize = iff.read_float();
            m_sunGlowShaderTemplateName = iff.read_string();
            m_sunGlowSize = iff.read_float();
            iff.exitChunk();
        }
        else if (name == TAG_SSUN)
        {
            iff.enterChunk(TAG_SSUN);
            m_supplementalSunShaderTemplateName = iff.read_string();
            m_supplementalSunSize = iff.read_float();
            m_supplementalSunGlowShaderTemplateName = iff.read_string();
            m_supplementalSunGlowSize = iff.read_float();
            m_supplementalSunYaw = degreesToRadians(iff.read_float());
            m_supplementalSunPitch = degreesToRadians(iff.read_float());
            iff.exitChunk();
        }
        else if (name == TAG_MOON)
        {
            iff.enterChunk(TAG_MOON);
            m_moonShaderTemplateName = iff.read_string();
            m_moonSize = iff.read_float();
            m_moonGlowShaderTemplateName = iff.read_string();
            m_moonGlowSize = iff.read_float();
            iff.exitChunk();
        }
        else if (name == TAG_SMOO)
        {
            iff.enterChunk(TAG_SMOO);
            m_supplementalMoonShaderTemplateName = iff.read_string();
            m_supplementalMoonSize = iff.read_float();
            m_supplementalMoonGlowShaderTemplateName = iff.read_string();
            m_supplementalMoonGlowSize = iff.read_float();
            m_supplementalMoonYaw = degreesToRadians(iff.read_float());
            m_supplementalMoonPitch = degreesToRadians(iff.read_float());
            iff.exitChunk();
        }
        else if (name == TAG_CELS)
        {
            iff.enterChunk(TAG_CELS);
            CelestialData data;
            data.m_shaderTemplateName = iff.read_string();
            data.m_size = iff.read_float();
            data.m_glowShaderTemplateName = iff.read_string();
            data.m_glowSize = iff.read_float();
            data.m_yaw = degreesToRadians(iff.read_float());
            data.m_pitch = degreesToRadians(iff.read_float());
            data.m_pitchDirection = iff.read_float();
            data.m_cycleTime = iff.read_float();
            m_celestialDataList.push_back(data);
            iff.exitChunk();
        }
        else
            skipCurrentBlock(iff);
    }
    iff.exitForm();
}
