// SwooshAppearanceTemplate.cpp -- see SwooshAppearanceTemplate.h.
#include "SwooshAppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CrcString.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffSource.h"
#include "Object.h"
#include "PaletteColorCustomizationVariable.h"
#include "ParticleIff.h"

#include <cstdio>
#include <map>

namespace
{
    const Tag TAG_SWSH = TAG_STR("SWSH");

    bool s_installed = false;
    SwooshAppearanceTemplate *s_defaultTemplate = nullptr;
    float s_fullVisibilitySpeed = 0.0f;
    float s_noVisibilitySpeed = 0.0f;
    SwooshAppearanceTemplate::CreateAppearanceFunction s_createAppearance = nullptr;
    SwooshAppearanceTemplate::ObjectBladeColorFunction s_bladeColor = nullptr;   // test seam; unset = the original lookup
    bool s_loggedUnimplemented = false;
    const std::string s_bladeColorVariableName("/private/index_color_blade");

    // the two weapon tables (map keyed by the normalised object template name, vector of hue rows)
    std::vector<SwooshAppearanceTemplate::SwooshInfo> s_swooshInfo;
    std::vector<uint32_t> s_swooshKeys;
    std::vector<SwooshAppearanceTemplate::HueEntry> s_hueEntries;

    const double kOneOver255 = 0.003921569;   // the original multiplies by this double literal: (float)int * 0.003921569

    const SwooshAppearanceTemplate::SwooshInfo *findSwooshInfo(uint32_t crc)
    {
        for (size_t i = 0; i < s_swooshKeys.size(); ++i)
            if (s_swooshKeys[i] == crc)
                return &s_swooshInfo[i];
        return nullptr;
    }
}

// hue in degrees [0,360) (-1 for value <= 0), saturation, value.  Written in the order of the x87 code (max / min by pairwise compare, the
// hue products stay in extended precision until the final store).
void SwooshAppearanceTemplate::rgbToHsv(float red, float green, float blue, float &hue, float &saturation, float &value)
{
    // (b < g) ? b : g, then (that < r) ? that : r ...
    const float *low = &blue;
    if (!(blue < green))
        low = &green;
    if (!(*low < red))
        low = &red;
    const float minimum = *low;

    const float *high = &blue;
    if (!(green < blue))
        high = &green;
    if (!(red < *high))
        high = &red;
    const float maximum = *high;

    const float delta = static_cast<float>(static_cast<double>(maximum) - static_cast<double>(minimum));
    hue = 0.0f;
    saturation = 0.0f;
    value = maximum;
    if (maximum <= 0.0f)
    {
        hue = -1.0f;
        return;
    }
    saturation = static_cast<float>(static_cast<double>(delta) / static_cast<double>(maximum));

    const double epsilon = static_cast<double>(1.0e-4f);   // float
    double h = 0.0;
    bool computed = false;
    if (delta > 0.0f)
    {
        computed = true;
        const double dmax = static_cast<double>(maximum);
        const double dd = static_cast<double>(delta);
        if (static_cast<double>(red) - epsilon <= dmax && !(static_cast<double>(red) + epsilon < dmax))
            h = (static_cast<double>(green) - static_cast<double>(blue)) / dd;
        else if (static_cast<double>(green) - epsilon <= dmax && !(static_cast<double>(green) + epsilon < dmax))
            h = (static_cast<double>(blue) - static_cast<double>(red)) / dd + 2.0;
        else
            h = (static_cast<double>(red) - static_cast<double>(green)) / dd + 4.0;
        // fstp dword: the quotient is stored as a float before it is scaled
        hue = static_cast<float>(h);
    }
    (void)computed;
    const double scaled = static_cast<double>(hue) * 60.0;
    hue = static_cast<float>(scaled);
    if (scaled < 0.0)
        hue = static_cast<float>(scaled + 360.0);
}

