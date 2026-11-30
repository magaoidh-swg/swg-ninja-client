// SkeletalMeshGeneratorTemplate.h -- the .mgn template: skinned mesh data with construction-time morph targets ("blend targets"), occlusion zones,
// hardpoints and per-shader draw data; plus its nested helper classes.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_SKELETALMESHGENERATORTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_SKELETALMESHGENERATORTEMPLATE_H

#include "Colors.h"
#include "MeshConstructionHelper.h"
#include "MeshGeneratorInterfaces.h"
#include "MeshGeneratorTemplate.h"
#include "OcclusionZoneSet.h"
#include "Quaternion.h"
#include "Vector.h"

#include <memory>
#include <string>
#include <vector>

class IndexedTriangleList;
class ShaderTemplate;
class SkeletalMeshGenerator;
class SkeletalMeshGeneratorTemplate;

// Services of other libraries the template calls at load time (see MeshGeneratorInterfaces.h).  The shader template cache is the clientGraphics
// ShaderTemplateList (fetch(char const *)); the texture renderer cache (TextureRendererList / release) belongs to the
// clientTextureRenderer library (src/client/textureRenderer), which sits above this one and is bound by SoftwareBlendSkeletalShaderPrimitive::bindTextureRenderers:
// unbound, texture renderer templates resolve to null (UNIMPLEMENTED, logged once).
struct MeshAssetServices
{
    // shader template cache (default: ShaderTemplateList::fetch); returns a fetched template or null
    static const ShaderTemplate *(*fetchShaderTemplate)(const char *shaderTemplateName);
    // TextureRendererList::fetch / TextureRendererTemplate::release / customization variables of a texture renderer template
    static const void *(*fetchTextureRendererTemplate)(const CrcLowerString &name);
    static void (*releaseTextureRendererTemplate)(const void *textureRendererTemplate);
    static void (*addTextureRendererCustomizationVariables)(const void *textureRendererTemplate, CustomizationDataAccess &customizationData);
    // SkeletalMeshGeneratorTemplate::createAppearance builds a SkeletalAppearanceTemplate and a SkeletalAppearance2 (skeletal appearance library, which sits above
    // this one): the library binds this function in SkeletalAppearanceTemplate::install; unbound it logs UNIMPLEMENTED once and creates nothing.
    static Appearance *(*createAppearance)(const SkeletalMeshGeneratorTemplate &meshGeneratorTemplate);
};

class SkeletalMeshGeneratorTemplate : public BasicMeshGeneratorTemplate
{
    friend class SkeletalMeshGenerator;
public:
    struct BlendVector
    {
        BlendVector(int index, const Vector &deltaVector) : m_index(index), m_deltaVector(deltaVector) {}
        int    m_index;
        Vector m_deltaVector;
    };

    struct Dot3Vector
    {
        Dot3Vector(float x, float y, float z, float flipState) : m_dot3Vector(x, y, z), m_flipState(flipState) {}
        Vector m_dot3Vector;
        float  m_flipState;
    };

    struct TransformWeightData
    {
        TransformWeightData(int transformIndex, float transformWeight) : m_transformIndex(transformIndex), m_transformWeight(transformWeight) {}
        int   m_transformIndex;
        float m_transformWeight;
    };

    struct TextureRendererEntry
    {
        TextureRendererEntry(int shaderIndex, Tag shaderTextureTag) : m_shaderIndex(shaderIndex), m_shaderTextureTag(shaderTextureTag) {}
        int m_shaderIndex;
        Tag m_shaderTextureTag;
    };

    typedef std::vector<int> IntVector;

