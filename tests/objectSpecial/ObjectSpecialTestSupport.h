// ObjectSpecialTestSupport.h -- TEST-ONLY helpers of the objectSpecial unit tests: a fake plugin data object for dynamic vertex buffers (the
// primitives lock a buffer, write their vertices into it and unlock it; the fake keeps the bytes), a stand-in Shader, and a recording graphics layer.
#ifndef SWG_TESTS_OBJECTSPECIAL_TESTSUPPORT_H
#define SWG_TESTS_OBJECTSPECIAL_TESTSUPPORT_H

#include "GraphicsDiffSupport.h"

#include "Shader.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/SystemVertexBuffer.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace ostest
{
    // what a dynamic buffer held when it was destroyed (the shadow code uses buffers that live on the stack of the function under test)
    struct BufferSnapshot
    {
        int                  count;
        int                  locks;
        std::vector<uint8_t> bytes;
    };
    inline std::vector<BufferSnapshot> &vertexSnapshots() { static std::vector<BufferSnapshot> v; return v; }
    inline std::vector<BufferSnapshot> &indexSnapshots() { static std::vector<BufferSnapshot> v; return v; }

    // the plugin side of a DynamicVertexBuffer: lock() hands out host memory pre-filled with 0xCD (so bytes a primitive does not write compare equal), unlock() keeps the count
    class FakeDynamicVertexData : public DynamicVertexBufferGraphicsData
    {
    public:
        explicit FakeDynamicVertexData(const VertexBufferFormat &format)
        : m_descriptor(SystemVertexBuffer::lookupDescriptor(format)), m_lockCount(0), m_locks(0), m_unlocks(0) {}
        virtual ~FakeDynamicVertexData()
        {
            if (m_locks != 0)
            {
                BufferSnapshot snapshot;
                snapshot.count = m_lockCount;
                snapshot.locks = m_locks;
                const size_t used = static_cast<size_t>(m_lockCount) * static_cast<size_t>(m_descriptor.vertexSize);
                snapshot.bytes.assign(m_storage.begin(), m_storage.begin() + static_cast<long>((std::min)(used, m_storage.size())));
                vertexSnapshots().push_back(snapshot);
            }
        }

        virtual void *lock(int numberOfVertices, bool)
        {
            ++m_locks;
            m_lockCount = numberOfVertices;
            m_storage.assign(static_cast<size_t>(numberOfVertices) * static_cast<size_t>(m_descriptor.vertexSize) + 64, 0xCD);
            return m_storage.data();
        }
        virtual void unlockCount(int) { ++m_unlocks; }
        virtual void unlock() { ++m_unlocks; }
        virtual const VertexBufferDescriptor &getDescriptor() const { return m_descriptor; }
        virtual int getNumberOfLockableDynamicVertices(bool) { return 1 << 16; }
        virtual int getSortKey() { return 0x1234; }

        void reset() { m_storage.clear(); m_lockCount = 0; m_locks = 0; m_unlocks = 0; }
        int lockCount() const { return m_lockCount; }
        int locks() const { return m_locks; }
        int unlocks() const { return m_unlocks; }
        const std::vector<uint8_t> &storage() const { return m_storage; }
        const VertexBufferDescriptor &descriptor() const { return m_descriptor; }

    private:
        VertexBufferDescriptor m_descriptor;
        int m_lockCount;
        int m_locks;
        int m_unlocks;
        std::vector<uint8_t> m_storage;
    };

    inline std::map<const void *, FakeDynamicVertexData *> &vertexDataMap()
    {
        static std::map<const void *, FakeDynamicVertexData *> m;
        return m;
    }

    inline DynamicVertexBufferGraphicsData *__cdecl hookCreateDynamicVertexBufferData(const DynamicVertexBuffer &vertexBuffer)
    {
        FakeDynamicVertexData *const data = new FakeDynamicVertexData(vertexBuffer.getFormat());
        vertexDataMap()[&vertexBuffer] = data;
        return data;
    }

    // the plugin side of a DynamicIndexBuffer
    class FakeDynamicIndexData : public DynamicIndexBufferGraphicsData
    {
    public:
        FakeDynamicIndexData() : m_count(0), m_locks(0) {}
        virtual ~FakeDynamicIndexData()
        {
            if (m_locks != 0)
            {
                BufferSnapshot snapshot;
                snapshot.count = m_count;
                snapshot.locks = m_locks;
                const size_t used = static_cast<size_t>(m_count) * sizeof(Index);
                const uint8_t *const raw = reinterpret_cast<const uint8_t *>(m_storage.data());
                snapshot.bytes.assign(raw, raw + (std::min)(used, m_storage.size() * sizeof(Index)));
                indexSnapshots().push_back(snapshot);
            }
        }
        virtual Index *lock(int numberOfIndices)
        {
            ++m_locks;
            m_count = numberOfIndices;
            m_storage.assign(static_cast<size_t>(numberOfIndices) + 16, 0xCDCD);
            return m_storage.data();
        }
        virtual void unlock() {}

    private:
        int                m_count;
        int                m_locks;
        std::vector<Index> m_storage;
    };

    inline DynamicIndexBufferGraphicsData *__cdecl hookCreateDynamicIndexBufferData() { return new FakeDynamicIndexData; }

    inline FakeDynamicVertexData *dataFor(const void *vertexBuffer)
    {
        std::map<const void *, FakeDynamicVertexData *>::const_iterator i = vertexDataMap().find(vertexBuffer);
        return i == vertexDataMap().end() ? nullptr : i->second;
    }

    // a shader with no graphics behind it: counts alter calls and releases
    class CountingShaderTemplate;
    class CountingShader : public Shader
    {
    public:
        explicit CountingShader(const ShaderTemplate &t) : Shader(t), alterCalls(0), lastAlterTime(0.0f) {}
        virtual Shader *convertToModifiableShader() const { return const_cast<CountingShader *>(this); }
        virtual bool obeysCustomizationData() const { return false; }
        virtual float alter(float time) const { ++const_cast<CountingShader *>(this)->alterCalls; const_cast<CountingShader *>(this)->lastAlterTime = time; return 3.3e38f; }
        // a block of zeros stands in for the StaticShader: nothing in the shadow code reads more than the graphics data pointer (+0xc), which is null
        virtual const StaticShader &prepareToView() const { static const uint8_t zeros[0x100] = {0}; return *reinterpret_cast<const StaticShader *>(zeros); }
        virtual bool usesVertexShader() const { return false; }
        virtual const StaticShader *getStaticShader() const { return nullptr; }
        virtual StaticShader *getStaticShader() { return nullptr; }
        int   alterCalls;
        float lastAlterTime;
    };

    class CountingShaderTemplate : public ShaderTemplate
    {
    public:
        explicit CountingShaderTemplate(const CrcString &name) : ShaderTemplate(name) {}
        virtual bool isOpaqueSolid() const { return false; }
        virtual bool isCollidable() const { return false; }
        virtual bool castsShadows() const { return false; }
        virtual const Shader *fetchShader() const { Shader *s = new CountingShader(*this); s->fetch(); return s; }
        virtual Shader *fetchModifiableShader() const { Shader *s = new CountingShader(*this); s->fetch(); return s; }
    };
}

#endif
