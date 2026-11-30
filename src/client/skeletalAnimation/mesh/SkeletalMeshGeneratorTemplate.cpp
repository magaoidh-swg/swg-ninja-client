// SkeletalMeshGeneratorTemplate.cpp -- see SkeletalMeshGeneratorTemplate.h.
//
// x87 precision: the original runs with the precision control at 53 bits.  Expressions the original keeps on the FPU stack are evaluated in `double`
// here; values are rounded to `float` exactly where the original stores them (see the individual notes).
#include "SkeletalMeshGeneratorTemplate.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "IndexedTriangleList.h"
#include "Log.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SkeletalAnimation.h"
#include "SkeletalAnimationCommon.h"
#include "SkeletalMeshGenerator.h"

#include <algorithm>
#include <cstring>

namespace
{
    const Tag TAG_BLT  = TAG_STR("BLT ");
    const Tag TAG_BLTS = TAG(B, L, T, S);
    const Tag TAG_DOT3 = TAG(D, O, T, 3);
    const Tag TAG_DYN  = TAG_STR("DYN ");
    const Tag TAG_FOZC = TAG(F, O, Z, C);
    const Tag TAG_HPTS = TAG(H, P, T, S);
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_ITL  = TAG_STR("ITL ");
    const Tag TAG_NAME = TAG(N, A, M, E);
    const Tag TAG_NIDX = TAG(N, I, D, X);
    const Tag TAG_NORM = TAG(N, O, R, M);
    const Tag TAG_OITL = TAG(O, I, T, L);
    const Tag TAG_OZC  = TAG_STR("OZC ");
    const Tag TAG_OZN  = TAG_STR("OZN ");
    const Tag TAG_PIDX = TAG(P, I, D, X);
    const Tag TAG_POSN = TAG(P, O, S, N);
    const Tag TAG_PRIM = TAG(P, R, I, M);
    const Tag TAG_PSDT = TAG(P, S, D, T);
    const Tag TAG_SKMG = TAG(S, K, M, G);
    const Tag TAG_SKTM = TAG(S, K, T, M);
    const Tag TAG_STAT = TAG(S, T, A, T);
    const Tag TAG_TCSD = TAG(T, C, S, D);
    const Tag TAG_TCSF = TAG(T, C, S, F);
    const Tag TAG_TRT  = TAG_STR("TRT ");
    const Tag TAG_TRTS = TAG(T, R, T, S);
    const Tag TAG_TXCI = TAG(T, X, C, I);
    const Tag TAG_TWDT = TAG(T, W, D, T);
    const Tag TAG_TWHD = TAG(T, W, H, D);
    const Tag TAG_VDCL = TAG(V, D, C, L);
    const Tag TAG_XFNM = TAG(X, F, N, M);
    const Tag TAG_ZTO  = TAG_STR("ZTO ");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0003 = TAG_STR("0003");
    const Tag TAG_0004 = TAG_STR("0004");

    typedef SkeletalMeshGeneratorTemplate::IntVector IntVector;
    typedef SkeletalMeshGeneratorTemplate::Dot3Vector Dot3Vector;
    typedef SkeletalMeshGeneratorTemplate::PerShaderData TemplatePerShaderData;

    // the float constants of the blend weight code
    const float kBlendWeightScale = 0.00392156885937f;     // 0x3b808081
    const float kApplyWeightThreshold = 0.00899999961257f; // 0x3c1374bc

    // statics of SkeletalMeshGeneratorTemplate
    bool                                         s_installed = false;
    MeshConstructionHelper                      *s_meshConstructionHelper = nullptr;
    std::vector<MeshConstructionHelper::PerShaderData *> *s_perShaderDataScratchpad = nullptr;
    std::vector<bool>                           *s_combinationsOccluded = nullptr;
    IntVector                                    s_localToOutputTransformIndices;
    std::vector<Vector>                          s_dynamicHardpointPositions;
    std::vector<Quaternion>                      s_dynamicHardpointRotations;
    std::vector<Dot3Vector>                     *s_blendedDot3Vectors = nullptr;

    inline double d(float v) { return static_cast<double>(v); }
    inline float  f(double v) { return static_cast<float>(v); }

    // The zero-area bind pose triangle test shared by the ITL / OITL loaders, reproduced from the x87 code
    //   v0 = pos[lookup[index0]], v1 = pos[lookup[index1]], v2 = pos[lookup[index2]]
    //   b = v1 - v0 (kept in extended precision), a = v0 - v2 with a.x / a.y stored to floats and a.z kept in extended precision
    //   cross.x = float(a.y * b.z - a.z * b.y)   cross.y = float(a.z * b.x - b.z * a.x)   cross.z = b.y * a.x - a.y * b.x (extended)
    //   zero area <=> cz^2 + cy^2 + cx^2 == 0 (a NaN sum is not zero)
    bool isZeroAreaTriangle(const Vector &v0, const Vector &v1, const Vector &v2)
    {
        const double bx = d(v1.x) - d(v0.x);
        const double by = d(v1.y) - d(v0.y);
        const double bz = d(v1.z) - d(v0.z);
        const float  ax = f(d(v0.x) - d(v2.x));
        const float  ay = f(d(v0.y) - d(v2.y));
        const double az = d(v0.z) - d(v2.z);
        const float  cx = f(d(ay) * bz - az * by);
        const float  cy = f(az * bx - bz * d(ax));
        const double cz = by * d(ax) - d(ay) * bx;
        const double sum = cz * cz + d(cy) * d(cy) + d(cx) * d(cx);
        return sum == 0.0;
    }

    // ---- DrawPrimitive implementations ----------------------------------------------------------------------------------------------------------------

    class IndexedTriListPrimitive : public SkeletalMeshGeneratorTemplate::DrawPrimitive
    {
    public:
        IndexedTriListPrimitive() : m_triangleCount(0) {}

        void load_0002(Iff &iff, const std::vector<Vector> &positions, const IntVector &indexLookup, int &zeroAreaTriCount)
        {
            int localZeroAreaTriCount = 0;
            SkelIff::enterChunk(iff, TAG_ITL);
            m_triangleCount = iff.read_int32();
            m_indices.reserve(static_cast<size_t>(3 * m_triangleCount));
            for (int i = 0; i < m_triangleCount; ++i)
            {
                const int index0 = iff.read_int32();
                const int index1 = iff.read_int32();
                const int index2 = iff.read_int32();
                const Vector &v0 = positions[static_cast<size_t>(indexLookup[static_cast<size_t>(index0)])];
                const Vector &v1 = positions[static_cast<size_t>(indexLookup[static_cast<size_t>(index1)])];
                const Vector &v2 = positions[static_cast<size_t>(indexLookup[static_cast<size_t>(index2)])];
                if (isZeroAreaTriangle(v0, v1, v2))
                    ++localZeroAreaTriCount;
                else
                {
                    m_indices.push_back(index0);
                    m_indices.push_back(index1);
                    m_indices.push_back(index2);
                }
            }
            SkelIff::exitChunk(iff);
            zeroAreaTriCount += localZeroAreaTriCount;
            m_triangleCount -= localZeroAreaTriCount;
        }

        virtual void addPrimitiveData(MeshConstructionHelper &outputMesh, MeshConstructionHelper::PerShaderData *outputMeshPsd, int firstShaderVertexIndex,
                                      const std::vector<bool> &) const
        {
            MeshConstructionHelper::TriListHeader &tlh = outputMesh.addTriList(outputMeshPsd);
            for (int triIndex = 0; triIndex < m_triangleCount; ++triIndex)
            {
                const size_t base = static_cast<size_t>(3 * triIndex);
                outputMesh.addTriListTri(outputMeshPsd, tlh, m_indices[base] + firstShaderVertexIndex, m_indices[base + 1] + firstShaderVertexIndex,
                                         m_indices[base + 2] + firstShaderVertexIndex);
            }
        }

        // every index through psdIndexMap
        virtual void collectTriangleIndices(const IntVector &psdIndexMap, IntVector &triangleIndices) const
        {
            triangleIndices.reserve(triangleIndices.size() + m_indices.size());
            for (size_t i = 0; i < m_indices.size(); ++i)
                triangleIndices.push_back(psdIndexMap[static_cast<size_t>(m_indices[i])]);
        }

        virtual const IntVector &getIndices() const { return m_indices; }
        virtual int getTriangleCount() const { return m_triangleCount; }

    private:
        int       m_triangleCount;      // +4
        IntVector m_indices;            // +8
    };

    class OccludedIndexedTriListPrimitive : public SkeletalMeshGeneratorTemplate::DrawPrimitive
    {
    public:
        OccludedIndexedTriListPrimitive() : m_triangleCount(0) {}

