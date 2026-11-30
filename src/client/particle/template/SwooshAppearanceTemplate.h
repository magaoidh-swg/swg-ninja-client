// SwooshAppearanceTemplate.h -- the AppearanceTemplate registered for FORM SWSH (weapon swoosh trail files) plus the weapon swoosh tables.
//
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_SWOOSHAPPEARANCETEMPLATE_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_SWOOSHAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Colors.h"
#include "ParticleTexture.h"
#include "Tag.h"

#include <string>
#include <vector>

class Appearance;
class Iff;
class Object;
namespace ParticleIff { class Writer; }

class SwooshAppearanceTemplate : public AppearanceTemplate
{
public:
    enum FadeAlpha { FA_none, FA_0, FA_1, FA_2, FA_3, FA_4, FA_5, FA_6, FA_7, FA_8, FA_9, FA_count };
    enum TaperGeometry { TG_none, TG_0, TG_1, TG_2, TG_3, TG_4, TG_5, TG_6, TG_7, TG_8, TG_9, TG_count };
    enum AppearancePosition { AP_top, AP_middle, AP_bottom, AP_random };
    typedef Appearance *(*CreateAppearanceFunction)(const SwooshAppearanceTemplate *appearanceTemplate);
    // replaces the original lookup (getObjectBladeColor) in tests; unset (the default) the original lookup runs
    typedef bool (*ObjectBladeColorFunction)(const Object &object, VectorArgb &color);

    // one row of datatables/weapon/swoosh.iff
    struct SwooshInfo
    {
        std::string objectTemplateName;   // ObjectTemplateName column
        std::string swooshName;           // SwooshName column
        bool        useObjectHue;         // UseObjectHue column
    };
    // one row of datatables/weapon/swoosh_hue.iff: hue range [hueMin, hueMax] -> replacement color (red, green, blue in [0,1])
    struct HueEntry
    {
        float hueMin, hueMax, red, green, blue;
    };

    SwooshAppearanceTemplate();
    explicit SwooshAppearanceTemplate(const char *name, Iff *iff = nullptr);
    virtual ~SwooshAppearanceTemplate();
    virtual Appearance *createAppearance() const;

    static void setDefaultTemplate(const SwooshAppearanceTemplate &swooshAppearanceTemplate);
    static const SwooshAppearanceTemplate *getDefaultTemplate();
    static AppearanceTemplate *create(const char *name, Iff *iff);
    static void install();                                           // reads the weapon tables through IffSource
    static void remove();
    static bool isInstalled();
    static Tag  getTag();
    static void setCreateAppearanceFunction(CreateAppearanceFunction factory);   // seam for SwooshAppearance (particle runtime)
    static void setObjectBladeColorFunction(ObjectBladeColorFunction colorFunction);   // test seam over (NULL = the original lookup)
    // the "/private/index_color_blade" palette colour of the object's CustomizationData; false (color untouched) when the object has no
    // CustomizationDataProperty or no such palette variable
    static bool getObjectBladeColor(const Object &object, VectorArgb &color);

    // the weapon swoosh for an object template (looked up by its normalised name); returns whether the object template has a swoosh entry.
    // With UseObjectHue the swoosh color is the object's blade color re-mapped through the hue table.
    static bool getWeaponSwooshInfo(const Object &object, std::string &swooshName, VectorArgb &color);
    static bool getWeaponSwooshInfo(const char *objectTemplateName, const Object *object, std::string &swooshName, VectorArgb &color);
    // RGB to hue (degrees, -1 when the color is black), saturation, value
    static void rgbToHsv(float red, float green, float blue, float &hue, float &saturation, float &value);
    static const std::vector<SwooshInfo> &getSwooshInfoTable();
    static const std::vector<HueEntry> &getHueTable();

    void load(Iff &iff);
    void write(ParticleIff::Writer &writer) const;

