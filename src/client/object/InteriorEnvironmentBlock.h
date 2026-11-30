// InteriorEnvironmentBlock.h -- the environment of one interior cell: ambient / music sound templates, fog, an environment texture, a room type.
//
//
// The environment texture is fetched through the texture hooks below (the reconstructed TextureList needs an installed graphics device; without one the
// default hook logs "UNIMPLEMENTED" and leaves the texture NULL so that the data tables still load).
#ifndef SWG_CLIENT_OBJECT_INTERIORENVIRONMENTBLOCK_H
#define SWG_CLIENT_OBJECT_INTERIORENVIRONMENTBLOCK_H

#include "Colors.h"
#include "CrcStrings.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Texture;

class InteriorEnvironmentBlockData
{
public:
    InteriorEnvironmentBlockData();

    const char *m_name;                                     // +0x00
    const char *m_dayAmbientSoundTemplateName;              // +0x04
    const char *m_nightAmbientSoundTemplateName;            // +0x08
    const char *m_firstMusicSoundTemplateName;              // +0x0c
    const char *m_surfaceType;                              // +0x10
    bool        m_fogEnabled;                               // +0x14
    float       m_fogDensity;                               // +0x18
    VectorArgb  m_fogColor;                                 // +0x1c
    const char *m_environmentTextureName;                   // +0x2c
    int         m_roomType;                                 // +0x30
};

class InteriorEnvironmentBlock
{
public:
    // texture seams: TextureList::fetch(char const *), TextureList::fetchDefaultEnvironmentTexture, Texture::release
    struct TextureHooks
    {
        const Texture *(*fetch)(const char *fileName);
        const Texture *(*fetchDefaultEnvironment)();
        void (*release)(const Texture *texture);
    };
    static TextureHooks &textureHooks();
    static void resetTextureHooks();

    InteriorEnvironmentBlock();
    ~InteriorEnvironmentBlock();

    void setData(const InteriorEnvironmentBlockData &data);

    const CrcString *getName() const { return m_name; }
    const CrcString *getDayAmbientSoundTemplateName() const { return m_dayAmbientSoundTemplateName; }
    const CrcString *getNightAmbientSoundTemplateName() const { return m_nightAmbientSoundTemplateName; }
    const CrcString *getFirstMusicSoundTemplateName() const { return m_firstMusicSoundTemplateName; }
    const char *getSurfaceType() const { return m_surfaceType; }
    bool getFogEnabled() const { return m_fogEnabled; }
    float getFogDensity() const { return m_fogDensity; }
    const VectorArgb &getFogColor() const { return m_fogColor; }
    const Texture *getEnvironmentTexture() const { return m_environmentTexture; }
    int getRoomType() const { return m_roomType; }                                          // no out-of-line copy in the original

private:
    InteriorEnvironmentBlock(const InteriorEnvironmentBlock &);
    InteriorEnvironmentBlock &operator=(const InteriorEnvironmentBlock &);
    void clear();

    PersistentCrcString *m_name;                            // +0x00
    PersistentCrcString *m_dayAmbientSoundTemplateName;     // +0x04
    PersistentCrcString *m_nightAmbientSoundTemplateName;   // +0x08
    PersistentCrcString *m_firstMusicSoundTemplateName;     // +0x0c
    char       *m_surfaceType;                              // +0x10
    bool        m_fogEnabled;                               // +0x14
    float       m_fogDensity;                               // +0x18
    VectorArgb  m_fogColor;                                 // +0x1c
    const Texture *m_environmentTexture;                    // +0x2c
    int         m_roomType;                                 // +0x30
};

SWG_ORIGINAL_LAYOUT(sizeof(InteriorEnvironmentBlock) == 0x34, "InteriorEnvironmentBlock is 0x34 bytes (operator new)");
SWG_ORIGINAL_LAYOUT(sizeof(InteriorEnvironmentBlockData) == 0x34, "InteriorEnvironmentBlockData is 0x34 bytes");

#endif
