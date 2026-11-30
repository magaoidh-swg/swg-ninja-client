// BlueprintTestSupport.h -- byte builders for 'BTRT' (.trt) images and the plugin-side doubles (vertex / index / texture graphics data) used by the
// blueprint texture renderer tests.  The layouts follow the files themselves (the eight shipped .trt files) and the loader
// of the original, not the code under test.
#ifndef SWG_TESTS_BLUEPRINT_SUPPORT_H
#define SWG_TESTS_BLUEPRINT_SUPPORT_H

#include "../customizableShader/CshdTestSupport.h"

#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/SystemVertexBuffer.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureFormatInfo.h"

#include <cstring>
#include <initializer_list>

namespace bptest
{
    using namespace shd;

    // ---- chunk / form builders --------------------------------------------------------------------------------------------------------------
    inline Bytes words(const char *tag, std::initializer_list<uint32_t> w)
    {
        IffWriter p;
        for (uint32_t v : w) p.put32(v);
        return chunk(tag, p);
    }
    inline uint32_t fbits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
    inline Bytes cat(std::initializer_list<Bytes> parts)
    {
        Bytes out;
        for (const Bytes &b : parts) out.insert(out.end(), b.begin(), b.end());
        return out;
    }
    inline Bytes formOf(const char *tag, const std::vector<Bytes> &kids) { return form(tag, kids); }

    // ---- render commands ----------------------------------------------------------------------------------------------------------------------
    inline Bytes cfbc(bool color, uint32_t colorValue, bool depth, float depthValue, bool stencil, uint32_t stencilValue)
    {
        return words("CFBC", { color ? 1u : 0u, colorValue, depth ? 1u : 0u, fbits(depthValue), stencil ? 1u : 0u, stencilValue });
    }
    inline Bytes rtfc(int vb) { return words("RTFC", { static_cast<uint32_t>(vb) }); }
    inline Bytes rtli(int vb, int ib, int minIndex, int vertices, int startIndex, int primitives)
    {
        return words("RTLI", { static_cast<uint32_t>(vb), static_cast<uint32_t>(ib), static_cast<uint32_t>(minIndex), static_cast<uint32_t>(vertices), static_cast<uint32_t>(startIndex), static_cast<uint32_t>(primitives) });
    }
    inline Bytes srsc(int shaderIndex, const std::vector<Bytes> &primitives)
    {
        std::vector<Bytes> kids;
        kids.push_back(words("INFO", { static_cast<uint32_t>(shaderIndex), static_cast<uint32_t>(primitives.size()) }));
        for (const Bytes &p : primitives) kids.push_back(p);
        return form("SRSC", kids);
    }

    // ---- conditions ----------------------------------------------------------------------------------------------------------------------------
    inline Bytes condTrue() { return chunk("TRUE", IffWriter()); }
    inline Bytes condFalse() { return chunk("FALS", IffWriter()); }
    inline Bytes condList(const char *tag, const std::vector<Bytes> &conditions)
    {
        std::vector<Bytes> kids;
        kids.push_back(words("INFO", { static_cast<uint32_t>(conditions.size()) }));
        for (const Bytes &c : conditions) kids.push_back(c);
        return form(tag, kids);
    }
    inline Bytes condOr(const std::vector<Bytes> &c) { return condList("OR  ", c); }
    inline Bytes condAnd(const std::vector<Bytes> &c) { return condList("AND ", c); }

