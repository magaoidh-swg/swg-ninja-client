// see SpaceTerrainAppearanceTemplate.h
#include "SpaceTerrainAppearanceTemplate.h"

#include "Fatal.h"
#include "Iff.h"
#include "X87Precision.h"

#include <cstddef>
#include <cstring>
#include <string>

namespace
{
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_AMBI = TAG_STR("AMBI");
    const Tag TAG_CELE = TAG_STR("CELE");
    const Tag TAG_CLEA = TAG_STR("CLEA");
    const Tag TAG_DIST = TAG_STR("DIST");
    const Tag TAG_DUST = TAG_STR("DUST");
    const Tag TAG_ENVI = TAG_STR("ENVI");
    const Tag TAG_FOG  = TAG_STR("FOG ");
    const Tag TAG_PARA = TAG_STR("PARA");
    const Tag TAG_PLAN = TAG_STR("PLAN");
    const Tag TAG_SKYB = TAG_STR("SKYB");
    const Tag TAG_STAR = TAG_STR("STAR");

    const float kPi = 3.1415927f;
    const float kOneEightieth = 0.0055555557f;
    const float kByteScale = 255.0f;

    // read_float through the x87 (load every float with fld and store it with fstp): a signalling NaN comes out quiet
    float readFloatThroughX87(Iff &iff)
    {
        uint32_t bits = iff.read_uint32();
        if ((bits & 0x7f800000u) == 0x7f800000u && (bits & 0x007fffffu) != 0)
            bits |= 0x00400000u;
        float value;
        std::memcpy(&value, &bits, 4);
        return value;
    }

    // a plain read_misc of 4 bytes: the bits as they are
    float readFloatRaw(Iff &iff)
    {
        const uint32_t bits = iff.read_uint32();
        float value;
        std::memcpy(&value, &bits, 4);
        return value;
    }

    VectorArgb readVectorArgb(Iff &iff)                                     // a, r, g, b
    {
        VectorArgb color;
        color.a = readFloatThroughX87(iff);
        color.r = readFloatThroughX87(iff);
        color.g = readFloatThroughX87(iff);
        color.b = readFloatThroughX87(iff);
        return color;
    }

    Vector readVector(Iff &iff)
    {
        Vector v;
        v.x = readFloatThroughX87(iff);
        v.y = readFloatThroughX87(iff);
        v.z = readFloatThroughX87(iff);
        return v;
    }

    // the IFF block skip of the default case (Iff::goForward)
    void goForward(Iff &iff)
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
}

const Tag SpaceTerrainAppearanceTemplate::cms_spaceTerrainAppearanceTemplateTag = TAG_STR("STAT");   // 0x53544154

SpaceTerrainAppearanceTemplate::SpaceTerrainAppearanceTemplate(const char *name, Iff *iff)
    : AppearanceTemplate(name),
      m_ambientColor(1.0f, 0.0f, 0.0f, 0.0f),                               // +0x24 := 1.0f, +0x28 .. +0x30 := 0
      m_lightDataList(new LightDataList),                                   // operator new(0xc)
      m_environmentTextureName(),
      m_fogEnabled(false),
      m_fogColor(),
      m_fogDensity(0.0f),
      m_numberOfStars(0),
      m_starColorRampName(),
      m_numberOfDust(0),
      m_dustRadius(0.0f),
      m_skyBoxCubeMap(false),
      m_skyBoxTextureNameMask(),
      m_celestialDataList(new CelestialDataList),                           // operator new(0xc), zeroed
      m_distantAppearanceDataList(new DistantAppearanceDataList)            // operator new(0xc), zeroed
{
#if defined(_M_IX86)
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_clearColor) == 0x20, "+0x20 clear colour");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_ambientColor) == 0x24, "+0x24 ambient colour");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_lightDataList) == 0x34, "+0x34 light data");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_environmentTextureName) == 0x38, "+0x38 environment texture");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_fogEnabled) == 0x48, "+0x48 fog enabled");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_fogColor) == 0x4c, "+0x4c fog colour");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_fogDensity) == 0x50, "+0x50 fog density");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_numberOfStars) == 0x54, "+0x54 stars");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_starColorRampName) == 0x58, "+0x58 star colour ramp");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_numberOfDust) == 0x68, "+0x68 dust");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_dustRadius) == 0x6c, "+0x6c dust radius");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_skyBoxCubeMap) == 0x70, "+0x70 sky box cube map");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_skyBoxTextureNameMask) == 0x74, "+0x74 sky box texture mask");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_celestialDataList) == 0x84, "+0x84 celestials");
    static_assert(offsetof(SpaceTerrainAppearanceTemplate, m_distantAppearanceDataList) == 0x88, "+0x88 distant appearances");
