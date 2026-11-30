// internal bridge between DllExportAbi.cpp (exact-mangling export surface) and DllExport.cpp (project services)
// DllExportBridge.h -- DllExportAbi.cpp must not include project headers (it defines classes named ConfigFile, Graphics, ... only to
// obtain the original MSVC-mangled export names), so it reaches the project through these plain functions.
#ifndef SWG_CLIENT_GRAPHICS_DLLEXPORTBRIDGE_H
#define SWG_CLIENT_GRAPHICS_DLLEXPORTBRIDGE_H

namespace DllExportBridge
{
    void log(const char *prefix, const char *message);                         // Log::write("[prefix] message")
    [[noreturn]] void fatal(const char *message);                              // log + fatal handler (default: terminate the process)
    bool getKeyBool(const char *section, const char *key, bool def);
    int  getKeyInt(const char *section, const char *key, int def);
    void setLastError(const char *table, const char *text);
    int  abiAnchor();                                                          // referenced by DllExport.cpp so the linker keeps DllExportAbi.obj

    // Engine classes behind the services (StaticIndexBuffer, Texture, StaticShader, ...) belong to the clientGraphics packages and are
    // wired at integration through this table (DllExportServices::setEngineHooks). A NULL entry makes the service abort with
    // "UNIMPLEMENTED DllExport <name>". `self` is the plugin-allocated object memory exactly as the original plugin passes it.
    struct EngineHooks
    {
        // StaticIndexBuffer::StaticIndexBuffer(int numberOfIndices)  -- thiscall on plugin-allocated 0x18 bytes
        void (*constructStaticIndexBuffer)(void *self, int numberOfIndices);
        // Object::getTransform_o2w() const -- the object's object-to-world Transform (3x4 floats, row major, translation in column 3)
        const float *(*getTransformObjectToWorld)(const void *object);
        // Texture::fetch() const / Texture::release() const -- reference counting of an engine Texture
        void (*textureFetch)(const void *texture);
        void (*textureRelease)(const void *texture);
        // StaticShader queries (the shader owns its per-pass values; tags are the 32 bit ids stored in the shader template)
        bool (*staticShaderContainsPrecalculatedVertexLighting)(const void *shader);
        bool (*staticShaderGetAlphaTestReferenceValue)(const void *shader, unsigned long tag, unsigned char *out);
        bool (*staticShaderGetMaterial)(const void *shader, unsigned long tag, void *material);                  // Material is 0x44 bytes
        bool (*staticShaderGetStencilReferenceValue)(const void *shader, unsigned long tag, unsigned long *out);
        bool (*staticShaderGetTextureCoordinateSet)(const void *shader, unsigned long tag, unsigned char *out);
        bool (*staticShaderGetTextureData)(const void *shader, unsigned long tag, void *textureData);            // StaticShaderTemplate::TextureData, 0x24 bytes
        bool (*staticShaderGetTextureFactor)(const void *shader, unsigned long tag, unsigned long *out);
        bool (*staticShaderGetTextureScroll)(const void *shader, unsigned long tag, void *textureScroll);       // StaticShaderTemplate::TextureScroll, 4 floats
        // TreeFile::open(name, priority, bool) -> an AbstractFile of the engine (original vtable layout: slot 0 deleting destructor,
        // slot 2 getLength, slot 9 readEntireFileAndClose); NULL = not found
        void *(*treeFileOpen)(const char *name, int priority, bool allowCache);
    };
    const EngineHooks *engineHooks();                                          // never NULL (all-NULL table when none installed)
}

#endif
