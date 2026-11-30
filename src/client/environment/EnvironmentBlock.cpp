// EnvironmentBlock.cpp -- see EnvironmentBlock.h for the layout.
#include "EnvironmentBlock.h"

#include "AppearanceTemplateList.h"
#include "CrcStrings.h"
#include "EnvironmentExternals.h"
#include "EnvironmentRampImage.h"
#include "Object.h"
#include "Vector.h"

#include <cstring>

namespace
{
    const float ms_oo128 = 1.0f / 128.0f;
    const float ms_oo255 = 1.0f / 255.0f;
    const float ms_lightScale = 4.0f;
    const float ms_128 = 128.0f;

    // operator new + byte copy loop of (null stays null)
    char *duplicate(const char *source)
    {
        if (!source)
            return nullptr;
        const size_t length = std::strlen(source) + 1;
        char *result = new char[length];
        std::memcpy(result, source, length);
        return result;
    }

    bool isNullOrEmpty(const char *text)
    {
        return !text || !*text;
    }

    // the three ramp channel kinds
    inline void splitRgb(PackedArgb p, PackedRgb &rgb)
    {
        const uint32_t argb = p.getArgb();
        rgb.r = static_cast<uint8_t>(argb >> 16);
        rgb.g = static_cast<uint8_t>(argb >> 8);
        rgb.b = static_cast<uint8_t>(argb);
    }

    inline float alphaUnit(PackedArgb p)
    {
        return static_cast<float>(p.getArgb() >> 24) * ms_oo255;
    }

    inline float alphaScale(PackedArgb p)
    {
        return (static_cast<float>(p.getArgb() >> 24) - ms_128) * ms_oo128 * ms_lightScale;
    }
}

// ======================================================================
// EnvironmentBlockNamespace::CameraAttachedController
// ======================================================================

namespace EnvironmentBlockNamespace
{
    CameraAttachedController::CameraAttachedController(Object *owner) :
        Controller(owner)
    {
    }

    CameraAttachedController::~CameraAttachedController()
    {
    }

    // the owner (the attached sky object) takes the orientation that makes it look the same way as the world, i.e. k and j of the
    // world axes expressed in the parent (camera) frame.  Returns 0.0 (cms_alterNextFrame in this build), not cms_keepNoAlter.
    float CameraAttachedController::realAlter(float /*time*/)
    {
        Object *const owner = getOwner();
        if (owner)
        {
            const Object *const parent = owner->getParent();
            if (parent)
            {
                const Vector k = parent->rotate_w2o(Vector::unitZ);
                const Vector j = parent->rotate_w2o(Vector::unitY);
                owner->setTransformKJ_o2p(k, j);
            }
        }
        return 0.0f;
    }
}

// ======================================================================
// EnvironmentBlockData
// ======================================================================

EnvironmentBlockData::EnvironmentBlockData() :
    m_name(nullptr),
    m_familyId(0),
    m_weatherIndex(0),
    m_gradientSkyTextureName(nullptr),
    m_cloudLayerBottomShaderTemplateName(nullptr),
    m_cloudLayerBottomShaderSize(0.0f),
    m_cloudLayerBottomSpeed(0.0f),
    m_cloudLayerTopShaderTemplateName(nullptr),
    m_cloudLayerTopShaderSize(0.0f),
    m_cloudLayerTopSpeed(0.0f),
    m_colorRampFileName(nullptr),
    m_shadowsEnabled(false),
    m_fogEnabled(false),
    m_minimumFogDensity(0.0f),
    m_maximumFogDensity(0.0f),
    m_cameraAppearanceTemplateName(nullptr),
    m_dayEnvironmentTextureName(nullptr),
    m_nightEnvironmentTextureName(nullptr),
    m_day1AmbientSoundTemplateName(nullptr),
    m_day2AmbientSoundTemplateName(nullptr),
    m_night1AmbientSoundTemplateName(nullptr),
    m_night2AmbientSoundTemplateName(nullptr),
    m_firstMusicSoundTemplateName(nullptr),
    m_sunriseMusicSoundTemplateName(nullptr),
    m_sunsetMusicSoundTemplateName(nullptr),
    m_windSpeedScale(0.0f)
{
}

// ======================================================================
// EnvironmentBlock
// ======================================================================