#endif
    m_clearColor.r = m_clearColor.g = m_clearColor.b = 0;                  // +0x20 .. +0x22 := 0
    load(*iff);
}

// the three lists (the light data has no destructor to run; the celestial / distant data destroy their PersistentCrcStrings), then the three
// PersistentCrcStrings (+0x74, +0x58, +0x38) and ~AppearanceTemplate
SpaceTerrainAppearanceTemplate::~SpaceTerrainAppearanceTemplate()
{
    delete m_lightDataList;
    delete m_celestialDataList;
    delete m_distantAppearanceDataList;
}

float SpaceTerrainAppearanceTemplate::convertDegreesToRadians(float degrees)
{
#if defined(_M_IX86)
    // the x87 sequence itself: under the 24-bit precision control the two products keep the extended exponent range, so a result in the
    // float denormal range is rounded to 24 significant bits first and denormalised only by the final store -- a double model rounds it differently
    const float pi = kPi;
    const float oneEightieth = kOneEightieth;
    float result;
    __asm
    {
        fld dword ptr [degrees]
        fmul dword ptr [pi]
        fmul dword ptr [oneEightieth]
        fstp dword ptr [result]
    }
    return result;
#else
    const X87::Rounder r;
    return static_cast<float>(r(r(static_cast<double>(degrees) * static_cast<double>(kPi)) * static_cast<double>(kOneEightieth)));
#endif
}

uint8_t SpaceTerrainAppearanceTemplate::convertClearColorChannel(float value)
{
    // fld v; fcomp 0.0 (below: 0.0); fcomp 1.0 (above: 1.0); otherwise v -- a NaN fails both tests and stays
    float clamped = value;
    if (value < 0.0f)
        clamped = 0.0f;
    else if (value > 1.0f)
        clamped = 1.0f;
    // fmul dword 255.0 (exact for a float operand in any precision); __ftol truncates; the store keeps the low byte
    const double scaled = static_cast<double>(clamped) * static_cast<double>(kByteScale);
    int64_t truncated;
    if (scaled != scaled || scaled >= 9.2233720368547758e18 || scaled < -9.2233720368547758e18)
        truncated = INT64_MIN;                                              // __ftol's integer indefinite
    else
        truncated = static_cast<int64_t>(scaled);
    return static_cast<uint8_t>(truncated);
}

void SpaceTerrainAppearanceTemplate::load(Iff &iff)
{
    iff.enterForm(cms_spaceTerrainAppearanceTemplateTag);
    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_0000)
        load_0000(iff);
    else
    {
        // the tag as four characters, '?' for the ones that are not printable, then Iff::formatLocation
        const std::string tagText = iff.atEndOfForm() ? std::string("????") : tagToString(iff.getCurrentName());
        Fatal("SpaceTerrainAppearanceTemplate::load: unsupported version tag %s/%s", getName() ? getName() : "", tagText.c_str());
    }
    iff.exitForm();
}

void SpaceTerrainAppearanceTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    while (iff.getNumberOfBlocksLeft() != 0)
    {
        const Tag name = iff.getCurrentName();
        if (name == TAG_CLEA)
        {
            iff.enterForm(TAG_CLEA);
            iff.enterChunk(TAG_0000);
            m_clearColor.r = convertClearColorChannel(readFloatRaw(iff));   // 0x20 (read_misc 4 bytes)
            m_clearColor.g = convertClearColorChannel(readFloatRaw(iff));   // +0x21
            m_clearColor.b = convertClearColorChannel(readFloatRaw(iff));   // +0x22
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_AMBI)
        {
            iff.enterForm(TAG_AMBI);
            iff.enterChunk(TAG_0000);
            m_ambientColor = readVectorArgb(iff);                           // +0x24 .. +0x30
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_PARA)
        {
            iff.enterForm(TAG_PARA);
            iff.enterChunk(TAG_0000);
            LightData lightData;
            lightData.m_dot3 = iff.read_uint8() != 0;                       // read_misc 1 byte: != 0
            lightData.m_diffuseColor = readVectorArgb(iff);
            lightData.m_specularColor = readVectorArgb(iff);
            lightData.m_direction_w = readVector(iff);
            m_lightDataList->push_back(lightData);                          // 0x34 (when full)
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_ENVI)
        {
            iff.enterForm(TAG_ENVI);
            iff.enterChunk(TAG_0000);
            const std::string environmentTextureName = iff.read_string();
            m_environmentTextureName.set(environmentTextureName.c_str(), true);   // vtable +0x10
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_FOG)
        {
            iff.enterForm(TAG_FOG);
            iff.enterChunk(TAG_0000);
            m_fogEnabled = true;                                            // +0x48 := 1
            const VectorArgb fogColor = readVectorArgb(iff);
            m_fogColor.setArgb(fogColor);                                   // on +0x4c
            m_fogDensity = fogColor.a;                                      // +0x50 := the alpha of the colour
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_STAR)
        {
            iff.enterForm(TAG_STAR);
            iff.enterChunk(TAG_0000);
            const std::string starColorRampName = iff.read_string();
            m_starColorRampName.set(starColorRampName.c_str(), true);      // +0x58
            m_numberOfStars = iff.read_int32();                             // +0x54
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_DUST)
        {
            iff.enterForm(TAG_DUST);
            iff.enterChunk(TAG_0000);
            m_numberOfDust = iff.read_int32();                              // +0x68
            m_dustRadius = readFloatRaw(iff);                               // +0x6c
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_SKYB)
        {
            iff.enterForm(TAG_SKYB);
            iff.enterChunk(TAG_0000);
            m_skyBoxCubeMap = iff.read_uint8() != 0;                        // +0x70
            const std::string textureNameMask = iff.read_string();
            m_skyBoxTextureNameMask.set(textureNameMask.c_str(), true);    // +0x74
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_DIST)
        {
            iff.enterForm(TAG_DIST);
            iff.enterChunk(TAG_0000);
            DistantAppearanceData distantAppearanceData;
            const std::string appearanceTemplateName = iff.read_string();
            distantAppearanceData.m_appearanceTemplateName.set(appearanceTemplateName.c_str(), true);
            distantAppearanceData.m_direction_w = readVector(iff);
            distantAppearanceData.m_orientation_w.x = convertDegreesToRadians(readFloatRaw(iff));
            distantAppearanceData.m_orientation_w.y = convertDegreesToRadians(readFloatRaw(iff));
            distantAppearanceData.m_orientation_w.z = convertDegreesToRadians(readFloatRaw(iff));
            distantAppearanceData.m_haloRoll = 0.0f;
            distantAppearanceData.m_haloScale = 1.0f;
            m_distantAppearanceDataList->push_back(distantAppearanceData); // 0x88 (when full)
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_PLAN)
        {
            iff.enterForm(TAG_PLAN);
            iff.enterChunk(TAG_0000);
            DistantAppearanceData distantAppearanceData;
            const std::string appearanceTemplateName = iff.read_string();
            distantAppearanceData.m_appearanceTemplateName.set(appearanceTemplateName.c_str(), true);
            distantAppearanceData.m_direction_w = readVector(iff);
            distantAppearanceData.m_orientation_w.x = convertDegreesToRadians(readFloatRaw(iff));
            distantAppearanceData.m_orientation_w.y = convertDegreesToRadians(readFloatRaw(iff));
            distantAppearanceData.m_orientation_w.z = convertDegreesToRadians(readFloatRaw(iff));
            distantAppearanceData.m_haloRoll = convertDegreesToRadians(readFloatRaw(iff));
            distantAppearanceData.m_haloScale = readFloatRaw(iff);          // the dword as it is (mov)
            m_distantAppearanceDataList->push_back(distantAppearanceData);
            iff.exitChunk();
            iff.exitForm();
        }
        else if (name == TAG_CELE)
        {
            iff.enterForm(TAG_CELE);
            iff.enterChunk(TAG_0000);
            CelestialData celestialData;
            std::string shaderTemplateName = iff.read_string();
            celestialData.m_backShaderTemplateName.set(shaderTemplateName.c_str(), true);
            celestialData.m_backSize = readFloatRaw(iff);                   // the dword as it is
            shaderTemplateName = iff.read_string();
            celestialData.m_frontShaderTemplateName.set(shaderTemplateName.c_str(), true);
            celestialData.m_frontSize = readFloatRaw(iff);
            celestialData.m_direction_w = readVector(iff);
            m_celestialDataList->push_back(celestialData);                  // 0x84 (when full)
            iff.exitChunk();
            iff.exitForm();
        }
        else
            goForward(iff);
    }
    iff.exitForm();
}