    // ---- BlendTarget (memory block 0x34 bytes: +0 std::string path name, +0xc positions, +0x18 normals, +0x24 dot3 vectors, +0x30 hardpoint targets*) -----
    class BlendTarget
    {
    public:
        BlendTarget();
        void load_0001(Iff &iff);                                                        // also load_0002: identical
        void load_0002(Iff &iff) { load_0001(iff); }
        void load_0003(Iff &iff);
        void load_0004(Iff &iff);
        void applyPositionDeformation(float weight, Vector *destPositions, int destCount) const;
        void applyNormalDeformation(float weight, Vector *destNormals, int destCount) const;
        void applyDot3VectorDeformation(float weight, std::vector<Dot3Vector> &dot3Vectors) const;
        void applyHardpointDeformation(float weight, std::vector<Vector> &hardpointPositions, std::vector<Quaternion> &hardpointRotations) const;
        const std::string &getCustomizationVariablePathName() const { return m_customizationVariablePathName; }
        const std::vector<BlendVector> &getPositions() const { return m_positions; }
        const std::vector<BlendVector> &getNormals() const { return m_normals; }
        const std::vector<BlendVector> &getDot3Vectors() const { return m_dot3Vectors; }
        size_t getHardpointTargetCount() const { return m_hardpointTargets ? m_hardpointTargets->size() : 0; }

        // memory block element, 0x20 bytes: +0 dynamic hardpoint index, +4 delta position, +0x10 delta rotation
        struct HardpointTarget
        {
            HardpointTarget(int dynamicHardpointIndex, const Vector &deltaPosition, const Quaternion &deltaRotation)
                : m_dynamicHardpointIndex(dynamicHardpointIndex), m_deltaPosition(deltaPosition), m_deltaRotation(deltaRotation) {}
            void applyHardpointDeformation(float weight, std::vector<Vector> &hardpointPositions, std::vector<Quaternion> &hardpointRotations) const;
            int        m_dynamicHardpointIndex;
            Vector     m_deltaPosition;
            Quaternion m_deltaRotation;
        };
        const HardpointTarget &getHardpointTarget(size_t index) const { return (*m_hardpointTargets)[index]; }

    private:
        static void applyVectorDeformation(float weight, const std::vector<BlendVector> &blendVectors, Vector *destVectors);
        void loadInfoPositionsNormals(Iff &iff);

        std::string                                    m_customizationVariablePathName;   // +0
        std::vector<BlendVector>                       m_positions;                       // +0xc
        std::vector<BlendVector>                       m_normals;                         // +0x18
        std::vector<BlendVector>                       m_dot3Vectors;                     // +0x24
        std::unique_ptr<std::vector<HardpointTarget> > m_hardpointTargets;                // +0x30
    };

    // Hardpoint: +0 CrcLowerString name, +0x10 parent name, +0x20 position, +0x2c rotation -
    class Hardpoint
    {
    public:
        Hardpoint(const char *hardpointName, const char *parentName, const Vector &position, const Quaternion &rotation)
            : m_hardpointName(hardpointName), m_parentName(parentName), m_position(position), m_rotation(rotation) {}
        const CrcLowerString &getHardpointName() const { return m_hardpointName; }
        const CrcLowerString &getParentName() const { return m_parentName; }
        const Vector &getPosition() const { return m_position; }
        const Quaternion &getRotation() const { return m_rotation; }
    private:
        CrcLowerString m_hardpointName;
        CrcLowerString m_parentName;
        Vector         m_position;
        Quaternion     m_rotation;
    };

    // draw primitives (SkeletalMeshGeneratorTemplateNamespace::DrawPrimitive, vtables ITL / OITL)
    class DrawPrimitive
    {
    public:
        virtual ~DrawPrimitive() {}
        virtual void addPrimitiveData(MeshConstructionHelper &outputMesh, MeshConstructionHelper::PerShaderData *outputMeshPsd, int firstShaderVertexIndex,
                                      const std::vector<bool> &combinationOccluded) const = 0;                    // slot 1
        virtual void collectTriangleIndices(const IntVector &psdIndexMap, IntVector &triangleIndices) const = 0;  // slot 2
        virtual const IntVector &getIndices() const = 0;
        virtual int getTriangleCount() const = 0;
    };

