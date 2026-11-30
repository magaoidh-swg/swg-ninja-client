// ShaderTemplateList.h -- cache of ShaderTemplate objects keyed by (normalised) .sht path, creation-function registry keyed by the
// first tag of the shader FORM, and the nine built-in vertex-colour static shaders.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADERTEMPLATELIST_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADERTEMPLATELIST_H

#include "Tag.h"

class CrcString;
class Iff;
class Shader;
class ShaderTemplate;
class StaticShader;

class ShaderTemplateList
{
    friend class ShaderTemplate;
public:
    typedef ShaderTemplate *(*CreationFunction)(const CrcString &name, Iff &iff);

    static void install();
    static void remove();
    static void registerShaderTemplateType(Tag tag, CreationFunction creationFunction);
    static void deregisterShaderTemplateType(Tag tag);

    static const ShaderTemplate *fetch(Iff &iff);
    static const ShaderTemplate *fetch(const char *name);
    static const ShaderTemplate *fetch(const CrcString &name);
    static const ShaderTemplate *fetchNoCreate(const char *name);                           // asynchronous loader flavour

    static const Shader *fetchShader(Iff &iff);
    static Shader       *fetchModifiableShader(Iff &iff);
    static const Shader *fetchShader(const char *name);
    static const Shader *fetchShader(const CrcString &name);
    static Shader       *fetchModifiableShader(const char *name);
    static Shader       *fetchModifiableShader(const CrcString &name);

    static void preloadVertexColorShaderTemplates();
    static void releaseVertexColorShaderTemplates();
    static const StaticShader &get2dVertexColorStaticShader();
    static const StaticShader &get2dVertexColorAStaticShader();
    static const StaticShader *find2dVertexColorAStaticShader();                            // the same pointer, null before the preload (headless tests)
    static const StaticShader &get3dVertexColorStaticShader();
    static const StaticShader &get3dVertexColorAStaticShader();
    static const StaticShader &get3dVertexColorACStaticShader();
    static const StaticShader &get3dVertexColorAZStaticShader();
    static const StaticShader &get3dVertexColorZStaticShader();
    static const StaticShader &get3dVertexColorLZStaticShader();
    static const StaticShader *getBadVertexShaderStaticShader();

    static int size();                                                                      // number of named templates in the map (test support)
    static int registeredTypeCount();                                                       // test support

private:
    static const ShaderTemplate *fetch(const CrcString &name, bool create);
    static const ShaderTemplate *fetch(const CrcString &name, Iff &iff);
    static ShaderTemplate *create(const CrcString &name, Iff &iff);
    static void stopTracking(const ShaderTemplate *shaderTemplate);
    static void enterCriticalSection();
    static void leaveCriticalSection();
};

#endif
