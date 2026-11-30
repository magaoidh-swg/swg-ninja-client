// W2902Support.h -- TEST-ONLY helpers of the ship debris tests: a shader / shader template pair without assets (the splits only fetch the template's shader
// again and keep it), meshes built from random numbers in several vertex formats, and their buffers on the recording graphics plugin of
// tests/common/StubGraphicsApi.h.
#ifndef SWG_TESTS_W29_02_W2902SUPPORT_H
#define SWG_TESTS_W29_02_W2902SUPPORT_H

#include "CrcStrings.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Shader.h"
#include "StubGraphicsApi.h"
#include "Transform.h"
#include "Vector.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/StaticVertexBuffer.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace w2902
{
    // the foundation the buffers and objects need (block managers, per thread data, the object module) and the recording graphics plugin
    inline void installEnvironment()
    {
        FoundationDebug::setThrowOnFatal(true);
        PerThreadData::install();
        Transform::install();
        MemoryBlockManager::install(false);
        PersistentCrcString::install();
        ObjectExternals::resetHooks();
        Object::install(false);
        StubGraphicsApi::install();
    }

    struct Rng
    {
        uint64_t s;
        explicit Rng(uint64_t seed) : s(seed * 6364136223846793005ull + 1442695040888963407ull) {}
        uint32_t next() { s = s * 6364136223846793005ull + 1442695040888963407ull; return static_cast<uint32_t>(s >> 33); }
        float unit() { return static_cast<float>(next() & 0xffffff) / 16777216.0f; }
        float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
        int below(int n) { return static_cast<int>(next() % static_cast<uint32_t>(n)); }
    };

    class TestShader;

    // ShaderTemplate slot 8 (fetchShader) is what MeshSplitter::PrimitiveData::set calls
    class TestShaderTemplate : public ShaderTemplate
    {
    public:
        TestShaderTemplate();
        virtual ~TestShaderTemplate();
        virtual bool isOpaqueSolid() const { return true; }
        virtual bool isCollidable() const { return true; }
        virtual bool castsShadows() const { return false; }
        virtual const Shader *fetchShader() const;
        virtual Shader *fetchModifiableShader() const { return 0; }
        TestShader &shader() const { return *m_shader; }
    private:
        TestShader *m_shader;
    };

    class TestShader : public Shader
    {
    public:
        explicit TestShader(const ShaderTemplate &shaderTemplate) : Shader(shaderTemplate) {}
        virtual ~TestShader() {}
        virtual Shader *convertToModifiableShader() const { return 0; }
        virtual bool obeysCustomizationData() const { return false; }
        virtual const StaticShader &prepareToView() const { return *static_cast<const StaticShader *>(0); }
        virtual bool usesVertexShader() const { return false; }
        virtual const StaticShader *getStaticShader() const { return 0; }
        virtual StaticShader *getStaticShader() { return 0; }
    };

    inline TestShaderTemplate::TestShaderTemplate() : ShaderTemplate(PersistentCrcString("shader/w29_02_test.sht", true)), m_shader(new TestShader(*this))
    {
        m_shader->fetch();
    }
    inline TestShaderTemplate::~TestShaderTemplate() {}
    inline const Shader *TestShaderTemplate::fetchShader() const
    {
        m_shader->fetch();
        return m_shader;
    }

    // the vertex formats of the ship meshes (position, normal, one to three texture coordinate sets, sometimes the colours)
    inline uint32_t formatFlags(int which)
    {
        switch (which % 4)
        {
        case 0: return VertexBufferFormat::F_position | VertexBufferFormat::F_normal | VertexBufferFormat::F_textureCoordinateCount1 | VertexBufferFormat::F_textureCoordinateSet0_2d;
        case 1: return VertexBufferFormat::F_position | VertexBufferFormat::F_normal | VertexBufferFormat::F_color0 | VertexBufferFormat::F_textureCoordinateCount2 |
                       VertexBufferFormat::F_textureCoordinateSet0_2d | VertexBufferFormat::F_textureCoordinateSet1_3d;
        case 2: return VertexBufferFormat::F_position | VertexBufferFormat::F_normal | VertexBufferFormat::F_color0 | VertexBufferFormat::F_color1 |
                       VertexBufferFormat::F_textureCoordinateCount3 | VertexBufferFormat::F_textureCoordinateSet0_2d | VertexBufferFormat::F_textureCoordinateSet1_2d |
                       VertexBufferFormat::F_textureCoordinateSet2_4d;
        default: return VertexBufferFormat::F_position | VertexBufferFormat::F_normal | VertexBufferFormat::F_textureCoordinateCount0;
        }
    }

    // a vertex buffer of `count` vertices from random numbers; `planeNormal` / `planeD` put some vertices exactly on (or very near) the plane
    inline StaticVertexBuffer *makeVertexBuffer(Rng &rng, uint32_t flags, int count, const Vector &planeNormal, float planeD, float size)
    {
        VertexBufferFormat format;
        format.setFlags(flags);
        StaticVertexBuffer *const vb = new StaticVertexBuffer(format, count);
        vb->lock();
        uint8_t *data = static_cast<uint8_t *>(vb->begin().getDataPointer());
        const VertexBufferDescriptor &d = vb->getVertexDescriptor();
        for (int i = 0; i < count; ++i, data += d.vertexSize)
        {
            Vector p(rng.range(-size, size), rng.range(-size, size), rng.range(-size, size));
            const int mode = rng.below(10);
            if (mode == 0)
            {
                // onto the plane (distance -(n.p + d) along the normal)
                const float t = -(planeNormal.x * p.x + planeNormal.y * p.y + planeNormal.z * p.z + planeD);
                p = Vector(p.x + planeNormal.x * t, p.y + planeNormal.y * t, p.z + planeNormal.z * t);
            }
            else if (mode == 1)
                p = Vector(std::floor(p.x), std::floor(p.y), std::floor(p.z));
            std::memcpy(data + d.offsetPosition, &p, 12);
            Vector n(rng.range(-1.0f, 1.0f), rng.range(-1.0f, 1.0f), rng.range(-1.0f, 1.0f));
            if (!n.normalize())
                n = Vector::unitY;
            std::memcpy(data + d.offsetNormal, &n, 12);
            if (format.hasColor0())
            {
                const uint32_t c = rng.next();
                std::memcpy(data + d.offsetColor0, &c, 4);
            }
            if (format.hasColor1())
            {
                const uint32_t c = rng.next();
                std::memcpy(data + d.offsetColor1, &c, 4);
            }
            for (int set = 0; set < format.getNumberOfTextureCoordinateSets(); ++set)
                for (int k = 0; k < format.getTextureCoordinateSetDimension(set); ++k)
                {
                    const float v = rng.range(-2.0f, 2.0f);
                    std::memcpy(data + d.offsetTextureCoordinateSet[set] + 4 * k, &v, 4);
                }
        }
        vb->unlock();
        return vb;
    }

    inline StaticIndexBuffer *makeIndexBuffer(Rng &rng, int vertexCount, int triangleCount)
    {
        StaticIndexBuffer *const ib = new StaticIndexBuffer(triangleCount * 3);
        ib->lock();
        Index *p = ib->begin();
        for (int i = 0; i < triangleCount * 3; ++i)
            p[i] = static_cast<Index>(rng.below(vertexCount));
        ib->unlock();
        return ib;
    }

    // the bytes / indices a buffer holds (the stub plugin's storage)
    inline std::vector<uint8_t> vertexBytes(const StaticVertexBuffer &vb)
    {
        std::vector<uint8_t> bytes;
        int count = 0;
        StubGraphicsApi::vertexBufferBytes(&vb, bytes, count);
        bytes.resize(static_cast<size_t>(vb.getNumberOfVertices()) * static_cast<size_t>(vb.getVertexDescriptor().vertexSize));
        return bytes;
    }
    inline std::vector<Index> indices(const StaticIndexBuffer &ib)
    {
        std::map<const void *, StubGraphicsApi::IndexData *>::const_iterator it = StubGraphicsApi::indexBuffers().find(&ib);
        std::vector<Index> result;
        if (it != StubGraphicsApi::indexBuffers().end())
            result.assign(it->second->buffer.begin(), it->second->buffer.begin() + ib.getNumberOfIndices());
        return result;
    }
}

#endif
