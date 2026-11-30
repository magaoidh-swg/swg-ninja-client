// LightningAppearanceTemplate.h -- the AppearanceTemplate registered for FORM LEFX (lightning bolt effect files).
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_LIGHTNINGAPPEARANCETEMPLATE_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_LIGHTNINGAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Colors.h"
#include "ParticleTexture.h"
#include "Tag.h"
#include "WaveForm.h"

#include <string>

class Appearance;
class Iff;
namespace ParticleIff { class Writer; }

class LightningAppearanceTemplate : public AppearanceTemplate
{
public:
    enum AppearanceCount { AC_single, AC_onePerBolt };
    typedef Appearance *(*CreateAppearanceFunction)(const LightningAppearanceTemplate *appearanceTemplate);

    LightningAppearanceTemplate();
    explicit LightningAppearanceTemplate(const char *name, Iff *iff = nullptr);
    virtual ~LightningAppearanceTemplate();
    virtual Appearance *createAppearance() const;

    static AppearanceTemplate *create(const char *name, Iff *iff);
    static void install();
    static void remove();
    static bool isInstalled();
    static Tag  getTag();
    static void setCreateAppearanceFunction(CreateAppearanceFunction factory);   // seam for LightningAppearance (particle runtime package)

    void load(Iff &iff);
    void write(ParticleIff::Writer &writer) const;

    const ParticleTexture &getParticleTexture() const { return m_particleTexture; }

    void  setLargeBoltPercent(float percent);
    float getLargeBoltPercent() const { return m_largeBoltPercent; }
    void  setLargeBoltColor(float red, float green, float blue);
    const VectorArgb &getLargeBoltColor() const { return m_largeBoltColor; }
    void  setLargeBoltThickness(float v) { m_largeBoltThickness = v; }
    float getLargeBoltThickness() const { return m_largeBoltThickness; }
    void  setLargeBoltAlpha(float v) { m_largeBoltAlpha = v; }
    float getLargeBoltAlpha() const { return m_largeBoltAlpha; }
    void  setLargeBoltChaos(float v) { m_largeBoltChaos = v; }
    float getLargeBoltChaos() const { return m_largeBoltChaos; }
    void  setLargeBoltAmplitude(const WaveForm &amplitude) { m_largeBoltAmplitude = amplitude; }
    const WaveForm &getLargeBoltAmplitude() const { return m_largeBoltAmplitude; }
    float getLargeBoltBaseAmplitude() const;
    float getLargeBoltStartAmplitude() const;
    float getLargeBoltStartUntil() const;
    float getLargeBoltEndFrom() const;
    float getLargeBoltEndAmplitude() const;
    void  setLargeBoltArc(float v) { m_largeBoltArc = v; }
    float getLargeBoltArc() const { return m_largeBoltArc; }
    void  setLargeBoltShaderScrollSpeed(float v) { m_largeBoltShaderScrollSpeed = v; }
    float getLargeBoltShaderScrollSpeed() const { return m_largeBoltShaderScrollSpeed; }
    void  setLargeBoltShaderStretchDistance(float v) { m_largeBoltShaderStretchDistance = v; }
    float getLargeBoltShaderStretchDistance() const { return m_largeBoltShaderStretchDistance; }