        void load_0002(Iff &iff, const std::vector<Vector> &positions, const IntVector &indexLookup, int &zeroAreaTriCount)
        {
            int localZeroAreaTriCount = 0;
            SkelIff::enterChunk(iff, TAG_OITL);
            m_triangleCount = iff.read_int32();
            m_indices.reserve(static_cast<size_t>(m_triangleCount) * 4);
            for (int i = 0; i < m_triangleCount; ++i)
            {
                const int occlusionZoneCombinationIndex = static_cast<int>(iff.read_int16());
                const int index0 = iff.read_int32();
                const int index1 = iff.read_int32();
                const int index2 = iff.read_int32();
                const Vector &v0 = positions[static_cast<size_t>(indexLookup[static_cast<size_t>(index0)])];
                const Vector &v1 = positions[static_cast<size_t>(indexLookup[static_cast<size_t>(index1)])];
                const Vector &v2 = positions[static_cast<size_t>(indexLookup[static_cast<size_t>(index2)])];
                if (isZeroAreaTriangle(v0, v1, v2))
                    ++localZeroAreaTriCount;
                else
                {
                    m_indices.push_back(occlusionZoneCombinationIndex);
                    m_indices.push_back(index0);
                    m_indices.push_back(index1);
                    m_indices.push_back(index2);
                }
            }
            SkelIff::exitChunk(iff);
            zeroAreaTriCount += localZeroAreaTriCount;
            m_triangleCount -= localZeroAreaTriCount;
        }

        // triangles whose occlusion zone combination is currently occluded are dropped
        virtual void addPrimitiveData(MeshConstructionHelper &outputMesh, MeshConstructionHelper::PerShaderData *outputMeshPsd, int firstShaderVertexIndex,
                                      const std::vector<bool> &combinationOccluded) const
        {
            MeshConstructionHelper::TriListHeader &tlh = outputMesh.addTriList(outputMeshPsd);
            for (int triIndex = 0; triIndex < m_triangleCount; ++triIndex)
            {
                const size_t base = static_cast<size_t>(4 * triIndex);
                const int ozCombinationIndex = m_indices[base];
                if (ozCombinationIndex >= 0 && combinationOccluded[static_cast<size_t>(ozCombinationIndex)])
                    continue;
                outputMesh.addTriListTri(outputMeshPsd, tlh, m_indices[base + 1] + firstShaderVertexIndex, m_indices[base + 2] + firstShaderVertexIndex,
                                         m_indices[base + 3] + firstShaderVertexIndex);
            }
        }

        virtual void collectTriangleIndices(const IntVector &psdIndexMap, IntVector &triangleIndices) const
        {
            triangleIndices.reserve(triangleIndices.size() + m_indices.size());
            for (size_t i = 0; i < m_indices.size(); ++i)
                triangleIndices.push_back(psdIndexMap[static_cast<size_t>(m_indices[i])]);
        }

        virtual const IntVector &getIndices() const { return m_indices; }
        virtual int getTriangleCount() const { return m_triangleCount; }

    private:
        int       m_triangleCount;
        IntVector m_indices;
    };

    const ShaderTemplate *defaultFetchShaderTemplate(const char *name) { return ShaderTemplateList::fetch(name); }
    bool g_loggedMissingTextureRenderer = false;
    const void *defaultFetchTextureRendererTemplate(const CrcLowerString &name)
    {
        if (!g_loggedMissingTextureRenderer)
        {
            g_loggedMissingTextureRenderer = true;
            Log::write("UNIMPLEMENTED TextureRendererList::fetch (clientTextureRenderer is outside the skeletal mesh package): texture renderer template [%s] "
                       "and every later one resolve to null", name.getString());
        }
        return nullptr;
    }
    void defaultReleaseTextureRendererTemplate(const void *) {}
    void defaultAddTextureRendererCustomizationVariables(const void *, CustomizationDataAccess &) {}
    bool g_loggedMissingCreateAppearance = false;
    Appearance *defaultCreateAppearance(const SkeletalMeshGeneratorTemplate &meshGeneratorTemplate)
    {
        if (!g_loggedMissingCreateAppearance)
        {
            g_loggedMissingCreateAppearance = true;
            Log::write("UNIMPLEMENTED SkeletalMeshGeneratorTemplate::createAppearance (the SkeletalAppearanceTemplate of the skeletal appearance library is not installed): "
                       "mesh generator [%s] and every later one create no appearance", meshGeneratorTemplate.getName().getString());
        }
        return nullptr;
    }
}

const ShaderTemplate *(*MeshAssetServices::fetchShaderTemplate)(const char *) = defaultFetchShaderTemplate;
const void *(*MeshAssetServices::fetchTextureRendererTemplate)(const CrcLowerString &) = defaultFetchTextureRendererTemplate;
void (*MeshAssetServices::releaseTextureRendererTemplate)(const void *) = defaultReleaseTextureRendererTemplate;
void (*MeshAssetServices::addTextureRendererCustomizationVariables)(const void *, CustomizationDataAccess &) = defaultAddTextureRendererCustomizationVariables;
Appearance *(*MeshAssetServices::createAppearance)(const SkeletalMeshGeneratorTemplate &) = defaultCreateAppearance;

// ======================================================================================================================
// BlendTarget
// ======================================================================================================================

// the memory block element is 0x34 bytes
SkeletalMeshGeneratorTemplate::BlendTarget::BlendTarget() {}

// static applyVectorDeformation: per entry, dest += weight * delta.
//   x87: the three products stay on the FPU stack (53-bit exact), but the z product is spilled to a float temporary ([ebp-4]) before it is added:
//   dest.x = float(w*dx + dest.x)   dest.y = float(w*dy + dest.y)   dest.z = float(double(float(w*dz)) + dest.z)
void SkeletalMeshGeneratorTemplate::BlendTarget::applyVectorDeformation(float weight, const std::vector<BlendVector> &blendVectors, Vector *destVectors)
{
    for (std::vector<BlendVector>::const_iterator it = blendVectors.begin(); it != blendVectors.end(); ++it)
    {
        Vector &dest = destVectors[it->m_index];
        const double px = d(weight) * d(it->m_deltaVector.x);
        const double py = d(weight) * d(it->m_deltaVector.y);
        const float  pz = f(d(weight) * d(it->m_deltaVector.z));
        dest.x = f(px + d(dest.x));
        dest.y = f(py + d(dest.y));
        dest.z = f(d(pz) + d(dest.z));
    }
}

void SkeletalMeshGeneratorTemplate::BlendTarget::applyPositionDeformation(float weight, Vector *destPositions, int) const { applyVectorDeformation(weight, m_positions, destPositions); }
void SkeletalMeshGeneratorTemplate::BlendTarget::applyNormalDeformation(float weight, Vector *destNormals, int) const { applyVectorDeformation(weight, m_normals, destNormals); }

// the same arithmetic on the Dot3Vector (stride 0x10) array
void SkeletalMeshGeneratorTemplate::BlendTarget::applyDot3VectorDeformation(float weight, std::vector<Dot3Vector> &dot3Vectors) const
{
    for (std::vector<BlendVector>::const_iterator it = m_dot3Vectors.begin(); it != m_dot3Vectors.end(); ++it)
    {
        Vector &dest = dot3Vectors[static_cast<size_t>(it->m_index)].m_dot3Vector;
        const double px = d(weight) * d(it->m_deltaVector.x);
        const double py = d(weight) * d(it->m_deltaVector.y);
        const float  pz = f(d(weight) * d(it->m_deltaVector.z));
        dest.x = f(px + d(dest.x));
        dest.y = f(py + d(dest.y));
        dest.z = f(d(pz) + d(dest.z));
    }
}

void SkeletalMeshGeneratorTemplate::BlendTarget::applyHardpointDeformation(float weight, std::vector<Vector> &hardpointPositions, std::vector<Quaternion> &hardpointRotations) const
{
    if (m_hardpointTargets)
        for (std::vector<HardpointTarget>::const_iterator it = m_hardpointTargets->begin(); it != m_hardpointTargets->end(); ++it)
            it->applyHardpointDeformation(weight, hardpointPositions, hardpointRotations);
}

// position += weight * delta (all three products stay in extended precision, only the sums are stored)
//   rotation = Quaternion::identity.slerp(deltaRotation, weight) * rotation  (slerp, operator*)
void SkeletalMeshGeneratorTemplate::BlendTarget::HardpointTarget::applyHardpointDeformation(float weight, std::vector<Vector> &hardpointPositions,
                                                                                            std::vector<Quaternion> &hardpointRotations) const
{
    Vector &position = hardpointPositions[static_cast<size_t>(m_dynamicHardpointIndex)];
    position.x = f(d(weight) * d(m_deltaPosition.x) + d(position.x));
    position.y = f(d(weight) * d(m_deltaPosition.y) + d(position.y));
    position.z = f(d(weight) * d(m_deltaPosition.z) + d(position.z));
    const Quaternion fractionalDeltaRotation = Quaternion::identity.slerp(m_deltaRotation, weight);
    Quaternion &rotation = hardpointRotations[static_cast<size_t>(m_dynamicHardpointIndex)];
    rotation = fractionalDeltaRotation * rotation;
}