SwooshAppearanceTemplate::SwooshAppearanceTemplate()
    : AppearanceTemplate(""), m_particleTexture(), m_alpha(1.0f), m_color(VectorArgb::solidRed), m_width(0.06f), m_shaderStretchDistance(0.5f),
      m_shaderScrollSpeed(0.0f), m_fadeAlpha(FA_4), m_taperGeometry(TG_none), m_multiplyColorByAlpha(false), m_startAppearancePath(),
      m_endAppearancePath(), m_soundPath(), m_startAppearancePosition(AP_middle), m_endAppearancePosition(AP_middle), m_samplesPerSecond(30.0f),
      m_samplePositionCount(10), m_splineSubQuads(5)
{
}

SwooshAppearanceTemplate::SwooshAppearanceTemplate(const char *name, Iff *iff)
    : AppearanceTemplate(name), m_particleTexture(), m_alpha(1.0f), m_color(VectorArgb::solidWhite), m_width(0.1f), m_shaderStretchDistance(0.5f),
      m_shaderScrollSpeed(0.0f), m_fadeAlpha(FA_4), m_taperGeometry(TG_none), m_multiplyColorByAlpha(false), m_startAppearancePath(),
      m_endAppearancePath(), m_soundPath(), m_startAppearancePosition(AP_middle), m_endAppearancePosition(AP_middle), m_samplesPerSecond(30.0f),
      m_samplePositionCount(10), m_splineSubQuads(5)
{
    if (iff)
        load(*iff);
}

SwooshAppearanceTemplate::~SwooshAppearanceTemplate() {}

void SwooshAppearanceTemplate::setDefaultTemplate(const SwooshAppearanceTemplate &t)
{
    if (!s_defaultTemplate)
        return;
    s_defaultTemplate->m_particleTexture = t.m_particleTexture;
    s_defaultTemplate->m_alpha = t.m_alpha;
    s_defaultTemplate->m_color = t.m_color;
    s_defaultTemplate->m_width = t.m_width;
    s_defaultTemplate->m_startAppearancePath = t.m_startAppearancePath;
    s_defaultTemplate->m_endAppearancePath = t.m_endAppearancePath;
    s_defaultTemplate->m_shaderStretchDistance = t.m_shaderStretchDistance;
    s_defaultTemplate->m_shaderScrollSpeed = t.m_shaderScrollSpeed;
    s_defaultTemplate->m_soundPath = t.m_soundPath;
    s_defaultTemplate->m_fadeAlpha = t.m_fadeAlpha;
    s_defaultTemplate->m_taperGeometry = t.m_taperGeometry;
    s_defaultTemplate->m_multiplyColorByAlpha = t.m_multiplyColorByAlpha;
    s_defaultTemplate->m_startAppearancePosition = t.m_startAppearancePosition;
    s_defaultTemplate->m_endAppearancePosition = t.m_endAppearancePosition;
    s_defaultTemplate->m_samplesPerSecond = t.m_samplesPerSecond;
    s_defaultTemplate->m_samplePositionCount = t.m_samplePositionCount;
    s_defaultTemplate->m_splineSubQuads = t.m_splineSubQuads;
}

const SwooshAppearanceTemplate *SwooshAppearanceTemplate::getDefaultTemplate() { return s_defaultTemplate; }

AppearanceTemplate *SwooshAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new SwooshAppearanceTemplate(name, iff);
}

