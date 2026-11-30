// LightsaberAppearanceTemplate.h -- the .lsb file of a lightsaber hilt: the hilt appearance, the humming sound, the glow light and one description per blade.
//
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABERAPPEARANCETEMPLATE_H
#define SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABERAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "CrcStrings.h"

#include <cstddef>
#include <vector>

class Iff;
class ShaderTemplate;

class LightsaberAppearanceTemplate : public AppearanceTemplate
{
public:
    class BladeTemplate
    {
    public:
        BladeTemplate(int index, const char *shaderName, float length, float width, float extendRate, float retractRate);
        int getIndex() const { return m_index; }
        const CrcString &getShaderName() const { return m_shaderName; }
        float getLength() const { return m_length; }                  // reads it through the template
        float getWidth() const { return m_width; }
        float getExtendRate() const { return m_extendRate; }
        float getRetractRate() const { return m_retractRate; }

    private:
        int m_index;                           // +0
        PersistentCrcString m_shaderName;      // +4
        float m_length;                        // +0x14
        float m_width;                         // +0x18
        float m_extendRate;                    // +0x1c
        float m_retractRate;                   // +0x20
    };

    // what preloadAssets keeps alive: the hilt template and the blade shader templates
    struct Cache
    {
        const AppearanceTemplate *coreTemplate;               // +0
        std::vector<const ShaderTemplate *> shaderTemplates;  // +4
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static AppearanceTemplate *create(const char *name, Iff *iff);

    LightsaberAppearanceTemplate(const char *name, Iff &iff);
    virtual ~LightsaberAppearanceTemplate();

    virtual Appearance *createAppearance() const;
    virtual void preloadAssets() const;
    virtual void garbageCollect() const;

    // the hilt: created from the preloaded template when there is one, else straight from the BASE file name
    Appearance *createCoreAppearance() const;
    Appearance *createBladeAppearance(int bladeIndex) const;                   // BladeTemplate::createAppearance

    const CrcString &getBaseAppearanceName() const { return m_baseAppearanceName; }
    const CrcString &getAmbientSoundName() const { return m_ambientSoundName; }
    bool  getHasLight() const { return m_hasLight; }
    uint32_t getLightColor() const { return m_lightColor; }                    // the address of +0x44; the colour is an ARGB word
    void  getLightRange(float &minimum, float &maximum) const { minimum = m_lightRangeMin; maximum = m_lightRangeMax; }
    void  getLightFadeTimes(float &fadeIn, float &fadeOut) const { fadeIn = m_lightFadeInTime; fadeOut = m_lightFadeOutTime; }
    bool  getLightOnlyAtDay() const { return m_lightOnlyAtDay; }
    int   getBladeCount() const { return static_cast<int>(m_blades.size()); }
    const BladeTemplate &getBladeTemplate(int index) const { return *m_blades[static_cast<size_t>(index)]; }
    float getBladeLength(int index) const { return getBladeTemplate(index).getLength(); }
    float getBladeWidth(int index) const { return getBladeTemplate(index).getWidth(); }
    float getBladeExtendRate(int index) const { return getBladeTemplate(index).getExtendRate(); }
    float getBladeRetractRate(int index) const { return getBladeTemplate(index).getRetractRate(); }
    const Cache *getCache() const { return m_cache; }                          // +0x68

private:
    LightsaberAppearanceTemplate();
    LightsaberAppearanceTemplate(const LightsaberAppearanceTemplate &);
    LightsaberAppearanceTemplate &operator=(const LightsaberAppearanceTemplate &);

    void load_0000(Iff &iff);

    PersistentCrcString m_baseAppearanceName;      // +0x20
    PersistentCrcString m_ambientSoundName;        // +0x30
    bool                m_hasLight;                // +0x40
    uint32_t            m_lightColor;              // +0x44
    float               m_lightRangeMin;           // +0x48
    float               m_lightRangeMax;           // +0x4c
    float               m_lightFadeInTime;         // +0x50
    float               m_lightFadeOutTime;        // +0x54
    bool                m_lightOnlyAtDay;          // +0x58
    std::vector<BladeTemplate *> m_blades;         // +0x5c (STLport layout in the original; std::vector here)
    mutable Cache      *m_cache;                   // +0x68
};

#endif
