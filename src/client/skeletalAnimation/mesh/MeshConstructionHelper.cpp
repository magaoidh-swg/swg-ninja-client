// MeshConstructionHelper.cpp -- see MeshConstructionHelper.h for the class description.
#include "MeshConstructionHelper.h"

#include "SkeletalAnimationCommon.h"

#include <algorithm>
#include <iterator>
#include <string>

namespace
{
    // the reservations of the constructor
    constexpr std::size_t kReservedPositions = 2500;    // positions, normals and vertices
    constexpr std::size_t kReservedUvFloats  = 5000;

    std::size_t at(int index)
    {
        return static_cast<std::size_t>(index);
    }

    // walks a name ordered table from its `usedIndex`-th entry until the entry whose used index matches: used indices
    // are handed out in table order, so the match can never lie before that position
    template <typename Table, typename Selector>
    typename Table::mapped_type findUsed(const Table &table, int usedIndex, Selector usedOf)
    {
        auto cursor = table.begin();
        std::advance(cursor, usedIndex);
        for (; cursor != table.end(); ++cursor)
        {
            if (usedOf(*cursor->second) == usedIndex)
                return cursor->second;
        }
        return nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// PerShaderData

// the name is normalised; everything else starts at zero
MeshConstructionHelper::PerShaderData::PerShaderData(const char *templateName)
    : name(templateName, true)
{
    std::fill(std::begin(uvSetSize), std::end(uvSetSize), 0);
    std::fill(std::begin(uvSetOffset), std::end(uvSetOffset), 0);
}

// each set starts where the previous ones end; the stride is the total
void MeshConstructionHelper::PerShaderData::calculateTextureCoordinateInfo()
{
    uvStride = 0;
    for (int set = 0; set < uvSetCount; ++set)
    {
        uvSetOffset[set] = uvStride;
        uvStride += uvSetSize[set];
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// construction / reset

MeshConstructionHelper::MeshConstructionHelper()
    : m_shadersInUse(0),
      m_renderersInUse(0)
{
    m_points.reserve(kReservedPositions);
    m_normalArray.reserve(kReservedPositions);
    m_vertexArray.reserve(kReservedPositions);
    m_uvArray.reserve(kReservedUvFloats);
}

MeshConstructionHelper::~MeshConstructionHelper()
{
    clearAllData();
}

// every array is emptied (capacity kept), then the texture renderer and the shader records are deleted
void MeshConstructionHelper::clearAllData()
{
    m_points.clear();
    m_weightHeaders.clear();
    m_weights.clear();
    m_normalArray.clear();
    m_vertexArray.clear();
    m_uvArray.clear();
    m_stripHeaders.clear();
    m_stripIndices.clear();
    m_listHeaders.clear();
    m_listIndices.clear();

    for (auto &entry : m_renderers)
        delete entry.second;
    m_renderers.clear();
    m_renderersInUse = 0;

    for (auto &entry : m_shaders)
        delete entry.second;
    m_shaders.clear();
    m_shadersInUse = 0;
}

// three passes: (1) per shader, the referenced vertices are renumbered in order and counted, and their weight counts summed; (2) shaders with
// referenced vertices get consecutive used indices (-1 otherwise); (3) per texture renderer, the affected shaders that are in use get consecutive
// slots, and renderers with at least one such shader get consecutive used indices
void MeshConstructionHelper::prepareForReading()
{
    for (auto &entry : m_shaders)
    {
        PerShaderData &shader = *entry.second;
        shader.usedVertices = 0;
        int nextNumber = 0;
        for (const size_t global : shader.vertices)
        {
            VertexData &vertex = m_vertexArray[global];
            if (!vertex.referenced)
                continue;
            vertex.renumbered = nextNumber++;
            ++shader.usedVertices;
            shader.weightPairs += m_weightHeaders[at(vertex.position)].weightCount;
        }
    }

    m_shadersInUse = 0;
    for (auto &entry : m_shaders)
    {
        PerShaderData &shader = *entry.second;
        shader.usedIndex = (shader.usedVertices != 0) ? m_shadersInUse++ : -1;
    }

    m_renderersInUse = 0;
    for (auto &entry : m_renderers)
    {
        PerTextureRendererData &renderer = *entry.second;
        renderer.usedShaders = 0;
        for (AffectedShaderData &affected : renderer.shaders)
            affected.usedIndex = (affected.shader->usedIndex >= 0) ? renderer.usedShaders++ : -1;
        renderer.usedIndex = (renderer.usedShaders != 0) ? m_renderersInUse++ : -1;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// writing

// `count` zero positions (each with an empty weight header) are appended; the caller writes them through the returned pointer
void MeshConstructionHelper::allocatePositionBuffer(int count, int *firstIndex, Vector **buffer)
{
    const size_t start = m_points.size();
    *firstIndex = static_cast<int>(start);

    const size_t total = start + at(count);
    m_points.resize(total, Vector(0.0f, 0.0f, 0.0f));
    m_weightHeaders.resize(total, TransformHeader());

    *buffer = m_points.data() + start;
}

// a position's weights are contiguous: the first weight records where they start
void MeshConstructionHelper::addPositionWeight(int position, int transform, float weight)
{
    TransformHeader &header = m_weightHeaders[at(position)];
    if (header.weightCount == 0)
        header.firstWeight = static_cast<int>(m_weights.size());
    m_weights.emplace_back(transform, weight);
    header.weightCount += 1;
}

void MeshConstructionHelper::allocateNormalBuffer(int count, int *firstIndex, Vector **buffer)
{
    const size_t start = m_normalArray.size();
    *firstIndex = static_cast<int>(start);
    m_normalArray.resize(start + at(count), Vector(0.0f, 0.0f, 0.0f));
    *buffer = m_normalArray.data() + start;
}

// one record per (normalised) shader template name; the table key is the record's own name
MeshConstructionHelper::PerShaderData *MeshConstructionHelper::addShaderTemplate(const char *templateName)
{
    const TemporaryCrcString key(templateName, true);
    const auto known = m_shaders.find(&key);
    if (known != m_shaders.end())
        return known->second;

    PerShaderData *const created = new PerShaderData(templateName);
    m_shaders.emplace(&created->name, created);
    return created;
}

void MeshConstructionHelper::setVertexFormat(PerShaderData *shader, unsigned format)
{
    shader->vertexFormat = format;
}

// every set starts out with two floats
void MeshConstructionHelper::setTextureCoordinateSetCount(PerShaderData *shader, int sets)
{
    shader->uvSetCount = sets;
    for (int set = 0; set < sets; ++set)
        shader->uvSetSize[set] = 2;
    shader->calculateTextureCoordinateInfo();
}

void MeshConstructionHelper::setTextureCoordinateDimensionality(PerShaderData *shader, int set, int floatsPerSet)
{
    shader->uvSetSize[set] = floatsPerSet;
    shader->calculateTextureCoordinateInfo();
}

int MeshConstructionHelper::getNextNewVertexIndex(const PerShaderData *shader) const
{
    return static_cast<int>(shader->vertices.size());
}

// a new global vertex for the position; with texture coordinates the vertex also reserves its stride of floats (zero)
void MeshConstructionHelper::addVertexPosition(PerShaderData *shader, int position)
{
    const size_t global = m_vertexArray.size();
    shader->vertices.push_back(global);
    m_vertexArray.resize(global + 1);

    VertexData &vertex = m_vertexArray[global];
    vertex.position = position;
    if (shader->uvSetCount > 0)
    {
        vertex.firstUv = static_cast<int>(m_uvArray.size());
        m_uvArray.resize(at(vertex.firstUv + shader->uvStride), 0.0f);
    }
}

MeshConstructionHelper::VertexData &MeshConstructionHelper::vertexOf(const PerShaderData *shader, int vertex)
{
    return m_vertexArray[shader->vertices[at(vertex)]];
}

const MeshConstructionHelper::VertexData &MeshConstructionHelper::vertexOf(const PerShaderData *shader, int vertex) const
{
    return m_vertexArray[shader->vertices[at(vertex)]];
}

void MeshConstructionHelper::setVertexNormal(PerShaderData *shader, int vertex, int normal)
{
    vertexOf(shader, vertex).normal = normal;
}

void MeshConstructionHelper::setVertexColor(PerShaderData *shader, int vertex, const PackedArgb &argb)
{
    vertexOf(shader, vertex).color = argb;
}

// the set's floats of the vertex, written in order
void MeshConstructionHelper::setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u)
{
    float *const slot = m_uvArray.data() + vertexOf(shader, vertex).firstUv + shader->uvSetOffset[set];
    slot[0] = u;
}

void MeshConstructionHelper::setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u, float v)
{
    float *const slot = m_uvArray.data() + vertexOf(shader, vertex).firstUv + shader->uvSetOffset[set];
    slot[0] = u;
    slot[1] = v;
}

void MeshConstructionHelper::setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u, float v, float w)
{
    float *const slot = m_uvArray.data() + vertexOf(shader, vertex).firstUv + shader->uvSetOffset[set];
    slot[0] = u;
    slot[1] = v;
    slot[2] = w;
}

void MeshConstructionHelper::setTextureCoordinates(PerShaderData *shader, int vertex, int set, float u, float v, float w, float q)
{
    float *const slot = m_uvArray.data() + vertexOf(shader, vertex).firstUv + shader->uvSetOffset[set];
    slot[0] = u;
    slot[1] = v;
    slot[2] = w;
    slot[3] = q;
}

// returns the strip's number within the shader; the strip's indices will start at the current end of the index array
int MeshConstructionHelper::addTriStrip(PerShaderData *shader, bool flipCull)
{
    const int localStrip = static_cast<int>(shader->strips.size());
    const size_t global = m_stripHeaders.size();
    m_stripHeaders.emplace_back(0, static_cast<int>(m_stripIndices.size()), flipCull);
    shader->strips.push_back(global);
    return localStrip;
}

// the index goes to the end of the (shared) index array, the vertex becomes referenced
void MeshConstructionHelper::addTriStripVertex(PerShaderData *shader, int strip, int vertex)
{
    TriStripHeader &header = m_stripHeaders[shader->strips[at(strip)]];
    m_stripIndices.push_back(at(vertex));
    header.indexTotal += 1;
    vertexOf(shader, vertex).referenced = true;
    shader->primitiveIndices += 1;
}

// an empty list whose triangles start at the current end of the triangle index array
MeshConstructionHelper::TriListHeader &MeshConstructionHelper::addTriList(PerShaderData *shader)
{
    const size_t global = m_listHeaders.size();
    m_listHeaders.resize(global + 1);
    shader->lists.push_back(global);

    TriListHeader &header = m_listHeaders[global];
    header.firstTriangle = m_listIndices.size() / 3;
    header.triangles     = 0;
    return header;
}

void MeshConstructionHelper::addTriListTri(PerShaderData *shader, TriListHeader &list, int a, int b, int c)
{
    list.triangles += 1;
    for (const int corner : {a, b, c})
        m_listIndices.push_back(corner);
    for (const int corner : {a, b, c})
        vertexOf(shader, corner).referenced = true;
    shader->primitiveIndices += 3;
}

// one record per texture renderer template name; the table key is the record's own copy of the name
MeshConstructionHelper::PerTextureRendererData *MeshConstructionHelper::addTextureRendererTemplate(const CrcLowerString &templateName)
{
    const auto known = m_renderers.find(&templateName);
    if (known != m_renderers.end())
        return known->second;

    PerTextureRendererData *const created = new PerTextureRendererData(templateName);
    m_renderers.emplace(&created->name, created);
    return created;
}

// the (shader, texture tag) pair is appended unless it is already there
void MeshConstructionHelper::addAffectedShaderTemplate(PerTextureRendererData *renderer, Tag textureTag, PerShaderData *shader)
{
    std::vector<AffectedShaderData> &affected = renderer->shaders;
    const bool present = std::any_of(affected.begin(), affected.end(),
                                     [shader, textureTag](const AffectedShaderData &entry) { return entry.shader == shader && entry.tag == textureTag; });
    if (!present)
        affected.emplace_back(shader, textureTag);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// reading

const MeshConstructionHelper::PerShaderData *MeshConstructionHelper::getPerShaderData(int usedShader) const
{
    return findUsed(m_shaders, usedShader, [](const PerShaderData &shader) { return shader.usedIndex; });
}

const CrcString &MeshConstructionHelper::getShaderTemplateName(const PerShaderData *shader) const
{
    return shader->name;
}

unsigned MeshConstructionHelper::getVertexFormat(const PerShaderData *shader) const
{
    return shader->vertexFormat;
}

int MeshConstructionHelper::getTextureCoordinateSets(const PerShaderData *shader) const
{
    return shader->uvSetCount;
}

int MeshConstructionHelper::getTextureCoordinateDimensionality(const PerShaderData *shader, int set) const
{
    return shader->uvSetSize[set];
}

int MeshConstructionHelper::getNumberOfTransformWeightPairs(const PerShaderData *shader) const
{
    return shader->weightPairs;
}

int MeshConstructionHelper::getNumberOfWeightedPrimitiveIndices(const PerShaderData *shader) const
{
    return shader->primitiveIndices;
}

int MeshConstructionHelper::getVertexCount(const PerShaderData *shader) const
{
    return shader->usedVertices;
}

// referenced vertices are renumbered in order, so the vertex with the wanted number is at or after that position in the shader's list
// not finding it is a Fatal of the original
const MeshConstructionHelper::VertexData &MeshConstructionHelper::getVertexData(const PerShaderData *shader, int usedVertex) const
{
    const size_t listed = shader->vertices.size();
    for (size_t candidate = at(usedVertex); candidate < listed; ++candidate)
    {
        const VertexData &vertex = m_vertexArray[shader->vertices[candidate]];
        if (vertex.renumbered == usedVertex)
            return vertex;
    }
    throw SkeletalAnimationError("failed to find used shaderVertexIndex [" + std::to_string(usedVertex) + "]");
}

const Vector &MeshConstructionHelper::getPosition(const VertexData &vertex) const
{
    return m_points[at(vertex.position)];
}

const Vector &MeshConstructionHelper::getNormal(const VertexData &vertex) const
{
    return m_normalArray[at(vertex.normal)];
}

const PackedArgb &MeshConstructionHelper::getDiffuseColor(const VertexData &vertex) const
{
    return vertex.color;
}

// unchecked reads at the vertex's first float plus the set's offset.  Some shipped .mgn files merge
// source shaders of one name whose texture coordinate sets differ; the merged offsets then run past the array for the vertices of the smaller source,
// where the original reads whatever follows its heap block.  That value is undefined, so this code reads 0 there instead.
namespace
{
    float uvOrZero(const std::vector<float> &floats, size_t index)
    {
        return (index < floats.size()) ? floats[index] : 0.0f;
    }
}

void MeshConstructionHelper::getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u) const
{
    const size_t first = at(vertex.firstUv + shader->uvSetOffset[set]);
    u = uvOrZero(m_uvArray, first);
}

void MeshConstructionHelper::getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u, float &v) const
{
    const size_t first = at(vertex.firstUv + shader->uvSetOffset[set]);
    u = uvOrZero(m_uvArray, first);
    v = uvOrZero(m_uvArray, first + 1);
}

void MeshConstructionHelper::getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u, float &v, float &w) const
{
    const size_t first = at(vertex.firstUv + shader->uvSetOffset[set]);
    u = uvOrZero(m_uvArray, first);
    v = uvOrZero(m_uvArray, first + 1);
    w = uvOrZero(m_uvArray, first + 2);
}

void MeshConstructionHelper::getTextureCoordinates(const PerShaderData *shader, const VertexData &vertex, int set, float &u, float &v, float &w, float &q) const
{
    const size_t first = at(vertex.firstUv + shader->uvSetOffset[set]);
    u = uvOrZero(m_uvArray, first);
    v = uvOrZero(m_uvArray, first + 1);
    w = uvOrZero(m_uvArray, first + 2);
    q = uvOrZero(m_uvArray, first + 3);
}

int MeshConstructionHelper::getVertexTransformCount(const VertexData &vertex) const
{
    return m_weightHeaders[at(vertex.position)].weightCount;
}

const MeshConstructionHelper::TransformData &MeshConstructionHelper::getVertexTransformData(const VertexData &vertex, int weightIndex) const
{
    const TransformHeader &header = m_weightHeaders[at(vertex.position)];
    return m_weights[at(header.firstWeight + weightIndex)];
}

int MeshConstructionHelper::getTriStripCount(const PerShaderData *shader) const
{
    return static_cast<int>(shader->strips.size());
}

const MeshConstructionHelper::TriStripHeader &MeshConstructionHelper::getTriStrip(const PerShaderData *shader, int strip) const
{
    return m_stripHeaders[shader->strips[at(strip)]];
}

bool MeshConstructionHelper::getTriStripCullModeFlipped(const TriStripHeader &strip) const
{
    return strip.flipCull;
}

int MeshConstructionHelper::getTriStripVertexCount(const TriStripHeader &strip) const
{
    return strip.indexTotal;
}

int MeshConstructionHelper::getTriStripVertexIndex(const TriStripHeader &strip, int position) const
{
    return static_cast<int>(m_stripIndices[at(strip.firstIndex + position)]);
}

int MeshConstructionHelper::getTriListCount(const PerShaderData *shader) const
{
    return static_cast<int>(shader->lists.size());
}

const MeshConstructionHelper::TriListHeader &MeshConstructionHelper::getTriList(const PerShaderData *shader, int list) const
{
    return m_listHeaders[shader->lists[at(list)]];
}

int MeshConstructionHelper::getTriListTriangleCount(const TriListHeader &list) const
{
    return list.triangles;
}

// the renumbered (referenced-only) indices of the triangle's three corners
void MeshConstructionHelper::getTriListTriangle(const PerShaderData *shader, const TriListHeader &list, int triangle, int &a, int &b, int &c) const
{
    const size_t corner = (list.firstTriangle + at(triangle)) * 3;
    a = vertexOf(shader, m_listIndices[corner]).renumbered;
    b = vertexOf(shader, m_listIndices[corner + 1]).renumbered;
    c = vertexOf(shader, m_listIndices[corner + 2]).renumbered;
}

const MeshConstructionHelper::PerTextureRendererData *MeshConstructionHelper::getPerTextureRendererData(int usedRenderer) const
{
    return findUsed(m_renderers, usedRenderer, [](const PerTextureRendererData &renderer) { return renderer.usedIndex; });
}

const CrcLowerString &MeshConstructionHelper::getTextureRendererTemplateName(const PerTextureRendererData *renderer) const
{
    return renderer->name;
}

int MeshConstructionHelper::getAffectedShaderCount(const PerTextureRendererData *renderer) const
{
    return renderer->usedShaders;
}

// scans from the slot's own position to the end; every entry with the wanted slot writes the outputs (no early exit)
void MeshConstructionHelper::getAffectedShaderData(const PerTextureRendererData *renderer, int usedSlot, int *usedShader, Tag *textureTag) const
{
    const std::vector<AffectedShaderData> &affected = renderer->shaders;
    for (size_t entry = at(usedSlot); entry < affected.size(); ++entry)
    {
        if (affected[entry].usedIndex != usedSlot)
            continue;
        *usedShader = affected[entry].shader->usedIndex;
        *textureTag = affected[entry].tag;
    }
}