// INFO { int32 positionCount, int32 normalCount, string name } POSN { (int32 index, vector) * positionCount } NORM { ... }   (shared by 0001-0004)
void SkeletalMeshGeneratorTemplate::BlendTarget::loadInfoPositionsNormals(Iff &iff)
{
    SkelIff::enterChunk(iff, TAG_INFO);
    const int positionCount = iff.read_int32();
    const int normalCount = iff.read_int32();
    const std::string blendTargetName = iff.read_string();
    m_customizationVariablePathName = "/shared_owner/";
    m_customizationVariablePathName += blendTargetName;
    SkelIff::exitChunk(iff);

    if (SkelIff::enterOptionalChunk(iff, TAG_POSN))
    {
        m_positions.reserve(static_cast<size_t>(positionCount));
        for (int i = 0; i < positionCount; ++i)
        {
            const int index = iff.read_int32();
            const Vector vector = SkelIff::readVector(iff);
            m_positions.push_back(BlendVector(index, vector));
        }
        SkelIff::exitChunk(iff);
    }
    if (SkelIff::enterOptionalChunk(iff, TAG_NORM))
    {
        m_normals.reserve(static_cast<size_t>(normalCount));
        for (int i = 0; i < normalCount; ++i)
        {
            const int index = iff.read_int32();
            const Vector vector = SkelIff::readVector(iff);
            m_normals.push_back(BlendVector(index, vector));
        }
        SkelIff::exitChunk(iff);
    }
}

// HPTS { int16 count, (int16 dynamicHardpointIndex, vector deltaPosition, quaternion deltaRotation) * count }
static void loadBlendTargetHardpoints(Iff &iff, std::unique_ptr<std::vector<SkeletalMeshGeneratorTemplate::BlendTarget::HardpointTarget> > &targets)
{
    if (SkelIff::enterOptionalChunk(iff, TAG_HPTS))
    {
        const int hardpointCount = static_cast<int>(iff.read_int16());
        targets.reset(new std::vector<SkeletalMeshGeneratorTemplate::BlendTarget::HardpointTarget>());
        targets->reserve(static_cast<size_t>(hardpointCount));
        for (int i = 0; i < hardpointCount; ++i)
        {
            const int dynamicHardpointIndex = static_cast<int>(iff.read_int16());
            const Vector deltaPosition = SkelIff::readVector(iff);
            const Quaternion deltaRotation = SkelIff::readQuaternion(iff);
            targets->push_back(SkeletalMeshGeneratorTemplate::BlendTarget::HardpointTarget(dynamicHardpointIndex, deltaPosition, deltaRotation));
        }
        SkelIff::exitChunk(iff);
    }
}

void SkeletalMeshGeneratorTemplate::BlendTarget::load_0001(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_BLT);
    loadInfoPositionsNormals(iff);
    SkelIff::exitForm(iff);
}

void SkeletalMeshGeneratorTemplate::BlendTarget::load_0003(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_BLT);
    loadInfoPositionsNormals(iff);
    loadBlendTargetHardpoints(iff, m_hardpointTargets);
    SkelIff::exitForm(iff);
}

void SkeletalMeshGeneratorTemplate::BlendTarget::load_0004(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_BLT);
    loadInfoPositionsNormals(iff);
    if (SkelIff::enterOptionalChunk(iff, TAG_DOT3))
    {
        if (!GraphicsOptionTags::get(TAG_DOT3))
            iff.exitChunk();                                  // chunk skipped without being read
        else
        {
            const int dot3VectorCount = iff.read_int32();
            m_dot3Vectors.reserve(static_cast<size_t>(dot3VectorCount));
            for (int i = 0; i < dot3VectorCount; ++i)
            {
                const int index = iff.read_int32();
                const Vector vector = SkelIff::readVector(iff);
                m_dot3Vectors.push_back(BlendVector(index, vector));
            }
            SkelIff::exitChunk(iff);
        }
    }
    loadBlendTargetHardpoints(iff, m_hardpointTargets);
    SkelIff::exitForm(iff);
}

// ======================================================================================================================
// PerShaderData
// ======================================================================================================================

SkeletalMeshGeneratorTemplate::PerShaderData::PerShaderData() : m_shaderTemplate(nullptr), m_vertexCount(0) {}

SkeletalMeshGeneratorTemplate::PerShaderData::~PerShaderData()
{
    if (m_shaderTemplate)
    {
        m_shaderTemplate->release();
        m_shaderTemplate = nullptr;
    }
}

// Shared tail of load_0002 / load_0004: TXCI (texture coordinate set dimensionalities), TCSF / TCSD (data), PRIM (draw primitives)
void SkeletalMeshGeneratorTemplate::PerShaderData::loadTextureCoordinatesAndPrimitives(Iff &iff, const std::vector<Vector> &positions, int &zeroAreaTriCount,
                                                                                       int textureCoordinateSetCount)
{
    if (SkelIff::enterOptionalChunk(iff, TAG_TXCI))
    {
        textureCoordinateSetCount = iff.read_int32();
        m_textureCoordinateSetDimensionality.reserve(static_cast<size_t>(textureCoordinateSetCount));
        for (int i = 0; i < textureCoordinateSetCount; ++i)
            m_textureCoordinateSetDimensionality.push_back(iff.read_int32());
        SkelIff::exitChunk(iff);
    }
    if (SkelIff::enterOptionalForm(iff, TAG_TCSF))
    {
        m_textureCoordinateSetData.resize(static_cast<size_t>(textureCoordinateSetCount));
        for (int i = 0; i < textureCoordinateSetCount; ++i)
        {
            SkelIff::enterChunk(iff, TAG_TCSD);
            std::vector<float> &tcSetData = m_textureCoordinateSetData[static_cast<size_t>(i)];
            const size_t arraySize = static_cast<size_t>(m_vertexCount * m_textureCoordinateSetDimensionality[static_cast<size_t>(i)]);
            tcSetData.reserve(arraySize);
            for (size_t j = 0; j < arraySize; ++j)
                tcSetData.push_back(iff.read_float());
            SkelIff::exitChunk(iff);
        }
        SkelIff::exitForm(iff);
    }
    SkelIff::enterForm(iff, TAG_PRIM);
    SkelIff::enterChunk(iff, TAG_INFO);
    const int primitiveCount = iff.read_int32();
    SkelIff::exitChunk(iff);
    m_drawPrimitives.reserve(static_cast<size_t>(primitiveCount));
    for (int i = 0; i < primitiveCount; ++i)
    {
        const Tag current = iff.getCurrentName();
        if (current == TAG_ITL)
        {
            std::unique_ptr<IndexedTriListPrimitive> primitive(new IndexedTriListPrimitive());
            primitive->load_0002(iff, positions, m_positionIndices, zeroAreaTriCount);
            m_drawPrimitives.push_back(std::move(primitive));
        }
        else if (current == TAG_OITL)
        {
            std::unique_ptr<OccludedIndexedTriListPrimitive> primitive(new OccludedIndexedTriListPrimitive());
            primitive->load_0002(iff, positions, m_positionIndices, zeroAreaTriCount);
            m_drawPrimitives.push_back(std::move(primitive));
        }
        else
            throw SkeletalAnimationError("unsupported draw primitive [" + SkelIff::describe(current) + "]");
    }
    SkelIff::exitForm(iff);          // PRIM
}

// shared by both loaders: VDCL { (a, r, g, b) * vertexCount }
static void loadDiffuseColors(Iff &iff, int vertexCount, std::vector<PackedArgb> &colors)
{
    colors.reserve(static_cast<size_t>(vertexCount));
    for (int i = 0; i < vertexCount; ++i)
    {
        const uint8_t a = iff.read_uint8();
        const uint8_t r = iff.read_uint8();
        const uint8_t g = iff.read_uint8();
        const uint8_t b = iff.read_uint8();
        colors.push_back(PackedArgb(a, r, g, b));
    }
}

void SkeletalMeshGeneratorTemplate::PerShaderData::load_0002(Iff &iff, const std::vector<Vector> &positions, int &zeroAreaTriCount)
{
    SkelIff::enterForm(iff, TAG_PSDT);
    SkelIff::enterChunk(iff, TAG_NAME);
    m_shaderTemplateName = iff.read_string();
    SkelIff::exitChunk(iff);
    SkelIff::enterChunk(iff, TAG_PIDX);
    m_vertexCount = iff.read_int32();
    m_positionIndices.reserve(static_cast<size_t>(m_vertexCount));
    for (int i = 0; i < m_vertexCount; ++i)
        m_positionIndices.push_back(iff.read_int32());
    SkelIff::exitChunk(iff);
    if (SkelIff::enterOptionalChunk(iff, TAG_NIDX))
    {
        m_normalIndices.reserve(static_cast<size_t>(m_vertexCount));
        for (int i = 0; i < m_vertexCount; ++i)
            m_normalIndices.push_back(iff.read_int32());
        SkelIff::exitChunk(iff);
    }
    if (SkelIff::enterOptionalChunk(iff, TAG_VDCL))
    {
        loadDiffuseColors(iff, m_vertexCount, m_diffuseColors);
        SkelIff::exitChunk(iff);
    }
    loadTextureCoordinatesAndPrimitives(iff, positions, zeroAreaTriCount, 0);
    SkelIff::exitForm(iff);          // PSDT
}

