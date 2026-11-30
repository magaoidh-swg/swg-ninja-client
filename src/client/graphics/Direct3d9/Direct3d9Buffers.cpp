// vertex/index buffer data classes, vertex format descriptors and the vertex declaration cache of s207_r.dll
// Direct3d9Buffers.cpp
//
//   Direct3d9_DynamicIndexBufferData   install, remove, release / create, constructor, lock, unlock
//   Direct3d9_DynamicVertexBufferData  install, remove, release / create, constructor, lock, unlock, capacity, align
//   Direct3d9_StaticIndexBufferData    install, remove, constructor, lock, unlock
//   Direct3d9_StaticVertexBufferData   install, remove, constructor, lock, unlock
//   Direct3d9_VertexBufferVectorData   constructor, destructor
//   the vertex format descriptor cache, the vertex declaration cache and the scratch buffer for failed locks
//
// The classes mirror the original vtable order exactly (the exe calls them through the *GraphicsData base classes by slot index).
#include "Direct3d9Internal.h"
#include "Direct3d9Ex.h"
#include "Direct3d9GraphicsData.h"
#include "MemoryBlockManager.h"

#include <cstring>
#include <map>
#include <new>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    using namespace Direct3d9;

    // ---- vertex format descriptor: byte offsets of the elements of one vertex format (flags word of the engine's VertexBufferFormat) --------
    struct VertexFormatDescriptor
    {
        int8_t stride;          // +0
        uint8_t position;       // +1
        uint8_t rhw;            // +2
        uint8_t normal;         // +3
        uint8_t pointSize;      // +4
        uint8_t color0;         // +5
        uint8_t color1;         // +6
        uint8_t texCoord[8];    // +7..+0xe
        uint8_t reserved[5];    // copied but never read
    };
    SWG_ORIGINAL_LAYOUT(sizeof(VertexFormatDescriptor) == 0x14, "descriptor is 0x14 bytes (node payload of the original's descriptor map)");

    std::map<uint32_t, VertexFormatDescriptor> s_descriptors;
    std::map<std::pair<uint32_t, uint32_t>, IDirect3DVertexDeclaration9 *> s_declarations;

    // dynamic index buffer
    int s_dynamicIndexCapacity = 0;
    IDirect3DIndexBuffer9 *s_dynamicIndexBuffer = nullptr;
    int s_dynamicIndexOffset = 0;
    bool s_dynamicIndexDiscardNext = false;
    int s_dynIbLocksFrame = 0, s_dynIbLocksTotalA = 0, s_dynIbLocksTotalB = 0;
    int s_dynIbDiscardsFrame = 0, s_dynIbDiscardsTotalA = 0, s_dynIbDiscardsTotalB = 0;
    MemoryBlockManager *s_dynamicIndexManager = nullptr;

    // dynamic vertex buffer
    int s_dynamicVertexCapacityBytes = 0;
    IDirect3DVertexBuffer9 *s_dynamicVertexBuffer = nullptr;
    int s_dynamicVertexOffset = 0;
    bool s_dynamicVertexDiscardNext = false;
    int s_dynVbLocksFrame = 0, s_dynVbLocksTotalA = 0, s_dynVbLocksTotalB = 0;
    int s_dynVbDiscardsFrame = 0, s_dynVbDiscardsTotalA = 0, s_dynVbDiscardsTotalB = 0;
    MemoryBlockManager *s_dynamicVertexManager = nullptr;

    MemoryBlockManager *s_staticIndexManager = nullptr;
    MemoryBlockManager *s_staticVertexManager = nullptr;

    // a scratch area handed out when the driver returns an unwritable pointer from Lock
    int s_scratchSize = 0;
    void *s_scratch = nullptr;
    void *scratchBuffer(int size)
    {
        if (s_scratchSize < size)
        {
            s_scratchSize = size;
            free(s_scratch);
            s_scratch = malloc(static_cast<size_t>(size));
        }
        return s_scratch;
    }

    MemoryBlockManager *createManager(const char *name, int elementSize)
    {
        return new MemoryBlockManager(name, true, elementSize, 0, 0, 0);
    }
    void destroyManager(MemoryBlockManager *&manager)
    {
        delete manager;
        manager = nullptr;
    }
}

