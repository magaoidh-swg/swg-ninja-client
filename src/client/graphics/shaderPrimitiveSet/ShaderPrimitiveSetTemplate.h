// ShaderPrimitiveSetTemplate.h -- the shared, immutable description of the drawable part of a static mesh: per shader a list of primitives
// (vertex buffer, optional index buffer, optional direction-sorted index buffers) plus the collision data built from the triangles.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADERPRIMITIVESET_SHADERPRIMITIVESETTEMPLATE_H
#define SWG_CLIENT_GRAPHICS_SHADERPRIMITIVESET_SHADERPRIMITIVESETTEMPLATE_H

#include "BoxExtent.h"
#include "CollisionInfo.h"
#include "IndexedTriangleList.h"
#include "Vector.h"

#include <cstdint>
#include <vector>

class Appearance;
class ConfigFile;
class Iff;
class ShaderPrimitiveSet;
class ShaderTemplate;
class StaticIndexBuffer;
class StaticVertexBuffer;

// ---------------------------------------------------------------------------------------------------------------------------------
// Layout-compatible stand-ins for the sharedCollision parameter / result classes the primitive collide functions use (the real classes belong
// to a later sharedCollision package; they are only touched through the members below).
//   CollideParameters (getQuality, typeMatches): +0 quality, +4 type
//   CollisionInfo: src/shared/collision/CollisionInfo.h (the one definition; +4 point, +0x10 normal, +0x1c time are written here)
class CollideParameters
{
public:
    enum Quality { Q_high = 0, Q_medium = 1, Q_low = 2 };      // quality 2 tests the extent only
    enum Type    { T_collidable = 0, T_opaque = 1 };

