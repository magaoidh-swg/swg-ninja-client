// ShaderCapability.h -- shader capability levels as (major << 8) | minor, and the two remapping tables used by old IMPL versions.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADERCAPABILITY_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADERCAPABILITY_H

inline int ShaderCapability(int major, int minor, bool allowInvalid = false)
{
    bool valid;
    if (major == 2)
        valid = (minor == 0);
    else if (major == 1)
        valid = (minor == 4 || minor == 1);
    else if (major == 0)
        valid = (minor == 3 || minor == 2 || minor == 0);
    else
        valid = false;
    if (!valid && !allowInvalid)
        return 0;
    return (major << 8) | minor;
}

inline int GetShaderCapabilityMajor(int capability) { return (capability >> 8) & 0xff; }
inline int GetShaderCapabilityMinor(int capability) { return capability & 0xff; }

inline int remapOldInconsistentShaderCapabilityLevels(int oldLevel)
{
    if (oldLevel == 0x100) return 2;                      // 1.0 -> 0.2
    if (oldLevel == 0x105) return 3;                      // 1.5 -> 0.3
    if (oldLevel == 0x200) return 0x101;                  // 2.0 -> 1.1
    if (oldLevel == 0x205) return 0x104;                  // 2.5 -> 1.4
    if (oldLevel == 0x300) return ShaderCapability(2, 0); // 3.0 -> 2.0
    return ShaderCapability(0, 0);
}

inline int remapRecentInconsistentShaderCapabilityLevels(int oldLevel)
{
    if (oldLevel == 2) return 2;
    if (oldLevel == 3) return 3;
    if (oldLevel == 0x100) return 0x101;
    if (oldLevel == 0x104) return 0x104;
    if (oldLevel == 0x200) return ShaderCapability(2, 0);
    return ShaderCapability(0, 0);
}

#endif