// ----------------------------------------------------------------------------------------------- format descriptors
namespace Direct3d9
{
    // the descriptor of a vertex format; created on first use and cached for the lifetime of the plugin
    const void *vertexFormatDescriptor(const uint32_t *format)
    {
        const uint32_t flags = *format;
        auto found = s_descriptors.find(flags);
        if (found != s_descriptors.end()) return &found->second;

        VertexFormatDescriptor descriptor;
        memset(&descriptor, 0, sizeof(descriptor));
        memset(descriptor.texCoord, 0xff, sizeof(descriptor.texCoord));
        int stride = 0;
        descriptor.position = 0xff;
        descriptor.rhw = 0xff;
        if (flags & 1)
        {
            descriptor.position = 0;
            stride = 12;
            if (flags & 2)
            {
                descriptor.rhw = 12;
                stride = 16;
            }
        }
        descriptor.normal = 0xff;
        if (flags & 4)
        {
            descriptor.normal = static_cast<uint8_t>(stride);
            stride += 12;
        }
        descriptor.pointSize = 0xff;
        if (flags & 0x20)
        {
            descriptor.pointSize = static_cast<uint8_t>(stride);
            stride += 4;
        }
        descriptor.color0 = 0xff;
        if (flags & 8)
        {
            descriptor.color0 = static_cast<uint8_t>(stride);
            stride += 4;
        }
        descriptor.color1 = 0xff;
        if (flags & 0x10)
        {
            descriptor.color1 = static_cast<uint8_t>(stride);
            stride += 4;
        }
        const int sets = static_cast<int>((flags >> 8) & 0xf);
        for (int i = 0; i < sets; ++i)
        {
            descriptor.texCoord[i] = static_cast<uint8_t>(stride);
            stride += static_cast<int>(((flags >> (12 + 2 * i)) & 3) + 1) * 4;
        }
        descriptor.stride = static_cast<int8_t>(stride);
        return &s_descriptors.insert(std::make_pair(flags, descriptor)).first->second;
    }

    // the vertex declaration for 1..2 streams of the given formats (one reference is handed to the caller, one stays in the cache)
    IDirect3DVertexDeclaration9 *vertexDeclarationFor(const uint32_t *const *formats, int streams)
    {
        std::pair<uint32_t, uint32_t> key(0, 0);
        if (streams > 0) key.first = *formats[0];
        if (streams > 1) key.second = *formats[1];
        auto found = s_declarations.find(key);
        if (found != s_declarations.end())
        {
            found->second->AddRef();
            return found->second;
        }

        D3DVERTEXELEMENT9 elements[64];
        int n = 0;
        int texCoordIndex = 0;
        for (int stream = 0; stream < streams; ++stream)
        {
            const uint32_t flags = *formats[stream];
            const VertexFormatDescriptor *d = static_cast<const VertexFormatDescriptor *>(vertexFormatDescriptor(formats[stream]));
            auto add = [&](uint8_t offset, uint8_t type, uint8_t usage, uint8_t usageIndex) {
                D3DVERTEXELEMENT9 &e = elements[n++];
                e.Stream = static_cast<WORD>(stream);
                e.Offset = offset;
                e.Type = type;
                e.Method = 0;
                e.Usage = usage;
                e.UsageIndex = usageIndex;
            };
            if (flags & 2) add(d->position, D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITION, 0);
            else if (flags & 1) add(d->position, D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_POSITION, 0);
            if (flags & 4) add(d->normal, D3DDECLTYPE_FLOAT3, D3DDECLUSAGE_NORMAL, 0);
            if (flags & 0x20) add(d->pointSize, D3DDECLTYPE_FLOAT1, D3DDECLUSAGE_PSIZE, 0);
            if (flags & 8) add(d->color0, D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 0);
            if (flags & 0x10) add(d->color1, D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR, 1);
            const int sets = static_cast<int>((flags >> 8) & 0xf);
            for (int i = 0; i < sets; ++i)
                add(d->texCoord[i], static_cast<uint8_t>((flags >> (12 + 2 * i)) & 3), D3DDECLUSAGE_TEXCOORD, static_cast<uint8_t>(texCoordIndex++));
        }
        const D3DVERTEXELEMENT9 end = D3DDECL_END();
        elements[n] = end;
        IDirect3DVertexDeclaration9 *declaration = nullptr;
        const HRESULT hr = device->CreateVertexDeclaration(elements, &declaration);
        if (FAILED(hr)) fatalHr("CreateVertexDeclaration failed %d", hr);
        s_declarations[key] = declaration;
        declaration->AddRef();
        return declaration;
    }