    CollideParameters(int quality, int type) : m_quality(quality), m_type(type) {}
    int  getQuality() const { return m_quality; }
    int  getType() const { return m_type; }                                         // (new code: read by the collide recording)
    // type 0 matches collidable shaders, type 1 matches opaque solid shaders
    bool typeMatches(bool shaderIsCollidable, bool shaderIsOpaqueSolid) const
    {
        if (m_type == T_collidable && shaderIsCollidable) return true;
        if (m_type == T_opaque && shaderIsOpaqueSolid) return true;
        return false;
    }

private:
    int m_quality;   // +0
    int m_type;      // +4
};

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderPrimitiveSetTemplate
{
public:
    class LocalShaderPrimitiveTemplate
    {
    public:
        enum PrimitiveType
        {
            PT_pointList, PT_lineList, PT_lineStrip, PT_triangleList, PT_triangleStrip, PT_triangleFan,
            PT_indexedPointList, PT_indexedLineList, PT_indexedLineStrip, PT_indexedTriangleList, PT_indexedTriangleStrip, PT_indexedTriangleFan,
            PT_COUNT
        };
        typedef void (*DrawFunction)();                       // Graphics::drawPointList ... (table, filled)

        struct SortedIndexBuffer
        {
            Vector             direction;                     // +0
            StaticIndexBuffer *indexBuffer;                   // +0xc
        };

        // New code ([ClientImprovements] fastCollision; ORIGINAL DESIGN): the triangle trees of one collision data (TriangleCandidateTree, one per
        // bucket), built on the first fast collide of the primitive and owned by it.  Defined in the .cpp.
        struct CollisionAccelerator;

        // -----------------------------------------------------------------------------------------------------------------------
        class CollisionData
        {
        public:
            virtual ~CollisionData();                                                                           // base body
            virtual bool collide(const Vector &start, const Vector &end, CollisionInfo &result) const = 0;      // slot 1
            virtual void createFloorTriangles() const = 0;                                                      // slot 2

            const IndexedTriangleList     *getIndexedTriangleList() const { return m_indexedTriangleList; }
            const BoxExtent               *getExtent() const { return &m_extent; }
            const std::vector<uint16_t>   *getFloorTriangles() const;
            void                           deleteFloorTriangles();

        protected:
            explicit CollisionData(IndexedTriangleList *indexedTriangleList);
            CollisionData(const CollisionData &);
            CollisionData &operator=(const CollisionData &);

            mutable std::vector<uint16_t> *m_floorTriangles;      // +4
            IndexedTriangleList           *m_indexedTriangleList; // +8
            BoxExtent                      m_extent;              // +0xc
        };

        class SimpleCollisionData : public CollisionData
        {
        public:
            explicit SimpleCollisionData(IndexedTriangleList *indexedTriangleList);
            virtual ~SimpleCollisionData();
            virtual bool collide(const Vector &start, const Vector &end, CollisionInfo &result) const;
            virtual void createFloorTriangles() const;
            // new code: the collide above with only the triangles the accelerator's tree cannot rule out (the same result, bit for bit); createAccelerator builds the tree
            CollisionAccelerator *createAccelerator() const;
            bool collideAccelerated(const Vector &start, const Vector &end, CollisionInfo &result, const CollisionAccelerator &accelerator) const;
            int  getNumberOfTriangles() const;
        private:
            Vector *m_normals;                                    // +0x40
        };

        class BucketedCollisionData : public CollisionData
        {
        public:
            explicit BucketedCollisionData(IndexedTriangleList *indexedTriangleList);
            virtual ~BucketedCollisionData();
            virtual bool collide(const Vector &start, const Vector &end, CollisionInfo &result) const;
            virtual void createFloorTriangles() const;
            static int  getBucket(const Vector &center, const Vector &point);
            static int  getBucket(const Vector &center, const Vector &v0, const Vector &v1, const Vector &v2);
            enum { NUMBER_OF_BUCKETS = 9 };
            // new code: the collide above with only the triangles the bucket trees cannot rule out (the same result, bit for bit); createAccelerator builds the trees
            CollisionAccelerator *createAccelerator() const;
            bool collideAccelerated(const Vector &start, const Vector &end, CollisionInfo &result, const CollisionAccelerator &accelerator) const;
            int  getNumberOfTriangles() const;
            const std::vector<uint16_t> *getBucketIndices(int bucket) const { return m_bucketIndices[bucket]; }      // (test support)
        private:
            BoxExtent                   m_bucketExtents[NUMBER_OF_BUCKETS];      // +0x40
            std::vector<uint16_t>      *m_bucketIndices[NUMBER_OF_BUCKETS];      // +0x214
            Vector                     *m_bucketNormals[NUMBER_OF_BUCKETS];      // +0x238
        };

        // -----------------------------------------------------------------------------------------------------------------------
        LocalShaderPrimitiveTemplate(const char *name, const ShaderTemplate *shaderTemplate);
        ~LocalShaderPrimitiveTemplate();

        void load(Iff &iff);
        void loadOld(Iff &iff);                                                                                 // old untagged form of SPS 0000
        void createCollisionData();

        const ShaderTemplate              *getShaderTemplate() const { return m_shaderTemplate; }
        const StaticVertexBuffer          *getVertexBuffer() const { return m_vertexBuffer; }
        const StaticIndexBuffer           *getIndexBuffer() const { return m_indexBuffer; }
        const std::vector<SortedIndexBuffer> *getSortedIndexBuffers() const { return m_sortedIndexBuffers; }
        DrawFunction                       getDrawFunction() const { return m_drawFunction; }
        PrimitiveType                      getPrimitiveType() const { return m_primitiveType; }
        const CollisionData               *getCollisionData() const { return m_collisionData; }
        const BoxExtent                   *getCollisionExtent() const { return m_collisionData ? m_collisionData->getExtent() : nullptr; }
        const IndexedTriangleList         *getIndexedTriangleList() const { return m_collisionData ? m_collisionData->getIndexedTriangleList() : nullptr; }
        const std::vector<uint16_t>       *getFloorTriangles() const { return m_collisionData ? m_collisionData->getFloorTriangles() : nullptr; }
        void                               deleteFloorTriangles() { if (m_collisionData) m_collisionData->deleteFloorTriangles(); }

        int   getVertexBufferSortKey() const;
        void  prepareToDraw(const Transform &appearanceToWorld) const;
        void  draw() const { m_drawFunction(); }
        void  getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const;
        bool  collide(const Vector &start, const Vector &end, const CollideParameters &collideParameters, CollisionInfo &result) const;

        static void setCollisionStatisticsEnabled(bool enabled);                                                // never read in the range
        static void setIgnoreCollideParameters(bool ignore);
        static void setCreateFloorTriangles(bool create);

        // New code ([ClientImprovements] fastCollision): with FastCollision::isOnHere() collide() runs the collision data's collideAccelerated with
        // the primitive's trees (built on its first collide; nullptr for a small primitive or over the trees' memory budget: the v1.0 loop).  Test support:
        static CollisionAccelerator *createCollisionAccelerator(const CollisionData &collisionData);
        static void                  destroyCollisionAccelerator(CollisionAccelerator *accelerator);
        static bool                  collideAccelerated(const CollisionData &collisionData, const CollisionAccelerator &accelerator, const Vector &start, const Vector &end,
                                                        CollisionInfo &result);
        // the triangle tests of the last collision data collide (looped: what the v1.0 loop tests; tested: the exact tests run), counted while
        // FastCollision::isMeasuring() (or with setCountingTriangles: test support)
        static void                  getLastCollideCounts(uint64_t &looped, uint64_t &tested);
        static void                  setCountingTriangles(bool counting);
        // the candidates of one tree (`tree`: the bucket of a bucketed collision data, 0 for a simple one); false without that tree or for a segment it cannot answer
        static bool                  queryCandidates(const CollisionAccelerator &accelerator, int tree, const Vector &start, const Vector &end, std::vector<int> &candidates);
        const CollisionAccelerator  *getCollisionAccelerator() const { return m_collisionAccelerator; }

    private:
        LocalShaderPrimitiveTemplate(const LocalShaderPrimitiveTemplate &);
        LocalShaderPrimitiveTemplate &operator=(const LocalShaderPrimitiveTemplate &);
        friend class ShaderPrimitiveSetTemplate;

        void load_0000(Iff &iff);
        void load_0001(Iff &iff);
        void loadCommon(Iff &iff, bool sixteenBitIndices);
        bool collideFast(const Vector &start, CollisionInfo &result) const;                                     // new code: the fast path of collide()
        void setRecordIdentity(const char *meshName, int index);                                                // recording (test support)

        const ShaderTemplate           *m_shaderTemplate;       // +0
        StaticVertexBuffer             *m_vertexBuffer;         // +4
        StaticIndexBuffer              *m_indexBuffer;          // +8
        std::vector<SortedIndexBuffer> *m_sortedIndexBuffers;   // +0xc
        DrawFunction                    m_drawFunction;         // +0x10
        CollisionData                  *m_collisionData;        // +0x14
        PrimitiveType                   m_primitiveType;        // (the original keeps only the draw function; the type is derived from it)
        // new members (after the original's): the trees of m_collisionData, built on the first fast collide (owned); the recording identity
        mutable CollisionAccelerator   *m_collisionAccelerator;
        mutable int                     m_fastCollides;         // the fast collides until the trees are built (FastCollision::cms_buildAfterCollides)
        char                           *m_recordName;           // (only with SWG_W35_02_RECORD: the mesh template's name)
        int                             m_recordIndex;          // (the primitive's index in its ShaderPrimitiveSetTemplate)
    };

    // -----------------------------------------------------------------------------------------------------------------------------
    static void install(const ConfigFile &config);
    static void remove();                                                                                       // ShaderPrimitiveSetTemplateNamespace::remove

    ShaderPrimitiveSetTemplate(const char *name, Iff &iff);
    ~ShaderPrimitiveSetTemplate();

    int                                   getNumberOfLocalShaderPrimitiveTemplates() const;
    const LocalShaderPrimitiveTemplate   *getLocalShaderPrimitiveTemplate(int index) const;
    ShaderPrimitiveSet                   *createShaderPrimitiveSet(const Appearance *appearance) const;

    // test support: the draw function table and the config / debug flags
    static LocalShaderPrimitiveTemplate::DrawFunction getDrawFunction(int primitiveType);
    static bool getCreateCollisionDataForNonCollidablePrimitives();

private:
    ShaderPrimitiveSetTemplate(const ShaderPrimitiveSetTemplate &);
    ShaderPrimitiveSetTemplate &operator=(const ShaderPrimitiveSetTemplate &);

    void load(const char *name, Iff &iff);
    void load_0000(const char *name, Iff &iff);
    void load_0001(const char *name, Iff &iff);

    std::vector<LocalShaderPrimitiveTemplate *> *m_localShaderPrimitiveTemplates;   // +0
};

#endif