    // ---- prepare operations --------------------------------------------------------------------------------------------------------------------
    inline Bytes opNop() { return chunk("NOP ", IffWriter()); }
    inline Bytes opSstc(int shader, uint32_t tag, int textureIndex) { return words("SSTC", { static_cast<uint32_t>(shader), tag, static_cast<uint32_t>(textureIndex) }); }
    inline Bytes opSst1(int shader, uint32_t tag, int base, const char *variable, int count)
    {
        IffWriter w;
        w.put32(static_cast<uint32_t>(shader)).put32(tag).put32(static_cast<uint32_t>(base)).putString(variable).put32(static_cast<uint32_t>(count));
        return chunk("SST1", w);
    }
    inline Bytes opSst2(int shader, uint32_t tag, int base, const char *variable0, int count0, const char *variable1, int count1)
    {
        IffWriter w;
        w.put32(static_cast<uint32_t>(shader)).put32(tag).put32(static_cast<uint32_t>(base)).putString(variable0).put32(static_cast<uint32_t>(count0))
            .putString(variable1).put32(static_cast<uint32_t>(count1));
        return chunk("SST2", w);
    }
    inline Bytes opStf(int shader, uint32_t tag, const char *variable)
    {
        IffWriter w;
        w.put32(static_cast<uint32_t>(shader)).put32(tag).putString(variable);
        return chunk("STF ", w);
    }
    inline Bytes opStfa(int shader, uint32_t tag, int r, int g, int b, const char *variable)
    {
        IffWriter w;
        w.put32(static_cast<uint32_t>(shader)).put32(tag).put8(static_cast<uint32_t>(r)).put8(static_cast<uint32_t>(g)).put8(static_cast<uint32_t>(b)).putString(variable);
        return chunk("STFA", w);
    }
    inline Bytes opStfp(int shader, uint32_t tag, const char *palette, const char *variable, bool isPrivate)
    {
        IffWriter w;
        w.put8(static_cast<uint32_t>(shader)).put8(static_cast<uint32_t>(shader) >> 8).put32(tag).putString(palette).putString(variable).put8(isPrivate ? 1 : 0);
        return chunk("STFP", w);
    }
    // FORM PCMD { [FORM COND { condition }] [FORM TOPS { INFO n, ops }] [FORM FOPS { INFO n, ops }] }
    inline Bytes pcmd(const Bytes *condition, const std::vector<Bytes> *trueOps, const std::vector<Bytes> *falseOps)
    {
        std::vector<Bytes> kids;
        if (condition) kids.push_back(form("COND", { *condition }));
        if (trueOps)
        {
            std::vector<Bytes> k;
            k.push_back(words("INFO", { static_cast<uint32_t>(trueOps->size()) }));
            for (const Bytes &o : *trueOps) k.push_back(o);
            kids.push_back(form("TOPS", k));
        }
        if (falseOps)
        {
            std::vector<Bytes> k;
            k.push_back(words("INFO", { static_cast<uint32_t>(falseOps->size()) }));
            for (const Bytes &o : *falseOps) k.push_back(o);
            kids.push_back(form("FOPS", k));
        }
        return form("PCMD", kids);
    }

    // ---- buffers ---------------------------------------------------------------------------------------------------------------------------------
    // FORM VTXA { FORM 0003 { INFO format, count; DATA } } with the format of the shipped files (0x1101: position + one 2D texture coordinate set, 20 bytes per vertex)
    inline Bytes vtxa(int vertexCount, uint32_t seed)
    {
        IffWriter info;
        info.put32(0x1101).put32(static_cast<uint32_t>(vertexCount));
        IffWriter data;
        uint32_t s = seed;
        for (int v = 0; v < vertexCount; ++v)
        {
            for (int c = 0; c < 5; ++c)
            {
                s = s * 1664525u + 1013904223u;
                data.putFloat(static_cast<float>(s >> 16) / 65536.0f);
            }
        }
        return form("VTXA", { form("0003", { chunk("INFO", info), chunk("DATA", data) }) });
    }
    inline Bytes idat(const std::vector<uint16_t> &indices)
    {
        IffWriter w;
        w.put32(static_cast<uint32_t>(indices.size()));
        for (uint16_t i : indices) w.put8(i).put8(i >> 8);
        return chunk("IDAT", w);
    }

    // ---- the whole image ---------------------------------------------------------------------------------------------------------------------------
    struct TrtSpec
    {
        int width = 128, height = 256;
        std::vector<uint32_t> formats = { 3, 5, 6 };
        std::vector<std::string> shaders;
        std::vector<std::string> textures;
        std::vector<Bytes> vertexBuffers;
        std::vector<std::vector<uint16_t>> indexBuffers;
        float cameraLength = 1.0f;
        Bytes camera;                           // replaces the PCAM chunk inside FORM CAM when not empty
        std::vector<Bytes> renderCommands;
        std::vector<Bytes> prepareCommands;
        const char *version = "0001";
    };