void SkeletalMeshGeneratorTemplate::PerShaderData::load_0004(Iff &iff, const std::vector<Vector> &positions, int &zeroAreaTriCount)
{
    SkelIff::enterForm(iff, TAG_PSDT);
    SkelIff::enterChunk(iff, TAG_NAME);
    m_shaderTemplateName = iff.read_string();
    SkelIff::exitChunk(iff);
    SkelIff::enterChunk(iff, TAG_PIDX);
    m_vertexCount = iff.read_int32();
    m_positionIndices.reserve(static_cast<size_t>(m_vertexCount));
    for (int i = 0; i < m_vertexCount; ++i)
        m_positionIndices.push_back(iff.read_int32());
    SkelIff::exitChunk(iff);
    if (SkelIff::enterOptionalChunk(iff, TAG_NIDX))
    {
        m_normalIndices.reserve(static_cast<size_t>(m_vertexCount));
        for (int i = 0; i < m_vertexCount; ++i)
            m_normalIndices.push_back(iff.read_int32());
        SkelIff::exitChunk(iff);
    }
    if (SkelIff::enterOptionalChunk(iff, TAG_DOT3))
    {
        if (!GraphicsOptionTags::get(TAG_DOT3))
            iff.exitChunk();
        else
        {
            m_dot3VectorIndices.reserve(static_cast<size_t>(m_vertexCount));
            for (int i = 0; i < m_vertexCount; ++i)
                m_dot3VectorIndices.push_back(iff.read_int32());
            SkelIff::exitChunk(iff);
        }
    }
    if (SkelIff::enterOptionalChunk(iff, TAG_VDCL))
    {
        loadDiffuseColors(iff, m_vertexCount, m_diffuseColors);
        SkelIff::exitChunk(iff);
    }
    loadTextureCoordinatesAndPrimitives(iff, positions, zeroAreaTriCount, 0);
    SkelIff::exitForm(iff);          // PSDT
}

// Warning + false when the shader template cannot be loaded
bool SkeletalMeshGeneratorTemplate::PerShaderData::isCollidableShaderTemplate() const
{
    if (!m_shaderTemplate)
        preloadAssets();
    if (m_shaderTemplate)
        return m_shaderTemplate->isCollidable();
    Warning("SkeletalMeshGeneratorTemplate::PerShaderData::isCollidableShaderTemplate(): could not load shader template [%s], reporting as collidable.",
            m_shaderTemplateName.c_str());
    return false;
}

void SkeletalMeshGeneratorTemplate::PerShaderData::preloadAssets() const
{
    const ShaderTemplate *const last = m_shaderTemplate;
    m_shaderTemplate = MeshAssetServices::fetchShaderTemplate ? MeshAssetServices::fetchShaderTemplate(m_shaderTemplateName.c_str()) : nullptr;
    if (last)
        last->release();
}

void SkeletalMeshGeneratorTemplate::PerShaderData::garbageCollect() const
{
    if (m_shaderTemplate)
    {
        m_shaderTemplate->release();
        m_shaderTemplate = nullptr;
    }
}

void SkeletalMeshGeneratorTemplate::PerShaderData::addPerShaderData(MeshConstructionHelper &outputMesh, int firstPositionIndex, int firstNormalIndex,
                                                                    const std::vector<Dot3Vector> *dot3Vectors, const std::vector<bool> &combinationOccluded,
                                                                    MeshConstructionHelper::PerShaderData *&outputMeshPsd) const
{
    outputMeshPsd = outputMesh.addShaderTemplate(m_shaderTemplateName.c_str());
    const unsigned outputVertexFlags = MeshConstructionHelper::SVF_xyz | (m_normalIndices.empty() ? 0u : static_cast<unsigned>(MeshConstructionHelper::SVF_normal)) |
                                       (m_diffuseColors.empty() ? 0u : static_cast<unsigned>(MeshConstructionHelper::SVF_argb));
    outputMesh.setVertexFormat(outputMeshPsd, outputVertexFlags);

    const int textureCoordinateSetCount = static_cast<int>(m_textureCoordinateSetDimensionality.size());
    const bool hasDot3 = !m_dot3VectorIndices.empty() && dot3Vectors != nullptr;
    outputMesh.setTextureCoordinateSetCount(outputMeshPsd, textureCoordinateSetCount + (hasDot3 ? 1 : 0));
    for (int j = 0; j < textureCoordinateSetCount; ++j)
        outputMesh.setTextureCoordinateDimensionality(outputMeshPsd, j, m_textureCoordinateSetDimensionality[static_cast<size_t>(j)]);
    if (hasDot3)
        outputMesh.setTextureCoordinateDimensionality(outputMeshPsd, textureCoordinateSetCount, 4);

    const int firstShaderVertexIndex = outputMesh.getNextNewVertexIndex(outputMeshPsd);
    for (int localVertexIndex = 0; localVertexIndex < m_vertexCount; ++localVertexIndex)
    {
        const size_t local = static_cast<size_t>(localVertexIndex);
        const int outputVertexIndex = firstShaderVertexIndex + localVertexIndex;
        outputMesh.addVertexPosition(outputMeshPsd, firstPositionIndex + m_positionIndices[local]);
        if (!m_normalIndices.empty())
            outputMesh.setVertexNormal(outputMeshPsd, outputVertexIndex, firstNormalIndex + m_normalIndices[local]);
        if (!m_diffuseColors.empty())
            outputMesh.setVertexColor(outputMeshPsd, outputVertexIndex, m_diffuseColors[local]);
        for (int tcSetIndex = 0; tcSetIndex < textureCoordinateSetCount; ++tcSetIndex)
        {
            const std::vector<float> &tcsData = m_textureCoordinateSetData[static_cast<size_t>(tcSetIndex)];
            switch (m_textureCoordinateSetDimensionality[static_cast<size_t>(tcSetIndex)])
            {
                case 1:
                    outputMesh.setTextureCoordinates(outputMeshPsd, outputVertexIndex, tcSetIndex, tcsData[local]);
                    break;
                case 2:
                    outputMesh.setTextureCoordinates(outputMeshPsd, outputVertexIndex, tcSetIndex, tcsData[2 * local], tcsData[2 * local + 1]);
                    break;
                case 3:
                    outputMesh.setTextureCoordinates(outputMeshPsd, outputVertexIndex, tcSetIndex, tcsData[3 * local], tcsData[3 * local + 1], tcsData[3 * local + 2]);
                    break;
                default:
                    Fatal("unsupported texture coordinate set dimensionality [%d]", m_textureCoordinateSetDimensionality[static_cast<size_t>(tcSetIndex)]);
                    throw SkeletalAnimationError("unsupported texture coordinate set dimensionality");
            }
        }
        if (hasDot3)
        {
            const Dot3Vector &dot3Vector = (*dot3Vectors)[static_cast<size_t>(m_dot3VectorIndices[local])];
            outputMesh.setTextureCoordinates(outputMeshPsd, outputVertexIndex, textureCoordinateSetCount, dot3Vector.m_dot3Vector.x, dot3Vector.m_dot3Vector.y,
                                             dot3Vector.m_dot3Vector.z, dot3Vector.m_flipState);
        }
    }
    for (size_t i = 0; i < m_drawPrimitives.size(); ++i)
        m_drawPrimitives[i]->addPrimitiveData(outputMesh, outputMeshPsd, firstShaderVertexIndex, combinationOccluded);
}

void SkeletalMeshGeneratorTemplate::PerShaderData::collectTriangleIndices(IntVector &triangleIndices) const
{
    for (size_t i = 0; i < m_drawPrimitives.size(); ++i)
        if (m_drawPrimitives[i])
            m_drawPrimitives[i]->collectTriangleIndices(m_positionIndices, triangleIndices);
}

// ======================================================================================================================
// TextureRendererHeader
// ======================================================================================================================

SkeletalMeshGeneratorTemplate::TextureRendererHeader::~TextureRendererHeader()
{
    if (m_textureRendererTemplate)
    {
        if (MeshAssetServices::releaseTextureRendererTemplate)
            MeshAssetServices::releaseTextureRendererTemplate(m_textureRendererTemplate);
        m_textureRendererTemplate = nullptr;
    }
}

void SkeletalMeshGeneratorTemplate::TextureRendererHeader::preloadAssets() const
{
    const void *const last = m_textureRendererTemplate;
    m_textureRendererTemplate = MeshAssetServices::fetchTextureRendererTemplate ? MeshAssetServices::fetchTextureRendererTemplate(m_textureRendererTemplateName) : nullptr;
    if (last && MeshAssetServices::releaseTextureRendererTemplate)
        MeshAssetServices::releaseTextureRendererTemplate(last);
}

void SkeletalMeshGeneratorTemplate::TextureRendererHeader::garbageCollect() const
{
    if (m_textureRendererTemplate)
    {
        if (MeshAssetServices::releaseTextureRendererTemplate)
            MeshAssetServices::releaseTextureRendererTemplate(m_textureRendererTemplate);
        m_textureRendererTemplate = nullptr;
    }
}

// ======================================================================================================================
// SkeletalMeshGeneratorTemplate
// ======================================================================================================================

// the shared blend weight rule, see the header
bool SkeletalMeshGeneratorTemplate::computeBlendWeight(int blendValue, float &weight)
{
    const double product = static_cast<double>(blendValue) * static_cast<double>(kBlendWeightScale);       // fild; fmul dword
    weight = static_cast<float>(product);                                                                 // fst dword [temp]: the stack value stays unrounded
    return product > static_cast<double>(kApplyWeightThreshold) || weight < -kApplyWeightThreshold;
}