void SwooshAppearanceTemplate::install()
{
    s_defaultTemplate = new SwooshAppearanceTemplate;
    AppearanceTemplateList::assignBinding(TAG_SWSH, create);

    s_swooshInfo.clear();
    s_swooshKeys.clear();
    s_hueEntries.clear();

    {
        Iff iff;
        IffSource::open("datatables/weapon/swoosh.iff", iff, false);
        DataTable table;
        table.load(iff);
        for (int row = 0; row < table.getNumRows(); ++row)
        {
            SwooshInfo info;
            info.objectTemplateName = table.getStringValue("ObjectTemplateName", row);
            info.swooshName = table.getStringValue("SwooshName", row);
            info.useObjectHue = table.getIntValue("UseObjectHue", row) != 0;
            const uint32_t key = CrcString::normalizeAndCalculate(info.objectTemplateName.c_str());
            if (!findSwooshInfo(key))   // map::insert keeps the first row of a duplicated key
            {
                s_swooshKeys.push_back(key);
                s_swooshInfo.push_back(info);
            }
        }
    }
    {
        Iff iff;
        IffSource::open("datatables/weapon/swoosh_hue.iff", iff, false);
        DataTable table;
        table.load(iff);
        for (int row = 0; row < table.getNumRows(); ++row)
        {
            HueEntry entry;
            entry.hueMin = table.getFloatValue("HueMin", row);
            entry.hueMax = table.getFloatValue("HueMax", row);
            entry.red = static_cast<float>(static_cast<double>(table.getIntValue("Red", row)) * kOneOver255);
            entry.green = static_cast<float>(static_cast<double>(table.getIntValue("Green", row)) * kOneOver255);
            entry.blue = static_cast<float>(static_cast<double>(table.getIntValue("Blue", row)) * kOneOver255);
            s_hueEntries.push_back(entry);
        }
    }

    ExitChain::add(&SwooshAppearanceTemplate::remove, "SwooshAppearanceTemplate::remove()");
    s_installed = true;
}

void SwooshAppearanceTemplate::remove()
{
    delete s_defaultTemplate;
    s_defaultTemplate = nullptr;
    AppearanceTemplateList::removeBinding(TAG_SWSH);
    s_swooshInfo.clear();
    s_swooshKeys.clear();
    s_hueEntries.clear();
    s_installed = false;
}

bool SwooshAppearanceTemplate::isInstalled() { return s_installed; }
Tag SwooshAppearanceTemplate::getTag() { return TAG_SWSH; }
void SwooshAppearanceTemplate::setCreateAppearanceFunction(CreateAppearanceFunction f) { s_createAppearance = f; }
void SwooshAppearanceTemplate::setObjectBladeColorFunction(ObjectBladeColorFunction f) { s_bladeColor = f; }
const std::vector<SwooshAppearanceTemplate::SwooshInfo> &SwooshAppearanceTemplate::getSwooshInfoTable() { return s_swooshInfo; }
const std::vector<SwooshAppearanceTemplate::HueEntry> &SwooshAppearanceTemplate::getHueTable() { return s_hueEntries; }

// new SwooshAppearance(this)
Appearance *SwooshAppearanceTemplate::createAppearance() const
{
    if (s_createAppearance)
        return s_createAppearance(this);
    if (!s_loggedUnimplemented)
    {
        s_loggedUnimplemented = true;
        std::fprintf(stderr, "UNIMPLEMENTED SwooshAppearanceTemplate::createAppearance: SwooshAppearance belongs to the particle runtime package\n");
    }
    return nullptr;
}

// the "/private/index_color_blade" palette colour of the object's CustomizationData.  Object::getProperty with the CustomizationDataProperty id
// __RTDynamicCast to CustomizationDataProperty, its data with a reference, findConstVariable, __RTDynamicCast to
// PaletteColorCustomizationVariable, getValueAsColor converted to VectorArgb (all four components are copied), release.
bool SwooshAppearanceTemplate::getObjectBladeColor(const Object &object, VectorArgb &color)
{
    bool found = false;
    const CustomizationDataProperty *const property =
        dynamic_cast<const CustomizationDataProperty *>(const_cast<Object &>(object).getProperty(CustomizationDataProperty::getClassPropertyId()));
    if (property)
    {
        CustomizationData *const customizationData = property->getCustomizationData();
        if (customizationData)   // (never NULL in the original: the property creates its data in its constructor)
        {
            const PaletteColorCustomizationVariable *const variable =
                dynamic_cast<const PaletteColorCustomizationVariable *>(customizationData->findConstVariable(s_bladeColorVariableName));
            found = variable != nullptr;
            if (found)
                color = VectorArgb(variable->getValueAsColor());
            customizationData->release();
        }
    }
    return found;
}