    inline Bytes trtImage(const TrtSpec &t)
    {
        std::vector<Bytes> kids;
        kids.push_back(words("INFO", { 1 }));
        {
            IffWriter d;
            d.put32(static_cast<uint32_t>(t.width)).put32(static_cast<uint32_t>(t.height)).put32(static_cast<uint32_t>(t.formats.size()));
            for (uint32_t f : t.formats) d.put32(f);
            kids.push_back(chunk("DEST", d));
        }
        {
            std::vector<Bytes> k;
            k.push_back(words("INFO", { static_cast<uint32_t>(t.shaders.size()) }));
            for (const std::string &s : t.shaders) k.push_back(nameChunk(s.c_str()));
            kids.push_back(form("SHTM", k));
        }
        {
            IffWriter w;
            w.put32(static_cast<uint32_t>(t.textures.size()));
            for (const std::string &s : t.textures) w.putString(s.c_str());
            kids.push_back(form("TXTS", { chunk("INFO", w) }));
        }
        {
            std::vector<Bytes> k;
            k.push_back(words("INFO", { static_cast<uint32_t>(t.vertexBuffers.size()) }));
            for (const Bytes &b : t.vertexBuffers) k.push_back(b);
            kids.push_back(form("VBS ", k));
        }
        {
            std::vector<Bytes> k;
            k.push_back(words("INFO", { static_cast<uint32_t>(t.indexBuffers.size()) }));
            for (const std::vector<uint16_t> &b : t.indexBuffers) k.push_back(idat(b));
            kids.push_back(form("IBS ", k));
        }
        kids.push_back(form("CAM ", { t.camera.empty() ? words("PCAM", { fbits(t.cameraLength) }) : t.camera }));
        {
            std::vector<Bytes> k;
            k.push_back(words("INFO", { static_cast<uint32_t>(t.renderCommands.size()) }));
            for (const Bytes &b : t.renderCommands) k.push_back(b);
            kids.push_back(form("RCMS", k));
        }
        {
            std::vector<Bytes> k;
            k.push_back(words("INFO", { static_cast<uint32_t>(t.prepareCommands.size()) }));
            for (const Bytes &b : t.prepareCommands) k.push_back(b);
            kids.push_back(form("PCMS", k));
        }
        return form("BTRT", { form(t.version, kids) });
    }

    // ---- plugin side doubles (the data objects Graphics::create*Data hands to the engine) --------------------------------------------------------------
    struct FakeCounters
    {
        int vertexBuffers = 0, vertexBuffersDestroyed = 0, indexBuffers = 0, indexBuffersDestroyed = 0, textures = 0, texturesDestroyed = 0;
    };
    inline FakeCounters &fakes() { static FakeCounters c; return c; }

    class FakeStaticVertexBufferData : public StaticVertexBufferGraphicsData
    {
    public:
        FakeStaticVertexBufferData(uint32_t formatFlags, int count)
        {
            VertexBufferFormat f;
            f.setFlags(formatFlags);
            descriptor = SystemVertexBuffer::lookupDescriptor(f);
            storage.assign(static_cast<size_t>(count) * static_cast<size_t>(descriptor.vertexSize) + 32, 0xcd);
        }
        ~FakeStaticVertexBufferData() { ++fakes().vertexBuffersDestroyed; }
        virtual const VertexBufferDescriptor &getDescriptor() const { return descriptor; }
        virtual int getSortKey() { return 9; }
        virtual void *lock(bool) { return storage.data() + 16; }
        virtual void unlock() {}
        VertexBufferDescriptor descriptor;
        std::vector<uint8_t> storage;
    };
    inline StaticVertexBufferGraphicsData *__cdecl hookCreateStaticVertexBufferData(const StaticVertexBuffer &vb)
    {
        uint32_t flags;
        int count;
        std::memcpy(&flags, reinterpret_cast<const uint8_t *>(&vb) + 4, 4);
        std::memcpy(&count, reinterpret_cast<const uint8_t *>(&vb) + 0x18, 4);
        ++fakes().vertexBuffers;
        return new FakeStaticVertexBufferData(flags, count);
    }

    class FakeStaticIndexBufferData : public StaticIndexBufferGraphicsData
    {
    public:
        explicit FakeStaticIndexBufferData(int count) : buffer(static_cast<size_t>(count), static_cast<Index>(0xcdcd)) {}
        ~FakeStaticIndexBufferData() { ++fakes().indexBuffersDestroyed; }
        virtual Index *lock(bool) { return buffer.data(); }
        virtual void unlock() {}
        std::vector<Index> buffer;
    };
    inline StaticIndexBufferGraphicsData *__cdecl hookCreateStaticIndexBufferData(const StaticIndexBuffer &ib)
    {
        int count;
        std::memcpy(&count, reinterpret_cast<const uint8_t *>(&ib) + 8, 4);
        ++fakes().indexBuffers;
        return new FakeStaticIndexBufferData(count);
    }

    class FakeTextureData : public TextureGraphicsData
    {
    public:
        explicit FakeTextureData(TextureFormat f) : native(f) {}
        ~FakeTextureData() { ++fakes().texturesDestroyed; }
        virtual TextureFormat getNativeFormat() const { return native; }
        virtual void lock(LockData &ld)
        {
            buffer.assign(static_cast<size_t>(ld.getWidth()) * static_cast<size_t>(ld.getHeight()) * 4u, 0);
            ld.setPitch(ld.getWidth() * 4);
            ld.setPixelData(buffer.data());
        }
        virtual void unlock(LockData &) {}
        TextureFormat native;
        std::vector<uint8_t> buffer;
    };
    inline TextureGraphicsData *__cdecl hookCreateTextureData(const Texture &, const TextureFormat *formats, int count)
    {
        ++fakes().textures;
        return new FakeTextureData(count > 0 ? formats[0] : TF_ARGB_8888);
    }
}

#endif
