// EngineObjectLayout.h -- the engine object fields the graphics plugin reads by byte offset, per architecture
//
// The plugin (recon_s207_r.dll, like the original s207_r.dll) receives the exe's engine objects (Texture, the vertex / index buffers, the shader
// classes, Light) as plain pointers and reads a few of their fields at fixed byte offsets: it is built without the engine's classes.  The x86 values
// below are the original's offsets, the ones the original s207_r.dll uses (their readers here are in src/client/graphics/Direct3d9) and the ones of the
// exe's own readers (ShaderPrimitiveSorter, the ClientEffect light constructor); the ORIGINAL layout asserts of
// the engine classes pin them.  On x64 the same classes are laid out with 8-byte pointers and vtable pointers, so the same fields sit elsewhere: the
// x64 values come from the x64 compiler (/d1reportSingleClassLayout<class>) and every one is
// tied to its member by an SWG_PORTABLE_LAYOUT assert next to the class (offsetof(class, member) == the constant), so the x64 build fails if a class
// changes and the constant does not.
//
// Besides objects the plugin reads by offset, two structures cross the module boundary as whole values (TextureLockData, StaticShaderTemplateTextureData);
// their sizes and field offsets are here for the same reason.
//
// Users: the plugin (Direct3d9*.cpp), the engine classes' asserts (Texture.h, IndexBuffers.h, HardwareVertexBuffer.h, StaticVertexBuffer.h,
// DynamicVertexBuffer.h, VertexBufferVector.h, Light.h / Light.cpp, ShaderPrimitiveSorter.h, Shader.h, StaticShader.h, StaticShaderTemplate.h,
// ShaderEffect.h, ShaderImplementation.h) and the test hosts that hand the plugin images of engine objects.  Header only, includes nothing but
// <stddef.h>: the plugin may not include engine headers (it is the original's separate module).
#ifndef SWG_CLIENT_GRAPHICS_ENGINEOBJECTLAYOUT_H
#define SWG_CLIENT_GRAPHICS_ENGINEOBJECTLAYOUT_H

#include <stddef.h>

// SWG_ENGINE_OFFSET(x86, x64): the x86 value (the original's) on x86, the x64 value on x64
#define SWG_ENGINE_OFFSET(x86, x64) (x64)

namespace EngineObjectLayout
{
    // clientGraphics Texture (0x30 bytes on x86, 0x48 on x64).  Readers: the plugin's texture data, setMouseCursor,
    // setRenderTarget, setGlobalTexture, the static shader stage builder.
    namespace Texture
    {
        constexpr size_t renderTarget = SWG_ENGINE_OFFSET(0x14, 0x28);       // bool m_renderTarget
        constexpr size_t cube = SWG_ENGINE_OFFSET(0x15, 0x29);               // bool m_cube
        constexpr size_t width = SWG_ENGINE_OFFSET(0x18, 0x2c);              // int m_width
        constexpr size_t height = SWG_ENGINE_OFFSET(0x1c, 0x30);             // int m_height
        constexpr size_t mipmapLevelCount = SWG_ENGINE_OFFSET(0x20, 0x34);   // int m_mipmapLevelCount
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(0x24, 0x38);       // TextureGraphicsData *m_graphicsData
    }

    // clientGraphics TextureGraphicsData::LockData (0x2c bytes on x86, 0x38 on x64): the descriptor Texture::lock / unlock hand the plugin's texture data
    // (lock / unlock, and the 9Ex texture data).  The plugin's one mirror (Direct3d9::TextureLockData,
    // Direct3d9Engine.h) and the engine class (Texture.h) both assert these values, so the two modules cannot disagree on x64 either.
    namespace TextureLockData
    {
        constexpr size_t size = SWG_ENGINE_OFFSET(0x2c, 0x38);
        constexpr size_t format = 0;                                         // TextureFormat m_format (seven 4-byte fields up to +0x18)
        constexpr size_t height = 0x18;                                      // int m_height
        constexpr size_t discardContents = 0x1c;                             // bool m_discardContents
        constexpr size_t readOnly = 0x1d;                                    // bool m_readOnly
        constexpr size_t pitch = 0x20;                                       // int m_pitch (out)
        constexpr size_t pixelData = SWG_ENGINE_OFFSET(0x24, 0x28);          // void *m_pixelData (out)
        constexpr size_t reserved = SWG_ENGINE_OFFSET(0x28, 0x30);           // void *m_reserved (out: the plugin's staging surface)
    }

