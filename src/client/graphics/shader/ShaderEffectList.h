// ShaderEffectList.h -- cache of ShaderEffect objects keyed by (normalised) .eft path.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADEREFFECTLIST_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADEREFFECTLIST_H

class CrcString;
class Iff;
class ShaderEffect;

class ShaderEffectList
{
public:
    static void install();
    static void remove();
    static const ShaderEffect *fetch(const CrcString &name);
    static const ShaderEffect *fetch(const char *name);
    static const ShaderEffect *fetchNoCreate(const char *name);             // asynchronous loader flavour
    static const ShaderEffect *fetch(Iff &iff);
    static void remove(const ShaderEffect *shaderEffect);
    static void enterCriticalSection();
    static void leaveCriticalSection();
    static int  size();                                                     // test support

private:
    static const ShaderEffect *fetch(const CrcString &name, bool create);
    static const ShaderEffect *fetch(const CrcString &name, Iff &iff);
};

#endif
