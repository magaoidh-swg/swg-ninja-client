// DllExportNames.h -- the exe's "DllExport.dll" export names, per architecture
//
// The graphics plugin binds the exe's services by their MSVC-mangled C++ names: the exe exports them
// (DllExportAbi.cpp, DllExportGraphicsCoreStandIns.cpp, DllExportShaderStandIns.cpp, SwgClient/EngineExports.cpp) and recon_s207_r.dll looks them
// up with GetProcAddress (Direct3d9Support.cpp resolveServices).  x86: the 53 names the original s20x_r.dll import (DllExportServices.inc, generated
// from the original DLLs).  x64 mangles the same declarations differently -- a member function is __cdecl with a __ptr64 `this` (QAE -> QEAA,
// QBE -> QEBA, UAE -> UEAA), every pointer and reference carries __ptr64 (PBD -> PEBD, ABV -> AEBV, AAK -> AEAK) -- so x64 has its own set:
// the names the x64 compiler emits for the same classes (tests/graphicsAbi checks that each
// x64 name undecorates to the x86 one's declaration, and that the exe exports every name the plugin looks up).
//
// SWG_DLLEXPORT_NAME(x86, x64) is the name of the architecture being compiled.  It is a string literal, so it works in
// #pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_...) as well as in a GetProcAddress call.  This header includes nothing.
#ifndef SWG_CLIENT_GRAPHICS_DLLEXPORTNAMES_H
#define SWG_CLIENT_GRAPHICS_DLLEXPORTNAMES_H

#if defined(_M_X64) || defined(__x86_64__)
#define SWG_DLLEXPORT_NAME(x86, x64) x64
#else
#define SWG_DLLEXPORT_NAME(x86, x64) x86
#endif