    // clientShader StaticShaderTemplate::TextureData (9 dwords on x86, 0x28 bytes on x64): StaticShader::getTextureData copies it into the plugin's
    // buffer (the static shader stage builder).
    namespace StaticShaderTemplateTextureData
    {
        constexpr size_t size = SWG_ENGINE_OFFSET(0x24, 0x28);
        constexpr size_t placeholder = 0;                                    // bool placeholder
        constexpr size_t addressU = 4;                                       // seven 4-byte enums / ints up to +0x1c
        constexpr size_t maxAnisotropy = 0x1c;                               // int maxAnisotropy
        constexpr size_t texture = 0x20;                                     // const Texture *texture
    }

    // clientGraphics HardwareIndexBuffer / StaticIndexBuffer / DynamicIndexBuffer.  Readers: setIndexBuffer, the static index buffer data
    // and the quad index buffer (which allocates and constructs a StaticIndexBuffer itself through the exe export).
    namespace HardwareIndexBuffer
    {
        constexpr size_t type = SWG_ENGINE_OFFSET(4, 8);                     // Type m_type (0 static, 1 dynamic)
    }
    namespace StaticIndexBuffer
    {
        constexpr size_t size = SWG_ENGINE_OFFSET(0x18, 0x30);               // sizeof(StaticIndexBuffer): the plugin's operator new of the quad index buffer
        constexpr size_t numberOfIndices = SWG_ENGINE_OFFSET(8, 0x10);       // int m_numberOfIndices
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(0xc, 0x18);        // StaticIndexBufferGraphicsData *m_graphicsData
        constexpr size_t indexData = SWG_ENGINE_OFFSET(0x10, 0x20);          // Index *m_indexData (the locked indices)
        constexpr size_t readOnly = SWG_ENGINE_OFFSET(0x14, 0x28);           // bool m_readOnly
    }
    namespace DynamicIndexBuffer
    {
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(8, 0x10);          // DynamicIndexBufferGraphicsData *m_graphicsData
    }

    // clientGraphics VertexBuffer / HardwareVertexBuffer / StaticVertexBuffer / DynamicVertexBuffer / VertexBufferVector.  Readers: setVertexBuffer,
    // setVertexBufferVector and the vertex buffer datas.
    namespace VertexBuffer
    {
        constexpr size_t format = SWG_ENGINE_OFFSET(4, 8);                   // VertexBufferFormat m_format (one uint32_t of flags)
    }
    namespace HardwareVertexBuffer
    {
        constexpr size_t type = SWG_ENGINE_OFFSET(0xc, 0x18);                // Type m_type (0 static, 1 dynamic)
    }
    namespace StaticVertexBuffer
    {
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(0x10, 0x20);       // StaticVertexBufferGraphicsData *m_graphicsData
        constexpr size_t numberOfVertices = SWG_ENGINE_OFFSET(0x18, 0x2c);   // int m_numberOfVertices
    }
    namespace DynamicVertexBuffer
    {
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(0x10, 0x20);       // DynamicVertexBufferGraphicsData *m_graphicsData
    }
    namespace VertexBufferVector
    {
        constexpr size_t vertexBuffers = 0;                                  // std::vector<HardwareVertexBuffer *> *m_vertexBuffers
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(4, 8);             // VertexBufferVectorGraphicsData *m_graphicsData
    }

