// ParticleTexture.cpp -- see ParticleTexture.h.
#include "X87Precision.h"
#include "ParticleTexture.h"
#include "Iff.h"
#include "ParticleIff.h"
#include "Shader.h"
#include "ShaderTemplateList.h"

namespace
{
    const Tag TAG_PTEX = TAG_STR("PTEX");

    // __ftol: truncate toward zero through a 64 bit integer, keep the low dword
    inline int ftol(double v) { return static_cast<int>(static_cast<long long>(v)); }
}

ParticleTexture::ParticleTexture()
    : m_cachedShaderTemplate(nullptr), m_shaderPath(), m_frameCount(1), m_frameStart(0), m_frameEnd(0), m_frameUVSize(1.0f),
      m_framesPerColumn(1), m_framesPerSecond(-1.0f), m_textureVisible(true)
{
}

ParticleTexture::ParticleTexture(const char *shaderPath, int frameCount, int startFrame, int endFrame, float framesPerSecond, bool textureVisible)
    : m_cachedShaderTemplate(nullptr), m_shaderPath(), m_frameCount(1), m_frameStart(startFrame), m_frameEnd(endFrame), m_frameUVSize(1.0f),
      m_framesPerColumn(1), m_framesPerSecond(framesPerSecond), m_textureVisible(textureVisible)
{
    setFrameCount(frameCount);
    setShaderPath(shaderPath);
}

ParticleTexture::ParticleTexture(const ParticleTexture &rhs)
    : m_cachedShaderTemplate(nullptr), m_shaderPath(), m_frameCount(rhs.m_frameCount), m_frameStart(rhs.m_frameStart), m_frameEnd(rhs.m_frameEnd),
      m_frameUVSize(rhs.m_frameUVSize), m_framesPerColumn(rhs.m_framesPerColumn), m_framesPerSecond(rhs.m_framesPerSecond),
      m_textureVisible(rhs.m_textureVisible)
{
    setShaderPath(rhs.m_shaderPath.getString());
}

ParticleTexture::~ParticleTexture()
{
    if (m_cachedShaderTemplate)
    {
        m_cachedShaderTemplate->release();
        m_cachedShaderTemplate = nullptr;
    }
}

ParticleTexture &ParticleTexture::operator=(const ParticleTexture &rhs)
{
    if (this != &rhs)
    {
        m_frameCount = rhs.m_frameCount;
        m_frameStart = rhs.m_frameStart;
        m_frameEnd = rhs.m_frameEnd;
        m_frameUVSize = rhs.m_frameUVSize;
        m_framesPerColumn = rhs.m_framesPerColumn;
        m_framesPerSecond = rhs.m_framesPerSecond;
        m_textureVisible = rhs.m_textureVisible;
        setShaderPath(rhs.m_shaderPath.getString());
    }
    return *this;
}

void ParticleTexture::setShaderPath(const char *path)
{
    TemporaryCrcString temporaryCrcString(path, false);
    if (m_shaderPath != temporaryCrcString)
    {
        if (m_cachedShaderTemplate)
        {
            m_cachedShaderTemplate->release();
            m_cachedShaderTemplate = nullptr;
        }
        m_shaderPath.set(path, false);
        if (!m_shaderPath.isEmpty())
            m_cachedShaderTemplate = ShaderTemplateList::fetch(path);
    }
}

// Cell (frame % framesPerColumn, frame / framesPerColumn) of the atlas; the products and sums are x87 temporaries rounded to float on store.
void ParticleTexture::getFrameUVs(int frame, float &au, float &av, float &bu, float &bv, float &cu, float &cv, float &du, float &dv) const
{
    const int columns = m_framesPerColumn;
    const double size = static_cast<double>(m_frameUVSize);
    cu = static_cast<float>(static_cast<double>(frame % columns) * size);
    cv = static_cast<float>(static_cast<double>(frame / columns) * size);
    au = static_cast<float>(static_cast<double>(cu) + size);
    av = static_cast<float>(size + static_cast<double>(cv));
    bu = au;
    bv = cv;
    du = cu;
    dv = av;
}

// the frame is truncate((wrappedAge / loopDuration) * usedFrames), instead of (age * fps) modulo usedFrames.
// Every x87 operation of the original (fmul / fdiv / fsub on the stack) is rounded to the precision control of the process (24 bits in the retail client,
// 53 bits in the 53 bit differential runs): X87::Rounder models both.
void ParticleTexture::getUVs(float particleAgePercent, float age, float &au, float &av, float &bu, float &bv, float &cu, float &cv, float &du, float &dv) const
{
    const X87::Rounder r;
    int frame = m_frameStart;
    const double usedFrames = static_cast<double>(static_cast<float>((m_frameEnd - m_frameStart) + 1));   // stored as a float (fstp dword [ebp - 4])

    union { float f; int i; } rate;
    rate.f = m_framesPerSecond;
    if (rate.i == static_cast<int>(0xbf800000))   // the original compares the raw bits with -1.0f
    {
        if (m_frameStart != m_frameEnd)
            frame += ftol(r(usedFrames * static_cast<double>(particleAgePercent)));
    }
    else if (age > 0.0f && m_framesPerSecond > 0.0f)
    {
        const double loopDuration = r(usedFrames / static_cast<double>(m_framesPerSecond));
        double wrapped = static_cast<double>(age);
        while (wrapped > loopDuration)
            wrapped = r(wrapped - loopDuration);
        frame += ftol(r(r(wrapped / loopDuration) * usedFrames));
    }
    getFrameUVs(frame, au, av, bu, bv, cu, cv, du, dv);
}

// unlike ParticleDescription an unknown version only leaves the texture untouched
void ParticleTexture::load(Iff &iff)
{
    if (!iff.enterForm(TAG_PTEX))
        return;
    if (iff.getCurrentName() == ParticleIff::tag0000())
        load_0000(iff);
    ParticleIff::exitForm(iff);
}

void ParticleTexture::load_0000(Iff &iff)
{
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "ParticleTexture::load_0000");
    const std::string shaderPath = iff.read_string();
    setShaderPath(shaderPath.c_str());
    m_frameCount = iff.read_int32();
    m_frameStart = iff.read_int32();
    m_frameEnd = iff.read_int32();
    m_frameUVSize = iff.read_float();
    m_framesPerColumn = iff.read_int32();
    m_framesPerSecond = iff.read_float();
    m_textureVisible = iff.read_uint8() != 0;
    ParticleIff::exitChunk(iff);
}

void ParticleTexture::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_PTEX);
    writer.insertChunk(ParticleIff::tag0000());
    writer.insertChunkString(m_shaderPath.getString());
    writer.insertChunkData(static_cast<int32_t>(m_frameCount));
    writer.insertChunkData(static_cast<int32_t>(m_frameStart));
    writer.insertChunkData(static_cast<int32_t>(m_frameEnd));
    writer.insertChunkData(m_frameUVSize);
    writer.insertChunkData(static_cast<int32_t>(m_framesPerColumn));
    writer.insertChunkData(m_framesPerSecond);
    writer.insertChunkData(static_cast<uint8_t>(m_textureVisible ? 1 : 0));
    writer.exitChunk();
    writer.exitForm();
}

void ParticleTexture::setFrameCount(int frameCount)
{
    m_frameCount = frameCount;
    if (frameCount == 4)
        m_framesPerColumn = 2;
    else if (frameCount == 16)
        m_framesPerColumn = 4;
    else if (frameCount != 1)
        m_framesPerColumn = 1;
    if (m_framesPerColumn > 1)
        m_frameUVSize = static_cast<float>(1.0 / static_cast<double>(m_framesPerColumn));
}