    // ---- PerShaderData (memory block): shader template name, vertex indirection, colours, texture coordinate sets, draw primitives ---------------------------
    class PerShaderData
    {
    public:
        PerShaderData();                                                                 // pool / ctor inline
        ~PerShaderData();
        void preloadAssets() const;
        void garbageCollect() const;
        void addPerShaderData(MeshConstructionHelper &outputMesh, int firstPositionIndex, int firstNormalIndex, const std::vector<Dot3Vector> *dot3Vectors,
                              const std::vector<bool> &combinationOccluded, MeshConstructionHelper::PerShaderData *&outputMeshPsd) const;
        void collectTriangleIndices(IntVector &triangleIndices) const;
        void load_0002(Iff &iff, const std::vector<Vector> &positions, int &zeroAreaTriCount);
        void load_0003(Iff &iff, const std::vector<Vector> &positions, int &zeroAreaTriCount) { load_0002(iff, positions, zeroAreaTriCount); }
        void load_0004(Iff &iff, const std::vector<Vector> &positions, int &zeroAreaTriCount);
        bool isCollidableShaderTemplate() const;

        const std::string &getShaderTemplateName() const { return m_shaderTemplateName; }
        int getVertexCount() const { return m_vertexCount; }
        const IntVector &getPositionIndices() const { return m_positionIndices; }
        const IntVector &getNormalIndices() const { return m_normalIndices; }
        const IntVector &getDot3VectorIndices() const { return m_dot3VectorIndices; }
        const std::vector<PackedArgb> &getDiffuseColors() const { return m_diffuseColors; }
        const IntVector &getTextureCoordinateSetDimensionality() const { return m_textureCoordinateSetDimensionality; }
        const std::vector<std::vector<float> > &getTextureCoordinateSetData() const { return m_textureCoordinateSetData; }
        size_t getDrawPrimitiveCount() const { return m_drawPrimitives.size(); }
        const DrawPrimitive &getDrawPrimitive(size_t index) const { return *m_drawPrimitives[index]; }

    private:
        PerShaderData(const PerShaderData &);
        PerShaderData &operator=(const PerShaderData &);
        void loadTextureCoordinatesAndPrimitives(Iff &iff, const std::vector<Vector> &positions, int &zeroAreaTriCount, int textureCoordinateSetCount);

        std::string                              m_shaderTemplateName;                  // +0
        mutable const ShaderTemplate            *m_shaderTemplate;                      // +0xc
        int                                      m_vertexCount;                         // +0x10
        IntVector                                m_positionIndices;                     // +0x14
        IntVector                                m_normalIndices;                       // +0x20
        IntVector                                m_dot3VectorIndices;                   // +0x2c
        std::vector<PackedArgb>                  m_diffuseColors;                       // +0x38
        IntVector                                m_textureCoordinateSetDimensionality;  // +0x44
        std::vector<std::vector<float> >         m_textureCoordinateSetData;            // +0x50
        std::vector<std::unique_ptr<DrawPrimitive> > m_drawPrimitives;                  // +0x5c
    };

    struct TextureRendererHeader
    {
        TextureRendererHeader(const char *name, int entryCount, int firstEntryIndex)
            : m_textureRendererTemplateName(name), m_textureRendererTemplate(nullptr), m_entryCount(entryCount), m_firstEntryIndex(firstEntryIndex) {}
        ~TextureRendererHeader();
        void preloadAssets() const;
        void garbageCollect() const;
        CrcLowerString     m_textureRendererTemplateName;      // +0
        mutable const void *m_textureRendererTemplate;         // +0x10
        int                m_entryCount;                       // +0x14
        int                m_firstEntryIndex;                  // +0x18
    };

public:
    static void install();
    static void remove();
    static bool isInstalled();

    // vtable
    virtual void preloadAssets() const;
    virtual void garbageCollect() const;
    virtual bool hasOnlyNonCollidableShaderTemplates() const;
    virtual MeshGenerator *createMeshGenerator() const;