    void removeVertexFormatCaches()
    {
        s_descriptors.clear();
        for (auto &entry : s_declarations) entry.second->Release();
        s_declarations.clear();
    }

    IDirect3DVertexBuffer9 *dynamicVertexD3dBuffer() { return s_dynamicVertexBuffer; }
    IDirect3DIndexBuffer9 *dynamicIndexD3dBuffer() { return s_dynamicIndexBuffer; }
    int getMaximumStreamCount() { return caps.MaxStreams ? static_cast<int>(caps.MaxStreams) : 1; }
    void releaseScratchBuffer() { free(s_scratch); s_scratch = nullptr; }                       // part of removeDevice
}

// ---------------------------------------------------------------------------------------------- dynamic index buffer
namespace Direct3d9
{
    class DynamicIndexBufferData : public DynamicIndexBufferGraphicsData      // Direct3d9_DynamicIndexBufferData, 12 bytes
    {
    public:
        DynamicIndexBufferData() : m_startIndex(0), m_indexCount(0)
        {
            // the members other translation units read by offset (Direct3d9Engine.h DataLayout), on every architecture
            SWG_PORTABLE_LAYOUT(offsetof(DynamicIndexBufferData, m_startIndex) == DataLayout::dynamicIndexStart &&
                                offsetof(DynamicIndexBufferData, m_indexCount) == DataLayout::dynamicIndexCount, "Direct3d9_DynamicIndexBufferData layout");
        }
        static void *operator new(size_t) { return s_dynamicIndexManager->allocate(false); }
        static void operator delete(void *p) { s_dynamicIndexManager->free(p); }

        uint16_t *lock(int numberOfIndices) override
        {
            m_indexCount = numberOfIndices;
            ++s_dynIbLocksFrame;
            ++s_dynIbLocksTotalA;
            ++s_dynIbLocksTotalB;
            const int bytes = numberOfIndices * 2;
            DWORD flags = D3DLOCK_NOOVERWRITE;
            int discard = 0;
            if (s_dynamicIndexDiscardNext || s_dynamicIndexOffset + numberOfIndices > s_dynamicIndexCapacity)
            {
                ++s_dynIbDiscardsFrame;
                ++s_dynIbDiscardsTotalA;
                ++s_dynIbDiscardsTotalB;
                s_dynamicIndexDiscardNext = false;
                discard = 1;
                flags = D3DLOCK_DISCARD;
                s_dynamicIndexOffset = 0;
            }
            m_startIndex = s_dynamicIndexOffset;
            s_dynamicIndexOffset += numberOfIndices;
            void *locked = nullptr;
            const HRESULT hr = s_dynamicIndexBuffer->Lock(static_cast<UINT>(m_startIndex * 2), static_cast<UINT>(bytes), &locked, flags);
            if (FAILED(hr))
                svc.fatal("Could not lock dynamic %s %d=err %d=discard %d=offset %d=length %d/%d/%d=locks %d/%d/%d=discards", "IB",
                          (unsigned)hr & 0xffffu, discard, m_startIndex * 2, bytes, s_dynIbLocksFrame, s_dynIbLocksTotalA, s_dynIbLocksTotalB,
                          s_dynIbDiscardsFrame, s_dynIbDiscardsTotalA, s_dynIbDiscardsTotalB);
            if (IsBadWritePtr(locked, 1))
                return static_cast<uint16_t *>(scratchBuffer(bytes));
            return static_cast<uint16_t *>(locked);
        }
        void unlock() override
        {
            const HRESULT hr = s_dynamicIndexBuffer->Unlock();
            if (FAILED(hr)) fatalHr("Could not unlock IB %d", hr);
        }
    private:
        int m_startIndex;      // +4
        int m_indexCount;      // +8
    };
    SWG_ORIGINAL_LAYOUT(sizeof(DynamicIndexBufferData) == 12, "Direct3d9_DynamicIndexBufferData is 12 bytes (MemoryBlockManager element size)");

