// CustomizationMorphParameter.cpp -- see CustomizationMorphParameter.h.
#include "CustomizationMorphParameter.h"

#include "CustomizationData.h"
#include "Object.h"
#include "RangedIntCustomizationVariable.h"
#include "SharedObjectTemplate.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    // the float constants of the original: pi and 1/180
    const float c_pi = 3.14159274101257f;
    const float c_degreesToRadians = 0.00555555569008f;

    const Unicode::unicode_char_t c_whitespace[] = {L' ', L'\n', L'\r', L'\t', 0};   // L" \n\r\t"
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the ScaleFactorChanged transceiver (the original constructs it at start up and destroys it at exit)
CustomizationMorphParameter::ScaleFactorChangedTransceiver &CustomizationMorphParameter::scaleFactorChangedTransceiver()
{
    static ScaleFactorChangedTransceiver s_transceiver;
    return s_transceiver;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
int CustomizationMorphParameter::parseTwoTokens(Unicode::String const &str, Unicode::String tokens[2])
{
    // find(',') on a non empty string, npos otherwise
    const size_t commaPos = str.empty() ? Unicode::String::npos : str.find(static_cast<Unicode::unicode_char_t>(','));
    tokens[0] = str.substr(0, commaPos);              // substr(0, pos)
    Unicode::trim(tokens[0], c_whitespace);
    if (commaPos != Unicode::String::npos)
    {
        tokens[1] = str.substr(commaPos + 1);         // substr(pos + 1, npos)
        Unicode::trim(tokens[1], c_whitespace);
        return 2;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Empty UI value adapter; the original constructor is the one below.
CustomizationMorphParameter::CustomizationMorphParameter()
    : varStart(nullptr), varEnd(nullptr), target(0.0f), current(0.0f), theDefault(0.0f), cameraYaw(0.0f), cameraYawValid(false),
      isScale(false), isDiscrete(false), discreteRange(0), reverse(false), randomizable(false), randomizableGroup(false) {}

CustomizationMorphParameter::CustomizationMorphParameter(CustomizationData &cdata, CustomizationManager::Customization const &data)
: name(),
  varStartName(),
  varEndName(),
  varStart(nullptr),
  varEnd(nullptr),
  target(0.0f),
  current(0.0f),
  theDefault(0.0f),
  pictureIconName(),
  cameraYaw(0.0f),
  cameraYawValid(false),
  isScale(false),
  isDiscrete(false),
  discreteRange(100),
  reverse(false),
  randomizable(true),
  randomizableGroup(false)
{
    name = Unicode::narrowToWide(data.name);

    Unicode::String tokens[2];
    Unicode::String tmpStr = Unicode::narrowToWide(data.variables);
    parseTwoTokens(tmpStr, tokens);

    varStartName = Unicode::wideToNarrow(tokens[0]);
    varEndName = Unicode::wideToNarrow(tokens[1]);

    if (!varStartName.empty())
        varStart = dynamic_cast<RangedIntCustomizationVariable *>(CustomizationManager::findVariable(cdata, varStartName));
    if (!varEndName.empty())
        varEnd = dynamic_cast<RangedIntCustomizationVariable *>(CustomizationManager::findVariable(cdata, varEndName));

    cameraYaw = data.cameraYaw;
    cameraYawValid = cameraYaw != 0.0f;                           // a compare with 0.0
    isScale = data.isScale;
    isDiscrete = data.discrete;
    reverse = data.reverse;
    randomizable = data.randomizable;
    randomizableGroup = data.randomizableGroup;

    if (isDiscrete && varStart)
    {
        int begin = 0;
        varStart->getRange(begin, discreteRange);                  // vtable slot 9
        --discreteRange;
    }

    //-- cameraYaw from degrees to radians: fld pi; fmul yaw; fmul 1/180; fstp (two multiplies at the precision control)
    if (cameraYawValid)
    {
        const X87::Rounder q;
        cameraYaw = static_cast<float>(q(q(static_cast<double>(c_pi) * static_cast<double>(cameraYaw)) * static_cast<double>(c_degreesToRadians)));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// "%20s  " (the name), "%20s" (the start variable), ",%20s" (the end variable, when there is one), a line feed
void CustomizationMorphParameter::debugPrint(std::string &result) const
{
    char buf[256];
    std::snprintf(buf, sizeof(buf), "%20s    ", Unicode::wideToNarrow(name).c_str());
    result += buf;
    std::snprintf(buf, sizeof(buf), "%20s", varStartName.c_str());
    result += buf;
    if (!varEndName.empty())
    {
        std::snprintf(buf, sizeof(buf), ",%20s", varEndName.c_str());
        result += buf;
    }
    result.append(1, '\n');
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CustomizationMorphParameter::computeDefaults(Object const &obj, SharedObjectTemplate const *tmpl)
{
    const X87::Rounder q;
    if (varStart)
    {
        current = varStart->getNormalizedFloatValue();
        if (varEnd)
        {
            const double end = static_cast<double>(varEnd->getNormalizedFloatValue());
            current = static_cast<float>(q(q(q(end + 1.0) - static_cast<double>(current)) * 0.5));
        }
    }
    else if (isScale)
        current = normalizeScale(obj, tmpl);
    else
        current = 0.0f;
    if (reverse)
        current = static_cast<float>(q(1.0 - static_cast<double>(current)));
    theDefault = current;
    target = current;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CustomizationMorphParameter::update(Object const &obj, float value)
{
    const X87::Rounder q;

    // the machine code (fcomp / test ah, 5 / jp ...) clamps like clamp(0, value, 1): below 0 -> 0, above 1 -> 1, everything else (a NaN included) unchanged
    float localValue;
    if (value < 0.0f)
        localValue = 0.0f;
    else
        localValue = (value > 1.0f) ? 1.0f : value;

    if (varStart)
    {
        float varValue = localValue;
        if (reverse)
            varValue = static_cast<float>(q(1.0 - static_cast<double>(localValue)));
        if (!varEnd)
            varStart->setNormalizedFloatValue(varValue);
        else
        {
            // max(0, (0.5 - v) + (0.5 - v)) and max(0, (v - 0.5) + (v - 0.5)): each term rounds to the precision control, the sum of two equal terms is exact
            const float low = static_cast<float>(q(0.5 - static_cast<double>(varValue)));
            const float startValue = static_cast<float>(q(static_cast<double>(low) + static_cast<double>(low)));
            varStart->setNormalizedFloatValue(startValue <= 0.0f ? 0.0f : startValue);
            const float high = static_cast<float>(q(static_cast<double>(varValue) - 0.5));
            const float endValue = static_cast<float>(q(static_cast<double>(high) + static_cast<double>(high)));
            varEnd->setNormalizedFloatValue(endValue <= 0.0f ? 0.0f : endValue);
        }
        current = localValue;
        return;
    }

    if (isScale)
    {
        // the unclamped value goes out (the original passes &param_2 to the pair constructor)
        scaleFactorChangedTransceiver().emitMessage(Messages::ScaleFactorChanged::Payload(obj.getNetworkId(), value));
    }
    current = localValue;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool CustomizationMorphParameter::incrementTarget(Object const &obj, float increment)
{
    const X87::Rounder q;
    const float old = current;
    float newValue = 0.0f;
    bool doUpdate = true;
    if (target > current)
    {
        // the target is above (ordered compare): min(target, increment + current); fcomp of the sum against the target picks the sum only when it is below (a NaN picks the target)
        const float sum = static_cast<float>(q(static_cast<double>(increment) + static_cast<double>(current)));
        newValue = (sum < target) ? sum : target;
    }
    else if (target < current)
    {
        // the target is below (ordered compare): max(target, current - increment); the difference is picked only when the target is below it (a NaN picks the target)
        const float diff = static_cast<float>(q(static_cast<double>(current) - static_cast<double>(increment)));
        newValue = (target < diff) ? diff : target;
    }
    else
        doUpdate = false;                                                         // equal or unordered: no update
    if (doUpdate)
        update(obj, newValue);
    return !(current == old && current == target);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CustomizationMorphParameter::resetDefaults(Object const &obj, bool interpolate)
{
    target = theDefault;
    if (!interpolate)
        update(obj, theDefault);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CustomizationMorphParameter::setTarget(float t)
{
    const X87::Rounder q;
    target = static_cast<float>(q(1.0 - static_cast<double>(t)));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
float CustomizationMorphParameter::normalizeScale(Object const &obj, SharedObjectTemplate const *tmpl)
{
    if (tmpl)
    {
        const X87::Rounder q;
        const double scaleMax = static_cast<double>(tmpl->getScaleMax());
        const double scaleMin = static_cast<double>(tmpl->getScaleMin());
        const double scaleRange = q(scaleMax - scaleMin);
        if (0.0 < scaleRange)
            return static_cast<float>(q(q(static_cast<double>(obj.getScale().y) - scaleMin) / scaleRange));   // the scale is the float at object + 0x48
    }
    return 1.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
float CustomizationMorphParameter::denormalizeScale(SharedObjectTemplate const *tmpl, float normalizedValue)
{
    if (tmpl)
    {
        const X87::Rounder q;
        const double scaleMax = static_cast<double>(tmpl->getScaleMax());
        const double scaleMin = static_cast<double>(tmpl->getScaleMin());
        return static_cast<float>(q(q(q(scaleMax - scaleMin) * static_cast<double>(normalizedValue)) + scaleMin));
    }
    return 1.0f;
}
