// see InteriorEnvironmentBlock.h
// InteriorEnvironmentBlock.cpp -- InteriorEnvironmentBlock.
#include "InteriorEnvironmentBlock.h"

#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

namespace
{
    std::set<std::string> s_reported;

    void logUnimplemented(const char *what)
    {
        if (s_reported.insert(what).second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }

    const Texture *defaultFetch(const char *fileName)
    {
        if (TextureList::isInstalled())
            return TextureList::fetch(fileName);
        logUnimplemented("InteriorEnvironmentBlock environment texture (TextureList::fetch): TextureList is not installed, the texture stays NULL");
        return nullptr;
    }

    const Texture *defaultFetchDefaultEnvironment()
    {
        if (TextureList::isInstalled())
            return TextureList::fetchDefaultEnvironmentTexture();
        logUnimplemented("InteriorEnvironmentBlock default environment texture (TextureList::fetchDefaultEnvironmentTexture): TextureList is not installed, the texture stays NULL");
        return nullptr;
    }

    void defaultRelease(const Texture *texture)
    {
        if (texture)
            texture->release();
    }

    InteriorEnvironmentBlock::TextureHooks makeDefaults()
    {
        InteriorEnvironmentBlock::TextureHooks h;
        h.fetch = &defaultFetch;
        h.fetchDefaultEnvironment = &defaultFetchDefaultEnvironment;
        h.release = &defaultRelease;
        return h;
    }

    InteriorEnvironmentBlock::TextureHooks s_hooks = makeDefaults();
}

InteriorEnvironmentBlock::TextureHooks &InteriorEnvironmentBlock::textureHooks() { return s_hooks; }
void InteriorEnvironmentBlock::resetTextureHooks() { s_hooks = makeDefaults(); }

InteriorEnvironmentBlockData::InteriorEnvironmentBlockData()
: m_name(nullptr),
  m_dayAmbientSoundTemplateName(nullptr),
  m_nightAmbientSoundTemplateName(nullptr),
  m_firstMusicSoundTemplateName(nullptr),
  m_surfaceType(nullptr),
  m_fogEnabled(false),
  m_fogDensity(0.0f),
  m_fogColor(1.0f, 0.0f, 0.0f, 0.0f),
  m_environmentTextureName(nullptr),
  m_roomType(0)
{
}

InteriorEnvironmentBlock::InteriorEnvironmentBlock()
: m_name(new PersistentCrcString),
  m_dayAmbientSoundTemplateName(new PersistentCrcString),
  m_nightAmbientSoundTemplateName(new PersistentCrcString),
  m_firstMusicSoundTemplateName(new PersistentCrcString),
  m_surfaceType(nullptr),
  m_fogEnabled(false),
  m_fogDensity(0.0f),
  m_fogColor(1.0f, 0.0f, 0.0f, 0.0f),
  m_environmentTexture(nullptr),
  m_roomType(0)
{
}

InteriorEnvironmentBlock::~InteriorEnvironmentBlock()
{
    clear();
    delete m_name;
    delete m_dayAmbientSoundTemplateName;
    delete m_nightAmbientSoundTemplateName;
    delete m_firstMusicSoundTemplateName;
}

void InteriorEnvironmentBlock::clear()
{
    m_name->set("", false);                                 // vtable slot 4 with the empty string
    m_dayAmbientSoundTemplateName->set("", false);
    m_nightAmbientSoundTemplateName->set("", false);
    m_firstMusicSoundTemplateName->set("", false);
    delete[] m_surfaceType;
    m_surfaceType = nullptr;
    if (m_environmentTexture)
    {
        s_hooks.release(m_environmentTexture);              // Texture::release
        m_environmentTexture = nullptr;
    }
}

void InteriorEnvironmentBlock::setData(const InteriorEnvironmentBlockData &data)
{
    clear();
    m_name->set(data.m_name, true);
    if (data.m_dayAmbientSoundTemplateName && *data.m_dayAmbientSoundTemplateName)
        m_dayAmbientSoundTemplateName->set(data.m_dayAmbientSoundTemplateName, true);
    if (data.m_nightAmbientSoundTemplateName && *data.m_nightAmbientSoundTemplateName)
        m_nightAmbientSoundTemplateName->set(data.m_nightAmbientSoundTemplateName, true);
    if (data.m_firstMusicSoundTemplateName && *data.m_firstMusicSoundTemplateName)
        m_firstMusicSoundTemplateName->set(data.m_firstMusicSoundTemplateName, true);
    if (data.m_surfaceType && *data.m_surfaceType)
    {
        const size_t length = std::strlen(data.m_surfaceType) + 1;
        m_surfaceType = new char[length];                   // copy
        std::memcpy(m_surfaceType, data.m_surfaceType, length);
    }
    m_fogEnabled = data.m_fogEnabled;
    m_fogDensity = data.m_fogDensity;
    m_fogColor = data.m_fogColor;
    if (data.m_environmentTextureName && *data.m_environmentTextureName)
        m_environmentTexture = s_hooks.fetch(data.m_environmentTextureName);
    else
        m_environmentTexture = s_hooks.fetchDefaultEnvironment();
    m_roomType = data.m_roomType;
}