// The 53 names, in the order of DllExportServices.inc.  X(id, x86 name, x64 name)
#define SWG_DLLEXPORT_NAME_LIST(X) \
    X(MaterialConstructor, "??0Material@@QAE@XZ", "??0Material@@QEAA@XZ") \
    X(MemoryBlockManagerConstructor, "??0MemoryBlockManager@@QAE@PBD_NHHHH@Z", "??0MemoryBlockManager@@QEAA@PEBD_NHHHH@Z") \
    X(PerformanceTimerConstructor, "??0PerformanceTimer@@QAE@XZ", "??0PerformanceTimer@@QEAA@XZ") \
    X(PersistentCrcStringConstructor, "??0PersistentCrcString@@QAE@ABVCrcString@@@Z", "??0PersistentCrcString@@QEAA@AEBVCrcString@@@Z") \
    X(StaticIndexBufferConstructor, "??0StaticIndexBuffer@@QAE@H@Z", "??0StaticIndexBuffer@@QEAA@H@Z") \
    X(TemporaryCrcStringConstructor, "??0TemporaryCrcString@@QAE@PBD_N@Z", "??0TemporaryCrcString@@QEAA@PEBD_N@Z") \
    X(DynamicIndexBufferGraphicsDataDestructor, "??1DynamicIndexBufferGraphicsData@@UAE@XZ", "??1DynamicIndexBufferGraphicsData@@UEAA@XZ") \
    X(DynamicVertexBufferGraphicsDataDestructor, "??1DynamicVertexBufferGraphicsData@@UAE@XZ", "??1DynamicVertexBufferGraphicsData@@UEAA@XZ") \
    X(MaterialDestructor, "??1Material@@QAE@XZ", "??1Material@@QEAA@XZ") \
    X(MemoryBlockManagerDestructor, "??1MemoryBlockManager@@QAE@XZ", "??1MemoryBlockManager@@QEAA@XZ") \
    X(PerformanceTimerDestructor, "??1PerformanceTimer@@QAE@XZ", "??1PerformanceTimer@@QEAA@XZ") \
    X(PersistentCrcStringDestructor, "??1PersistentCrcString@@UAE@XZ", "??1PersistentCrcString@@UEAA@XZ") \
    X(ShaderImplementationGraphicsDataDestructor, "??1ShaderImplementationGraphicsData@@UAE@XZ", "??1ShaderImplementationGraphicsData@@UEAA@XZ") \
    X(ShaderImplementationPassPixelShaderProgramGraphicsDataDestructor, "??1ShaderImplementationPassPixelShaderProgramGraphicsData@@UAE@XZ", \
      "??1ShaderImplementationPassPixelShaderProgramGraphicsData@@UEAA@XZ") \
    X(ShaderImplementationPassVertexShaderGraphicsDataDestructor, "??1ShaderImplementationPassVertexShaderGraphicsData@@UAE@XZ", \
      "??1ShaderImplementationPassVertexShaderGraphicsData@@UEAA@XZ") \
    X(StaticIndexBufferGraphicsDataDestructor, "??1StaticIndexBufferGraphicsData@@UAE@XZ", "??1StaticIndexBufferGraphicsData@@UEAA@XZ") \
    X(StaticShaderGraphicsDataDestructor, "??1StaticShaderGraphicsData@@UAE@XZ", "??1StaticShaderGraphicsData@@UEAA@XZ") \
    X(StaticVertexBufferGraphicsDataDestructor, "??1StaticVertexBufferGraphicsData@@UAE@XZ", "??1StaticVertexBufferGraphicsData@@UEAA@XZ") \
    X(TemporaryCrcStringDestructor, "??1TemporaryCrcString@@UAE@XZ", "??1TemporaryCrcString@@UEAA@XZ") \
    X(TextureGraphicsDataDestructor, "??1TextureGraphicsData@@UAE@XZ", "??1TextureGraphicsData@@UEAA@XZ") \
    X(VertexBufferVectorGraphicsDataDestructor, "??1VertexBufferVectorGraphicsData@@UAE@XZ", "??1VertexBufferVectorGraphicsData@@UEAA@XZ") \
    X(CrcStringLess, "??MCrcString@@QBE_NABV0@@Z", "??MCrcString@@QEBA_NAEBV0@@Z") \
    X(Fatal, "?Fatal@@YAXPBDZZ", "?Fatal@@YAXPEBDZZ") \
    X(Warning, "?Warning@@YAXPBDZZ", "?Warning@@YAXPEBDZZ") \
    X(CrashReportInformationAddStaticText, "?addStaticText@CrashReportInformation@@SAXPBDZZ", "?addStaticText@CrashReportInformation@@SAXPEBDZZ") \
    X(MemoryBlockManagerAllocate, "?allocate@MemoryBlockManager@@QAEPAX_N@Z", "?allocate@MemoryBlockManager@@QEAAPEAX_N@Z") \
    X(MemoryManagerAllocate, "?allocate@MemoryManager@@SAPAXIK_N0@Z", "?allocate@MemoryManager@@SAPEAXIK_N0@Z") \
    X(StaticShaderContainsPrecalculatedVertexLighting, "?containsPrecalculatedVertexLighting@StaticShader@@QBE_NXZ", \
      "?containsPrecalculatedVertexLighting@StaticShader@@QEBA_NXZ") \
    X(TextureFetch, "?fetch@Texture@@QBEXXZ", "?fetch@Texture@@QEBAXXZ") \
    X(MemoryBlockManagerFree, "?free@MemoryBlockManager@@QAEXPAX@Z", "?free@MemoryBlockManager@@QEAAXPEAX@Z") \
    X(MemoryManagerFree, "?free@MemoryManager@@SAXPAX_N@Z", "?free@MemoryManager@@SAXPEAX_N@Z") \
    X(StaticShaderGetAlphaTestReferenceValue, "?getAlphaTestReferenceValue@StaticShader@@QBE_NKAAE@Z", "?getAlphaTestReferenceValue@StaticShader@@QEBA_NKAEAE@Z") \
    X(PerformanceTimerGetElapsedTime, "?getElapsedTime@PerformanceTimer@@QBEMXZ", "?getElapsedTime@PerformanceTimer@@QEBAMXZ") \
    X(TextureFormatInfoGetInfo, "?getInfo@TextureFormatInfo@@SAABU1@W4TextureFormat@@@Z", "?getInfo@TextureFormatInfo@@SAAEBU1@W4TextureFormat@@@Z") \
    X(ConfigFileGetKeyBool, "?getKeyBool@ConfigFile@@SA_NPBD0_N@Z", "?getKeyBool@ConfigFile@@SA_NPEBD0_N@Z") \
    X(ConfigFileGetKeyInt, "?getKeyInt@ConfigFile@@SAHPBD0H@Z", "?getKeyInt@ConfigFile@@SAHPEBD0H@Z") \
    X(StaticShaderGetMaterial, "?getMaterial@StaticShader@@QBE_NKAAVMaterial@@@Z", "?getMaterial@StaticShader@@QEBA_NKAEAVMaterial@@@Z") \
    X(StaticShaderGetStencilReferenceValue, "?getStencilReferenceValue@StaticShader@@QBE_NKAAK@Z", "?getStencilReferenceValue@StaticShader@@QEBA_NKAEAK@Z") \
    X(StaticShaderGetTextureCoordinateSet, "?getTextureCoordinateSet@StaticShader@@QBE_NKAAE@Z", "?getTextureCoordinateSet@StaticShader@@QEBA_NKAEAE@Z") \
    X(StaticShaderGetTextureData, "?getTextureData@StaticShader@@QBE_NKAAUTextureData@StaticShaderTemplate@@@Z", \
      "?getTextureData@StaticShader@@QEBA_NKAEAUTextureData@StaticShaderTemplate@@@Z") \
    X(StaticShaderGetTextureFactor, "?getTextureFactor@StaticShader@@QBE_NKAAK@Z", "?getTextureFactor@StaticShader@@QEBA_NKAEAK@Z") \
    X(StaticShaderGetTextureScroll, "?getTextureScroll@StaticShader@@QBE_NKAAUTextureScroll@StaticShaderTemplate@@@Z", \
      "?getTextureScroll@StaticShader@@QEBA_NKAEAUTextureScroll@StaticShaderTemplate@@@Z") \
    X(ObjectGetTransformObjectToWorld, "?getTransform_o2w@Object@@QBEABVTransform@@XZ", "?getTransform_o2w@Object@@QEBAAEBVTransform@@XZ") \
    X(ConfigSharedFoundationGetVerboseHardwareLogging, "?getVerboseHardwareLogging@ConfigSharedFoundation@@SA_NXZ", \
      "?getVerboseHardwareLogging@ConfigSharedFoundation@@SA_NXZ") \
    X(ExitChainIsFataling, "?isFataling@ExitChain@@SA_NXZ", "?isFataling@ExitChain@@SA_NXZ") \
    X(TreeFileOpen, "?open@TreeFile@@SAPAVAbstractFile@@PBDW4PriorityType@2@_N@Z", "?open@TreeFile@@SAPEAVAbstractFile@@PEBDW4PriorityType@2@_N@Z") \
    X(ReportPrintf, "?printf@Report@@SAXPBDZZ", "?printf@Report@@SAXPEBDZZ") \
    X(TextureRelease, "?release@Texture@@QBEXXZ", "?release@Texture@@QEBAXXZ") \
    X(ReportSetFlags, "?setFlags@Report@@SAXH@Z", "?setFlags@Report@@SAXH@Z") \
    X(GraphicsSetLastError, "?setLastError@Graphics@@SAXPBD0@Z", "?setLastError@Graphics@@SAXPEBD0@Z") \
    X(TextureFormatInfoSetSupported, "?setSupported@TextureFormatInfo@@SAXW4TextureFormat@@_N@Z", "?setSupported@TextureFormatInfo@@SAXW4TextureFormat@@_N@Z") \
    X(PerformanceTimerStart, "?start@PerformanceTimer@@QAEXXZ", "?start@PerformanceTimer@@QEAAXXZ") \
    X(PerformanceTimerStop, "?stop@PerformanceTimer@@QAEXXZ", "?stop@PerformanceTimer@@QEAAXXZ")

