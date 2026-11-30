// GraphicsApi.h -- the plugin ABI between the exe and the graphics DLL (s2NN_r.dll).
//
//
// The slot list itself lives in GlApiSlots.inc (X-macro; index = slot number, offset = 4*index).
// Gl_api member names; they are verified/inferred per slot (see the evidence letter there). Slots our reconstructed DLL does
// not implement point to a stub that logs "UNIMPLEMENTED Gl_api slot <name>" once and returns 0/false/NULL.
//
// Our exe NEVER loads the original s20x_r.dll: it loads recon_s2NN_r.dll from its own directory. The conformance test
// (tests/graphics) is the only place that loads the original DLL.
#ifndef SWG_CLIENT_GRAPHICS_GRAPHICSAPI_H
#define SWG_CLIENT_GRAPHICS_GRAPHICSAPI_H

#include <stddef.h>
#include <stdint.h>
#include <windows.h>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// Number of slots in the DLL-side table (the exe's own struct definition ends at slot 99; slots 100..103 are never called by it).
#define GL_API_SLOT_COUNT 104
#define GL_API_EXE_SLOT_COUNT 100

// ---- opaque engine types (they only appear behind pointers/references here) ----------
class ShaderImplementation;                                  class ShaderImplementationGraphicsData;
class StaticShader;                                          class StaticShaderGraphicsData;
class ShaderImplementationPassVertexShader;                  class ShaderImplementationPassVertexShaderGraphicsData;
class ShaderImplementationPassPixelShaderProgram;            class ShaderImplementationPassPixelShaderProgramGraphicsData;
class StaticVertexBuffer;                                    class StaticVertexBufferGraphicsData;
class DynamicVertexBuffer;                                   class DynamicVertexBufferGraphicsData;
class VertexBufferVector;                                    class VertexBufferVectorGraphicsData;
class HardwareVertexBuffer;                                  class HardwareIndexBuffer;
class StaticIndexBuffer;                                     class StaticIndexBufferGraphicsData;
class DynamicIndexBufferGraphicsData;
class Texture;                                               class TextureGraphicsData;
class Transform;  class Vector;  class PackedArgb;  class VectorRgba;  class Rectangle2d;  class Light;
enum TextureFormat : int;                                    // original enum; only used behind a pointer

typedef uint32_t Tag;                                        // sharedFoundation Tag (4 chars packed big-endian)
typedef void (__cdecl *GlCallbackFunction)(void);            // Gl_api::CallbackFunction

// STLport vectors as passed by reference across the boundary (VC6 + STLport: begin / end / end-of-storage).
struct StlportRectVector  { RECT *start;         RECT *finish;         RECT *endOfStorage; };
struct StlportLightVector { const Light **start; const Light **finish; const Light **endOfStorage; };

// Values confirmed from s207_r.dll: setFillMode maps 0->D3DFILL_WIREFRAME(2)
// 1->D3DFILL_SOLID(3) on D3DRS_FILLMODE; setCullMode maps 0->D3DCULL_NONE(1), 1->CW(2), 2->CCW(3) on D3DRS_CULLMODE.
enum GlFillMode { GFM_wire, GFM_solid };
enum GlCullMode { GCM_none, GCM_clockwise, GCM_counterClockwise };
enum GlScreenShotFormat { GSSF_tga, GSSF_bmp, GSSF_jpg };    // the exe clamps the configured value to <= 2
enum Gl_imageFormat { GLIF_bmp, GLIF_jpg, GLIF_tga, GLIF_png, GLIF_dds, GLIF_ppm, GLIF_dib, GLIF_hdr, GLIF_pfm };
struct GlMatrix4x4 { float matrix[4][4]; };

// ---- Gl_install: filled by the exe, passed to install(). 0x2c bytes (exe zero-fills 11 dwords; DLL reads/writes them) ------
// The exe stores these fields and the plugin loads them.  There is no skipInitialClearViewport; engineOwnsWindow is at +0x1d and borderlessWindow at +0x1e.
struct Gl_install
{
    HWND   window;                  // +0x00 Os::getWindow()
    int    width;                   // +0x04 [ClientGraphics] screenWidth   (install may lower it: video-memory limits)
    int    height;                  // +0x08 [ClientGraphics] screenHeight
    int    colorBufferBitDepth;     // +0x0c
    int    alphaBufferBitDepth;     // +0x10
    int    zBufferBitDepth;         // +0x14
    int    stencilBufferBitDepth;   // +0x18
    bool   windowed;                // +0x1c engineOwnsWindow ? [ClientGraphics] windowed : true; DLL may write it back (false when unsupported)
    bool   engineOwnsWindow;        // +0x1d Os::engineOwnsWindow()
    bool   borderlessWindow;        // +0x1e [ClientGraphics] borderlessWindow
    bool   reserved1f;              // +0x1f (padding, never written by the exe)
    int    windowX;                 // +0x20 [ClientGraphics] windowX
    int    windowY;                 // +0x24 [ClientGraphics] windowY
    void (__cdecl *windowedModeChanged)(bool windowed);   // +0x28 the DLL calls it when it toggles windowed mode
};
SWG_ORIGINAL_LAYOUT(sizeof(Gl_install) == 0x2c, "Gl_install must be 0x2c bytes");
SWG_ORIGINAL_LAYOUT(offsetof(Gl_install, windowed) == 0x1c && offsetof(Gl_install, windowX) == 0x20 &&
                    offsetof(Gl_install, windowedModeChanged) == 0x28, "Gl_install layout");

// ---- Gl_api: the table returned by GetApi ---------------------------------------------------------------------------------
struct Gl_api
{
#define GL_API_SLOT(index, ret, name, args, evidence) ret (__cdecl *name) args;
#include "GlApiSlots.inc"
#undef GL_API_SLOT
};
SWG_PORTABLE_LAYOUT(sizeof(Gl_api) == GL_API_SLOT_COUNT * sizeof(void *), "Gl_api must have 104 pointer slots");

// Compile-time check that every member sits at index*4 (the order in GlApiSlots.inc IS the ABI).
#define GL_API_SLOT(index, ret, name, args, evidence) \
    SWG_PORTABLE_LAYOUT(offsetof(Gl_api, name) == (index) * sizeof(void *), "Gl_api slot " #name " is not at its recovered index");
#include "GlApiSlots.inc"
#undef GL_API_SLOT

// The plugin's only export (name and no-argument signature as in the original).
extern "C" typedef const Gl_api *(__cdecl *GetApiFunction)(void);

// Extra, reconstruction-only diagnostic export of recon_s2NN_r.dll (NOT in the original): reports how many of the 104 slots
// are real implementations vs. UNIMPLEMENTED stubs. The exe logs it at startup.
extern "C" typedef void (__cdecl *ReconGetSlotStatsFunction)(unsigned *implemented, unsigned *unimplemented);

#endif
