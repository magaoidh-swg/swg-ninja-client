// MeshAppearanceTemplate.h -- static mesh appearance (.msh): VertexBuffer (VTXA), ShaderPrimitiveSetTemplate (SPS ), MESH.
#ifndef SWG_APPEARANCE_MESHAPPEARANCETEMPLATE_H
#define SWG_APPEARANCE_MESHAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "ShaderTemplate.h"

namespace swg_empirical {

// VertexBufferFormat: 32 bit flags (verified against 52,750 vertex buffers)
//   bit0 position (3 float)  bit1 transformed (+1 float oozw)  bit2 normal (3 float)  bit3 color0 (uint32 ARGB)  bit4 color1 (uint32)
//   bit5 pointSize (float)   bits8..11 number of texture coordinate sets   bits 12+2*i..13+2*i  dimension-1 of set i
//   Vertex order in memory: position, [oozw], normal, [pointSize], color0, color1, uv sets.
struct VertexBufferFormat
{
    uint32_t flags = 0;
    bool hasPosition() const    { return (flags & 0x01) != 0; }
    bool isTransformed() const  { return (flags & 0x02) != 0; }
    bool hasNormal() const      { return (flags & 0x04) != 0; }
    bool hasColor0() const      { return (flags & 0x08) != 0; }
    bool hasColor1() const      { return (flags & 0x10) != 0; }
    bool hasPointSize() const   { return (flags & 0x20) != 0; }
    int  numberOfTextureCoordinateSets() const { return (int)((flags >> 8) & 0xF); }
    int  textureCoordinateSetDimension(int set) const { return (int)((flags >> (12 + 2 * set)) & 3) + 1; }
    int  vertexSize() const;                                 // bytes per vertex
    std::string describe() const;                            // e.g. "position|normal|color0|2|4"
};

struct VertexBuffer
{
    int version = 0;                                         // VTXA form version (2 or 3)
    VertexBufferFormat format;
    int numberOfVertices = 0;
    int vertexSize = 0;
    std::vector<uint8_t> data;                               // numberOfVertices * vertexSize bytes, little-endian, order as described above
    int offsetPosition = -1, offsetOoz = -1, offsetNormal = -1, offsetPointSize = -1, offsetColor0 = -1, offsetColor1 = -1;
    int offsetTextureCoordinate[8] = {-1, -1, -1, -1, -1, -1, -1, -1};

    Vector   position(int i) const;
    Vector   normal(int i) const;
    uint32_t color0(int i) const;
    float    textureCoordinate(int i, int set, int component) const;
    static VertexBuffer load(Iff &iff);                      // enters FORM VTXA
};

// ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate (one drawable: vertex buffer + optional index buffer)
struct LocalShaderPrimitiveTemplate
{
    enum PrimitiveType { PT_pointList, PT_lineList, PT_lineStrip, PT_triangleList, PT_triangleStrip, PT_triangleFan,
                         PT_indexedPointList, PT_indexedLineList, PT_indexedLineStrip, PT_indexedTriangleList, PT_indexedTriangleStrip, PT_indexedTriangleFan };
    int  formVersion = -1;                                   // -1: old untagged form (SPS 0000); 0: int32 indices; 1: uint16 indices
    int  primitiveType = 0;
    VertexBuffer vertexBuffer;
    bool hasIndices = false;
    std::vector<uint32_t> indices;
    struct SortedIndices
    {
        Vector direction;
        std::vector<uint32_t> indices;
    };
    std::vector<SortedIndices> sortedIndices;                // SIDX (direction-sorted index buffers for transparency)
    static const char *primitiveTypeName(int t);
};

struct ShaderPrimitiveSetShader
{
    ShaderTemplateRef shader;                                // NAME chunk (all 52,750 in the data) or inline template
    std::vector<LocalShaderPrimitiveTemplate> primitives;
};

struct ShaderPrimitiveSetTemplate
{
    int version = 0;                                         // SPS  form version 0000 / 0001
    std::vector<ShaderPrimitiveSetShader> shaders;
    static ShaderPrimitiveSetTemplate load(Iff &iff);        // enters FORM SPS
    int numberOfShaderPrimitiveTemplates() const;
};

struct MeshAppearanceTemplate
{
    int version = 0;                                         // MESH 0003 / 0004 / 0005
    bool hasAppearanceBase = false;                          // v4/v5: FORM APPR present
    AppearanceTemplateBase appearance;                       // v4/v5
    Extent extent;                                           // v3: trailing EXBX outside the version form (copied here)
    std::vector<Hardpoint> hardpoints;                       // v3 trailing HPTS (or appearance.hardpoints)
    Sphere sphere;                                           // v3 CNTR/RADI; v4/v5: appearance.extent.sphere
    ShaderPrimitiveSetTemplate shaderPrimitiveSet;

    static MeshAppearanceTemplate load(Iff &iff);            // enters FORM MESH
    static MeshAppearanceTemplate loadFile(const std::vector<uint8_t> &bytes);   // whole-file parse; throws on trailing data
    const Extent &getExtent() const { return hasAppearanceBase ? appearance.extent : extent; }
    // union of all vertex positions of all primitives
    bool computeVertexBounds(AxialBox &out) const;
};

} // namespace swg_empirical

#endif
