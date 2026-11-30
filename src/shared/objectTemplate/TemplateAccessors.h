// TemplateAccessors.h -- shared helpers for the generated Shared*ObjectTemplate parameter accessors.
//
// Behaviour:
//   The accessor logic is the standard generated-template getter (e.g. getContainerVolumeLimit / getScale): if the parameter
//   itself was not loaded the value comes from the base
//   template (m_baseData cast to the same class); a loaded Integer/Float with delta type '+', '-', '=' (percent of base,
//   up) or '_' (percent of base, down) is combined with the base template's value (see
//   applyDelta). Integer parameters that are enums in the original (containerType, gameObjectType, surfaceType,
//   gender, niche, species, race, attackType) have no delta block and no Min/Max getters; the generator emits them
//   from the spec flag "enum".
//   Differences: a missing parameter with no base template returns a default value and is recorded through
//   ObjectTemplateSupport::noteMissingParameter instead of dereferencing a null base.
#ifndef SWG_SHARED_TEMPLATEACCESSORS_H
#define SWG_SHARED_TEMPLATEACCESSORS_H

#include "ObjectTemplateSupport.h"
#include <string>
#include <type_traits>

namespace TemplateAccess
{
    template <class V>
    V missing(const char *parameter, const char *templateName, V defaultValue)
    {
        ObjectTemplateSupport::noteMissingParameter(templateName, parameter);
        return defaultValue;
    }

    inline const std::string &missingString(const char *parameter, const char *templateName)
    {
        static const std::string empty;
        ObjectTemplateSupport::noteMissingParameter(templateName, parameter);
        return empty;
    }

    // Delta arithmetic exactly as the 2005 getters do it (VERIFIED from the binary, e.g. SharedObjectTemplate
    // getContainerType / Min / Max for Integer, getScale / Min for
    // Float). The percent factor is the float constant 0.01f and the x87 code multiplies in this order
    //   Integer '=':  base + __ftol((float)value * 0.01f * base)      (fild value; fmul 0.01f; fimul base)
    //   Integer '_':  base - __ftol((float)value * 0.01f * base)
    //   Float   '=':  (value * 0.01f + 1.0f) * base                   (fmul 0.01f; fadd 1.0f; fmul base)
    //   Float   '_':  base - value * 0.01f * base                     (fmul 0.01f; fmul base; fsubr base)
    //   '+': value + base, '-': base - value.
    // The intermediate stays on the x87 stack; it is evaluated here in double (the MSVC default x87 precision control
    // is 53 bits) and the float result is rounded once on return.
    // (base + base * (value / 100.0f)): e.g. Integer base 50 with '=' 10 gives 54 in the binary (0.01f is slightly
    template <class V>
    V applyDelta(char delta, V baseValue, V value)
    {
        const double pct = static_cast<double>(0.01f);
        if (delta == '+') return value + baseValue;
        if (delta == '-') return baseValue - value;
        if (delta == '=' || delta == '_')
        {
            if constexpr (std::is_integral<V>::value)
            {
                const V part = static_cast<V>(static_cast<double>(value) * pct * static_cast<double>(baseValue));   // __ftol truncates
                return delta == '=' ? static_cast<V>(part + baseValue) : static_cast<V>(baseValue - part);
            }
            else
            {
                const double b = static_cast<double>(baseValue);
                const double v = static_cast<double>(value);
                return delta == '=' ? static_cast<V>((v * pct + 1.0) * b) : static_cast<V>(b - v * pct * b);
            }
        }
        return value;
    }

    // C: the template class (base cast); P: IntegerParam/FloatParam; pg: value extractor; bg: base value getter
    template <class V, class C, class P, class PG, class BG>
    V resolveNumeric(const C *base, bool hasBaseData, const P &param, const char *name, const char *templateName, PG pg, BG bg)
    {
        if (!param.isLoaded())
            return base ? bg(base) : missing<V>(name, templateName, V());
        V value = pg(param);
        const char delta = param.getDeltaType();
        if (delta == '+' || delta == '-' || delta == '_' || delta == '=')
        {
            V baseValue = V();
            if (hasBaseData && base)
                baseValue = bg(base);
            value = applyDelta<V>(delta, baseValue, value);
        }
        return value;
    }
}

#endif