void SkeletalMeshGeneratorTemplate::install()
{
    if (s_installed)
        return;
    MeshGeneratorTemplateList::registerMeshGeneratorTemplate(TAG_SKMG, create, true, TemporaryCrcString("mgn", false));
    s_perShaderDataScratchpad = new std::vector<MeshConstructionHelper::PerShaderData *>();
    s_combinationsOccluded = new std::vector<bool>();
    s_meshConstructionHelper = new MeshConstructionHelper();
    s_blendedDot3Vectors = new std::vector<Dot3Vector>();
    s_installed = true;
    ExitChain::add(SkeletalMeshGeneratorTemplate::remove, "SkeletalMeshGeneratorTemplate");
}

void SkeletalMeshGeneratorTemplate::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    delete s_blendedDot3Vectors;        s_blendedDot3Vectors = nullptr;
    delete s_meshConstructionHelper;    s_meshConstructionHelper = nullptr;
    delete s_combinationsOccluded;      s_combinationsOccluded = nullptr;
    delete s_perShaderDataScratchpad;   s_perShaderDataScratchpad = nullptr;
    if (MeshGeneratorTemplateList::isInstalled())
        MeshGeneratorTemplateList::deregisterMeshGeneratorTemplate(TAG_SKMG);
}

bool SkeletalMeshGeneratorTemplate::isInstalled() { return s_installed; }

MeshGeneratorTemplate *SkeletalMeshGeneratorTemplate::create(Iff *iff, const CrcString &name) { return new SkeletalMeshGeneratorTemplate(iff, name); }

void SkeletalMeshGeneratorTemplate::asynchronousLoadCallback(void *data) { static_cast<SkeletalMeshGeneratorTemplate *>(data)->asynchronousLoadCallback(); }

SkeletalMeshGeneratorTemplate::SkeletalMeshGeneratorTemplate(Iff *iff, const CrcString &name)
    : BasicMeshGeneratorTemplate(name), m_isLoaded(false), m_asynchronousLoadInProgress(false), m_uninitializedMeshGenerators(nullptr),
      m_maxTransformsPerVertex(0), m_maxTransformsPerShader(0), m_occlusionLayer(-1), m_zeroAreaTriangleCount(0), m_loadedVersion(0)
{
    if (iff)
        load(*iff);
}

SkeletalMeshGeneratorTemplate::~SkeletalMeshGeneratorTemplate()
{
    delete m_uninitializedMeshGenerators;
    if (!m_isLoaded && MeshAsynchronousLoader::remove)
        MeshAsynchronousLoader::remove(asynchronousLoadCallback, this);
}

void SkeletalMeshGeneratorTemplate::load(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_SKMG);
    const Tag version = iff.getCurrentName();
    m_loadedVersion = version;
    if (version == TAG_0002)
        load_0002(iff);
    else if (version == TAG_0003)
        load_0003(iff);
    else if (version == TAG_0004)
        load_0004(iff);
    else
        throw SkeletalAnimationError("Unsupported SkeletalMeshGeneratorTemplate version [" + SkelIff::describe(version) + "]");
    SkelIff::exitForm(iff);

    // grow the shared scratch buffers to this template's needs (cannot shrink)
    if (m_transformNames.size() > s_localToOutputTransformIndices.size())
        s_localToOutputTransformIndices.resize(m_transformNames.size());
    if (m_dynamicHardpoints)
    {
        const size_t dynamicHardpointCount = m_dynamicHardpoints->size();
        if (dynamicHardpointCount > s_dynamicHardpointPositions.size())
        {
            s_dynamicHardpointPositions.resize(dynamicHardpointCount);
            s_dynamicHardpointRotations.resize(dynamicHardpointCount);
        }
    }

    preloadAssets();                  // vtable slot 2
    m_isLoaded = true;
}

// Reads INFO .. NORM (identical in every version); returns the counts the later chunks need
void SkeletalMeshGeneratorTemplate::loadCommonPrefix(Iff &iff, Tag version, int &occlusionZoneCount, int &occlusionZoneCombinationCount, int &zonesThisOccludesCount,
                                                     int &perShaderDataCount, int &blendTargetCount)
{
    SkelIff::enterForm(iff, version);
    SkelIff::enterChunk(iff, TAG_INFO);
    m_maxTransformsPerVertex = iff.read_int32();
    m_maxTransformsPerShader = iff.read_int32();
    const int skeletonTemplateNameCount = iff.read_int32();
    const int transformNameCount = iff.read_int32();
    const int positionCount = iff.read_int32();
    const int transformWeightDataCount = iff.read_int32();
    const int normalCount = iff.read_int32();
    perShaderDataCount = iff.read_int32();
    blendTargetCount = iff.read_int32();
    occlusionZoneCount = static_cast<int>(iff.read_int16());
    occlusionZoneCombinationCount = static_cast<int>(iff.read_int16());
    zonesThisOccludesCount = static_cast<int>(iff.read_int16());
    m_occlusionLayer = static_cast<int>(iff.read_int16());
    SkelIff::exitChunk(iff);

    SkelIff::enterChunk(iff, TAG_SKTM);
    m_skeletonTemplateNames.reserve(static_cast<size_t>(skeletonTemplateNameCount));
    for (int i = 0; i < skeletonTemplateNameCount; ++i)
        m_skeletonTemplateNames.push_back(CrcLowerString(iff.read_string().c_str()));
    SkelIff::exitChunk(iff);

    SkelIff::enterChunk(iff, TAG_XFNM);
    m_transformNames.reserve(static_cast<size_t>(transformNameCount));
    for (int i = 0; i < transformNameCount; ++i)
        m_transformNames.push_back(CrcLowerString(iff.read_string().c_str()));
    SkelIff::exitChunk(iff);

    SkelIff::enterChunk(iff, TAG_POSN);
    m_positions.reserve(static_cast<size_t>(positionCount));
    for (int i = 0; i < positionCount; ++i)
        m_positions.push_back(SkelIff::readVector(iff));
    SkelIff::exitChunk(iff);

    SkelIff::enterChunk(iff, TAG_TWHD);
    m_transformWeightCounts.reserve(static_cast<size_t>(positionCount));
    for (int i = 0; i < positionCount; ++i)
        m_transformWeightCounts.push_back(iff.read_int32());
    SkelIff::exitChunk(iff);

    SkelIff::enterChunk(iff, TAG_TWDT);
    m_transformWeightData.reserve(static_cast<size_t>(transformWeightDataCount));
    for (int i = 0; i < transformWeightDataCount; ++i)
    {
        const int transformIndex = iff.read_int32();
        const float transformWeight = iff.read_float();
        m_transformWeightData.push_back(TransformWeightData(transformIndex, transformWeight));
    }
    SkelIff::exitChunk(iff);

    if (SkelIff::enterOptionalChunk(iff, TAG_NORM))
    {
        m_normals.reserve(static_cast<size_t>(normalCount));
        for (int i = 0; i < normalCount; ++i)
            m_normals.push_back(SkelIff::readVector(iff));
        SkelIff::exitChunk(iff);
    }
}

// OZN / FOZC / OZC / ZTO: occlusion zone names are registered process wide and the local indices are translated to the system ids
void SkeletalMeshGeneratorTemplate::loadOcclusionZones(Iff &iff, int occlusionZoneCount, int occlusionZoneCombinationCount, int zonesThisOccludesCount)
{
    IntVector occlusionZoneIds;
    if (occlusionZoneCount)
    {
        OcclusionZoneSet::CrcLowerStringVector occlusionZoneNames;
        occlusionZoneNames.reserve(static_cast<size_t>(occlusionZoneCount));
        SkelIff::enterChunk(iff, TAG_OZN);
        for (int i = 0; i < occlusionZoneCount; ++i)
            occlusionZoneNames.push_back(std::shared_ptr<CrcLowerString>(new CrcLowerString(iff.read_string().c_str())));
        SkelIff::exitChunk(iff);
        OcclusionZoneSet::registerOcclusionZones(occlusionZoneNames, occlusionZoneIds);
    }
    if (SkelIff::enterOptionalChunk(iff, TAG_FOZC))
    {
        m_fullyOccludedZoneCombination.reset(new IntVector());
        const size_t count = static_cast<size_t>(iff.read_uint16());
        m_fullyOccludedZoneCombination->reserve(count);
        for (size_t i = 0; i < count; ++i)
        {
            const int localOzIndex = static_cast<int>(iff.read_int16());
            m_fullyOccludedZoneCombination->push_back(occlusionZoneIds.at(static_cast<size_t>(localOzIndex)));
        }
        SkelIff::exitChunk(iff);
    }
    if (occlusionZoneCombinationCount)
    {
        m_occlusionZoneCombinations.resize(static_cast<size_t>(occlusionZoneCombinationCount));
        SkelIff::enterChunk(iff, TAG_OZC);
        for (int i = 0; i < occlusionZoneCombinationCount; ++i)
        {
            const int combinationZoneCount = static_cast<int>(iff.read_int16());
            IntVector &combination = m_occlusionZoneCombinations[static_cast<size_t>(i)];
            combination.reserve(static_cast<size_t>(combinationZoneCount));
            for (int ozIndex = 0; ozIndex < combinationZoneCount; ++ozIndex)
            {
                const int localOzIndex = static_cast<int>(iff.read_int16());
                combination.push_back(occlusionZoneIds.at(static_cast<size_t>(localOzIndex)));
            }
        }
        SkelIff::exitChunk(iff);
    }
    if (zonesThisOccludesCount)
    {
        SkelIff::enterChunk(iff, TAG_ZTO);
        m_zonesThisOccludes.reserve(static_cast<size_t>(zonesThisOccludesCount));
        for (int i = 0; i < zonesThisOccludesCount; ++i)
        {
            const int localOzIndex = static_cast<int>(iff.read_int16());
            m_zonesThisOccludes.push_back(occlusionZoneIds.at(static_cast<size_t>(localOzIndex)));
        }
        SkelIff::exitChunk(iff);
    }
}