    void createDynamicIndexBuffer()
    {
        s_dynamicIndexDiscardNext = config.discardDynamicBuffersAtBeginning;
        s_dynamicIndexOffset = 0;
        const HRESULT hr = device->CreateIndexBuffer(static_cast<UINT>(s_dynamicIndexCapacity * 2), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &s_dynamicIndexBuffer, nullptr);
        if (FAILED(hr)) fatalHr("could not restore dynamic IB %d", hr);
        s_dynIbDiscardsTotalA = 0;
        s_dynIbLocksTotalA = 0;
    }
    void releaseDynamicIndexBuffer()
    {
        if (s_dynamicIndexBuffer)
        {
            s_dynamicIndexBuffer->Release();
            s_dynamicIndexBuffer = nullptr;
            s_dynIbLocksTotalA = 0;
            s_dynIbDiscardsTotalA = 0;
        }
    }
    void installDynamicIndexBuffer()
    {
        s_dynamicIndexCapacity = static_cast<int>((static_cast<unsigned>(config.dynamicIndexBufferSize) & 0x3fffffu) << 9);
        createDynamicIndexBuffer();
        s_dynamicIndexManager = createManager("Direct3d9_DynamicIndexBufferData", memoryBlockElementSize<DynamicIndexBufferData>(12));
    }
    void removeDynamicIndexBuffer()
    {
        releaseDynamicIndexBuffer();
        destroyManager(s_dynamicIndexManager);
    }
    // per frame (beginScene)
    void beginFrameDynamicIndexBuffer()
    {
        s_dynamicIndexDiscardNext = config.discardDynamicBuffersAtBeginning;
        s_dynIbLocksFrame = 0;
        s_dynIbDiscardsFrame = 0;
    }
    // Gl_api slot 65
    DynamicIndexBufferGraphicsData *createDynamicIndexBufferData() { return new DynamicIndexBufferData(); }
}

// --------------------------------------------------------------------------------------------- dynamic vertex buffer
namespace Direct3d9
{
    class DynamicVertexBufferData : public DynamicVertexBufferGraphicsData    // Direct3d9_DynamicVertexBufferData, 0x14 bytes
    {
    public:
        // param: the engine's DynamicVertexBuffer; its vertex format sits at +4
        explicit DynamicVertexBufferData(const void *engineBuffer)
        {
            // the members other translation units read by offset (Direct3d9Engine.h DataLayout), on every architecture
            SWG_PORTABLE_LAYOUT(offsetof(DynamicVertexBufferData, m_descriptor) == DataLayout::dynamicVertexDescriptor &&
                                offsetof(DynamicVertexBufferData, m_numberOfVertices) == DataLayout::dynamicVertexCount &&
                                offsetof(DynamicVertexBufferData, m_firstVertex) == DataLayout::dynamicVertexFirst &&
                                offsetof(DynamicVertexBufferData, m_declaration) == DataLayout::dynamicVertexDeclaration, "Direct3d9_DynamicVertexBufferData layout");
            const uint32_t *format = reinterpret_cast<const uint32_t *>(static_cast<const char *>(engineBuffer) + EngineObjectLayout::VertexBuffer::format);   // +4
            m_descriptor = vertexFormatDescriptor(format);
            m_numberOfVertices = 0;
            m_firstVertex = 0;
            m_declaration = vertexDeclarationFor(&format, 1);
        }
        ~DynamicVertexBufferData() override { m_declaration->Release(); }
        static void *operator new(size_t) { return s_dynamicVertexManager->allocate(false); }
        static void operator delete(void *p) { s_dynamicVertexManager->free(p); }

