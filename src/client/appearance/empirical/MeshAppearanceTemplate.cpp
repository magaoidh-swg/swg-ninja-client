// MeshAppearanceTemplate.cpp -- see MeshAppearanceTemplate.h.
#include "MeshAppearanceTemplate.h"
#include <algorithm>
#include <cstring>

namespace swg_empirical {

using namespace ApprIff;

namespace
{
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_DATA = TAG(D, A, T, A);
    const Tag TAG_INDX = TAG(I, N, D, X);
    const Tag TAG_SIDX = TAG(S, I, D, X);
}

int VertexBufferFormat::vertexSize() const
{
    int s = 0;
    if (hasPosition()) s += 12;
    if (isTransformed()) s += 4;
    if (hasNormal()) s += 12;
    if (hasPointSize()) s += 4;
    if (hasColor0()) s += 4;
    if (hasColor1()) s += 4;
    for (int i = 0; i < numberOfTextureCoordinateSets(); ++i) s += 4 * textureCoordinateSetDimension(i);
    return s;
}

std::string VertexBufferFormat::describe() const
{
    std::string r;
    if (hasPosition()) r += "position|";
    if (isTransformed()) r += "transformed|";
    if (hasNormal()) r += "normal|";
    if (hasPointSize()) r += "pointSize|";
    if (hasColor0()) r += "color0|";
    if (hasColor1()) r += "color1|";
    for (int i = 0; i < numberOfTextureCoordinateSets(); ++i) r += std::to_string(textureCoordinateSetDimension(i)) + "|";
    return r;
}

Vector VertexBuffer::position(int i) const
{
    Vector v;
    if (offsetPosition >= 0) std::memcpy(&v, &data[(size_t)i * vertexSize + offsetPosition], 12);
    return v;
}
Vector VertexBuffer::normal(int i) const
{
    Vector v;
    if (offsetNormal >= 0) std::memcpy(&v, &data[(size_t)i * vertexSize + offsetNormal], 12);
    return v;
}
uint32_t VertexBuffer::color0(int i) const
{
    uint32_t c = 0;
    if (offsetColor0 >= 0) std::memcpy(&c, &data[(size_t)i * vertexSize + offsetColor0], 4);
    return c;
}
float VertexBuffer::textureCoordinate(int i, int set, int component) const
{
    float f = 0;
    if (set >= 0 && set < 8 && offsetTextureCoordinate[set] >= 0) std::memcpy(&f, &data[(size_t)i * vertexSize + offsetTextureCoordinate[set] + 4 * component], 4);
    return f;
}

VertexBuffer VertexBuffer::load(Iff &iff)
{
    VertexBuffer vb;
    enterForm(iff, TAG(V, T, X, A));
    vb.version = enterVersionForm(iff);
    if (vb.version != 2 && vb.version != 3) throw AppearanceError("VTXA version " + std::to_string(vb.version));
    enterChunk(iff, TAG_INFO);
    vb.format.flags = iff.read_uint32();
    vb.numberOfVertices = iff.read_int32();
    exitChunk(iff);
    if (vb.numberOfVertices <= 0) throw AppearanceError("empty vertex buffer");
    if (vb.version == 2 && vb.format.hasPointSize()) throw AppearanceError("VTXA 0002 with pointSize");
    if (vb.format.numberOfTextureCoordinateSets() > 8) throw AppearanceError("more than 8 texture coordinate sets");
    if (vb.format.flags & ~0x00FFFF3Fu) throw AppearanceError("unknown vertex format flag bits");
    vb.vertexSize = vb.format.vertexSize();
    int offset = 0;
    if (vb.format.hasPosition())
    {
        vb.offsetPosition = offset;
        offset += 12;
    }
    if (vb.format.isTransformed())
    {
        vb.offsetOoz = offset;
        offset += 4;
    }
    if (vb.format.hasNormal())
    {
        vb.offsetNormal = offset;
        offset += 12;
    }
    if (vb.format.hasPointSize())
    {
        vb.offsetPointSize = offset;
        offset += 4;
    }
    if (vb.format.hasColor0())
    {
        vb.offsetColor0 = offset;
        offset += 4;
    }
    if (vb.format.hasColor1())
    {
        vb.offsetColor1 = offset;
        offset += 4;
    }
    for (int i = 0; i < vb.format.numberOfTextureCoordinateSets(); ++i)
    {
        vb.offsetTextureCoordinate[i] = offset;
        offset += 4 * vb.format.textureCoordinateSetDimension(i);
    }
    enterChunk(iff, TAG_DATA);
    if (iff.getChunkLengthLeft() != (size_t)vb.vertexSize * (size_t)vb.numberOfVertices)
        throw AppearanceError("VTXA DATA size " + std::to_string(iff.getChunkLengthLeft()) + " != " + std::to_string(vb.vertexSize) + " x " + std::to_string(vb.numberOfVertices));
    vb.data.resize(iff.getChunkLengthLeft());
    iff.read_bytes(vb.data.data(), vb.data.size());
    exitChunk(iff);
    exitForm(iff);
    exitForm(iff);
    return vb;
}

const char *LocalShaderPrimitiveTemplate::primitiveTypeName(int t)
{
    static const char *n[] = {"pointList", "lineList", "lineStrip", "triangleList", "triangleStrip", "triangleFan",
                              "indexedPointList", "indexedLineList", "indexedLineStrip", "indexedTriangleList", "indexedTriangleStrip", "indexedTriangleFan"};
    return (t >= 0 && t < 12) ? n[t] : "?";
}

namespace
{
    // index list: int32 count, then count x (int32 | uint16)
    std::vector<uint32_t> readIndexList(Iff &iff, bool wide)
    {
        int32_t n = iff.read_int32();
        if (n < 0) throw AppearanceError("negative index count");
        if (iff.getChunkLengthLeft() < (size_t)n * (wide ? 4 : 2)) throw AppearanceError("index list overruns chunk");
        std::vector<uint32_t> v((size_t)n);
        for (int32_t i = 0; i < n; ++i) v[(size_t)i] = wide ? iff.read_uint32() : iff.read_uint16();
        return v;
    }