EnvironmentBlock::EnvironmentBlock() :
    m_name(nullptr),
    m_familyId(0),
    m_weatherIndex(0),
    m_gradientSkyTextureName(nullptr),
    m_gradientSkyTexture(nullptr),
    m_cloudLayerBottomShaderTemplateName(nullptr),
    m_cloudLayerBottomShaderSize(0.0f),
    m_cloudLayerBottomSpeed(0.0f),
    m_cloudLayerTopShaderTemplateName(nullptr),
    m_cloudLayerTopShaderSize(0.0f),
    m_cloudLayerTopSpeed(0.0f),
    m_ambientColorRamp(),
    m_celestialAlphaRamp(),
    m_mainDiffuseColorRamp(),
    m_mainDiffuseColorScale(),
    m_mainSpecularColorRamp(),
    m_mainSpecularColorScale(),
    m_fillColorRamp(),
    m_fillColorScale(),
    m_bounceColorRamp(),
    m_bounceColorScale(),
    m_clearColorRamp(),
    m_sunMoonAlphaRamp(),
    m_shadowsEnabled(false),
    m_fogEnabled(false),
    m_fogColorRamp(),
    m_starAlphaRamp(),
    m_minimumFogDensity(0.0f),
    m_maximumFogDensity(0.0f),
    m_shadowRamp(),                                       // VectorArgb == {1, 0, 0, 0}: the loop of stores 0x3f800000, 0, 0, 0
    m_cameraAttachedObject(),
    m_dayEnvironmentTexture(nullptr),
    m_nightEnvironmentTexture(nullptr),
    m_day1AmbientSoundTemplateName(new PersistentCrcString()),
    m_day2AmbientSoundTemplateName(new PersistentCrcString()),
    m_night1AmbientSoundTemplateName(new PersistentCrcString()),
    m_night2AmbientSoundTemplateName(new PersistentCrcString()),
    m_firstMusicSoundTemplateName(new PersistentCrcString()),
    m_sunriseMusicSoundTemplateName(new PersistentCrcString()),
    m_sunsetMusicSoundTemplateName(new PersistentCrcString()),
    m_windSpeedScale(0.0f)
{
}

EnvironmentBlock::~EnvironmentBlock()
{
    clear();
    delete m_day1AmbientSoundTemplateName;
    delete m_day2AmbientSoundTemplateName;
    delete m_night1AmbientSoundTemplateName;
    delete m_night2AmbientSoundTemplateName;
    delete m_firstMusicSoundTemplateName;
    delete m_sunriseMusicSoundTemplateName;
    delete m_sunsetMusicSoundTemplateName;
    // ~Watcher<Object> follows (resets the vptr to the base watcher and removes itself from the target's list)
}

const CrcString *EnvironmentBlock::getDay1AmbientSoundTemplateName() const { return m_day1AmbientSoundTemplateName; }
const CrcString *EnvironmentBlock::getDay2AmbientSoundTemplateName() const { return m_day2AmbientSoundTemplateName; }
const CrcString *EnvironmentBlock::getNight1AmbientSoundTemplateName() const { return m_night1AmbientSoundTemplateName; }
const CrcString *EnvironmentBlock::getNight2AmbientSoundTemplateName() const { return m_night2AmbientSoundTemplateName; }
const CrcString *EnvironmentBlock::getFirstMusicSoundTemplateName() const { return m_firstMusicSoundTemplateName; }
const CrcString *EnvironmentBlock::getSunriseMusicSoundTemplateName() const { return m_sunriseMusicSoundTemplateName; }
const CrcString *EnvironmentBlock::getSunsetMusicSoundTemplateName() const { return m_sunsetMusicSoundTemplateName; }