    const ParticleTexture &getParticleTexture() const { return m_particleTexture; }
    void  setAlpha(float v) { m_alpha = v; }
    float getAlpha() const { return m_alpha; }
    void  setWidth(float v) { m_width = v; }
    float getWidth() const { return m_width; }
    void  setShaderStretchDistance(float v) { m_shaderStretchDistance = v; }
    float getShaderStretchDistance() const { return m_shaderStretchDistance; }
    void  setShaderScrollSpeed(float v) { m_shaderScrollSpeed = v; }
    float getShaderScrollSpeed() const { return m_shaderScrollSpeed; }
    void  setColor(float red, float green, float blue);
    const VectorArgb &getColor() const { return m_color; }
    void  setShader(const char *path, int frameCount, float framesPerSecond, int startFrame, int endFrame);
    void  setStartAppearancePath(const std::string &path) { m_startAppearancePath = path; }
    const std::string &getStartAppearancePath() const { return m_startAppearancePath; }
    void  setEndAppearancePath(const std::string &path) { m_endAppearancePath = path; }
    const std::string &getEndAppearancePath() const { return m_endAppearancePath; }
    void  setSoundPath(const std::string &path) { m_soundPath = path; }
    const std::string &getSoundPath() const { return m_soundPath; }
    void  setFadeAlpha(FadeAlpha v) { m_fadeAlpha = v; }
    FadeAlpha getFadeAlpha() const { return m_fadeAlpha; }
    void  setTaperGeometry(TaperGeometry v) { m_taperGeometry = v; }
    TaperGeometry getTaperGeometry() const { return m_taperGeometry; }
    void  setMultiplyColorByAlpha(bool v) { m_multiplyColorByAlpha = v; }
    bool  isMultiplyColorByAlpha() const { return m_multiplyColorByAlpha; }
    void  setStartAppearancePosition(AppearancePosition v) { m_startAppearancePosition = v; }
    AppearancePosition getStartAppearancePosition() const { return m_startAppearancePosition; }
    void  setEndAppearancePosition(AppearancePosition v) { m_endAppearancePosition = v; }
    AppearancePosition getEndAppearancePosition() const { return m_endAppearancePosition; }
    void  setSamplesPerSecond(float samplesPerSecond);
    float getSamplesPerSecond() const { return m_samplesPerSecond; }
    void  setSamplePositionCount(unsigned int count);
    unsigned int getSamplePositionCount() const { return m_samplePositionCount; }
    void  setSplineSubQuads(int splineSubQuads);
    int   getSplineSubQuads() const { return m_splineSubQuads; }

    static void  setFullVisibilitySpeed(float speed);
    static float getFullVisibilitySpeed();
    static void  setNoVisibilitySpeed(float speed);
    static float getNoVisibilitySpeed();

private:
    SwooshAppearanceTemplate(const SwooshAppearanceTemplate &);
    SwooshAppearanceTemplate &operator=(const SwooshAppearanceTemplate &);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    ParticleTexture    m_particleTexture;            // +0x20
    float              m_alpha;                      // +0x50
    VectorArgb         m_color;                      // +0x54
    float              m_width;                      // +0x64
    float              m_shaderStretchDistance;      // +0x68
    float              m_shaderScrollSpeed;          // +0x6c
    FadeAlpha          m_fadeAlpha;                  // +0x70
    TaperGeometry      m_taperGeometry;              // +0x74
    bool               m_multiplyColorByAlpha;       // +0x78
    std::string        m_startAppearancePath;        // +0x7c
    std::string        m_endAppearancePath;          // +0x88
    std::string        m_soundPath;                  // +0x94
    AppearancePosition m_startAppearancePosition;    // +0xa0
    AppearancePosition m_endAppearancePosition;      // +0xa4
    float              m_samplesPerSecond;           // +0xa8
    unsigned int       m_samplePositionCount;        // +0xac
    int                m_splineSubQuads;             // +0xb0
};

// (no sizeof static_assert: the original members are STLport containers; the offsets above are the original layout, read from the stores of the original ctors / loaders; the diff test does not compare these objects)

#endif