    // renderWorld Light (derives from sharedObject Object, which is packed to 4 bytes: #pragma pack(4) of Object.h / Light.h).  Readers: the plugin's
    // light selection (Direct3d9Draw.cpp), ShaderPrimitiveSorter::enableLight / disableLight and the
    // attenuation writer of ClientEffect.
    namespace Light
    {
        constexpr int type = SWG_ENGINE_OFFSET(0xa0, 0xe8);
        constexpr int colorA0 = SWG_ENGINE_OFFSET(0xa4, 0xec);
        constexpr int intensityB0 = SWG_ENGINE_OFFSET(0xb4, 0xfc);
        constexpr int colorA1 = SWG_ENGINE_OFFSET(0xbc, 0x104);
        constexpr int intensityB1 = SWG_ENGINE_OFFSET(0xcc, 0x114);
        constexpr int colorB0 = SWG_ENGINE_OFFSET(0xd0, 0x118);
        constexpr int intensityA0 = SWG_ENGINE_OFFSET(0xe0, 0x128);
        constexpr int colorB1 = SWG_ENGINE_OFFSET(0xe8, 0x130);
        constexpr int intensityA1 = SWG_ENGINE_OFFSET(0xf8, 0x140);
        constexpr int range = SWG_ENGINE_OFFSET(0xfc, 0x144);
        constexpr int attenuation = SWG_ENGINE_OFFSET(0x100, 0x148);
        constexpr int regionOfInfluence = SWG_ENGINE_OFFSET(0x118, 0x160);
        constexpr int affectsWithoutPrecalculated = SWG_ENGINE_OFFSET(0x11c, 0x168);
        constexpr int affectsWithPrecalculated = SWG_ENGINE_OFFSET(0x11d, 0x169);
        constexpr int sorterListIndex = SWG_ENGINE_OFFSET(0x120, 0x16c);
    }

    // clientShader Shader / StaticShader / StaticShaderTemplate / ShaderEffect.  Readers: the static shader data (StaticShader ->
    // template -> effect -> implementation), setStaticShader (its graphics data, and the lighting style for setLightingStyle).
    namespace Shader
    {
        constexpr size_t shaderTemplate = SWG_ENGINE_OFFSET(8, 0x10);        // const ShaderTemplate *m_template
    }
    namespace StaticShader
    {
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(0xc, 0x18);        // StaticShaderGraphicsData *m_graphicsData
        constexpr size_t obeysLightScale = SWG_ENGINE_OFFSET(0x12, 0x22);    // bool m_obeysLightScale
    }
    namespace StaticShaderTemplate
    {
        constexpr size_t effect = SWG_ENGINE_OFFSET(0x18, 0x30);             // const ShaderEffect *m_effect
    }
    namespace ShaderEffect
    {
        constexpr size_t implementation = SWG_ENGINE_OFFSET(0x14, 0x28);     // const ShaderImplementation *m_implementation
    }

