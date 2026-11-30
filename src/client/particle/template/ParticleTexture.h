// ParticleTexture.h -- the shader / frame-animation description of a particle (square power-of-two atlas).
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLETEXTURE_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLETEXTURE_H

#include "CrcStrings.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
class ShaderTemplate;
namespace ParticleIff { class Writer; }

class ParticleTexture
{
public:
    ParticleTexture();
    ParticleTexture(const char *shaderPath, int frameCount = 1, int startFrame = 0, int endFrame = 0, float framesPerSecond = -1.0f, bool textureVisible = true);
    ParticleTexture(const ParticleTexture &rhs);
    ~ParticleTexture();
    ParticleTexture &operator=(const ParticleTexture &rhs);

    void setShaderPath(const char *path);
    const PersistentCrcString &getShaderPath() const { return m_shaderPath; }
    int   getFrameCount() const { return m_frameCount; }
    int   getFrameStart() const { return m_frameStart; }
    int   getFrameEnd() const { return m_frameEnd; }
    float getFramesPerSecond() const { return m_framesPerSecond; }
    bool  isTextureVisible() const { return m_textureVisible; }
    float getFrameUVSize() const { return m_frameUVSize; }
    int   getFramesPerColumn() const { return m_framesPerColumn; }
    const ShaderTemplate *getCachedShaderTemplate() const { return m_cachedShaderTemplate; }

    void getUVs(float particleAgePercent, float age, float &au, float &av, float &bu, float &bv, float &cu, float &cv, float &du, float &dv) const;
    void getFrameUVs(int frame, float &au, float &av, float &bu, float &bv, float &cu, float &cv, float &du, float &dv) const;

    void setStartFrame(int startFrame) { m_frameStart = startFrame; }
    void setEndFrame(int endFrame) { m_frameEnd = endFrame; }
    void setFrameCount(int frameCount);
    void setFramesPerSecond(float framesPerSecond) { m_framesPerSecond = framesPerSecond; }

    void load(Iff &iff);
    void write(ParticleIff::Writer &writer) const;

private:
    void load_0000(Iff &iff);

    const ShaderTemplate *m_cachedShaderTemplate;   // +0
    PersistentCrcString   m_shaderPath;             // +4
    int                   m_frameCount;             // +0x14
    int                   m_frameStart;             // +0x18
    int                   m_frameEnd;               // +0x1c
    float                 m_frameUVSize;            // +0x20
    int                   m_framesPerColumn;        // +0x24
    float                 m_framesPerSecond;        // +0x28
    bool                  m_textureVisible;         // +0x2c
};

SWG_ORIGINAL_LAYOUT(sizeof(ParticleTexture) == 0x30, "ParticleTexture is 0x30 bytes in the original");

#endif