void EnvironmentBlock::clear()
{
    delete[] m_name;
    m_name = nullptr;
    if (m_gradientSkyTextureName)
    {
        delete[] m_gradientSkyTextureName;
        m_gradientSkyTextureName = nullptr;
    }
    if (m_gradientSkyTexture)
    {
        EnvironmentExternals::hooks().releaseTexture(m_gradientSkyTexture);
        m_gradientSkyTexture = nullptr;
    }
    if (m_cloudLayerBottomShaderTemplateName)
    {
        delete[] m_cloudLayerBottomShaderTemplateName;
        m_cloudLayerBottomShaderTemplateName = nullptr;
    }
    if (m_cloudLayerTopShaderTemplateName)
    {
        delete[] m_cloudLayerTopShaderTemplateName;
        m_cloudLayerTopShaderTemplateName = nullptr;
    }
    if (Object *const camera = m_cameraAttachedObject.getPointer())
    {
        delete camera;                                  // virtual deleting destructor (slot 0, flag 1); clears the watcher through the WatchedByList
        if (m_cameraAttachedObject.getPointer())
            m_cameraAttachedObject = static_cast<Object *>(nullptr);
    }
    if (m_dayEnvironmentTexture)
    {
        EnvironmentExternals::hooks().releaseTexture(m_dayEnvironmentTexture);
        m_dayEnvironmentTexture = nullptr;
    }
    if (m_nightEnvironmentTexture)
    {
        EnvironmentExternals::hooks().releaseTexture(m_nightEnvironmentTexture);
        m_nightEnvironmentTexture = nullptr;
    }
    m_day1AmbientSoundTemplateName->set("", false);
    m_day2AmbientSoundTemplateName->set("", false);
    m_night1AmbientSoundTemplateName->set("", false);
    m_night2AmbientSoundTemplateName->set("", false);
    m_firstMusicSoundTemplateName->set("", false);
    m_sunriseMusicSoundTemplateName->set("", false);
    m_sunsetMusicSoundTemplateName->set("", false);
}

void EnvironmentBlock::setData(const EnvironmentBlockData &data)
{
    clear();

    m_name = duplicate(data.m_name);
    m_familyId = data.m_familyId;
    m_weatherIndex = data.m_weatherIndex;

    if (!isNullOrEmpty(data.m_gradientSkyTextureName))
    {
        m_gradientSkyTextureName = duplicate(data.m_gradientSkyTextureName);
        m_gradientSkyTexture = EnvironmentExternals::hooks().fetchTexture(data.m_gradientSkyTextureName);      // TextureList::fetch
    }

    if (!isNullOrEmpty(data.m_cloudLayerBottomShaderTemplateName))
        m_cloudLayerBottomShaderTemplateName = duplicate(data.m_cloudLayerBottomShaderTemplateName);
    m_cloudLayerBottomShaderSize = data.m_cloudLayerBottomShaderSize;
    m_cloudLayerBottomSpeed = data.m_cloudLayerBottomSpeed;

    if (!isNullOrEmpty(data.m_cloudLayerTopShaderTemplateName))
        m_cloudLayerTopShaderTemplateName = duplicate(data.m_cloudLayerTopShaderTemplateName);
    m_cloudLayerTopShaderSize = data.m_cloudLayerTopShaderSize;
    m_cloudLayerTopSpeed = data.m_cloudLayerTopSpeed;

    loadColorRamps(data.m_colorRampFileName);

    m_shadowsEnabled = data.m_shadowsEnabled;
    m_fogEnabled = data.m_fogEnabled;
    m_minimumFogDensity = data.m_minimumFogDensity;
    m_maximumFogDensity = data.m_maximumFogDensity;

    if (!isNullOrEmpty(data.m_cameraAppearanceTemplateName))
    {
        Object *const camera = new Object();
        if (m_cameraAttachedObject.getPointer() != camera)
            m_cameraAttachedObject = camera;
        camera->setController(new EnvironmentBlockNamespace::CameraAttachedController(m_cameraAttachedObject.getPointer()));
        camera->setAppearance(AppearanceTemplateList::createAppearance(data.m_cameraAppearanceTemplateName));
        EnvironmentExternals::hooks().addObjectNotifications(*camera);                         // RenderWorld::addObjectNotifications
    }

    if (isNullOrEmpty(data.m_dayEnvironmentTextureName))
        m_dayEnvironmentTexture = EnvironmentExternals::hooks().fetchDefaultEnvironmentTexture();
    else
        m_dayEnvironmentTexture = EnvironmentExternals::hooks().fetchTexture(data.m_dayEnvironmentTextureName);

    if (isNullOrEmpty(data.m_nightEnvironmentTextureName))
        m_nightEnvironmentTexture = EnvironmentExternals::hooks().fetchDefaultEnvironmentTexture();
    else
        m_nightEnvironmentTexture = EnvironmentExternals::hooks().fetchTexture(data.m_nightEnvironmentTextureName);

    if (!isNullOrEmpty(data.m_day1AmbientSoundTemplateName))
        m_day1AmbientSoundTemplateName->set(data.m_day1AmbientSoundTemplateName, true);
    if (!isNullOrEmpty(data.m_day2AmbientSoundTemplateName))
        m_day2AmbientSoundTemplateName->set(data.m_day2AmbientSoundTemplateName, true);
    if (!isNullOrEmpty(data.m_night1AmbientSoundTemplateName))
        m_night1AmbientSoundTemplateName->set(data.m_night1AmbientSoundTemplateName, true);
    if (!isNullOrEmpty(data.m_night2AmbientSoundTemplateName))
        m_night2AmbientSoundTemplateName->set(data.m_night2AmbientSoundTemplateName, true);
    if (!isNullOrEmpty(data.m_firstMusicSoundTemplateName))
        m_firstMusicSoundTemplateName->set(data.m_firstMusicSoundTemplateName, true);
    if (!isNullOrEmpty(data.m_sunriseMusicSoundTemplateName))
        m_sunriseMusicSoundTemplateName->set(data.m_sunriseMusicSoundTemplateName, true);
    if (!isNullOrEmpty(data.m_sunsetMusicSoundTemplateName))
        m_sunsetMusicSoundTemplateName->set(data.m_sunsetMusicSoundTemplateName, true);
    m_windSpeedScale = data.m_windSpeedScale;
}

