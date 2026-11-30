// the exe's "DllExport.dll" names that are REAL engine classes in SwgClient_r.exe
// EngineExports.cpp -- the graphics plugin imports these names from the exe.  In SwgClient they are the members
// of the reconstructed client-graphics-core classes (src/client/graphics/core), whose compiler-generated names are exactly the original
// MSVC-mangled names, so they are exported with /EXPORT linker directives (no second copy of any class).  The remaining DllExport names
// (foundation services, Report, ConfigFile, MemoryManager, the StaticShader-getter / TreeFile stand-ins) come from
// src/client/graphics/ClientGraphics/DllExportAbi.cpp.  Test hosts that load a plugin without the engine link
// DllExportGraphicsCoreStandIns.cpp and DllExportShaderStandIns.cpp instead of this file.
//   Graphics::setLastError StaticIndexBuffer::StaticIndexBuffer(int)
//   Texture::fetch Texture::release
//   TextureFormatInfo::getInfo TextureFormatInfo::setSupported
//   the virtual destructors of DynamicIndexBufferGraphicsData, DynamicVertexBufferGraphicsData, StaticIndexBufferGraphicsData,
//   StaticVertexBufferGraphicsData and TextureGraphicsData
// client-graphics-shaders (src/client/graphics/shader):
//   Material::Material Material::~Material  StaticShader::containsPrecalculatedVertexLighting
//   the virtual destructors of ShaderImplementationGraphicsData, ShaderImplementationPassPixelShaderProgramGraphicsData,
//   ShaderImplementationPassVertexShaderGraphicsData and StaticShaderGraphicsData
// (the other seven StaticShader getters are mangled with unsigned int tags in the reconstruction; DllExportAbi.cpp exports the
// unsigned long names and forwards through DllExportServices::EngineHooks, installed in ClientGraphicsSetup.cpp)
// The names are DllExportNames.h's -- the original's on x86, the x64 compiler's names of the
// same members on x64.
#include "DllExportNames.h"

#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ObjectGetTransformObjectToWorld)     // sharedObject Object::getTransform_o2w (the plugin reads a light's transform)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_GraphicsSetLastError)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_StaticIndexBufferConstructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_TextureFetch)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_TextureRelease)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_TextureFormatInfoGetInfo)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_TextureFormatInfoSetSupported)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_DynamicIndexBufferGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_DynamicVertexBufferGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_StaticIndexBufferGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_StaticVertexBufferGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_TextureGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_VertexBufferVectorGraphicsDataDestructor)   // clientGraphics/VertexBufferVector
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ReportPrintf)                    // sharedDebug Report (src/shared/diagnostics)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ReportSetFlags)                    // sharedDebug Report
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_CrashReportInformationAddStaticText)           // sharedDebug CrashReportInformation (src/shared/crashReport)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_MaterialConstructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_MaterialDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_StaticShaderContainsPrecalculatedVertexLighting)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ShaderImplementationGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ShaderImplementationPassPixelShaderProgramGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ShaderImplementationPassVertexShaderGraphicsDataDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_StaticShaderGraphicsDataDestructor)
