// PlanetAppearanceTemplate.cpp -- see PlanetAppearanceTemplate.h.
#include "PlanetAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "EnvironmentExternals.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "MathCommon.h"
#include "Shader.h"

namespace
{
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INIT = TAG(I, N, I, T);
    const Tag TAG_SURF = TAG(S, U, R, F);
    const Tag TAG_CLOD = TAG(C, L, O, D);
    const Tag TAG_HALO = TAG(H, A, L, O);

    const float ms_oneEightieth = 1.0f / 180.0f;

    // fld PI; fmul degrees; fmul 1/180; fstp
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

    // Image of the clamp: at least 2, then rounded up to even
    int clampLines(int lines)
    {
        if (lines < 2)
            lines = 2;
        if (lines % 2 != 0)
            ++lines;
        return lines;
    }
}

const Tag PlanetAppearanceTemplate::cms_planetAppearanceTemplateTag = TAG(P, L, N, T);

void PlanetAppearanceTemplate::install()
{
    AppearanceTemplateList::assignBinding(cms_planetAppearanceTemplateTag, &PlanetAppearanceTemplate::create);
    ExitChain::add(&PlanetAppearanceTemplate::remove, "PlanetAppearanceTemplate::remove");
}

void PlanetAppearanceTemplate::remove()
{
    AppearanceTemplateList::removeBinding(cms_planetAppearanceTemplateTag);
}

AppearanceTemplate *PlanetAppearanceTemplate::create(const char *filename, Iff *iff)
{
    return new PlanetAppearanceTemplate(filename, iff);
}

PlanetAppearanceTemplate::PlanetAppearanceTemplate(const char *filename, Iff *iff) :
    AppearanceTemplate(filename),
    m_numberOfLatitudeLines(0),
    m_numberOfLongitudeLines(0),
    m_surfaceRotationRate(0.0f),
    m_surfaceShader(nullptr),
    m_surfaceRadius(0.0f),
    m_surfaceUScaleMAIN(1.0f),
    m_surfaceVScaleMAIN(1.0f),
    m_surfaceUScaleDETA(1.0f),
    m_surfaceVScaleDETA(1.0f),
    m_cloudRotationRate(0.0f),
    m_cloudShader(nullptr),
    m_cloudRadius(0.0f),
    m_cloudUScaleMAIN(1.0f),
    m_cloudVScaleMAIN(1.0f),
    m_haloShader(nullptr),
    m_haloScale(0.0f)
{
    load(*iff);
}

PlanetAppearanceTemplate::~PlanetAppearanceTemplate()
{
    if (m_surfaceShader)
    {
        EnvironmentExternals::hooks().releaseShader(m_surfaceShader);
        m_surfaceShader = nullptr;
    }
    if (m_cloudShader)
    {
        EnvironmentExternals::hooks().releaseShader(m_cloudShader);
        m_cloudShader = nullptr;
    }
    if (m_haloShader)
    {
        EnvironmentExternals::hooks().releaseShader(m_haloShader);
        m_haloShader = nullptr;
    }
}

Appearance *PlanetAppearanceTemplate::createAppearance() const
{
    return EnvironmentExternals::hooks().createPlanetAppearance(this);
}

// the shader gains a user (++Shader+4); the surface shader is always present after a successful load
const Shader *PlanetAppearanceTemplate::fetchSurfaceShader() const
{
    m_surfaceShader->fetch();
    return m_surfaceShader;
}

const Shader *PlanetAppearanceTemplate::fetchCloudShader() const
{
    if (m_cloudShader)
        m_cloudShader->fetch();
    return m_cloudShader;
}

const Shader *PlanetAppearanceTemplate::fetchHaloShader() const
{
    if (m_haloShader)
        m_haloShader->fetch();
    return m_haloShader;
}

Sphere PlanetAppearanceTemplate::getSphere() const
{
    const float radius = m_surfaceRadius < m_cloudRadius ? m_cloudRadius : m_surfaceRadius;
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    return Sphere(Vector::zero, radius);
}

void PlanetAppearanceTemplate::load(Iff &iff)
{
    iff.enterForm(cms_planetAppearanceTemplateTag);
    if (iff.getCurrentName() == TAG_0000)
        load_0000(iff);
    else
        Fatal("PlanetAppearanceTemplate::load: unsupported version tag %s/%s", getName(), tagToString(iff.getCurrentName()).c_str());
    iff.exitForm();
}

void PlanetAppearanceTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    while (!iff.atEndOfForm())
    {
        const Tag name = iff.getCurrentName();
        if (iff.isCurrentChunk() && name == TAG_INIT)
        {
            iff.enterChunk(TAG_INIT);
            m_numberOfLatitudeLines = clampLines(iff.read_int32());
            m_numberOfLongitudeLines = clampLines(iff.read_int32());
            iff.exitChunk();
        }
        else if (iff.isCurrentChunk() && name == TAG_SURF)
        {
            iff.enterChunk(TAG_SURF);
            m_surfaceRotationRate = degreesToRadians(iff.read_float());
            const std::string shaderTemplateName = iff.read_string();
            m_surfaceShader = EnvironmentExternals::hooks().fetchShader(shaderTemplateName.c_str());
            m_surfaceRadius = iff.read_float();
            m_surfaceUScaleMAIN = iff.read_float();
            m_surfaceVScaleMAIN = iff.read_float();
            m_surfaceUScaleDETA = iff.read_float();
            m_surfaceVScaleDETA = iff.read_float();
            iff.exitChunk();
        }
        else if (iff.isCurrentChunk() && name == TAG_CLOD)
        {
            iff.enterChunk(TAG_CLOD);
            m_cloudRotationRate = degreesToRadians(iff.read_float());
            const std::string shaderTemplateName = iff.read_string();
            m_cloudShader = EnvironmentExternals::hooks().fetchShader(shaderTemplateName.c_str());
            m_cloudRadius = iff.read_float();
            m_cloudUScaleMAIN = iff.read_float();
            m_cloudVScaleMAIN = iff.read_float();
            iff.exitChunk();
        }
        else if (iff.isCurrentChunk() && name == TAG_HALO)
        {
            iff.enterChunk(TAG_HALO);
            const std::string shaderTemplateName = iff.read_string();
            m_haloShader = EnvironmentExternals::hooks().fetchShader(shaderTemplateName.c_str());
            m_haloScale = iff.read_float();
            iff.exitChunk();
        }
        else
            skipCurrentBlock(iff);
    }
    iff.exitForm();
}