    void  setSmallBoltColor(float red, float green, float blue);
    const VectorArgb &getSmallBoltColor() const { return m_smallBoltColor; }
    void  setSmallBoltThickness(float v) { m_smallBoltThickness = v; }
    float getSmallBoltThickness() const { return m_smallBoltThickness; }
    void  setSmallBoltAlpha(float v) { m_smallBoltAlpha = v; }
    float getSmallBoltAlpha() const { return m_smallBoltAlpha; }
    void  setSmallBoltChaos(float v) { m_smallBoltChaos = v; }
    float getSmallBoltChaos() const { return m_smallBoltChaos; }
    void  setSmallBoltAmplitude(const WaveForm &amplitude) { m_smallBoltAmplitude = amplitude; }
    const WaveForm &getSmallBoltAmplitude() const { return m_smallBoltAmplitude; }
    float getSmallBoltBaseAmplitude() const;
    float getSmallBoltStartAmplitude() const;
    float getSmallBoltStartUntil() const;
    float getSmallBoltEndFrom() const;
    float getSmallBoltEndAmplitude() const;
    void  setSmallBoltArc(float v) { m_smallBoltArc = v; }
    float getSmallBoltArc() const { return m_smallBoltArc; }
    void  setSmallBoltShaderScrollSpeed(float v) { m_smallBoltShaderScrollSpeed = v; }
    float getSmallBoltShaderScrollSpeed() const { return m_smallBoltShaderScrollSpeed; }
    void  setSmallBoltShaderStretchDistance(float v) { m_smallBoltShaderStretchDistance = v; }
    float getSmallBoltShaderStretchDistance() const { return m_smallBoltShaderStretchDistance; }

    void setShader(const char *path, int frameCount, float framesPerSecond, int startFrame, int endFrame);
    void setStartAppearancePath(const std::string &path) { m_startAppearancePath = path; }
    const std::string &getStartAppearancePath() const { return m_startAppearancePath; }
    void setStartAppearanceCount(AppearanceCount c) { m_startAppearanceCount = c; }
    AppearanceCount getStartAppearanceCount() const { return m_startAppearanceCount; }
    void setEndAppearancePath(const std::string &path) { m_endAppearancePath = path; }
    const std::string &getEndAppearancePath() const { return m_endAppearancePath; }
    void setEndAppearanceCount(AppearanceCount c) { m_endAppearanceCount = c; }
    AppearanceCount getEndAppearanceCount() const { return m_endAppearanceCount; }
    void setSoundPath(const std::string &path) { m_soundPath = path; }
    const std::string &getSoundPath() const { return m_soundPath; }

private:
    LightningAppearanceTemplate(const LightningAppearanceTemplate &);
    LightningAppearanceTemplate &operator=(const LightningAppearanceTemplate &);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);

    // data members in object order (offsets in the header comment); the initialisers are the values both constructors store
    ParticleTexture m_particleTexture;                                                    // +0x20
    float           m_largeBoltPercent = 0.5f;                                            // +0x50
    float           m_largeBoltThickness = 0.25f, m_largeBoltAlpha = 1.0f;                // +0x54, +0x58
    VectorArgb      m_largeBoltColor = VectorArgb::solidWhite;                            // +0x5c
    float           m_largeBoltChaos = 1.0f;                                              // +0x6c
    WaveForm        m_largeBoltAmplitude;                                                 // +0x70
    float           m_largeBoltArc = 0.0f;                                                // +0x88
    float           m_largeBoltShaderStretchDistance = 0.5f, m_largeBoltShaderScrollSpeed = 0.0f;   // +0x8c, +0x90
    float           m_smallBoltThickness = 0.1f, m_smallBoltAlpha = 0.5f;                 // +0x94, +0x98
    VectorArgb      m_smallBoltColor = VectorArgb::solidWhite;                            // +0x9c
    float           m_smallBoltChaos = 1.0f;                                              // +0xac
    WaveForm        m_smallBoltAmplitude;                                                 // +0xb0
    float           m_smallBoltArc = 0.0f;                                                // +0xc8
    float           m_smallBoltShaderStretchDistance = 0.5f, m_smallBoltShaderScrollSpeed = 0.0f;   // +0xcc, +0xd0
    std::string     m_startAppearancePath, m_endAppearancePath, m_soundPath;              // +0xd4, +0xe0, +0xec
    AppearanceCount m_startAppearanceCount = AC_single, m_endAppearanceCount = AC_single; // +0xf8, +0xfc
};

// (no sizeof static_assert: the original members are STLport containers; the offsets above are the original layout, read from the stores of the original ctors / loaders; the diff test does not compare these objects)

#endif