// TRTS { INFO { int32 headerCount, int32 entryCount } (TRT { string name, int32 affectedShaderCount, (int32 shaderIndex, uint32 shaderTextureTag) * n }) * headerCount }
void SkeletalMeshGeneratorTemplate::loadTextureRenderers(Iff &iff)
{
    if (!SkelIff::enterOptionalForm(iff, TAG_TRTS))
        return;
    SkelIff::enterChunk(iff, TAG_INFO);
    const int headerCount = iff.read_int32();
    const int entryCount = iff.read_int32();
    SkelIff::exitChunk(iff);
    m_textureRendererHeaders.reset(new std::vector<std::unique_ptr<TextureRendererHeader> >());
    m_textureRendererHeaders->reserve(static_cast<size_t>(headerCount));
    m_textureRendererEntries.reset(new std::vector<TextureRendererEntry>());
    m_textureRendererEntries->reserve(static_cast<size_t>(entryCount));
    int currentEntryIndex = 0;
    for (int i = 0; i < headerCount; ++i)
    {
        SkelIff::enterChunk(iff, TAG_TRT);
        const std::string textureRendererTemplateName = iff.read_string();
        const int affectedShaderCount = iff.read_int32();
        m_textureRendererHeaders->push_back(std::unique_ptr<TextureRendererHeader>(new TextureRendererHeader(textureRendererTemplateName.c_str(), affectedShaderCount, currentEntryIndex)));
        for (int affectedShaderIndex = 0; affectedShaderIndex < affectedShaderCount; ++affectedShaderIndex, ++currentEntryIndex)
        {
            const int shaderIndex = iff.read_int32();
            const Tag shaderTextureTag = static_cast<Tag>(iff.read_uint32());
            m_textureRendererEntries->push_back(TextureRendererEntry(shaderIndex, shaderTextureTag));
        }
        SkelIff::exitChunk(iff);
    }
    SkelIff::exitForm(iff);
}

// HPTS content (STAT / DYN chunk)
void SkeletalMeshGeneratorTemplate::loadHardpoints(Iff &iff, std::vector<std::unique_ptr<Hardpoint> > &hardpoints)
{
    const int hardpointCount = static_cast<int>(iff.read_int16());
    hardpoints.reserve(hardpoints.size() + static_cast<size_t>(hardpointCount));
    for (int i = 0; i < hardpointCount; ++i)
    {
        const std::string hardpointName = iff.read_string();
        const std::string parentName = iff.read_string();
        const Quaternion rotation = SkelIff::readQuaternion(iff);
        const Vector position = SkelIff::readVector(iff);
        hardpoints.push_back(std::unique_ptr<Hardpoint>(new Hardpoint(hardpointName.c_str(), parentName.c_str(), position, rotation)));
    }
}

void SkeletalMeshGeneratorTemplate::load_0002(Iff &iff)
{
    int occlusionZoneCount = 0, occlusionZoneCombinationCount = 0, zonesThisOccludesCount = 0, perShaderDataCount = 0, blendTargetCount = 0;
    loadCommonPrefix(iff, TAG_0002, occlusionZoneCount, occlusionZoneCombinationCount, zonesThisOccludesCount, perShaderDataCount, blendTargetCount);
    if (blendTargetCount)
    {
        SkelIff::enterForm(iff, TAG_BLTS);
        m_blendTargets.reset(new std::vector<std::unique_ptr<BlendTarget> >());
        m_blendTargets->reserve(static_cast<size_t>(blendTargetCount));
        for (int i = 0; i < blendTargetCount; ++i)
        {
            m_blendTargets->push_back(std::unique_ptr<BlendTarget>(new BlendTarget()));
            m_blendTargets->back()->load_0002(iff);
        }
        SkelIff::exitForm(iff);
    }
    loadOcclusionZones(iff, occlusionZoneCount, occlusionZoneCombinationCount, zonesThisOccludesCount);
    m_perShaderData.reserve(static_cast<size_t>(perShaderDataCount));
    int zeroAreaTriCount = 0;
    for (int i = 0; i < perShaderDataCount; ++i)
    {
        m_perShaderData.push_back(std::unique_ptr<PerShaderData>(new PerShaderData()));
        m_perShaderData.back()->load_0002(iff, m_positions, zeroAreaTriCount);
    }
    m_zeroAreaTriangleCount += zeroAreaTriCount;
    loadTextureRenderers(iff);
    SkelIff::exitForm(iff);
}

// HPTS { STAT { hardpoints } DYN { hardpoints } } (0003 and 0004)
static void loadHardpointForm(Iff &iff, std::unique_ptr<std::vector<std::unique_ptr<SkeletalMeshGeneratorTemplate::Hardpoint> > > &staticHardpoints,
                              std::unique_ptr<std::vector<std::unique_ptr<SkeletalMeshGeneratorTemplate::Hardpoint> > > &dynamicHardpoints,
                              void (*loader)(Iff &, std::vector<std::unique_ptr<SkeletalMeshGeneratorTemplate::Hardpoint> > &))
{
    if (!SkelIff::enterOptionalForm(iff, TAG_HPTS))
        return;
    if (SkelIff::enterOptionalChunk(iff, TAG_STAT))
    {
        staticHardpoints.reset(new std::vector<std::unique_ptr<SkeletalMeshGeneratorTemplate::Hardpoint> >());
        loader(iff, *staticHardpoints);
        SkelIff::exitChunk(iff);
    }
    if (SkelIff::enterOptionalChunk(iff, TAG_DYN))
    {
        dynamicHardpoints.reset(new std::vector<std::unique_ptr<SkeletalMeshGeneratorTemplate::Hardpoint> >());
        loader(iff, *dynamicHardpoints);
        SkelIff::exitChunk(iff);
    }
    SkelIff::exitForm(iff);
}

void SkeletalMeshGeneratorTemplate::load_0003(Iff &iff)
{
    int occlusionZoneCount = 0, occlusionZoneCombinationCount = 0, zonesThisOccludesCount = 0, perShaderDataCount = 0, blendTargetCount = 0;
    loadCommonPrefix(iff, TAG_0003, occlusionZoneCount, occlusionZoneCombinationCount, zonesThisOccludesCount, perShaderDataCount, blendTargetCount);
    loadHardpointForm(iff, m_staticHardpoints, m_dynamicHardpoints, &SkeletalMeshGeneratorTemplate::loadHardpoints);
    if (blendTargetCount)
    {
        SkelIff::enterForm(iff, TAG_BLTS);
        m_blendTargets.reset(new std::vector<std::unique_ptr<BlendTarget> >());
        m_blendTargets->reserve(static_cast<size_t>(blendTargetCount));
        for (int i = 0; i < blendTargetCount; ++i)
        {
            m_blendTargets->push_back(std::unique_ptr<BlendTarget>(new BlendTarget()));
            m_blendTargets->back()->load_0003(iff);
        }
        SkelIff::exitForm(iff);
    }
    loadOcclusionZones(iff, occlusionZoneCount, occlusionZoneCombinationCount, zonesThisOccludesCount);
    m_perShaderData.reserve(static_cast<size_t>(perShaderDataCount));
    int zeroAreaTriCount = 0;
    for (int i = 0; i < perShaderDataCount; ++i)
    {
        m_perShaderData.push_back(std::unique_ptr<PerShaderData>(new PerShaderData()));
        m_perShaderData.back()->load_0003(iff, m_positions, zeroAreaTriCount);
    }
    m_zeroAreaTriangleCount += zeroAreaTriCount;
    loadTextureRenderers(iff);
    SkelIff::exitForm(iff);
}

