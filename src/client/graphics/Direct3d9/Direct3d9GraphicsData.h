// the engine-facing abstract *GraphicsData base classes (virtual slot order = vtable order of s207_r.dll)
// Direct3d9GraphicsData.h
//
// The exe owns these classes (clientGraphics); it calls the plugin's data objects ONLY through these vtables, so the slot order is the ABI.
// The slot order is that of the vtables of the original's Direct3d9_*Data classes (DynamicIndexBuffer, DynamicVertexBuffer, StaticIndexBuffer,
// StaticVertexBuffer, VertexBufferVector); the slot names say what each function does.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_GRAPHICSDATA_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_GRAPHICSDATA_H

#include <d3d9.h>
#include <cstdint>

class DynamicIndexBufferGraphicsData
{
public:
    virtual ~DynamicIndexBufferGraphicsData() {}                  // slot 0 (deleting destructor)
    virtual uint16_t *lock(int numberOfIndices) = 0;               // slot 1
    virtual void unlock() = 0;                                     // slot 2
};

class StaticIndexBufferGraphicsData
{
public:
    virtual ~StaticIndexBufferGraphicsData() {}                   // slot 0
    virtual uint16_t *lock(bool readOnly) = 0;                     // slot 1
    virtual void unlock() = 0;                                     // slot 2
};

class DynamicVertexBufferGraphicsData
{
public:
    virtual ~DynamicVertexBufferGraphicsData() {}                 // slot 0
    virtual void *lock(int numberOfVertices, bool discard) = 0;    // slot 1
    virtual void unlock(int numberOfVertices) = 0;                 // slot 2
    virtual void unlockAll() = 0;                                  // slot 3 (unlock(numberOfVertices locked last))
    virtual const void *getDescriptor() const = 0;                 // slot 4
    virtual int getMaximumVertices(bool discard) = 0;              // slot 5
    virtual IDirect3DVertexBuffer9 *getVertexBuffer() const = 0;   // slot 6
};

class StaticVertexBufferGraphicsData
{
public:
    virtual ~StaticVertexBufferGraphicsData() {}                  // slot 0
    virtual const void *getDescriptor() const = 0;                 // slot 1
    virtual IDirect3DVertexBuffer9 *getVertexBuffer() const = 0;   // slot 2
    virtual void *lock(bool readOnly) = 0;                         // slot 3
    virtual void unlock() = 0;                                     // slot 4
};

class VertexBufferVectorGraphicsData
{
public:
    virtual ~VertexBufferVectorGraphicsData() {}                  // slot 0
};

class TextureGraphicsData
{
public:
    virtual ~TextureGraphicsData() {}                             // slot 0
    virtual int getNativeFormat() const = 0;                       // slot 1
    virtual void lock(void *lockData) = 0;                         // slot 2 (Texture::LockData &)
    virtual void unlock(void *lockData) = 0;                       // slot 3
};

class ShaderImplementationGraphicsData
{
public:
    virtual ~ShaderImplementationGraphicsData() {}                // slot 0
};

class StaticShaderGraphicsData
{
public:
    virtual ~StaticShaderGraphicsData() {}                        // slot 0
    virtual void rebuild(const void *engineStaticShader) = 0;      // slot 1: the shader's values changed: rebuild the pass data (re-binding it when it is the current one)
    virtual IDirect3DBaseTexture9 *getFirstTexture() = 0;          // slot 2: d3d texture of the first stage with a texture (NULL = none)
};

class ShaderImplementationPassVertexShaderGraphicsData
{
public:
    virtual ~ShaderImplementationPassVertexShaderGraphicsData() {}   // slot 0
};

class ShaderImplementationPassPixelShaderProgramGraphicsData
{
public:
    virtual ~ShaderImplementationPassPixelShaderProgramGraphicsData() {}   // slot 0
};

#endif