    // clientShader ShaderImplementation and its pass objects.  Readers: the shader implementation data, the pixel shader program
    // data, the vertex shader data, the static shader pass builder and its sampler stages.
    namespace ShaderImplementation
    {
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(4, 8);             // ShaderImplementationGraphicsData *m_graphicsData
        constexpr size_t passes = SWG_ENGINE_OFFSET(0xc, 0x18);              // std::vector<ShaderImplementationPass *> *m_pass
    }
    namespace ShaderImplementationPass
    {
        constexpr size_t vertexShader = SWG_ENGINE_OFFSET(4, 8);             // ShaderImplementationPassVertexShader *m_vertexShader
        constexpr size_t pixelShader = SWG_ENGINE_OFFSET(0xc, 0x18);         // ShaderImplementationPassPixelShader *m_pixelShader
        constexpr size_t shadeMode = SWG_ENGINE_OFFSET(0x10, 0x20);
        constexpr size_t fogMode = SWG_ENGINE_OFFSET(0x14, 0x24);
        constexpr size_t ditherEnable = SWG_ENGINE_OFFSET(0x18, 0x28);
        constexpr size_t zEnable = SWG_ENGINE_OFFSET(0x19, 0x29);
        constexpr size_t zWrite = SWG_ENGINE_OFFSET(0x1a, 0x2a);
        constexpr size_t zCompare = SWG_ENGINE_OFFSET(0x1c, 0x2c);
        constexpr size_t alphaBlendEnable = SWG_ENGINE_OFFSET(0x20, 0x30);
        constexpr size_t alphaBlendOperation = SWG_ENGINE_OFFSET(0x24, 0x34);
        constexpr size_t alphaBlendSource = SWG_ENGINE_OFFSET(0x28, 0x38);
        constexpr size_t alphaBlendDestination = SWG_ENGINE_OFFSET(0x2c, 0x3c);
        constexpr size_t alphaTestEnable = SWG_ENGINE_OFFSET(0x30, 0x40);
        constexpr size_t alphaTestReferenceValueTag = SWG_ENGINE_OFFSET(0x34, 0x44);
        constexpr size_t alphaTestFunction = SWG_ENGINE_OFFSET(0x38, 0x48);
        constexpr size_t writeEnable = SWG_ENGINE_OFFSET(0x3c, 0x4c);
        constexpr size_t textureFactorTag = SWG_ENGINE_OFFSET(0x40, 0x50);
        constexpr size_t textureFactorTag2 = SWG_ENGINE_OFFSET(0x44, 0x54);
        constexpr size_t textureScrollTag = SWG_ENGINE_OFFSET(0x48, 0x58);
        constexpr size_t stencilEnable = SWG_ENGINE_OFFSET(0x4c, 0x5c);
        constexpr size_t stencilTwoSidedMode = SWG_ENGINE_OFFSET(0x4d, 0x5d);
        constexpr size_t stencilReferenceValueTag = SWG_ENGINE_OFFSET(0x50, 0x60);
        constexpr size_t stencilCompareFunction = SWG_ENGINE_OFFSET(0x54, 0x64);
        constexpr size_t stencilPassOperation = SWG_ENGINE_OFFSET(0x58, 0x68);
        constexpr size_t stencilZFailOperation = SWG_ENGINE_OFFSET(0x5c, 0x6c);
        constexpr size_t stencilFailOperation = SWG_ENGINE_OFFSET(0x60, 0x70);
        constexpr size_t stencilCounterClockwiseCompareFunction = SWG_ENGINE_OFFSET(0x64, 0x74);
        constexpr size_t stencilCounterClockwisePassOperation = SWG_ENGINE_OFFSET(0x68, 0x78);
        constexpr size_t stencilCounterClockwiseZFailOperation = SWG_ENGINE_OFFSET(0x6c, 0x7c);
        constexpr size_t stencilCounterClockwiseFailOperation = SWG_ENGINE_OFFSET(0x70, 0x80);
        constexpr size_t stencilWriteMask = SWG_ENGINE_OFFSET(0x74, 0x84);
        constexpr size_t stencilMask = SWG_ENGINE_OFFSET(0x78, 0x88);
        constexpr size_t materialTag = SWG_ENGINE_OFFSET(0x7c, 0x8c);
    }
    namespace ShaderImplementationPassPixelShader
    {
        constexpr size_t program = 0;                                        // ShaderImplementationPassPixelShaderProgram *m_program
        constexpr size_t textureSamplers = SWG_ENGINE_OFFSET(4, 8);          // std::vector<ShaderImplementationPassPixelShaderTextureSampler *> *m_textureSamplers
        constexpr size_t maxTextureSampler = SWG_ENGINE_OFFSET(8, 0x10);     // int m_maxTextureSampler
    }
    namespace ShaderImplementationPassPixelShaderProgram
    {
        constexpr size_t fileName = SWG_ENGINE_OFFSET(0x4, 0x8);             // PersistentCrcString m_fileName (the HDR measurement's census names programs)
        constexpr size_t exe = SWG_ENGINE_OFFSET(0x14, 0x28);                // const DWORD *m_exe (the compiled token stream)
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(0x18, 0x30);       // ShaderImplementationPassPixelShaderProgramGraphicsData *m_graphicsData
    }
    namespace ShaderImplementationPassPixelShaderTextureSampler           // eight 4-byte fields: the same on both architectures
    {
        constexpr size_t textureIndex = 0;
        constexpr size_t textureTag = 4;
        constexpr size_t textureAddressU = 8;
        constexpr size_t textureAddressV = 0xc;
        constexpr size_t textureAddressW = 0x10;
        constexpr size_t textureMipFilter = 0x14;
        constexpr size_t textureMinificationFilter = 0x18;
        constexpr size_t textureMagnificationFilter = 0x1c;
    }
    namespace ShaderImplementationPassVertexShader
    {
        constexpr size_t fileName = SWG_ENGINE_OFFSET(4, 8);                 // PersistentCrcString m_fileName
        constexpr size_t text = SWG_ENGINE_OFFSET(0x14, 0x28);               // const char *m_text
        constexpr size_t graphicsData = SWG_ENGINE_OFFSET(0x1c, 0x38);       // ShaderImplementationPassVertexShaderGraphicsData *m_graphicsData
    }
}

#endif
