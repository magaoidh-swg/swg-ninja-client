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
#pragma comment(linker, "/EXPORT:?getTransform_o2w@Object@@QBEABVTransform@@XZ")     // sharedObject Object::getTransform_o2w (the plugin reads a light's transform)
#pragma comment(linker, "/EXPORT:?setLastError@Graphics@@SAXPBD0@Z")
#pragma comment(linker, "/EXPORT:??0StaticIndexBuffer@@QAE@H@Z")
#pragma comment(linker, "/EXPORT:?fetch@Texture@@QBEXXZ")
#pragma comment(linker, "/EXPORT:?release@Texture@@QBEXXZ")
#pragma comment(linker, "/EXPORT:?getInfo@TextureFormatInfo@@SAABU1@W4TextureFormat@@@Z")
#pragma comment(linker, "/EXPORT:?setSupported@TextureFormatInfo@@SAXW4TextureFormat@@_N@Z")
#pragma comment(linker, "/EXPORT:??1DynamicIndexBufferGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1DynamicVertexBufferGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1StaticIndexBufferGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1StaticVertexBufferGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1TextureGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1VertexBufferVectorGraphicsData@@UAE@XZ")   // clientGraphics/VertexBufferVector
#pragma comment(linker, "/EXPORT:?printf@Report@@SAXPBDZZ")                    // sharedDebug Report (src/shared/diagnostics)
#pragma comment(linker, "/EXPORT:?setFlags@Report@@SAXH@Z")                    // sharedDebug Report
#pragma comment(linker, "/EXPORT:?addStaticText@CrashReportInformation@@SAXPBDZZ")           // sharedDebug CrashReportInformation (src/shared/crashReport)
#pragma comment(linker, "/EXPORT:??0Material@@QAE@XZ")
#pragma comment(linker, "/EXPORT:??1Material@@QAE@XZ")
#pragma comment(linker, "/EXPORT:?containsPrecalculatedVertexLighting@StaticShader@@QBE_NXZ")
#pragma comment(linker, "/EXPORT:??1ShaderImplementationGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1ShaderImplementationPassPixelShaderProgramGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1ShaderImplementationPassVertexShaderGraphicsData@@UAE@XZ")
#pragma comment(linker, "/EXPORT:??1StaticShaderGraphicsData@@UAE@XZ")