void SkeletalMeshGeneratorTemplate::load_0004(Iff &iff)
{
    int occlusionZoneCount = 0, occlusionZoneCombinationCount = 0, zonesThisOccludesCount = 0, perShaderDataCount = 0, blendTargetCount = 0;
    loadCommonPrefix(iff, TAG_0004, occlusionZoneCount, occlusionZoneCombinationCount, zonesThisOccludesCount, perShaderDataCount, blendTargetCount);
    if (SkelIff::enterOptionalChunk(iff, TAG_DOT3))
    {
        if (!GraphicsOptionTags::get(TAG_DOT3))
            iff.exitChunk();
        else
        {
            const int dot3VectorCount = iff.read_int32();
            m_dot3Vectors.reset(new std::vector<Dot3Vector>());
            m_dot3Vectors->reserve(static_cast<size_t>(dot3VectorCount));
            for (int i = 0; i < dot3VectorCount; ++i)
            {
                const float x = iff.read_float();
                const float y = iff.read_float();
                const float z = iff.read_float();
                const float flipState = iff.read_float();
                m_dot3Vectors->push_back(Dot3Vector(x, y, z, flipState));
            }
            SkelIff::exitChunk(iff);
        }
    }
    loadHardpointForm(iff, m_staticHardpoints, m_dynamicHardpoints, &SkeletalMeshGeneratorTemplate::loadHardpoints);
    if (blendTargetCount)
    {
        SkelIff::enterForm(iff, TAG_BLTS);
        m_blendTargets.reset(new std::vector<std::unique_ptr<BlendTarget> >());
        m_blendTargets->reserve(static_cast<size_t>(blendTargetCount));
        for (int i = 0; i < blendTargetCount; ++i)
        {
            m_blendTargets->push_back(std::unique_ptr<BlendTarget>(new BlendTarget()));
            m_blendTargets->back()->load_0004(iff);
        }
        SkelIff::exitForm(iff);
    }
    loadOcclusionZones(iff, occlusionZoneCount, occlusionZoneCombinationCount, zonesThisOccludesCount);
    m_perShaderData.reserve(static_cast<size_t>(perShaderDataCount));
    int zeroAreaTriCount = 0;
    for (int i = 0; i < perShaderDataCount; ++i)
    {
        m_perShaderData.push_back(std::unique_ptr<PerShaderData>(new PerShaderData()));
        m_perShaderData.back()->load_0004(iff, m_positions, zeroAreaTriCount);
    }
    m_zeroAreaTriangleCount += zeroAreaTriCount;
    loadTextureRenderers(iff);
    SkelIff::exitForm(iff);
}

// loads the (previously empty) template from its file, then initialises the mesh generators created while it was unloaded
void SkeletalMeshGeneratorTemplate::asynchronousLoadCallback()
{
    try
    {
        const std::vector<uint8_t> bytes = SkelIff::readFile(getName().getString());
        Iff iff(bytes);
        load(iff);
    }
    catch (const SkeletalAnimationError &)
    {
        return;                      // "failed to load via iff": the template is left unloaded
    }
    m_asynchronousLoadInProgress = false;
    if (m_uninitializedMeshGenerators)
    {
        const std::vector<SkeletalMeshGenerator *> generators(*m_uninitializedMeshGenerators);
        for (size_t i = 0; i < generators.size(); ++i)
            generators[i]->create();
        delete m_uninitializedMeshGenerators;
        m_uninitializedMeshGenerators = nullptr;
    }
}

MeshGenerator *SkeletalMeshGeneratorTemplate::createMeshGenerator() const
{
    if (!m_isLoaded && !m_asynchronousLoadInProgress)
    {
        if (MeshAsynchronousLoader::isEnabled && MeshAsynchronousLoader::isEnabled() && MeshAsynchronousLoader::add)
        {
            m_asynchronousLoadInProgress = true;
            MeshAsynchronousLoader::add(getName().getString(), asynchronousLoadCallback, const_cast<SkeletalMeshGeneratorTemplate *>(this));
        }
        else
            const_cast<SkeletalMeshGeneratorTemplate *>(this)->asynchronousLoadCallback();
    }
    SkeletalMeshGenerator *const meshGenerator = new SkeletalMeshGenerator(this);
    meshGenerator->fetch();
    if (!m_isLoaded)
    {
        if (!m_uninitializedMeshGenerators)
            m_uninitializedMeshGenerators = new std::vector<SkeletalMeshGenerator *>();
        m_uninitializedMeshGenerators->push_back(meshGenerator);
    }
    return meshGenerator;
}

void SkeletalMeshGeneratorTemplate::preloadAssets() const
{
    for (size_t i = 0; i < m_perShaderData.size(); ++i)
        m_perShaderData[i]->preloadAssets();
    if (m_textureRendererHeaders)
        for (size_t i = 0; i < m_textureRendererHeaders->size(); ++i)
            (*m_textureRendererHeaders)[i]->preloadAssets();
}

void SkeletalMeshGeneratorTemplate::garbageCollect() const
{
    for (size_t i = 0; i < m_perShaderData.size(); ++i)
        m_perShaderData[i]->garbageCollect();
    if (m_textureRendererHeaders)
        for (size_t i = 0; i < m_textureRendererHeaders->size(); ++i)
            (*m_textureRendererHeaders)[i]->garbageCollect();
}

bool SkeletalMeshGeneratorTemplate::hasOnlyNonCollidableShaderTemplates() const
{
    for (size_t i = 0; i < m_perShaderData.size(); ++i)
        if (m_perShaderData[i]->isCollidableShaderTemplate())
            return false;
    return true;
}

int SkeletalMeshGeneratorTemplate::getBlendVariableCount() const { return m_blendTargets ? static_cast<int>(m_blendTargets->size()) : 0; }

const std::string &SkeletalMeshGeneratorTemplate::getBlendVariableName(int index) const
{
    return (*m_blendTargets)[static_cast<size_t>(index)]->getCustomizationVariablePathName();
}

int SkeletalMeshGeneratorTemplate::getTextureRendererTemplateCount() const { return m_textureRendererHeaders ? static_cast<int>(m_textureRendererHeaders->size()) : 0; }

// TextureRendererList::fetch(header name) -- the caller releases the result
const void *SkeletalMeshGeneratorTemplate::fetchTextureRendererTemplate(int index) const
{
    return MeshAssetServices::fetchTextureRendererTemplate((*m_textureRendererHeaders)[static_cast<size_t>(index)]->m_textureRendererTemplateName);
}

void SkeletalMeshGeneratorTemplate::applySkeletonModifications(const IntVector *blendValues, SkeletonHardpointSink &skeleton) const
{
    Transform hardpointToParent(Transform::IF_none);
    if (m_staticHardpoints)
        for (size_t i = 0; i < m_staticHardpoints->size(); ++i)
        {
            const Hardpoint &hardpoint = *(*m_staticHardpoints)[i];
            hardpoint.getRotation().getTransformPreserveTranslation(&hardpointToParent);
            hardpointToParent.setPosition_p(hardpoint.getPosition());
            skeleton.addHardpoint(hardpoint.getHardpointName(), hardpoint.getParentName(), hardpointToParent);
        }
    if (m_dynamicHardpoints)
    {
        if (s_dynamicHardpointPositions.size() < m_dynamicHardpoints->size())
        {
            s_dynamicHardpointPositions.resize(m_dynamicHardpoints->size());
            s_dynamicHardpointRotations.resize(m_dynamicHardpoints->size());
        }
        for (size_t i = 0; i < m_dynamicHardpoints->size(); ++i)
        {
            const Hardpoint &hardpoint = *(*m_dynamicHardpoints)[i];
            s_dynamicHardpointPositions[i] = hardpoint.getPosition();
            s_dynamicHardpointRotations[i] = hardpoint.getRotation();
        }
        if (m_blendTargets)
        {
            for (size_t blendTargetIndex = 0; blendTargetIndex < m_blendTargets->size(); ++blendTargetIndex)
            {
                float weight = 0.0f;
                if (computeBlendWeight((*blendValues)[blendTargetIndex], weight))
                    (*m_blendTargets)[blendTargetIndex]->applyHardpointDeformation(weight, s_dynamicHardpointPositions, s_dynamicHardpointRotations);
            }
        }
        for (size_t i = 0; i < m_dynamicHardpoints->size(); ++i)
        {
            const Hardpoint &hardpoint = *(*m_dynamicHardpoints)[i];
            s_dynamicHardpointRotations[i].getTransformPreserveTranslation(&hardpointToParent);
            hardpointToParent.setPosition_p(s_dynamicHardpointPositions[i]);
            skeleton.addHardpoint(hardpoint.getHardpointName(), hardpoint.getParentName(), hardpointToParent);
        }
    }
}

void SkeletalMeshGeneratorTemplate::addShaderPrimitives(int lodIndex, CustomizationDataAccess *customizationData, const IntVector *blendValues,
                                                        const TransformNameMap &transformNameMap, const OcclusionZoneSet &zonesCurrentlyOccluded,
                                                        OcclusionZoneSet &zonesOccludedByThisLayer, MeshShaderPrimitiveSink &sink) const
{
    fillMeshConstructionHelper(*s_meshConstructionHelper, blendValues, transformNameMap, zonesCurrentlyOccluded, zonesOccludedByThisLayer);
    s_meshConstructionHelper->prepareForReading();
    sink.addShaderPrimitives(lodIndex, customizationData, *s_meshConstructionHelper);
    s_meshConstructionHelper->clearAllData();
}

void SkeletalMeshGeneratorTemplate::addCustomizationVariables(CustomizationDataAccess &customizationData) const
{
    const int variableCount = getBlendVariableCount();
    for (int i = 0; i < variableCount; ++i)
    {
        const std::string &variableName = getBlendVariableName(i);
        if (!customizationData.hasVariable(variableName))
            customizationData.addRangedIntVariable(variableName, 0, 0, 256);      // new BasicRangedIntCustomizationVariable(0, 0, 0x100)
    }
    const int trTemplateCount = getTextureRendererTemplateCount();
    for (int i = 0; i < trTemplateCount; ++i)
    {
        const void *const trTemplate = fetchTextureRendererTemplate(i);
        if (!trTemplate)
            continue;
        if (MeshAssetServices::addTextureRendererCustomizationVariables)
            MeshAssetServices::addTextureRendererCustomizationVariables(trTemplate, customizationData);
        if (MeshAssetServices::releaseTextureRendererTemplate)
            MeshAssetServices::releaseTextureRendererTemplate(trTemplate);
    }
}

