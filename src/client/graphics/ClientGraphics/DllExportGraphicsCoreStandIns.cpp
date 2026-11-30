// the 12 DllExport names whose real classes are reconstructed by client-graphics-core (sharedObject's Object)
// DllExportGraphicsCoreStandIns.cpp -- exports Graphics::setLastError, StaticIndexBuffer::StaticIndexBuffer(int), Texture::fetch/release,
// TextureFormatInfo::getInfo/setSupported, Object::getTransform_o2w (the real Object is linked into SwgClient_r.exe through Camera) and the destructors of
// Dynamic/Static Index/Vertex BufferGraphicsData, TextureGraphicsData and VertexBufferVectorGraphicsData
// under their original MSVC-mangled names, for programs that host a graphics plugin WITHOUT the engine: test programs that load a plugin
// (also the ORIGINAL s207_r.dll) and trace its calls into the exe through DllExportServices::EngineHooks.
// SwgClient_r.exe does NOT link this file: it exports the real swg_client_graphics_core members (SwgClient/EngineExports.cpp).  Linking
// both into one program would define each name twice.
// Like DllExportAbi.cpp, this file must not include project headers other than sharedFoundation (the classes collide with project names).
#include "DllExportBridge.h"

#include <cstdarg>
#include <cstdio>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#pragma warning(disable : 4722)   // "destructor never returns": the unimplemented-service destructors abort on purpose
#define SWG_EXPORT __declspec(dllexport)
#define UNIMPLEMENTED(text) DllExportBridge::fatal("UNIMPLEMENTED DllExport " text)

class Graphics
{
public:
    SWG_EXPORT static void setLastError(const char *stringTable, const char *stringText) { DllExportBridge::setLastError(stringTable, stringText); }
};

// sharedDebug Report (the real class is src/shared/diagnostics/Report.cpp, exported by SwgClient): the test hosts log the plugin's reports through the bridge.
namespace
{
    int s_reportFlags = 0;
}
class Report
{
public:
    SWG_EXPORT static void printf(const char *fmt, ...)
    {
        char b[2048];
        va_list ap;
        va_start(ap, fmt);
        _vsnprintf(b, sizeof(b) - 1, fmt ? fmt : "", ap);
        va_end(ap);
        b[sizeof(b) - 1] = 0;
        char p[32];
        sprintf(p, "Report:%d", s_reportFlags);
        DllExportBridge::log(p, b);
    }
    SWG_EXPORT static void setFlags(int flags) { s_reportFlags = flags; }
};

// sharedDebug CrashReportInformation (the real class is src/shared/crashReport/CrashReportInformation.cpp, exported by SwgClient): the test hosts log the
// plugin's crash report lines through the bridge.
class CrashReportInformation
{
public:
    SWG_EXPORT static void addStaticText(const char *fmt, ...)
    {
        char b[2048];
        va_list ap;
        va_start(ap, fmt);
        _vsnprintf(b, sizeof(b) - 1, fmt ? fmt : "", ap);
        va_end(ap);
        b[sizeof(b) - 1] = 0;
        DllExportBridge::log("crash-report text", b);
    }
};

class StaticIndexBuffer
{
public:
    SWG_EXPORT StaticIndexBuffer(int numberOfIndices)
    {
        const DllExportBridge::EngineHooks *h = DllExportBridge::engineHooks();
        if (!h->constructStaticIndexBuffer) UNIMPLEMENTED("StaticIndexBuffer::StaticIndexBuffer(int)");
        h->constructStaticIndexBuffer(this, numberOfIndices);
    }
};

// The *GraphicsData classes are the engine-side abstract bases of the plugin's data classes; their destructors are empty (the
// derived plugin destructors only call them as the last step of the chain, e.g. s207_r.dll).
#define GRAPHICS_DATA_DTOR(cls) \
    class cls { public: SWG_EXPORT virtual ~cls() {} };
GRAPHICS_DATA_DTOR(DynamicIndexBufferGraphicsData)
GRAPHICS_DATA_DTOR(DynamicVertexBufferGraphicsData)
GRAPHICS_DATA_DTOR(StaticIndexBufferGraphicsData)
GRAPHICS_DATA_DTOR(StaticVertexBufferGraphicsData)
GRAPHICS_DATA_DTOR(TextureGraphicsData)
GRAPHICS_DATA_DTOR(VertexBufferVectorGraphicsData)

class Texture
{
public:
    SWG_EXPORT void fetch() const
    {
        const DllExportBridge::EngineHooks *h = DllExportBridge::engineHooks();
        if (!h->textureFetch) UNIMPLEMENTED("Texture::fetch(void)const");
        h->textureFetch(this);
    }
    SWG_EXPORT void release() const
    {
        const DllExportBridge::EngineHooks *h = DllExportBridge::engineHooks();
        if (!h->textureRelease) UNIMPLEMENTED("Texture::release(void)const");
        h->textureRelease(this);
    }
};

enum TextureFormat { TextureFormat_unused };
// TextureFormatInfo (engine table, 0x38 bytes per format as the plugin reads it): +0 bool "supported by the device", +0x34 name. The flag is
// written by the plugin at install time through setSupported; getInfo hands out the table entry.
struct TextureFormatInfo
{
    SWG_EXPORT static const TextureFormatInfo &getInfo(TextureFormat format) { return s_entries[(unsigned)format < 64u ? (unsigned)format : 0u]; }
    SWG_EXPORT static void setSupported(TextureFormat format, bool supported) { if ((unsigned)format < 64u) s_entries[format].supported = supported; }
    bool supported;
    char reserved[0x33];
    const char *name;
    static TextureFormatInfo s_entries[64];
};
// The names (+0x34) are the original table's (SwgClient_r.exe, 0x38 bytes per format; entries 14 and 15 have none). The
// fields between +1 and +0x33 (bytes per pixel, channel masks, block sizes) are only read by engine code that is not part of this ABI
// surface and are left zero. The plugin reads +0 and +0x34 (s207_r.dll builds a format list from the names).
TextureFormatInfo TextureFormatInfo::s_entries[64] = {
    { false, {}, "TF_ARGB_8888" }, { false, {}, "TF_ARGB_4444" }, { false, {}, "TF_ARGB_1555" }, { false, {}, "TF_XRGB_8888" },
    { false, {}, "TF_RGB_888" },   { false, {}, "TF_RGB_565" },   { false, {}, "TF_RGB_555" },   { false, {}, "TF_DXT1" },
    { false, {}, "TF_DXT2" },      { false, {}, "TF_DXT3" },      { false, {}, "TF_DXT4" },      { false, {}, "TF_DXT5" },
    { false, {}, "TF_A_8" },       { false, {}, "TF_P_8" },
};
SWG_ORIGINAL_LAYOUT(sizeof(TextureFormatInfo) == 0x38, "TextureFormatInfo entries are 0x38 bytes");

// Object (sharedObject): the plugin asks a light's Object for its object-to-world transform (3x4 floats, row major).  SwgClient exports the real Object member.
class Transform;
class Object
{
public:
    SWG_EXPORT const Transform &getTransform_o2w() const
    {
        const DllExportBridge::EngineHooks *h = DllExportBridge::engineHooks();
        if (!h->getTransformObjectToWorld) UNIMPLEMENTED("Object::getTransform_o2w(void)const");
        return *reinterpret_cast<const Transform *>(h->getTransformObjectToWorld(this));
    }
};