bool SwooshAppearanceTemplate::getWeaponSwooshInfo(const char *objectTemplateName, const Object *object, std::string &swooshName, VectorArgb &color)
{
    const SwooshInfo *info = findSwooshInfo(CrcString::normalizeAndCalculate(objectTemplateName ? objectTemplateName : ""));
    if (!info)
        return false;
    swooshName = info->swooshName;
    if (info->useObjectHue)
    {
        // the result is not used: the color keeps its previous value when the object has no blade color.  The original always has an object here
        // (it reads the template name from it); the by-name overload without one skips the lookup.
        if (object)
        {
            if (s_bladeColor)
                s_bladeColor(*object, color);
            else
                getObjectBladeColor(*object, color);
        }
        float hue, saturation, value;
        rgbToHsv(color.r, color.g, color.b, hue, saturation, value);
        for (size_t i = 0; i < s_hueEntries.size(); ++i)
        {
            const HueEntry &e = s_hueEntries[i];
            if (e.hueMin <= hue && !(e.hueMax < hue))
            {
                color.r = e.red;
                color.g = e.green;
                color.b = e.blue;
                break;
            }
        }
    }
    return true;
}

bool SwooshAppearanceTemplate::getWeaponSwooshInfo(const Object &object, std::string &swooshName, VectorArgb &color)
{
    return getWeaponSwooshInfo(object.getObjectTemplateName(), &object, swooshName, color);
}

// A missing FORM SWSH or an unknown version leaves the default values.  (The original ends with Iff::allowNonlinearFunctions
// goToTopOfForm, which the read-only Iff does not need.)
void SwooshAppearanceTemplate::load(Iff &iff)
{
    if (!iff.enterForm(TAG_SWSH))
        return;
    const Tag version = iff.getCurrentName();
    if (version == ParticleIff::tag0000())
        load_0000(iff);
    else if (version == ParticleIff::tag0001())
        load_0001(iff);
    ParticleIff::exitForm(iff);
}

void SwooshAppearanceTemplate::load_0000(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0000(), "SwooshAppearanceTemplate::load_0000");
    m_particleTexture.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "SwooshAppearanceTemplate::load_0000");
    const float red = iff.read_float();
    const float green = iff.read_float();
    const float blue = iff.read_float();
    m_color = VectorArgb(1.0f, red, green, blue);
    m_alpha = iff.read_float();
    m_width = iff.read_float();
    m_startAppearancePath = iff.read_string();
    m_endAppearancePath = iff.read_string();
    m_soundPath = iff.read_string();
    m_shaderStretchDistance = iff.read_float();
    m_shaderScrollSpeed = iff.read_float();
    m_fadeAlpha = static_cast<FadeAlpha>(iff.read_int32());
    m_taperGeometry = static_cast<TaperGeometry>(iff.read_int32());
    m_multiplyColorByAlpha = iff.read_uint8() != 0;
    m_startAppearancePosition = static_cast<AppearancePosition>(iff.read_int32());
    m_endAppearancePosition = static_cast<AppearancePosition>(iff.read_int32());
    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
}

void SwooshAppearanceTemplate::load_0001(Iff &iff)
{
    ParticleIff::requireForm(iff, ParticleIff::tag0001(), "SwooshAppearanceTemplate::load_0001");
    m_particleTexture.load(iff);
    ParticleIff::requireChunk(iff, ParticleIff::tag0000(), "SwooshAppearanceTemplate::load_0001");
    const float red = iff.read_float();
    const float green = iff.read_float();
    const float blue = iff.read_float();
    m_color = VectorArgb(1.0f, red, green, blue);
    m_alpha = iff.read_float();
    m_width = iff.read_float();
    m_startAppearancePath = iff.read_string();
    m_endAppearancePath = iff.read_string();
    m_soundPath = iff.read_string();
    m_shaderStretchDistance = iff.read_float();
    m_shaderScrollSpeed = iff.read_float();
    m_fadeAlpha = static_cast<FadeAlpha>(iff.read_int32());
    m_taperGeometry = static_cast<TaperGeometry>(iff.read_int32());
    m_multiplyColorByAlpha = iff.read_uint8() != 0;
    m_startAppearancePosition = static_cast<AppearancePosition>(iff.read_int32());
    m_endAppearancePosition = static_cast<AppearancePosition>(iff.read_int32());
    m_samplesPerSecond = iff.read_float();
    m_samplePositionCount = iff.read_uint32();
    m_splineSubQuads = iff.read_int32();
    ParticleIff::exitChunk(iff);
    ParticleIff::exitForm(iff);
}