// the 256x8 ramp image, row 0 ambient, 1 main diffuse, 2 main specular, 3 fill, 4 bounce, 5 clear + sun/moon alpha
// 6 fog + star alpha, 7 shadow; a missing / invalid image installs the default ramps (second half of the function)
void EnvironmentBlock::loadColorRamps(const char *fileName)
{
    if (fileName)
    {
        const std::unique_ptr<EnvironmentRampImage> image = EnvironmentRampImage::load(fileName);          // ImageFormatList::loadImage
        if (image && image->isValidColorRamp())
        {
            for (int x = 0; x < cms_numberOfRampColors; ++x)
            {
                PackedArgb p = image->getPixel(x, 0);
                splitRgb(p, m_ambientColorRamp[x]);
                m_celestialAlphaRamp[x] = alphaUnit(p);

                p = image->getPixel(x, 1);
                splitRgb(p, m_mainDiffuseColorRamp[x]);
                m_mainDiffuseColorScale[x] = alphaScale(p);

                p = image->getPixel(x, 2);
                splitRgb(p, m_mainSpecularColorRamp[x]);
                m_mainSpecularColorScale[x] = alphaScale(p);

                p = image->getPixel(x, 3);
                splitRgb(p, m_fillColorRamp[x]);
                m_fillColorScale[x] = alphaScale(p);

                p = image->getPixel(x, 4);
                splitRgb(p, m_bounceColorRamp[x]);
                m_bounceColorScale[x] = alphaScale(p);

                p = image->getPixel(x, 5);
                splitRgb(p, m_clearColorRamp[x]);
                m_sunMoonAlphaRamp[x] = alphaUnit(p);

                p = image->getPixel(x, 6);
                splitRgb(p, m_fogColorRamp[x]);
                m_starAlphaRamp[x] = alphaUnit(p);

                p = image->getPixel(x, 7);
                m_shadowRamp[x] = VectorArgb(p);
            }
            return;
        }
    }

    for (int x = 0; x < cms_numberOfRampColors; ++x)
    {
        m_ambientColorRamp[x] = PackedRgb::solidGray;
        m_celestialAlphaRamp[x] = 1.0f;
        m_mainDiffuseColorRamp[x] = PackedRgb::solidWhite;
        m_mainDiffuseColorScale[x] = 1.0f;
        m_mainSpecularColorRamp[x] = PackedRgb::solidWhite;
        m_mainSpecularColorScale[x] = 1.0f;
        m_fillColorRamp[x] = PackedRgb::solidBlack;
        m_fillColorScale[x] = 1.0f;
        m_bounceColorRamp[x] = PackedRgb::solidBlack;
        m_bounceColorScale[x] = 1.0f;
        m_clearColorRamp[x] = PackedRgb(0xff, 0x00, 0xff);              // stores 0x00ff then 0xff: magenta (not white)
        m_sunMoonAlphaRamp[x] = 1.0f;
        m_fogColorRamp[x] = PackedRgb::solidGray;
        m_starAlphaRamp[x] = 1.0f;
        m_shadowRamp[x] = VectorArgb::solidGray;
    }
}