        int stride() const { return *static_cast<const int8_t *>(m_descriptor); }
        // the next lock starts at a vertex boundary of this format
        void alignOffset()
        {
            const int s = stride();
            s_dynamicVertexOffset = ((s_dynamicVertexOffset - 1 + s) / s) * s;
        }
        void *lock(int numberOfVertices, bool discard) override
        {
            alignOffset();
            const int s = stride();
            const int bytes = s * numberOfVertices;
            ++s_dynVbLocksFrame;
            ++s_dynVbLocksTotalA;
            ++s_dynVbLocksTotalB;
            int discardFlag = 0;
            DWORD flags = D3DLOCK_NOOVERWRITE;
            if (s_dynamicVertexDiscardNext || discard || s_dynamicVertexCapacityBytes < s_dynamicVertexOffset + bytes)
            {
                ++s_dynVbDiscardsFrame;
                ++s_dynVbDiscardsTotalA;
                ++s_dynVbDiscardsTotalB;
                s_dynamicVertexDiscardNext = false;
                discardFlag = 1;
                flags = D3DLOCK_DISCARD;
                s_dynamicVertexOffset = 0;
            }
            void *locked = nullptr;
            const HRESULT hr = s_dynamicVertexBuffer->Lock(static_cast<UINT>(s_dynamicVertexOffset), static_cast<UINT>(bytes), &locked, flags);
            if (FAILED(hr))
                svc.fatal("Could not lock dynamic %s %d=err %d=discard %d=offset %d=length %d/%d/%d=locks %d/%d/%d=discards", "VB",
                          (unsigned)hr & 0xffffu, discardFlag, s_dynamicVertexOffset, bytes, s_dynVbLocksFrame, s_dynVbLocksTotalA, s_dynVbLocksTotalB,
                          s_dynVbDiscardsFrame, s_dynVbDiscardsTotalA, s_dynVbDiscardsTotalB);
            if (IsBadWritePtr(locked, 1))
                locked = scratchBuffer(bytes);
            m_numberOfVertices = numberOfVertices;
            m_firstVertex = s_dynamicVertexOffset / s;
            return locked;
        }
        void unlock(int numberOfVertices) override
        {
            const HRESULT hr = s_dynamicVertexBuffer->Unlock();
            if (FAILED(hr)) fatalHr("Could not unlock vb %d", hr);
            m_numberOfVertices = numberOfVertices;
            s_dynamicVertexOffset += stride() * numberOfVertices;
        }
        void unlockAll() override { unlock(m_numberOfVertices); }
        const void *getDescriptor() const override { return m_descriptor; }
        int getMaximumVertices(bool discard) override
        {
            alignOffset();
            return (s_dynamicVertexCapacityBytes - (discard ? 0 : s_dynamicVertexOffset)) / stride();
        }
        IDirect3DVertexBuffer9 *getVertexBuffer() const override { return s_dynamicVertexBuffer; }
    private:
        const void *m_descriptor;                   // +4
        int m_numberOfVertices;                     // +8
        int m_firstVertex;                          // +0xc
        IDirect3DVertexDeclaration9 *m_declaration; // +0x10
    };
    SWG_ORIGINAL_LAYOUT(sizeof(DynamicVertexBufferData) == 0x14, "Direct3d9_DynamicVertexBufferData is 0x14 bytes (MemoryBlockManager element size)");

    void createDynamicVertexBuffer()
    {
        s_dynamicVertexDiscardNext = config.discardDynamicBuffersAtBeginning;
        const HRESULT hr = device->CreateVertexBuffer(static_cast<UINT>(s_dynamicVertexCapacityBytes), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &s_dynamicVertexBuffer, nullptr);
        if (FAILED(hr)) fatalHr("Could not create dynamic VB %d", hr);
        s_dynamicVertexOffset = 0;
        s_dynVbDiscardsTotalA = 0;
        s_dynVbLocksTotalA = 0;
    }
    void releaseDynamicVertexBuffer()
    {
        if (s_dynamicVertexBuffer)
        {
            s_dynamicVertexBuffer->Release();
            s_dynamicVertexBuffer = nullptr;
            s_dynVbDiscardsTotalA = 0;
            s_dynVbLocksTotalA = 0;
        }
    }
    // the buffer is 256KB..2MB depending on the video memory
    void installDynamicVertexBuffer()
    {
        s_dynamicVertexManager = createManager("Direct3d9_DynamicVertexBufferData", memoryBlockElementSize<DynamicVertexBufferData>(0x14));
        const int memory = videoMemoryMegabytes;
        if (memory < 17) s_dynamicVertexCapacityBytes = 0x40000;
        else if (memory < 33) s_dynamicVertexCapacityBytes = 0x80000;
        else s_dynamicVertexCapacityBytes = static_cast<int>(((memory > 64 ? 0u : 0xffffffffu) & 0xfff00000u) + 0x200000u);
        s_dynamicVertexOffset = 0;
        createDynamicVertexBuffer();
    }
    void removeDynamicVertexBuffer()
    {
        releaseDynamicVertexBuffer();
        destroyManager(s_dynamicVertexManager);
    }
    // per frame
    void beginFrameDynamicVertexBuffer()
    {
        s_dynamicVertexDiscardNext = config.discardDynamicBuffersAtBeginning;
        s_dynVbLocksFrame = 0;
        s_dynVbDiscardsFrame = 0;
    }
    // Gl_api slot 60
    DynamicVertexBufferGraphicsData *createDynamicVertexBufferData(const void *engineBuffer) { return new DynamicVertexBufferData(engineBuffer); }
}

