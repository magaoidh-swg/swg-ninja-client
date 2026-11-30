// MarkerAppearanceTemplate.h -- the 'MKAT' appearance template: the animated sub-texture sheet of a MarkerAppearance (target markers, selection quads).
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_MARKERAPPEARANCETEMPLATE_H
#define SWG_CLIENT_OBJECTSPECIAL_MARKERAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
class Shader;
class ShaderTemplate;

class MarkerAppearanceTemplate : public AppearanceTemplate
{
public:
    enum AnimationMode
    {
        AM_none,
        AM_timeBasedWrap,
        AM_timeBasedPingPong,
        AM_COUNT
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);
    static AppearanceTemplate *create(const char *name, Iff *iff);

    MarkerAppearanceTemplate(const char *name, Iff &iff);
    virtual ~MarkerAppearanceTemplate();

    virtual Appearance *createAppearance() const;

    float getParentRadiusMultiplier() const { return m_parentRadiusMultiplier; }
    float getParentRadiusAddition() const { return m_parentRadiusAddition; }
    const Shader *fetchShader() const;
    int getTextureStartIndex() const { return m_textureStartIndex; }
    int getTextureStopIndex() const { return m_textureStopIndex; }
    AnimationMode getTextureAnimationMode() const { return m_textureAnimationMode; }
    float getTexturesPerSecond() const { return m_texturesPerSecond; }
    void getUvCoordinates(int textureIndex, float &left, float &top, float &right, float &bottom) const;

private:
    MarkerAppearanceTemplate();
    MarkerAppearanceTemplate(const MarkerAppearanceTemplate &);
    MarkerAppearanceTemplate &operator=(const MarkerAppearanceTemplate &);

    void load_0000(Iff &iff);

    float                 m_parentRadiusMultiplier;   // +0x20
    float                 m_parentRadiusAddition;     // +0x24
    const ShaderTemplate *m_shaderTemplate;           // +0x28
    int                   m_xTextureCount;            // +0x2c
    int                   m_yTextureCount;            // +0x30
    float                 m_uTextureInterval;         // +0x34
    float                 m_vTextureInterval;         // +0x38
    int                   m_textureStartIndex;        // +0x3c
    int                   m_textureStopIndex;         // +0x40
    AnimationMode         m_textureAnimationMode;     // +0x44
    float                 m_texturesPerSecond;        // +0x48
};

SWG_ORIGINAL_LAYOUT(sizeof(MarkerAppearanceTemplate) == 0x4c, "MarkerAppearanceTemplate is 0x4c bytes (MemoryBlockManager element size)");

#endif