// SWG_DLLEXPORT_<id>: the name of this architecture, e.g. SWG_DLLEXPORT_Fatal (the same pairs as the list; tests/graphicsAbi checks that every
// SWG_DLLEXPORT_<id> is the list's name of its architecture)
#define SWG_DLLEXPORT_MaterialConstructor SWG_DLLEXPORT_NAME("??0Material@@QAE@XZ", "??0Material@@QEAA@XZ")
#define SWG_DLLEXPORT_MemoryBlockManagerConstructor SWG_DLLEXPORT_NAME("??0MemoryBlockManager@@QAE@PBD_NHHHH@Z", "??0MemoryBlockManager@@QEAA@PEBD_NHHHH@Z")
#define SWG_DLLEXPORT_PerformanceTimerConstructor SWG_DLLEXPORT_NAME("??0PerformanceTimer@@QAE@XZ", "??0PerformanceTimer@@QEAA@XZ")
#define SWG_DLLEXPORT_PersistentCrcStringConstructor SWG_DLLEXPORT_NAME("??0PersistentCrcString@@QAE@ABVCrcString@@@Z", "??0PersistentCrcString@@QEAA@AEBVCrcString@@@Z")
#define SWG_DLLEXPORT_StaticIndexBufferConstructor SWG_DLLEXPORT_NAME("??0StaticIndexBuffer@@QAE@H@Z", "??0StaticIndexBuffer@@QEAA@H@Z")
#define SWG_DLLEXPORT_TemporaryCrcStringConstructor SWG_DLLEXPORT_NAME("??0TemporaryCrcString@@QAE@PBD_N@Z", "??0TemporaryCrcString@@QEAA@PEBD_N@Z")
#define SWG_DLLEXPORT_DynamicIndexBufferGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1DynamicIndexBufferGraphicsData@@UAE@XZ", "??1DynamicIndexBufferGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_DynamicVertexBufferGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1DynamicVertexBufferGraphicsData@@UAE@XZ", "??1DynamicVertexBufferGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_MaterialDestructor SWG_DLLEXPORT_NAME("??1Material@@QAE@XZ", "??1Material@@QEAA@XZ")
#define SWG_DLLEXPORT_MemoryBlockManagerDestructor SWG_DLLEXPORT_NAME("??1MemoryBlockManager@@QAE@XZ", "??1MemoryBlockManager@@QEAA@XZ")
#define SWG_DLLEXPORT_PerformanceTimerDestructor SWG_DLLEXPORT_NAME("??1PerformanceTimer@@QAE@XZ", "??1PerformanceTimer@@QEAA@XZ")
#define SWG_DLLEXPORT_PersistentCrcStringDestructor SWG_DLLEXPORT_NAME("??1PersistentCrcString@@UAE@XZ", "??1PersistentCrcString@@UEAA@XZ")
#define SWG_DLLEXPORT_ShaderImplementationGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1ShaderImplementationGraphicsData@@UAE@XZ", "??1ShaderImplementationGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_ShaderImplementationPassPixelShaderProgramGraphicsDataDestructor \
    SWG_DLLEXPORT_NAME("??1ShaderImplementationPassPixelShaderProgramGraphicsData@@UAE@XZ", "??1ShaderImplementationPassPixelShaderProgramGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_ShaderImplementationPassVertexShaderGraphicsDataDestructor \
    SWG_DLLEXPORT_NAME("??1ShaderImplementationPassVertexShaderGraphicsData@@UAE@XZ", "??1ShaderImplementationPassVertexShaderGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_StaticIndexBufferGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1StaticIndexBufferGraphicsData@@UAE@XZ", "??1StaticIndexBufferGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_StaticShaderGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1StaticShaderGraphicsData@@UAE@XZ", "??1StaticShaderGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_StaticVertexBufferGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1StaticVertexBufferGraphicsData@@UAE@XZ", "??1StaticVertexBufferGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_TemporaryCrcStringDestructor SWG_DLLEXPORT_NAME("??1TemporaryCrcString@@UAE@XZ", "??1TemporaryCrcString@@UEAA@XZ")
#define SWG_DLLEXPORT_TextureGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1TextureGraphicsData@@UAE@XZ", "??1TextureGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_VertexBufferVectorGraphicsDataDestructor SWG_DLLEXPORT_NAME("??1VertexBufferVectorGraphicsData@@UAE@XZ", "??1VertexBufferVectorGraphicsData@@UEAA@XZ")
#define SWG_DLLEXPORT_CrcStringLess SWG_DLLEXPORT_NAME("??MCrcString@@QBE_NABV0@@Z", "??MCrcString@@QEBA_NAEBV0@@Z")
#define SWG_DLLEXPORT_Fatal SWG_DLLEXPORT_NAME("?Fatal@@YAXPBDZZ", "?Fatal@@YAXPEBDZZ")
#define SWG_DLLEXPORT_Warning SWG_DLLEXPORT_NAME("?Warning@@YAXPBDZZ", "?Warning@@YAXPEBDZZ")
#define SWG_DLLEXPORT_CrashReportInformationAddStaticText SWG_DLLEXPORT_NAME("?addStaticText@CrashReportInformation@@SAXPBDZZ", "?addStaticText@CrashReportInformation@@SAXPEBDZZ")
#define SWG_DLLEXPORT_MemoryBlockManagerAllocate SWG_DLLEXPORT_NAME("?allocate@MemoryBlockManager@@QAEPAX_N@Z", "?allocate@MemoryBlockManager@@QEAAPEAX_N@Z")
#define SWG_DLLEXPORT_MemoryManagerAllocate SWG_DLLEXPORT_NAME("?allocate@MemoryManager@@SAPAXIK_N0@Z", "?allocate@MemoryManager@@SAPEAXIK_N0@Z")
#define SWG_DLLEXPORT_StaticShaderContainsPrecalculatedVertexLighting \
    SWG_DLLEXPORT_NAME("?containsPrecalculatedVertexLighting@StaticShader@@QBE_NXZ", "?containsPrecalculatedVertexLighting@StaticShader@@QEBA_NXZ")
#define SWG_DLLEXPORT_TextureFetch SWG_DLLEXPORT_NAME("?fetch@Texture@@QBEXXZ", "?fetch@Texture@@QEBAXXZ")
#define SWG_DLLEXPORT_MemoryBlockManagerFree SWG_DLLEXPORT_NAME("?free@MemoryBlockManager@@QAEXPAX@Z", "?free@MemoryBlockManager@@QEAAXPEAX@Z")
#define SWG_DLLEXPORT_MemoryManagerFree SWG_DLLEXPORT_NAME("?free@MemoryManager@@SAXPAX_N@Z", "?free@MemoryManager@@SAXPEAX_N@Z")
#define SWG_DLLEXPORT_StaticShaderGetAlphaTestReferenceValue SWG_DLLEXPORT_NAME("?getAlphaTestReferenceValue@StaticShader@@QBE_NKAAE@Z", "?getAlphaTestReferenceValue@StaticShader@@QEBA_NKAEAE@Z")
#define SWG_DLLEXPORT_PerformanceTimerGetElapsedTime SWG_DLLEXPORT_NAME("?getElapsedTime@PerformanceTimer@@QBEMXZ", "?getElapsedTime@PerformanceTimer@@QEBAMXZ")
#define SWG_DLLEXPORT_TextureFormatInfoGetInfo SWG_DLLEXPORT_NAME("?getInfo@TextureFormatInfo@@SAABU1@W4TextureFormat@@@Z", "?getInfo@TextureFormatInfo@@SAAEBU1@W4TextureFormat@@@Z")
#define SWG_DLLEXPORT_ConfigFileGetKeyBool SWG_DLLEXPORT_NAME("?getKeyBool@ConfigFile@@SA_NPBD0_N@Z", "?getKeyBool@ConfigFile@@SA_NPEBD0_N@Z")
#define SWG_DLLEXPORT_ConfigFileGetKeyInt SWG_DLLEXPORT_NAME("?getKeyInt@ConfigFile@@SAHPBD0H@Z", "?getKeyInt@ConfigFile@@SAHPEBD0H@Z")
#define SWG_DLLEXPORT_StaticShaderGetMaterial SWG_DLLEXPORT_NAME("?getMaterial@StaticShader@@QBE_NKAAVMaterial@@@Z", "?getMaterial@StaticShader@@QEBA_NKAEAVMaterial@@@Z")
#define SWG_DLLEXPORT_StaticShaderGetStencilReferenceValue SWG_DLLEXPORT_NAME("?getStencilReferenceValue@StaticShader@@QBE_NKAAK@Z", "?getStencilReferenceValue@StaticShader@@QEBA_NKAEAK@Z")
#define SWG_DLLEXPORT_StaticShaderGetTextureCoordinateSet SWG_DLLEXPORT_NAME("?getTextureCoordinateSet@StaticShader@@QBE_NKAAE@Z", "?getTextureCoordinateSet@StaticShader@@QEBA_NKAEAE@Z")
#define SWG_DLLEXPORT_StaticShaderGetTextureData \
    SWG_DLLEXPORT_NAME("?getTextureData@StaticShader@@QBE_NKAAUTextureData@StaticShaderTemplate@@@Z", "?getTextureData@StaticShader@@QEBA_NKAEAUTextureData@StaticShaderTemplate@@@Z")
#define SWG_DLLEXPORT_StaticShaderGetTextureFactor SWG_DLLEXPORT_NAME("?getTextureFactor@StaticShader@@QBE_NKAAK@Z", "?getTextureFactor@StaticShader@@QEBA_NKAEAK@Z")
#define SWG_DLLEXPORT_StaticShaderGetTextureScroll \
    SWG_DLLEXPORT_NAME("?getTextureScroll@StaticShader@@QBE_NKAAUTextureScroll@StaticShaderTemplate@@@Z", "?getTextureScroll@StaticShader@@QEBA_NKAEAUTextureScroll@StaticShaderTemplate@@@Z")
#define SWG_DLLEXPORT_ObjectGetTransformObjectToWorld SWG_DLLEXPORT_NAME("?getTransform_o2w@Object@@QBEABVTransform@@XZ", "?getTransform_o2w@Object@@QEBAAEBVTransform@@XZ")
#define SWG_DLLEXPORT_ConfigSharedFoundationGetVerboseHardwareLogging \
    SWG_DLLEXPORT_NAME("?getVerboseHardwareLogging@ConfigSharedFoundation@@SA_NXZ", "?getVerboseHardwareLogging@ConfigSharedFoundation@@SA_NXZ")
#define SWG_DLLEXPORT_ExitChainIsFataling SWG_DLLEXPORT_NAME("?isFataling@ExitChain@@SA_NXZ", "?isFataling@ExitChain@@SA_NXZ")
#define SWG_DLLEXPORT_TreeFileOpen SWG_DLLEXPORT_NAME("?open@TreeFile@@SAPAVAbstractFile@@PBDW4PriorityType@2@_N@Z", "?open@TreeFile@@SAPEAVAbstractFile@@PEBDW4PriorityType@2@_N@Z")
#define SWG_DLLEXPORT_ReportPrintf SWG_DLLEXPORT_NAME("?printf@Report@@SAXPBDZZ", "?printf@Report@@SAXPEBDZZ")
#define SWG_DLLEXPORT_TextureRelease SWG_DLLEXPORT_NAME("?release@Texture@@QBEXXZ", "?release@Texture@@QEBAXXZ")
#define SWG_DLLEXPORT_ReportSetFlags SWG_DLLEXPORT_NAME("?setFlags@Report@@SAXH@Z", "?setFlags@Report@@SAXH@Z")
#define SWG_DLLEXPORT_GraphicsSetLastError SWG_DLLEXPORT_NAME("?setLastError@Graphics@@SAXPBD0@Z", "?setLastError@Graphics@@SAXPEBD0@Z")
#define SWG_DLLEXPORT_TextureFormatInfoSetSupported SWG_DLLEXPORT_NAME("?setSupported@TextureFormatInfo@@SAXW4TextureFormat@@_N@Z", "?setSupported@TextureFormatInfo@@SAXW4TextureFormat@@_N@Z")
#define SWG_DLLEXPORT_PerformanceTimerStart SWG_DLLEXPORT_NAME("?start@PerformanceTimer@@QAEXXZ", "?start@PerformanceTimer@@QEAAXXZ")
#define SWG_DLLEXPORT_PerformanceTimerStop SWG_DLLEXPORT_NAME("?stop@PerformanceTimer@@QAEXXZ", "?stop@PerformanceTimer@@QEAAXXZ")

// An export only the x64 exe has (no x86 counterpart: on x86 the exe and the plugin share the thread's hardware x87 control word).
// `unsigned short __cdecl Recon_GetX87ControlWord(void)` -- the calling thread's software x87 control word of the EXE module (X87Precision.h keeps one
// per module); the x64 plugin reads it where the x86 plugin reads the hardware word (the texture scroll product, the shader cache's floating point key).
#define SWG_RECON_X87_CONTROL_WORD_EXPORT "Recon_GetX87ControlWord"
// `void __cdecl Recon_SetX87ControlWord(unsigned short word)` -- loads the calling thread's software x87 control word of the EXE module (X87::setControlWord).
// The x64 plugin calls it where x86 Direct3D 9 loads the thread's hardware word itself (device creation, Reset of a plain device: Direct3d9Internal.h).
#define SWG_RECON_SET_X87_CONTROL_WORD_EXPORT "Recon_SetX87ControlWord"

#endif
