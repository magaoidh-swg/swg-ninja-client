// ShaderHostGl.cpp -- binds ShaderHost to a live Gl_api table: exactly the four tiny Graphics wrappers of the exe
//   Graphics::createShaderImplementationGraphicsData  -> (*(ms_api + 0xa0))(impl)
//   Graphics::createStaticShaderGraphicsData  -> (*(ms_api + 0xa4))(shader)
//   Graphics::createVertexShaderData  -> (*(ms_api + 0x118))(vs)
//   Graphics::createPixelShaderProgramData  -> (*(ms_api + 0x11c))(ps)
//   Graphics::getShaderCapability  -> the value of api->getShaderCapability at Graphics::install
#include "ShaderHost.h"
#include "GraphicsApi.h"

namespace
{
    const Gl_api *s_api = nullptr;
    int s_capability = 0;

    int glGetShaderCapability() { return s_capability; }
    ShaderImplementationGraphicsData *glCreateImpl(const ShaderImplementation &i) { return s_api->createShaderImplementationGraphicsData(i); }
    StaticShaderGraphicsData *glCreateStatic(const StaticShader &s) { return s_api->createStaticShaderGraphicsData(s); }
    ShaderImplementationPassVertexShaderGraphicsData *glCreateVs(const ShaderImplementationPassVertexShader &v) { return s_api->createVertexShaderData(v); }
    ShaderImplementationPassPixelShaderProgramGraphicsData *glCreatePs(const ShaderImplementationPassPixelShaderProgram &p) { return s_api->createPixelShaderProgramData(p); }
}

void ShaderHost::bindGlApi(const Gl_api *api)
{
    s_api = api;
    s_capability = api ? api->getShaderCapability() : 0;   // Graphics::install caches slot 4's result once
    Services &s = services();
    s.getShaderCapability = glGetShaderCapability;
    s.createShaderImplementationGraphicsData = glCreateImpl;
    s.createStaticShaderGraphicsData = glCreateStatic;
    s.createVertexShaderData = glCreateVs;
    s.createPixelShaderProgramData = glCreatePs;
}