    void checkIndices(const std::vector<uint32_t> &idx, int nv)
    {
        for (uint32_t i : idx) if (i >= (uint32_t)nv) throw AppearanceError("index " + std::to_string(i) + " out of range (" + std::to_string(nv) + " vertices)");
    }

    LocalShaderPrimitiveTemplate loadPrimitive(Iff &iff, bool oldForm)
    {
        LocalShaderPrimitiveTemplate p;
        if (iff.atEndOfForm() || !iff.isCurrentForm()) throw AppearanceError("expected a primitive FORM");
        if (oldForm)
        {
            iff.enterForm();                                  // untagged wrapper (SPS 0000)
            p.formVersion = -1;
            enterChunk(iff, TAG_INFO);
            p.primitiveType = iff.read_int32();
            exitChunk(iff);
            p.vertexBuffer = VertexBuffer::load(iff);
            if (p.primitiveType >= LocalShaderPrimitiveTemplate::PT_indexedPointList && p.primitiveType <= LocalShaderPrimitiveTemplate::PT_indexedTriangleFan)
            {
                p.hasIndices = true;
                enterChunk(iff, TAG_INDX);
                if (iff.getChunkLengthLeft() % 4) throw AppearanceError("old INDX size");
                size_t n = iff.getChunkLengthLeft() / 4;
                p.indices.resize(n);
                for (size_t i = 0; i < n; ++i) p.indices[i] = iff.read_uint32();
                exitChunk(iff);
            }
            exitForm(iff);
        }
        else
        {
            p.formVersion = versionOf(iff.getCurrentName());
            if (p.formVersion != 0 && p.formVersion != 1) throw AppearanceError("primitive form version " + std::to_string(p.formVersion));
            iff.enterForm();
            const bool wide = (p.formVersion == 0);
            enterChunk(iff, TAG_INFO);
            p.primitiveType = iff.read_int32();
            bool hasIdx = iff.read_uint8() != 0;
            bool hasSorted = iff.read_uint8() != 0;
            exitChunk(iff);
            p.vertexBuffer = VertexBuffer::load(iff);
            if (hasIdx)
            {
                p.hasIndices = true;
                enterChunk(iff, TAG_INDX);
                p.indices = readIndexList(iff, wide);
                exitChunk(iff);
            }
            if (hasSorted)
            {
                enterChunk(iff, TAG_SIDX);
                int32_t n = iff.read_int32();
                for (int32_t i = 0; i < n; ++i)
                {
                    LocalShaderPrimitiveTemplate::SortedIndices s;
                    s.direction = readVector(iff);
                    s.indices = readIndexList(iff, wide);
                    checkIndices(s.indices, p.vertexBuffer.numberOfVertices);
                    p.sortedIndices.push_back(std::move(s));
                }
                exitChunk(iff);
            }
            exitForm(iff);
        }
        if (p.primitiveType < 0 || p.primitiveType > LocalShaderPrimitiveTemplate::PT_indexedTriangleFan) throw AppearanceError("primitive type out of range");
        checkIndices(p.indices, p.vertexBuffer.numberOfVertices);
        return p;
    }
}

ShaderPrimitiveSetTemplate ShaderPrimitiveSetTemplate::load(Iff &iff)
{
    ShaderPrimitiveSetTemplate s;
    enterForm(iff, TAG_STR("SPS "));
    s.version = enterVersionForm(iff);
    if (s.version != 0 && s.version != 1) throw AppearanceError("SPS version " + std::to_string(s.version));
    enterChunk(iff, TAG_STR("CNT "));
    int32_t numberOfShaders = iff.read_int32();
    exitChunk(iff);
    for (int32_t i = 0; i < numberOfShaders; ++i)
    {
        ShaderPrimitiveSetShader sh;
        if (iff.atEndOfForm() || !iff.isCurrentForm()) throw AppearanceError("expected per-shader FORM");
        iff.enterForm();                                      // per-shader form, tag is the 1-based index "0001".."NNNN"
        sh.shader = ShaderTemplateRef::load(iff);
        enterChunk(iff, TAG_INFO);
        int32_t np = iff.read_int32();
        exitChunk(iff);
        for (int32_t k = 0; k < np; ++k) sh.primitives.push_back(loadPrimitive(iff, s.version == 0));
        exitForm(iff);
        s.shaders.push_back(std::move(sh));
    }
    exitForm(iff);
    exitForm(iff);
    return s;
}

int ShaderPrimitiveSetTemplate::numberOfShaderPrimitiveTemplates() const
{
    int n = 0;
    for (const auto &s : shaders) n += (int)s.primitives.size();
    return n;
}

MeshAppearanceTemplate MeshAppearanceTemplate::load(Iff &iff)
{
    MeshAppearanceTemplate m;
    enterForm(iff, TAG_STR("MESH"));
    m.version = enterVersionForm(iff);
    if (m.version == 3)
    {
        m.shaderPrimitiveSet = ShaderPrimitiveSetTemplate::load(iff);
        enterChunk(iff, TAG(C, N, T, R));
        m.sphere.setCenter(readVector(iff));
        exitChunk(iff);
        enterChunk(iff, TAG(R, A, D, I));
        m.sphere.setRadius(iff.read_float());
        exitChunk(iff);
        exitForm(iff);
        // AppearanceTemplate::loadExtents / loadHardpoints follow outside the version form
        m.extent = AppearanceTemplateBase::loadExtents(iff);
        m.hardpoints = AppearanceTemplateBase::loadHardpoints(iff);
    }
    else if (m.version == 4 || m.version == 5)
    {
        m.hasAppearanceBase = true;
        m.appearance = AppearanceTemplateBase::load(iff);
        m.sphere = m.appearance.extent.sphere;
        m.hardpoints = m.appearance.hardpoints;
        m.shaderPrimitiveSet = ShaderPrimitiveSetTemplate::load(iff);
        exitForm(iff);
    }
    else throw AppearanceError("MESH version " + std::to_string(m.version));
    exitForm(iff);   // MESH
    return m;
}

MeshAppearanceTemplate MeshAppearanceTemplate::loadFile(const std::vector<uint8_t> &bytes)
{
    Iff iff(bytes);
    if (!iff.isIff()) throw AppearanceError("not an IFF");
    MeshAppearanceTemplate m = load(iff);
    if (!iff.atEndOfForm()) throw AppearanceError("trailing data after FORM MESH");
    return m;
}

bool MeshAppearanceTemplate::computeVertexBounds(AxialBox &out) const
{
    bool any = false;
    Vector mn, mx;
    for (const auto &sh : shaderPrimitiveSet.shaders)
        for (const auto &p : sh.primitives)
        {
            const VertexBuffer &vb = p.vertexBuffer;
            if (vb.offsetPosition < 0) continue;
            for (int i = 0; i < vb.numberOfVertices; ++i)
            {
                Vector v = vb.position(i);
                if (!any)
                {
                    mn = mx = v;
                    any = true;
                    continue;
                }
                mn.x = std::min(mn.x, v.x);
                mn.y = std::min(mn.y, v.y);
                mn.z = std::min(mn.z, v.z);
                mx.x = std::max(mx.x, v.x);
                mx.y = std::max(mx.y, v.y);
                mx.z = std::max(mx.z, v.z);
            }
        }
    if (any)
    {
        out.setMin(mn);
        out.setMax(mx);
    }
    return any;
}

} // namespace swg_empirical