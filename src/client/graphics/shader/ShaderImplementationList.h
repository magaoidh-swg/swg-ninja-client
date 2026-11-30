// ShaderImplementationList.h -- cache of named ShaderImplementation objects (implementation/*.imp referenced from effects).
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADERIMPLEMENTATIONLIST_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADERIMPLEMENTATIONLIST_H

class Iff;
class ShaderImplementation;

class ShaderImplementationList
{
public:
    static void install();
    static void remove();
    static const ShaderImplementation *fetch(const char *name);
    static const ShaderImplementation *fetch(Iff &iff);
    static void remove(const ShaderImplementation *shaderImplementation);
    static void enterCriticalSection();
    static void leaveCriticalSection();
    static int  size();                                                      // test support

private:
    static const ShaderImplementation *fetch(const char *name, Iff &iff);
};

#endif