    int                getBlendVariableCount() const;
    const std::string &getBlendVariableName(int index) const;
    int                getOcclusionLayer() const { return m_occlusionLayer; }
    bool               isLoaded() const { return m_isLoaded; }
    Appearance        *createAppearance() const;
    int                getReferencedSkeletonTemplateCount() const { return static_cast<int>(m_skeletonTemplateNames.size()); }
    const CrcLowerString &getReferencedSkeletonTemplateName(int index) const { return m_skeletonTemplateNames[static_cast<size_t>(index)]; }
    int                getTextureRendererTemplateCount() const;
    const void        *fetchTextureRendererTemplate(int index) const;                    // TextureRendererList::fetch(header name)
    void               applySkeletonModifications(const IntVector *blendValues, SkeletonHardpointSink &skeleton) const;
    void               addShaderPrimitives(int lodIndex, CustomizationDataAccess *customizationData, const IntVector *blendValues, const TransformNameMap &transformNameMap,
                                           const OcclusionZoneSet &zonesCurrentlyOccluded, OcclusionZoneSet &zonesOccludedByThisLayer, MeshShaderPrimitiveSink &sink) const;
    void               addCustomizationVariables(CustomizationDataAccess &customizationData) const;
    void               fillIndexedTriangleList(IndexedTriangleList &list) const;
    // Returns false when the mesh was skipped (fully occluded zone combination, or a transform name the skeleton lacks).
    bool               fillMeshConstructionHelper(MeshConstructionHelper &meshConstructionHelper, const IntVector *blendValues, const TransformNameMap &transformNameMap,
                                                  const OcclusionZoneSet &zonesCurrentlyOccluded, OcclusionZoneSet &zonesOccludedByThisLayer) const;

    // read access (tests, tools)
    int  getMaxTransformsPerVertex() const { return m_maxTransformsPerVertex; }
    int  getMaxTransformsPerShader() const { return m_maxTransformsPerShader; }
    const std::vector<CrcLowerString> &getTransformNames() const { return m_transformNames; }
    const std::vector<Vector> &getPositions() const { return m_positions; }
    const IntVector &getTransformWeightCounts() const { return m_transformWeightCounts; }
    const std::vector<TransformWeightData> &getTransformWeightData() const { return m_transformWeightData; }
    const std::vector<Vector> &getNormals() const { return m_normals; }
    size_t getBlendTargetCount() const { return m_blendTargets ? m_blendTargets->size() : 0; }
    const BlendTarget &getBlendTarget(size_t index) const { return *(*m_blendTargets)[index]; }
    size_t getPerShaderDataCount() const { return m_perShaderData.size(); }
    const PerShaderData &getPerShaderData(size_t index) const { return *m_perShaderData[index]; }
    const IntVector *getFullyOccludedZoneCombination() const { return m_fullyOccludedZoneCombination.get(); }
    const std::vector<IntVector> &getOcclusionZoneCombinations() const { return m_occlusionZoneCombinations; }
    const IntVector &getZonesThisOccludes() const { return m_zonesThisOccludes; }
    size_t getStaticHardpointCount() const { return m_staticHardpoints ? m_staticHardpoints->size() : 0; }
    size_t getDynamicHardpointCount() const { return m_dynamicHardpoints ? m_dynamicHardpoints->size() : 0; }
    const Hardpoint &getStaticHardpoint(size_t index) const { return *(*m_staticHardpoints)[index]; }
    const Hardpoint &getDynamicHardpoint(size_t index) const { return *(*m_dynamicHardpoints)[index]; }
    const std::vector<Dot3Vector> *getDot3Vectors() const { return m_dot3Vectors.get(); }
    size_t getTextureRendererHeaderCount() const { return m_textureRendererHeaders ? m_textureRendererHeaders->size() : 0; }
    const TextureRendererHeader &getTextureRendererHeader(size_t index) const { return *(*m_textureRendererHeaders)[index]; }
    const std::vector<TextureRendererEntry> *getTextureRendererEntries() const { return m_textureRendererEntries.get(); }
    int  getZeroAreaTriangleCount() const { return m_zeroAreaTriangleCount; }
    Tag  getLoadedVersion() const { return m_loadedVersion; }                       // 0002 / 0003 / 0004 (reconstruction aid)