// ----------------------------------------------------------------------------------------------- static index buffer
namespace Direct3d9
{
    class StaticIndexBufferData : public StaticIndexBufferGraphicsData      // Direct3d9_StaticIndexBufferData, 12 bytes
    {
    public:
        // param: the engine's StaticIndexBuffer (numberOfIndices at +8)
        explicit StaticIndexBufferData(const void *engineBuffer) : m_engineBuffer(engineBuffer), m_indexBuffer(nullptr)
        {
            // the members other translation units read by offset (Direct3d9Engine.h DataLayout), on every architecture
            SWG_PORTABLE_LAYOUT(offsetof(StaticIndexBufferData, m_indexBuffer) == DataLayout::staticIndexBuffer, "Direct3d9_StaticIndexBufferData layout");
            const int indices = *reinterpret_cast<const int *>(static_cast<const char *>(engineBuffer) + EngineObjectLayout::StaticIndexBuffer::numberOfIndices);   // +8
            const HRESULT hr = device->CreateIndexBuffer(static_cast<UINT>(indices * 2), 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &m_indexBuffer, nullptr);
            if (FAILED(hr)) fatalHr("Could not create IB %d", hr);
        }
        ~StaticIndexBufferData() override { m_indexBuffer->Release(); }
        static void *operator new(size_t) { return s_staticIndexManager->allocate(false); }
        static void operator delete(void *p) { s_staticIndexManager->free(p); }
        uint16_t *lock(bool readOnly) override
        {
            void *locked = nullptr;
            const int indices = *reinterpret_cast<const int *>(static_cast<const char *>(m_engineBuffer) + EngineObjectLayout::StaticIndexBuffer::numberOfIndices);   // +8
            const HRESULT hr = m_indexBuffer->Lock(0, static_cast<UINT>(indices * 2), &locked, readOnly ? D3DLOCK_READONLY : 0);
            if (FAILED(hr)) fatalHr("Could not lock static IB %d", hr);
            return static_cast<uint16_t *>(locked);
        }
        void unlock() override
        {
            const HRESULT hr = m_indexBuffer->Unlock();
            if (FAILED(hr)) fatalHr("Could not unlock IB %d", hr);
        }
    private:
        const void *m_engineBuffer;               // +4
        IDirect3DIndexBuffer9 *m_indexBuffer;     // +8
    };
    SWG_ORIGINAL_LAYOUT(sizeof(StaticIndexBufferData) == 12, "Direct3d9_StaticIndexBufferData is 12 bytes");

    void installStaticIndexBufferManager() { s_staticIndexManager = createManager("Direct3d9_StaticIndexBufferData", memoryBlockElementSize<StaticIndexBufferData>(12)); }
    void removeStaticIndexBufferManager() { destroyManager(s_staticIndexManager); }
    // Gl_api slot 64 (a 9Ex device has no D3DPOOL_MANAGED -- Direct3d9Ex.cpp)
    StaticIndexBufferGraphicsData *createStaticIndexBufferData(const void *engineBuffer)
    {
        if (Ex::active) return Ex::createStaticIndexBufferData(engineBuffer);
        return new StaticIndexBufferData(engineBuffer);
    }
}

