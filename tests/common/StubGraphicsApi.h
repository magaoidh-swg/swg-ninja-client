// StubGraphicsApi.h -- TEST-ONLY: a recording graphics plugin whose vertex / index buffers keep their bytes, for tests that run code which creates
// DynamicVertexBuffer / StaticVertexBuffer / StaticIndexBuffer objects (the sky appearances, the particle emitters' LocalShaderPrimitive).
//
// The table is tests/clientGraphics/GraphicsDiffSupport.h's RecordingApi (every slot logs its arguments and returns a configurable value) with the buffer
// factories replaced.  install() hands it to the Graphics class and installs the buffer classes' block managers.
#ifndef SWG_TESTS_COMMON_STUBGRAPHICSAPI_H
#define SWG_TESTS_COMMON_STUBGRAPHICSAPI_H

#include "GraphicsDiffSupport.h"

#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/SystemVertexBuffer.h"

#include <cstring>
#include <map>
#include <vector>

namespace StubGraphicsApi
{
    class StaticVertexData : public StaticVertexBufferGraphicsData
    {
    public:
        StaticVertexData(uint32_t formatFlags, int count) : vertices(count)
        {
            VertexBufferFormat f;
            f.setFlags(formatFlags);
            descriptor = SystemVertexBuffer::lookupDescriptor(f);
            storage.assign(static_cast<size_t>(count) * static_cast<size_t>(descriptor.vertexSize) + 8, 0xcd);
        }
        virtual const VertexBufferDescriptor &getDescriptor() const { return descriptor; }
        virtual int getSortKey() { return 9; }
        virtual void *lock(bool) { return storage.data(); }
        virtual void unlock() {}
        VertexBufferDescriptor descriptor;
        std::vector<uint8_t> storage;
        int vertices;
    };

    class DynamicVertexData : public DynamicVertexBufferGraphicsData
    {
    public:
        explicit DynamicVertexData(uint32_t formatFlags)
        {
            VertexBufferFormat f;
            f.setFlags(formatFlags);
            descriptor = SystemVertexBuffer::lookupDescriptor(f);
        }
        virtual void *lock(int numberOfVertices, bool)
        {
            lockedVertices = numberOfVertices;
            usedBytes = static_cast<size_t>(numberOfVertices) * static_cast<size_t>(descriptor.vertexSize);
            storage.assign(usedBytes + 4096, 0xcd);                         // (a margin that the test can check for stray writes)
            return storage.data();
        }
        virtual void unlockCount(int) {}
        virtual void unlock() {}
        virtual const VertexBufferDescriptor &getDescriptor() const { return descriptor; }
        virtual int getNumberOfLockableDynamicVertices(bool) { return 1 << 20; }
        virtual int getSortKey() { return 7; }
        bool marginIntact() const
        {
            for (size_t i = usedBytes; i < storage.size(); ++i)
                if (storage[i] != 0xcd)
                    return false;
            return true;
        }
        VertexBufferDescriptor descriptor;
        std::vector<uint8_t> storage;
        int lockedVertices = 0;
        size_t usedBytes = 0;
    };

    class IndexData : public StaticIndexBufferGraphicsData
    {
    public:
        explicit IndexData(int count) : buffer(static_cast<size_t>(count) + 1, static_cast<Index>(0xcdcd)), indices(count) {}
        virtual Index *lock(bool) { return buffer.data(); }
        virtual void unlock() {}
        std::vector<Index> buffer;
        int indices;
    };

    inline std::map<const void *, StaticVertexData *> &staticBuffers() { static std::map<const void *, StaticVertexData *> m; return m; }
    inline std::map<const void *, DynamicVertexData *> &dynamicBuffers() { static std::map<const void *, DynamicVertexData *> m; return m; }
    inline std::map<const void *, IndexData *> &indexBuffers() { static std::map<const void *, IndexData *> m; return m; }

    inline StaticVertexBufferGraphicsData *__cdecl createStatic(const StaticVertexBuffer &vb)
    {
        uint32_t flags;
        int count;
        std::memcpy(&flags, reinterpret_cast<const uint8_t *>(&vb) + 4, 4);
        std::memcpy(&count, reinterpret_cast<const uint8_t *>(&vb) + 0x18, 4);
        StaticVertexData *const d = new StaticVertexData(flags, count);
        staticBuffers()[&vb] = d;
        return d;
    }
    inline DynamicVertexBufferGraphicsData *__cdecl createDynamic(const DynamicVertexBuffer &vb)
    {
        uint32_t flags;
        std::memcpy(&flags, reinterpret_cast<const uint8_t *>(&vb) + 4, 4);
        DynamicVertexData *const d = new DynamicVertexData(flags);
        dynamicBuffers()[&vb] = d;
        return d;
    }
    inline StaticIndexBufferGraphicsData *__cdecl createIndex(const StaticIndexBuffer &ib)
    {
        int count;
        std::memcpy(&count, reinterpret_cast<const uint8_t *>(&ib) + 8, 4);
        IndexData *const d = new IndexData(count);
        indexBuffers()[&ib] = d;
        return d;
    }

    inline Gl_api &api() { static Gl_api a; return a; }

    // creates the table, hands it to Graphics and installs the buffer classes
    inline Gl_api *install()
    {
        api() = RecordingApi::make();
        api().createStaticVertexBufferData = &createStatic;
        api().createDynamicVertexBufferData = &createDynamic;
        api().createStaticIndexBufferData = &createIndex;
        Graphics::installApi(&api());
        SystemVertexBuffer::install();
        StaticVertexBuffer::install();
        DynamicVertexBuffer::install();
        return &api();
    }

    // the bytes a vertex buffer (static or dynamic) holds, by the address handed to setVertexBuffer (slot 62); false for an unknown buffer
    inline bool vertexBufferBytes(const void *buffer, std::vector<uint8_t> &bytes, int &count)
    {
        std::map<const void *, StaticVertexData *>::const_iterator s = staticBuffers().find(buffer);
        if (s != staticBuffers().end())
        {
            bytes.assign(s->second->storage.begin(), s->second->storage.end() - 8);
            count = s->second->vertices;
            return true;
        }
        std::map<const void *, DynamicVertexData *>::const_iterator d = dynamicBuffers().find(buffer);
        if (d != dynamicBuffers().end())
        {
            bytes.assign(d->second->storage.begin(), d->second->storage.begin() + static_cast<std::ptrdiff_t>(d->second->usedBytes));
            count = d->second->lockedVertices;
            return true;
        }
        return false;
    }
}

#endif
