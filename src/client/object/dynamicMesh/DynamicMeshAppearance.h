// DynamicMeshAppearance.h -- the appearance of a piece of a destroyed ship: the drawables of a mesh cut along a plane (MeshSplitter), with their own
// vertex / index buffers, a sphere and box around them and an alpha the debris fades out with.  The static split functions cut any appearance the
// original knows how to cut (MeshAppearance, DetailAppearance, DynamicMeshAppearance, ComponentAppearance) and attach the trailing damage particle to a
// big enough piece.
//
#ifndef SWG_CLIENT_OBJECT_DYNAMICMESH_DYNAMICMESHAPPEARANCE_H
#define SWG_CLIENT_OBJECT_DYNAMICMESH_DYNAMICMESHAPPEARANCE_H

#include "Appearance.h"
#include "BoxExtent.h"
#include "MeshSplitter.h"
#include "Sphere.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <vector>

class ComponentAppearance;
class DetailAppearance;
class Hardpoint;
class MeshAppearance;
class Object;
class Plane;
class ShaderPrimitiveSet;

class DynamicMeshAppearance : public Appearance
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        LocalShaderPrimitive(const DynamicMeshAppearance &owner, MeshSplitter::PrimitiveData *data);
        virtual ~LocalShaderPrimitive();

        virtual float               alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector        getPosition_w() const;
        virtual float               getDepthSquaredSortKey() const;
        virtual int                 getVertexBufferSortKey() const;
        virtual void                prepareToDraw() const;
        virtual void                draw() const;
        virtual bool                collide(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const;

        MeshSplitter::PrimitiveData *getPrimitiveData() const { return m_data; }
        const BoxExtent &getExtent() const { return m_extent; }
        const Vector &getCenter() const { return m_center; }
        float getRadius() const { return m_radius; }

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);

        const DynamicMeshAppearance *m_owner;          // +4
        Vector m_center;                               // +8
        float m_radius;                                // +0x14
        BoxExtent m_extent;                            // +0x18
        MeshSplitter::PrimitiveData *m_data;           // +0x4c
    };

    typedef std::vector<MeshSplitter::PrimitiveData *> PrimitiveDataList;

    // takes the primitives of the list (which it empties)
    explicit DynamicMeshAppearance(PrimitiveDataList &primitives);
    virtual ~DynamicMeshAppearance();

    virtual const Sphere *getSphere() const;
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;
    virtual bool implementsCollide() const;
    virtual AxialBox getTangibleExtent() const;
    virtual bool findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const;
    virtual int getHardpointCount() const;
    virtual int getHardpointIndex(const CrcString &hardpointName, bool optional = false) const;
    virtual const Hardpoint &getHardpoint(int index) const;
    virtual void render() const;

    void setAlpha(float alpha) { m_alpha = alpha; }
    float getAlpha() const { return m_alpha; }
    const Vector &getSplitCenter() const { return m_splitCenter; }
    void setSplitCenter(const Vector &center) { m_splitCenter = center; }
    const MeshSplitter::EdgeList &getSplitEdges() const { return *m_splitEdges; }
    void setSplitEdges(const MeshSplitter::EdgeList &edges) { *m_splitEdges = edges; }
    int getNumberOfLocalShaderPrimitives() const { return static_cast<int>(m_localShaderPrimitives.size()); }
    const LocalShaderPrimitive &getLocalShaderPrimitive(int index) const { return *m_localShaderPrimitives[static_cast<size_t>(index)]; }

    static void setDetailLevelBias(int bias);
    static int getDetailLevelBias();
    static bool getShowSplitEdge();

    // cuts `appearance` along `plane` (in the appearance's space).  A component appearance gives Objects (frontObject / backObject, holding
    // the cut parts as children), the others give appearances (front / back).  `jitter` moves the new vertices of the cut (MeshSplitter), pieces at least
    // `minimumTrailRadius` big get the trailing damage particle.  False when nothing was cut.
    static bool splitAppearance(Appearance &appearance, const Plane &plane, const Vector &jitter, Object *&frontObject, Object *&backObject,
                                DynamicMeshAppearance *&front, DynamicMeshAppearance *&back, float minimumTrailRadius);
    static bool splitAppearance(Appearance &appearance, const Plane &plane, const Vector &jitter, DynamicMeshAppearance *&front,
                                DynamicMeshAppearance *&back, float minimumTrailRadius);
    static bool splitMeshAppearance(const MeshAppearance &mesh, const Plane &plane, const Vector &jitter, DynamicMeshAppearance *&front,
                                    DynamicMeshAppearance *&back);
    static bool splitShaderPrimitiveSet(const ShaderPrimitiveSet &shaderPrimitiveSet, const Plane &plane, const Vector &jitter, DynamicMeshAppearance *&front,
                                        DynamicMeshAppearance *&back);
    static bool splitDynamicMeshAppearance(const DynamicMeshAppearance &dynamicMesh, const Plane &plane, const Vector &jitter, DynamicMeshAppearance *&front,
                                           DynamicMeshAppearance *&back);
    static bool splitDetailAppearance(DetailAppearance &detail, const Plane &plane, const Vector &jitter, Object *&frontObject, Object *&backObject,
                                      DynamicMeshAppearance *&front, DynamicMeshAppearance *&back, float minimumTrailRadius);
    static bool splitComponentAppearance(ComponentAppearance &component, const Plane &plane, const Vector &jitter, Object *&frontObject, Object *&backObject,
                                         float minimumTrailRadius);
    // a piece whose box is at least `minimumRadius` (half the diagonal) big gets appearance/pt_ship_trailing_damage_5.prt as a child, facing
    // along `normal`, at the center of the cut when the piece is a DynamicMeshAppearance
    static void attachTrailingDamage(Object &piece, const Vector &normal, float minimumRadius);

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    DynamicMeshAppearance(const DynamicMeshAppearance &);
    DynamicMeshAppearance &operator=(const DynamicMeshAppearance &);

    void computeSphereAndBox();
    void createExtentAndDpvsObject();
    // the end: a DynamicMeshAppearance of the list, the cut edges (debug) and their center
    static DynamicMeshAppearance *create(PrimitiveDataList &primitives, const MeshSplitter::EdgeList &edges, const Vector &edgeCenter);

    Sphere m_sphere;                                   // +0x54
    BoxExtent m_boxExtent;                             // +0x64
    DPVS::Object *m_dpvsObject;                        // +0x98
    std::vector<LocalShaderPrimitive *> m_localShaderPrimitives;   // +0x9c
    MeshSplitter::EdgeList *m_splitEdges;              // +0xa8
    float m_alpha;                                     // +0xac
    std::vector<const Hardpoint *> *m_hardpoints;      // +0xb0
    Vector m_splitCenter;                              // +0xb4
};

#endif