void SwooshAppearanceTemplate::write(ParticleIff::Writer &writer) const
{
    writer.insertForm(TAG_SWSH);
    writer.insertForm(ParticleIff::tag0001());
    m_particleTexture.write(writer);
    writer.insertChunk(ParticleIff::tag0000());
    writer.insertChunkData(m_color.r);
    writer.insertChunkData(m_color.g);
    writer.insertChunkData(m_color.b);
    writer.insertChunkData(m_alpha);
    writer.insertChunkData(m_width);
    writer.insertChunkString(m_startAppearancePath.c_str());
    writer.insertChunkString(m_endAppearancePath.c_str());
    writer.insertChunkString(m_soundPath.c_str());
    writer.insertChunkData(m_shaderStretchDistance);
    writer.insertChunkData(m_shaderScrollSpeed);
    writer.insertChunkData(static_cast<int32_t>(m_fadeAlpha));
    writer.insertChunkData(static_cast<int32_t>(m_taperGeometry));
    writer.insertChunkData(static_cast<uint8_t>(m_multiplyColorByAlpha ? 1 : 0));
    writer.insertChunkData(static_cast<int32_t>(m_startAppearancePosition));
    writer.insertChunkData(static_cast<int32_t>(m_endAppearancePosition));
    writer.insertChunkData(m_samplesPerSecond);
    writer.insertChunkData(m_samplePositionCount);
    writer.insertChunkData(static_cast<int32_t>(m_splineSubQuads));
    writer.exitChunk();
    writer.exitForm();
    writer.exitForm();
}

void SwooshAppearanceTemplate::setColor(float red, float green, float blue)
{
    m_color.r = red;
    m_color.g = green;
    m_color.b = blue;
}

void SwooshAppearanceTemplate::setShader(const char *path, int frameCount, float framesPerSecond, int startFrame, int endFrame)
{
    m_particleTexture.setShaderPath(path);
    m_particleTexture.setFrameCount(frameCount);
    m_particleTexture.setFramesPerSecond(framesPerSecond);
    m_particleTexture.setStartFrame(startFrame);
    m_particleTexture.setEndFrame(endFrame);
}

void SwooshAppearanceTemplate::setSamplesPerSecond(float samplesPerSecond)
{
    if (samplesPerSecond < 0.01f)
        m_samplesPerSecond = 0.01f;
    else if (256.0f < samplesPerSecond)
        m_samplesPerSecond = 256.0f;
    else
        m_samplesPerSecond = samplesPerSecond;
}

void SwooshAppearanceTemplate::setSamplePositionCount(unsigned int count)
{
    if (count < 2)
        m_samplePositionCount = 2;
    else if (0x1000 < count)
        m_samplePositionCount = 0x1000;
    else
        m_samplePositionCount = count;
}

void SwooshAppearanceTemplate::setSplineSubQuads(int splineSubQuads)
{
    if (splineSubQuads < 0)
        m_splineSubQuads = 0;
    else if (0x10 < splineSubQuads)
        m_splineSubQuads = 0x10;
    else
        m_splineSubQuads = splineSubQuads;
}

void SwooshAppearanceTemplate::setFullVisibilitySpeed(float speed) { s_fullVisibilitySpeed = speed; }
float SwooshAppearanceTemplate::getFullVisibilitySpeed() { return s_fullVisibilitySpeed; }
void SwooshAppearanceTemplate::setNoVisibilitySpeed(float speed) { s_noVisibilitySpeed = speed; }
float SwooshAppearanceTemplate::getNoVisibilitySpeed() { return s_noVisibilitySpeed; }
