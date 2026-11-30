// MeshConstructionHelper.h -- the scratch mesh the mesh generators fill with blended / weighted geometry, grouped by shader template; the
// software-blend shader primitive and the texture-renderer wiring read it back.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_MESHCONSTRUCTIONHELPER_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_MESHCONSTRUCTIONHELPER_H

#include "Colors.h"
#include "CrcStrings.h"
#include "Tag.h"
#include "Vector.h"

#include <map>
#include <memory>
#include <vector>

class MeshConstructionHelper
{
public:
    // vertex format bits of a shader's vertices
    enum
    {
        SVF_xyz    = 0x01,
        SVF_normal = 0x02,
        SVF_argb   = 0x04
    };

    enum { cs_maxSupportedTextureCoordinateSetCount = 4 };

    // one transform weight of a position (8 bytes)
    struct TransformData
    {
        TransformData() : m_transformIndex(-1), m_transformWeight(0.0f) {}
        TransformData(int transform, float weight) : m_transformIndex(transform), m_transformWeight(weight) {}
        int   m_transformIndex;
        float m_transformWeight;
    };

    // one vertex (0x18 bytes, defaults)
    struct VertexData
    {
        int        position     = -1;      // +0x00
        int        normal       = -1;      // +0x04
        int        firstUv      = -1;      // +0x08 first float in the texture coordinate array
        PackedArgb color;                  // +0x0c
        bool       referenced   = false;   // +0x10 used by a strip or list
        int        renumbered   = -1;      // +0x14 index among the shader's referenced vertices (prepareForReading)
    };

    // where the weights of one position start in the weight array
    struct TransformHeader
    {
        int weightCount = 0;
        int firstWeight = -1;
    };

    // one triangle strip
    struct TriStripHeader
    {
        TriStripHeader() = default;
        TriStripHeader(int count, int first, bool flipped) : indexTotal(count), firstIndex(first), flipCull(flipped) {}
        int  indexTotal = 0;
        int  firstIndex = -1;
        bool flipCull   = false;
    };

    // one triangle list (8 bytes)
    struct TriListHeader
    {
        int    triangles;
        size_t firstTriangle;
    };

    // everything collected for one shader template
    struct PerShaderData
    {
        explicit PerShaderData(const char *templateName);
        void calculateTextureCoordinateInfo();

        unsigned            vertexFormat = 0;                                        // +0x00
        int                 uvSetCount   = 0;                                        // +0x04
        int                 uvSetSize[cs_maxSupportedTextureCoordinateSetCount];    // +0x08 floats per set
        int                 uvStride     = 0;                                        // +0x18 floats per vertex
        int                 uvSetOffset[cs_maxSupportedTextureCoordinateSetCount];  // +0x1c first float of each set
        PersistentCrcString name;                                                    // +0x2c
        std::vector<size_t> vertices;                                                // +0x3c global vertex numbers
        std::vector<size_t> strips;                                                  // +0x48 global strip header numbers
        std::vector<size_t> lists;                                                   // +0x54 global list header numbers
        int                 usedIndex    = 0;                                        // +0x60
        int                 usedVertices = 0;                                        // +0x64
        int                 weightPairs  = 0;                                        // +0x68 summed over the referenced vertices (never reset)
        int                 primitiveIndices = 0;                                    // +0x6c

    private:
        PerShaderData(const PerShaderData &);
        PerShaderData &operator=(const PerShaderData &);
    };

    // one shader a texture renderer writes into (0xc bytes)
    struct AffectedShaderData
    {
        AffectedShaderData(PerShaderData *target, Tag textureTag) : shader(target), tag(textureTag), usedIndex(-1) {}
        PerShaderData *shader;
        Tag            tag;
        int            usedIndex;
    };

    // everything collected for one texture renderer template
    struct PerTextureRendererData
    {
        explicit PerTextureRendererData(const CrcLowerString &templateName) : name(templateName), usedIndex(-1), usedShaders(0) {}
        CrcLowerString                  name;          // +0x00
        std::vector<AffectedShaderData> shaders;       // +0x10
        int                             usedIndex;     // +0x1c
        int                             usedShaders;   // +0x20
    };

    MeshConstructionHelper();
    ~MeshConstructionHelper();

    void clearAllData();
    void prepareForReading();