// appends the (unwelded: a default IndexedTriangleList has its merge flag cleared) bind pose positions and the draw primitive indices
void SkeletalMeshGeneratorTemplate::fillIndexedTriangleList(IndexedTriangleList &list) const
{
    list.clear();
    IntVector triangleIndices;
    for (size_t i = 0; i < m_perShaderData.size(); ++i)
        if (m_perShaderData[i])
            m_perShaderData[i]->collectTriangleIndices(triangleIndices);
    // IndexedTriangleList::addIndexedTriangleList (no merge): vertex i becomes new vertex (oldCount + i)
    const int32_t base = static_cast<int32_t>(list.getVertices().size());
    list.getVertices().insert(list.getVertices().end(), m_positions.begin(), m_positions.end());
    for (size_t i = 0; i < triangleIndices.size(); ++i)
        list.getIndices().push_back(base + triangleIndices[i]);
}

bool SkeletalMeshGeneratorTemplate::fillMeshConstructionHelper(MeshConstructionHelper &meshConstructionHelper, const IntVector *blendValues, const TransformNameMap &transformNameMap,
                                                               const OcclusionZoneSet &zonesCurrentlyOccluded, OcclusionZoneSet &zonesOccludedByThisLayer) const
{
    if (m_fullyOccludedZoneCombination && !m_fullyOccludedZoneCombination->empty() && zonesCurrentlyOccluded.allZonesPresent(*m_fullyOccludedZoneCombination))
        return false;

    // which occlusion zone combinations are fully occluded
    s_combinationsOccluded->assign(m_occlusionZoneCombinations.size(), false);
    for (size_t i = 0; i < m_occlusionZoneCombinations.size(); ++i)
        (*s_combinationsOccluded)[i] = zonesCurrentlyOccluded.allZonesPresent(m_occlusionZoneCombinations[i]);

    // local transform index -> skeleton transform index
    if (s_localToOutputTransformIndices.size() < m_transformNames.size())
        s_localToOutputTransformIndices.resize(m_transformNames.size());
    for (size_t i = 0; i < m_transformNames.size(); ++i)
    {
        int transformIndex = -1;
        bool found = false;
        transformNameMap.findTransformIndex(m_transformNames[i], &transformIndex, &found);
        if (!found || transformIndex < 0)
            return false;            // "skeletal mesh references non-existent joint" (debug warning only)
        s_localToOutputTransformIndices[i] = transformIndex;
    }

    // positions, blended
    const size_t positionCount = m_positions.size();
    int firstPositionIndex = -1;
    {
        Vector *destPositions = nullptr;
        meshConstructionHelper.allocatePositionBuffer(static_cast<int>(positionCount), &firstPositionIndex, &destPositions);
        std::copy(m_positions.begin(), m_positions.end(), destPositions);
        if (m_blendTargets)
            for (size_t blendTargetIndex = 0; blendTargetIndex < m_blendTargets->size(); ++blendTargetIndex)
            {
                float weight = 0.0f;
                if (computeBlendWeight((*blendValues)[blendTargetIndex], weight))
                    (*m_blendTargets)[blendTargetIndex]->applyPositionDeformation(weight, destPositions, static_cast<int>(positionCount));
            }
    }

    // transform weights
    {
        size_t currentTransformWeightIndex = 0;
        for (size_t i = 0; i < positionCount; ++i)
        {
            const int transformWeightCount = m_transformWeightCounts[i];
            for (int j = 0; j < transformWeightCount; ++j)
            {
                const TransformWeightData &twd = m_transformWeightData[currentTransformWeightIndex + static_cast<size_t>(j)];
                meshConstructionHelper.addPositionWeight(firstPositionIndex + static_cast<int>(i), s_localToOutputTransformIndices[static_cast<size_t>(twd.m_transformIndex)], twd.m_transformWeight);
            }
            currentTransformWeightIndex += static_cast<size_t>(transformWeightCount);
        }
    }

    // normals, blended and renormalised when any blend target was applied
    int firstNormalIndex = -1;
    if (!m_normals.empty())
    {
        Vector *destNormals = nullptr;
        meshConstructionHelper.allocateNormalBuffer(static_cast<int>(m_normals.size()), &firstNormalIndex, &destNormals);
        std::copy(m_normals.begin(), m_normals.end(), destNormals);
        int appliedNormalCount = 0;
        if (m_blendTargets)
        {
            for (size_t blendTargetIndex = 0; blendTargetIndex < m_blendTargets->size(); ++blendTargetIndex)
            {
                float weight = 0.0f;
                if (computeBlendWeight((*blendValues)[blendTargetIndex], weight))
                {
                    (*m_blendTargets)[blendTargetIndex]->applyNormalDeformation(weight, destNormals, static_cast<int>(m_normals.size()));
                    ++appliedNormalCount;
                }
            }
            if (appliedNormalCount)
                for (size_t normalIndex = 0; normalIndex < m_normals.size(); ++normalIndex)
                    destNormals[normalIndex].normalize();
        }
    }

    const std::vector<Dot3Vector> *const preparedDot3Vectors = m_dot3Vectors ? prepareDot3Vectors(blendValues) : nullptr;

    // per shader data
    if (s_perShaderDataScratchpad->size() < m_perShaderData.size())
        s_perShaderDataScratchpad->resize(m_perShaderData.size(), nullptr);
    for (size_t i = 0; i < m_perShaderData.size(); ++i)
        m_perShaderData[i]->addPerShaderData(meshConstructionHelper, firstPositionIndex, firstNormalIndex, preparedDot3Vectors, *s_combinationsOccluded, (*s_perShaderDataScratchpad)[i]);

    // texture renderers
    if (m_textureRendererHeaders)
        for (size_t i = 0; i < m_textureRendererHeaders->size(); ++i)
        {
            const TextureRendererHeader &trh = *(*m_textureRendererHeaders)[i];
            MeshConstructionHelper::PerTextureRendererData *const ptrd = meshConstructionHelper.addTextureRendererTemplate(trh.m_textureRendererTemplateName);
            const int lastEntryIndex = trh.m_firstEntryIndex + trh.m_entryCount - 1;
            for (int entryIndex = trh.m_firstEntryIndex; entryIndex <= lastEntryIndex; ++entryIndex)
            {
                const TextureRendererEntry &entry = (*m_textureRendererEntries)[static_cast<size_t>(entryIndex)];
                meshConstructionHelper.addAffectedShaderTemplate(ptrd, entry.m_shaderTextureTag, (*s_perShaderDataScratchpad)[static_cast<size_t>(entry.m_shaderIndex)]);
            }
        }

    for (size_t i = 0; i < m_zonesThisOccludes.size(); ++i)
        zonesOccludedByThisLayer.addZone(m_zonesThisOccludes[i]);
    return true;
}

const std::vector<Dot3Vector> *SkeletalMeshGeneratorTemplate::prepareDot3Vectors(const IntVector *blendValues) const
{
    if (!m_dot3Vectors)
        return nullptr;
    if (!m_blendTargets)
        return m_dot3Vectors.get();
    *s_blendedDot3Vectors = *m_dot3Vectors;
    int appliedDot3Count = 0;
    for (size_t blendTargetIndex = 0; blendTargetIndex < m_blendTargets->size(); ++blendTargetIndex)
    {
        float weight = 0.0f;
        if (computeBlendWeight((*blendValues)[blendTargetIndex], weight))
        {
            (*m_blendTargets)[blendTargetIndex]->applyDot3VectorDeformation(weight, *s_blendedDot3Vectors);
            ++appliedDot3Count;
        }
    }
    if (appliedDot3Count)
        for (size_t i = 0; i < s_blendedDot3Vectors->size(); ++i)
            (*s_blendedDot3Vectors)[i].m_dot3Vector.normalize();
    return s_blendedDot3Vectors;
}

// an Appearance that shows just this mesh generator on its first referenced skeleton template (a development helper: the SkeletalAppearanceTemplate and
// SkeletalAppearance2 it builds belong to the skeletal appearance library, which binds MeshAssetServices::createAppearance).  Nothing without a skeleton template.
// The whole body is one try block whose only handler is `catch (const FatalException &)` (FuncInfo, handler: continue, return
// null); any other exception propagates.
Appearance *SkeletalMeshGeneratorTemplate::createAppearance() const
{
    try
    {
        if (getReferencedSkeletonTemplateCount() == 0)
            return nullptr;
        return MeshAssetServices::createAppearance ? MeshAssetServices::createAppearance(*this) : nullptr;
    }
    catch (const FatalException &)
    {
    }
    return nullptr;
}

void SkeletalMeshGeneratorTemplate::removeAsynchronouslyLoadedMeshGenerator(SkeletalMeshGenerator *meshGenerator) const
{
    if (!m_uninitializedMeshGenerators)
        return;
    std::vector<SkeletalMeshGenerator *>::iterator it = std::find(m_uninitializedMeshGenerators->begin(), m_uninitializedMeshGenerators->end(), meshGenerator);
    if (it != m_uninitializedMeshGenerators->end())
    {
        m_uninitializedMeshGenerators->erase(it);
        if (m_uninitializedMeshGenerators->empty())
        {
            delete m_uninitializedMeshGenerators;
            m_uninitializedMeshGenerators = nullptr;
        }
    }
}