// ---------------------------------------------------------------------------------------- static vertex buffer, vector
namespace Direct3d9
{
    class StaticVertexBufferData : public StaticVertexBufferGraphicsData      // Direct3d9_StaticVertexBufferData, 0x14 bytes
    {
    public:
        // param: the engine's StaticVertexBuffer (vertex format at +4, numberOfVertices at +0x18)
        explicit StaticVertexBufferData(const void *engineBuffer) : m_engineBuffer(engineBuffer)
        {
            // the members other translation units read by offset (Direct3d9Engine.h DataLayout), on every architecture
            SWG_PORTABLE_LAYOUT(offsetof(StaticVertexBufferData, m_descriptor) == DataLayout::staticVertexDescriptor &&
                                offsetof(StaticVertexBufferData, m_vertexBuffer) == DataLayout::staticVertexBuffer &&
                                offsetof(StaticVertexBufferData, m_declaration) == DataLayout::staticVertexDeclaration, "Direct3d9_StaticVertexBufferData layout");
            const uint32_t *format = reinterpret_cast<const uint32_t *>(static_cast<const char *>(engineBuffer) + EngineObjectLayout::VertexBuffer::format);   // +4
            m_descriptor = vertexFormatDescriptor(format);
            m_vertexBuffer = nullptr;
            m_declaration = vertexDeclarationFor(&format, 1);
            const int vertices = *reinterpret_cast<const int *>(static_cast<const char *>(engineBuffer) + EngineObjectLayout::StaticVertexBuffer::numberOfVertices);   // +0x18
            const HRESULT hr = device->CreateVertexBuffer(static_cast<UINT>(*static_cast<const int8_t *>(m_descriptor) * vertices), 0, 0, D3DPOOL_MANAGED, &m_vertexBuffer, nullptr);
            if (FAILED(hr)) fatalHr("could not create VB %d", hr);
        }
        ~StaticVertexBufferData() override
        {
            m_declaration->Release();
            m_vertexBuffer->Release();
        }
        static void *operator new(size_t) { return s_staticVertexManager->allocate(false); }
        static void operator delete(void *p) { s_staticVertexManager->free(p); }
        const void *getDescriptor() const override { return m_descriptor; }
        IDirect3DVertexBuffer9 *getVertexBuffer() const override { return m_vertexBuffer; }
        void *lock(bool readOnly) override
        {
            void *locked = nullptr;
            const HRESULT hr = m_vertexBuffer->Lock(0, 0, &locked, readOnly ? D3DLOCK_READONLY : 0);
            if (FAILED(hr)) fatalHr("Could not lock static vb %d", hr);
            return locked;
        }
        void unlock() override
        {
            const HRESULT hr = m_vertexBuffer->Unlock();
            if (FAILED(hr)) fatalHr("Could not unlock vb %d", hr);
        }
    private:
        const void *m_engineBuffer;                 // +4
        const void *m_descriptor;                   // +8
        IDirect3DVertexBuffer9 *m_vertexBuffer;     // +0xc
        IDirect3DVertexDeclaration9 *m_declaration; // +0x10
    };
    SWG_ORIGINAL_LAYOUT(sizeof(StaticVertexBufferData) == 0x14, "Direct3d9_StaticVertexBufferData is 0x14 bytes");

    class VertexBufferVectorData : public VertexBufferVectorGraphicsData       // Direct3d9_VertexBufferVectorData, 8 bytes
    {
    public:
        // param: the engine's VertexBufferVector; +0 -> vector<HardwareVertexBuffer *>, each element's format at +4
        explicit VertexBufferVectorData(const void *engineVector)
        {
            // the members other translation units read by offset (Direct3d9Engine.h DataLayout), on every architecture
            SWG_PORTABLE_LAYOUT(offsetof(VertexBufferVectorData, m_declaration) == DataLayout::vertexBufferVectorDeclaration, "Direct3d9_VertexBufferVectorData layout");
            const uintptr_t *header = *reinterpret_cast<const uintptr_t *const *>(engineVector);
            const uintptr_t *begin = reinterpret_cast<const uintptr_t *>(header[0]);
            const uintptr_t *end = reinterpret_cast<const uintptr_t *>(header[1]);
            const uint32_t *formats[3];
            int n = 0;
            for (const uintptr_t *it = begin; it != end; ++it)
                formats[n++] = reinterpret_cast<const uint32_t *>(*it + EngineObjectLayout::VertexBuffer::format);   // each element's format at +4
            m_declaration = vertexDeclarationFor(formats, n);
        }
        ~VertexBufferVectorData() override { m_declaration->Release(); }
    private:
        IDirect3DVertexDeclaration9 *m_declaration;   // +4
    };
    SWG_ORIGINAL_LAYOUT(sizeof(VertexBufferVectorData) == 8, "Direct3d9_VertexBufferVectorData is 8 bytes");

    void installStaticVertexBufferManager() { s_staticVertexManager = createManager("Direct3d9_StaticVertexBufferData", memoryBlockElementSize<StaticVertexBufferData>(0x14)); }
    void removeStaticVertexBufferManager() { destroyManager(s_staticVertexManager); }
    // Gl_api slots 59 / 61
    StaticVertexBufferGraphicsData *createStaticVertexBufferData(const void *engineBuffer)
    {
        if (Ex::active) return Ex::createStaticVertexBufferData(engineBuffer);     // a 9Ex device has no D3DPOOL_MANAGED (Direct3d9Ex.cpp)
        return new StaticVertexBufferData(engineBuffer);
    }
    VertexBufferVectorGraphicsData *createVertexBufferVectorData(const void *engineVector) { return new VertexBufferVectorData(engineVector); }
}