    // ---- writing (the mesh generators) ----------------------------------------------------------------------------------------------
    void allocatePositionBuffer(int count, int *firstIndex, Vector **buffer);
    void addPositionWeight(int position, int transform, float weight);
    void allocateNormalBuffer(int count, int *firstIndex, Vector **buffer);
    PerShaderData *addShaderTemplate(const char *templateName);
    void setVertexFormat(PerShaderData *shader, unsigned format);
    void setTextureCoordinateSetCount(PerShaderData *shader, int sets);
    void setTextureCoordinateDimensionality(PerShaderData *shader, int set, int floatsPerSet);
    int  getNextNewVertexIndex(const PerShaderData *shader) const;
    void addVertexPosition(PerShaderData *shader, int position);
    void setVertexNormal(PerShaderData *shader, int vertex, int normal);
    void setVertexColor(PerShaderData *shader, int vertex, const PackedArgb &argb);
    void setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u);
    void setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u, float v);
    void setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u, float v, float w);
    void setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u, float v, float w, float q);
    int  addTriStrip(PerShaderData *shader, bool flipCull);
    void addTriStripVertex(PerShaderData *shader, int strip, int vertex);
    TriListHeader &addTriList(PerShaderData *shader);
    void addTriListTri(PerShaderData *shader, TriListHeader &list, int a, int b, int c);
    PerTextureRendererData *addTextureRendererTemplate(const CrcLowerString &templateName);
    void addAffectedShaderTemplate(PerTextureRendererData *renderer, Tag textureTag, PerShaderData *shader);

    // ---- reading (after prepareForReading) -----------------------------------------------------------------------------------------
    int  getShaderCount() const { return m_shadersInUse; }                                              // field +0x28
    const PerShaderData *getPerShaderData(int usedShader) const;
    const CrcString &getShaderTemplateName(const PerShaderData *shader) const;
    unsigned getVertexFormat(const PerShaderData *shader) const;
    int  getTextureCoordinateSets(const PerShaderData *shader) const;
    int  getTextureCoordinateDimensionality(const PerShaderData *shader, int set) const;
    int  getNumberOfTransformWeightPairs(const PerShaderData *shader) const;
    int  getNumberOfWeightedPrimitiveIndices(const PerShaderData *shader) const;
    int  getVertexCount(const PerShaderData *shader) const;
    const VertexData &getVertexData(const PerShaderData *shader, int usedVertex) const;
    const Vector &getPosition(const VertexData &vertex) const;
    const Vector &getNormal(const VertexData &vertex) const;
    const PackedArgb &getDiffuseColor(const VertexData &vertex) const;
    void getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u) const;
    void getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u, float &v) const;
    void getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u, float &v, float &w) const;
    void getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u, float &v, float &w, float &q) const;
    int  getVertexTransformCount(const VertexData &vertex) const;
    const TransformData &getVertexTransformData(const VertexData &vertex, int weightIndex) const;
    int  getTriStripCount(const PerShaderData *shader) const;
    const TriStripHeader &getTriStrip(const PerShaderData *shader, int strip) const;
    bool getTriStripCullModeFlipped(const TriStripHeader &strip) const;
    int  getTriStripVertexCount(const TriStripHeader &strip) const;
    int  getTriStripVertexIndex(const TriStripHeader &strip, int position) const;
    int  getTriListCount(const PerShaderData *shader) const;
    const TriListHeader &getTriList(const PerShaderData *shader, int list) const;
    int  getTriListTriangleCount(const TriListHeader &list) const;
    void getTriListTriangle(const PerShaderData *shader, const TriListHeader &list, int triangle, int &a, int &b, int &c) const;
    int  getTextureRendererCount() const { return m_renderersInUse; }                                   // field +0x30
    const PerTextureRendererData *getPerTextureRendererData(int usedRenderer) const;
    const CrcLowerString &getTextureRendererTemplateName(const PerTextureRendererData *renderer) const;
    int  getAffectedShaderCount(const PerTextureRendererData *renderer) const;
    void getAffectedShaderData(const PerTextureRendererData *renderer, int usedSlot, int *usedShader, Tag *textureTag) const;

    // whole-mesh access for the tests
    size_t getPositionCount() const { return m_points.size(); }
    size_t getNormalCount() const { return m_normalArray.size(); }
    const Vector &getPositionByIndex(size_t index) const { return m_points[index]; }
    const Vector &getNormalByIndex(size_t index) const { return m_normalArray[index]; }
    const TransformHeader &getTransformHeaderByIndex(size_t position) const { return m_weightHeaders[position]; }
    const TransformData &getTransformDataByIndex(size_t index) const { return m_weights[index]; }
    size_t getTransformDataCount() const { return m_weights.size(); }
    size_t getVertexDataCount() const { return m_vertexArray.size(); }

private:
    // the maps of the original are ordered by the CrcString the key points at
    struct ByName
    {
        bool operator()(const CrcString *left, const CrcString *right) const { return *left < *right; }
    };
    using ShaderTable   = std::map<const CrcString *, PerShaderData *, ByName>;
    using RendererTable = std::map<const CrcLowerString *, PerTextureRendererData *, ByName>;

    MeshConstructionHelper(const MeshConstructionHelper &);
    MeshConstructionHelper &operator=(const MeshConstructionHelper &);

    VertexData       &vertexOf(const PerShaderData *shader, int vertex);
    const VertexData &vertexOf(const PerShaderData *shader, int vertex) const;

    std::vector<Vector>          m_points;          // +0x00
    std::vector<TransformHeader> m_weightHeaders;   // +0x04
    std::vector<TransformData>   m_weights;         // +0x08
    std::vector<Vector>          m_normalArray;     // +0x0c
    std::vector<VertexData>      m_vertexArray;     // +0x10
    std::vector<float>           m_uvArray;         // +0x14
    std::vector<TriStripHeader>  m_stripHeaders;    // +0x18
    std::vector<size_t>          m_stripIndices;    // +0x1c
    std::vector<TriListHeader>   m_listHeaders;     // +0x20
    std::vector<int>             m_listIndices;     // +0x24
    int                          m_shadersInUse;    // +0x28
    ShaderTable                  m_shaders;         // +0x2c
    int                          m_renderersInUse;  // +0x30
    RendererTable                m_renderers;       // +0x34
};

#endif