    // the 0x009 blend weight rule shared by fillMeshConstructionHelper / prepareDot3Vectors / applySkeletonModifications: value * 0.003921569f (x87, 53-bit)
    // is stored as a float; the threshold test compares the UNROUNDED product against +0.009f and the stored float against -0.009f (asm)
    static bool computeBlendWeight(int blendValue, float &weight);

    SkeletalMeshGeneratorTemplate(Iff *iff, const CrcString &name);
    virtual ~SkeletalMeshGeneratorTemplate();

private:
    static MeshGeneratorTemplate *create(Iff *iff, const CrcString &name);
    static void asynchronousLoadCallback(void *data);
    static void loadHardpoints(Iff &iff, std::vector<std::unique_ptr<Hardpoint> > &hardpoints);

    void load(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void load_0004(Iff &iff);
    void loadCommonPrefix(Iff &iff, Tag version, int &occlusionZoneCount, int &occlusionZoneCombinationCount, int &zonesThisOccludesCount, int &perShaderDataCount, int &blendTargetCount);
    void loadOcclusionZones(Iff &iff, int occlusionZoneCount, int occlusionZoneCombinationCount, int zonesThisOccludesCount);
    void loadTextureRenderers(Iff &iff);
    void asynchronousLoadCallback();
    const std::vector<Dot3Vector> *prepareDot3Vectors(const IntVector *blendValues) const;
    void removeAsynchronouslyLoadedMeshGenerator(SkeletalMeshGenerator *meshGenerator) const;

    SkeletalMeshGeneratorTemplate();
    SkeletalMeshGeneratorTemplate(const SkeletalMeshGeneratorTemplate &);
    SkeletalMeshGeneratorTemplate &operator=(const SkeletalMeshGeneratorTemplate &);

    bool                                              m_isLoaded;                          // +0x18
    mutable bool                                      m_asynchronousLoadInProgress;        // +0x19
    mutable std::vector<SkeletalMeshGenerator *>     *m_uninitializedMeshGenerators;       // +0x1c
    int                                               m_maxTransformsPerVertex;            // +0x20
    int                                               m_maxTransformsPerShader;            // +0x24
    std::vector<CrcLowerString>                       m_skeletonTemplateNames;             // +0x28
    std::vector<CrcLowerString>                       m_transformNames;                    // +0x34
    std::vector<Vector>                               m_positions;                         // +0x40
    IntVector                                         m_transformWeightCounts;             // +0x4c
    std::vector<TransformWeightData>                  m_transformWeightData;               // +0x58
    std::vector<Vector>                               m_normals;                           // +0x64
    std::unique_ptr<std::vector<std::unique_ptr<BlendTarget> > > m_blendTargets;           // +0x70
    std::vector<std::unique_ptr<PerShaderData> >      m_perShaderData;                     // +0x74
    std::unique_ptr<std::vector<std::unique_ptr<TextureRendererHeader> > > m_textureRendererHeaders;   // +0x80
    std::unique_ptr<std::vector<TextureRendererEntry> > m_textureRendererEntries;          // +0x84
    std::unique_ptr<IntVector>                        m_fullyOccludedZoneCombination;      // +0x88
    std::vector<IntVector>                            m_occlusionZoneCombinations;         // +0x8c
    IntVector                                         m_zonesThisOccludes;                 // +0x98
    int                                               m_occlusionLayer;                    // +0xa4
    std::unique_ptr<std::vector<std::unique_ptr<Hardpoint> > > m_staticHardpoints;         // +0xa8
    std::unique_ptr<std::vector<std::unique_ptr<Hardpoint> > > m_dynamicHardpoints;        // +0xac
    std::unique_ptr<std::vector<Dot3Vector> >         m_dot3Vectors;                       // +0xb0
    int                                               m_zeroAreaTriangleCount;             // reconstruction aid: the sum of the loaders' zeroAreaTriCount
    Tag                                               m_loadedVersion;                     // reconstruction aid
};

#endif
