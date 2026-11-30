// object_special_unit_test.cpp -- behaviour tests of the clientObject special appearances / shadows: every expectation is computed by hand or by an
// independent brute force oracle (double precision), not by the code under test.
//   ShadowManager        distance levels (clamping, the three linear maps), the option flags and their effect on ShadowBlobManager / ShadowVolume
//   ShadowVolume         compaction of a cube, edge connectivity, silhouette extraction against a brute force oracle, the cap index lists, the extruded triangles
//   ShadowBlobManager    the pool of vertex lists
//   ObjectListCamera     the object list bookkeeping and the watched view object
//   Wind controllers     the swing angle and turn angle formulas with hand computed values, the clamp
//   GlowAppearance       the visibility timer / line of sight / fade state machine with a scripted line of sight
//   SetupClientObjectSpecial  the ClientObjectHost shadow seams forward to the classes of this library
#include "TestHarness.h"
#include "ObjectSpecialTestSupport.h"

#include "AlterResult.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientObjectServices.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "ExtentList.h"
#include "Fatal.h"
#include "GlowAppearance.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectList.h"
#include "ObjectListCamera.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SetupClientObjectSpecial.h"
#include "ShaderHost.h"
#include "ShaderTemplateList.h"
#include "ShadowBlobManager.h"
#include "ShadowManager.h"
#include "ShadowVolume.h"
#include "Transform.h"
#include "Watcher.h"
#include "WindControllers.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    class TestCamera : public Camera
    {
    public:
        TestCamera() {}
    protected:
        void drawScene() const override {}
    };

    Gl_api g_api;
    ostest::CountingShaderTemplate *g_shaderTemplate = nullptr;

    bool nearf(float a, float b, float tolerance = 1e-5f) { return std::fabs(a - b) <= tolerance; }

    // ---- ShadowManager ----------------------------------------------------------------------------------------------------------------------
    void testShadowManager()
    {
        ShadowManager::resetForTesting();
        // volumetric distance level 0.5: maximum = (512 - 128) * 0.5 + 128 = 320
        ShadowManager::setVolumetricShadowDistanceLevel(0.5f);
        CHECK(nearf(ShadowManager::getMaximumVolumetricShadowDistance(), 320.0f));
        // detail 1: simple = 256, volumetric = the maximum
        ShadowManager::setShadowDetailLevel(1.0f);
        CHECK(nearf(ShadowManager::getSimpleShadowDistance(), 256.0f));
        CHECK(nearf(ShadowManager::getVolumetricShadowDistance(), 320.0f));
        // detail 0: simple = 32, volumetric = 128
        ShadowManager::setShadowDetailLevel(0.0f);
        CHECK(nearf(ShadowManager::getSimpleShadowDistance(), 32.0f));
        CHECK(nearf(ShadowManager::getVolumetricShadowDistance(), 128.0f));
        // detail 0.25: simple = 224 * 0.25 + 32 = 88, volumetric = (320 - 128) * 0.25 + 128 = 176
        ShadowManager::setShadowDetailLevel(0.25f);
        CHECK(nearf(ShadowManager::getSimpleShadowDistance(), 88.0f));
        CHECK(nearf(ShadowManager::getVolumetricShadowDistance(), 176.0f));
        // the levels are clamped to [0, 1]
        ShadowManager::setShadowDetailLevel(7.0f);
        CHECK(nearf(ShadowManager::getShadowDetailLevel(), 1.0f));
        ShadowManager::setShadowDetailLevel(-3.0f);
        CHECK(nearf(ShadowManager::getShadowDetailLevel(), 0.0f));
        ShadowManager::setVolumetricShadowDistanceLevel(5.0f);
        CHECK(nearf(ShadowManager::getMaximumVolumetricShadowDistance(), 512.0f));
        ShadowManager::setVolumetricShadowDistanceLevel(-1.0f);
        CHECK(nearf(ShadowManager::getMaximumVolumetricShadowDistance(), 128.0f));
        // changing the volumetric level recomputes the volumetric distance with the current detail level
        ShadowManager::setShadowDetailLevel(1.0f);
        ShadowManager::setVolumetricShadowDistanceLevel(1.0f);
        CHECK(nearf(ShadowManager::getVolumetricShadowDistance(), 512.0f));

        // the option flags drive the blob manager and the volumes
        ShadowManager::setSkeletalShadowsNone(true);
        CHECK(ShadowManager::getSkeletalShadowsNone() && !ShadowManager::getSkeletalShadowsSimple() && !ShadowManager::getSkeletalShadowsVolumetric());
        CHECK(!ShadowBlobManager::getEnabled());
        CHECK(!ShadowVolume::getEnabled());
        ShadowManager::setSkeletalShadowsSimple(true);
        CHECK(ShadowManager::getSkeletalShadowsSimple());
        CHECK(ShadowBlobManager::getEnabled());
        ShadowManager::setSkeletalShadowsVolumetric(true);
        CHECK(ShadowManager::getSkeletalShadowsVolumetric());
        CHECK(!ShadowBlobManager::getEnabled());
        ShadowVolume::setDirectionToLight(Vector(0.0f, -1.0f, 0.0f), true);               // getEnabled also needs the volumes not to be disabled for lack of memory
        CHECK(ShadowVolume::getEnabled());
        ShadowManager::setSkeletalShadowsNone(true);
        ShadowManager::setMeshShadowsVolumetric(true);
        CHECK(ShadowManager::getMeshShadowsVolumetric());
        CHECK(ShadowVolume::getEnabled());                       // the mesh shadows alone keep the volumes enabled
        ShadowManager::setMeshShadowsNone(true);
        CHECK(!ShadowManager::getMeshShadowsVolumetric());
        CHECK(!ShadowVolume::getEnabled());
        // setting a false value leaves the state (the setters only act on true)
        ShadowManager::setSkeletalShadowsSimple(true);
        ShadowManager::setSkeletalShadowsSimple(false);
        CHECK(ShadowManager::getSkeletalShadowsSimple());

        // everything off without the render option
        ShadowManager::setEnabled(false);
        const Vector farPosition(1.0f, 2.0f, 3.0f);
        TestCamera camera;
        CHECK(!ShadowManager::simpleShouldRender(camera, farPosition, 1.0f));
        CHECK(!ShadowManager::volumetricShouldRender(camera, farPosition, 1.0f));
        ShadowVolume::resetForTesting();
        ShadowManager::resetForTesting();
    }

    // ---- ShadowVolume ----------------------------------------------------------------------------------------------------------------------
    struct SimpleMesh
    {
        std::vector<Vector> positions;
        std::vector<Index>  indices;
    };

    // a unit cube with eight shared corners and twelve triangles
    SimpleMesh cube(bool splitVertices)
    {
        SimpleMesh mesh;
        static const float c[8][3] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}};
        static const int tri[12][3] = {{0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
        if (!splitVertices)
        {
            for (int i = 0; i < 8; ++i)
                mesh.positions.push_back(Vector(c[i][0], c[i][1], c[i][2]));
            for (int t = 0; t < 12; ++t)
                for (int k = 0; k < 3; ++k)
                    mesh.indices.push_back(static_cast<Index>(tri[t][k]));
        }
        else
        {
            for (int t = 0; t < 12; ++t)
                for (int k = 0; k < 3; ++k)
                {
                    mesh.positions.push_back(Vector(c[tri[t][k]][0], c[tri[t][k]][1], c[tri[t][k]][2]));
                    mesh.indices.push_back(static_cast<Index>(t * 3 + k));
                }
        }
        return mesh;
    }

    SystemVertexBuffer *vertexBufferOf(const SimpleMesh &mesh)
    {
        VertexBufferFormat format;
        format.setFlags(1);
        SystemVertexBuffer *const vb = new SystemVertexBuffer(format, static_cast<int>(mesh.positions.size()));
        VertexBufferWriteIterator v = vb->beginWriteOnly();
        for (size_t i = 0; i < mesh.positions.size(); ++i, ++v)
            v.setPosition(mesh.positions[i]);
        return vb;
    }

    struct D3 { double x, y, z; };
    D3 sub(const D3 &a, const D3 &b) { D3 r = {a.x - b.x, a.y - b.y, a.z - b.z}; return r; }
    D3 cross(const D3 &a, const D3 &b) { D3 r = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; return r; }
    D3 toD3(const Vector &v) { D3 r = {v.x, v.y, v.z}; return r; }

    void testShadowVolume()
    {
        const Shader *const shader = g_shaderTemplate->fetchShader();
        ShadowVolume::installForTesting(shader, shader, shader, shader, false, 4096);

        for (int split = 0; split < 2; ++split)
        {
            const SimpleMesh mesh = cube(split != 0);
            SystemVertexBuffer *const vb = vertexBufferOf(mesh);
            ShadowVolume volume(ShadowVolume::ST_fixedFunction, ShadowVolume::PT_static, "cube");
            volume.addPrimitive(vb->beginReadOnly(), static_cast<int>(mesh.positions.size()), mesh.indices.data(), static_cast<int>(mesh.indices.size()));
            CHECK_EQ(volume.getShadowPrimitiveList().size(), static_cast<size_t>(1));
            const ShadowVolume::ShadowPrimitive &p = *volume.getShadowPrimitiveList()[0];
            CHECK_EQ(p.compactVertexCount, 8);                 // the split corners are joined again
            CHECK_EQ(p.compactIndexCount, 36);
            CHECK_EQ(p.compactFaceCount, 12);
            CHECK_EQ(p.compactEdgeCount, 18);                  // 12 cube edges + 6 diagonals
            bool allShared = true;
            for (int e = 0; e < p.compactEdgeCount; ++e)
                allShared = allShared && p.compactEdgeArray[e].numberOfFaces == 2;
            CHECK(allShared);                                  // a closed mesh: every edge has two faces
            CHECK_EQ(p.shadowVertexBuffer->getNumberOfVertices(), 8);

            // face normals point along the cross product (a - c) x (b - a) of the face
            bool normalsOk = true;
            for (int f = 0; f < p.compactFaceCount; ++f)
            {
                const D3 a = toD3(p.compactVertexArray[p.compactIndexArray[f * 3]]), b = toD3(p.compactVertexArray[p.compactIndexArray[f * 3 + 1]]),
                         c = toD3(p.compactVertexArray[p.compactIndexArray[f * 3 + 2]]);
                const D3 n = cross(sub(a, c), sub(b, a));
                const Vector &got = p.compactFaceNormalArray[f];
                normalsOk = normalsOk && std::fabs(got.x - n.x) < 1e-5 && std::fabs(got.y - n.y) < 1e-5 && std::fabs(got.z - n.z) < 1e-5;
            }
            CHECK(normalsOk);

            // silhouette extraction against a brute force oracle for a set of light directions
            const Vector lights[] = {Vector(0, 1, 0), Vector(0, -1, 0), Vector(1, 0, 0), Vector(0.3f, 0.8f, -0.5f), Vector(-1, -1, -1), Vector(0, 0, 0)};
            for (size_t li = 0; li < sizeof(lights) / sizeof(lights[0]); ++li)
            {
                const Vector &light = lights[li];
                volume.extrudeShadowVolume(light);
                std::vector<bool> lit;
                for (int f = 0; f < p.compactFaceCount; ++f)
                {
                    const D3 a = toD3(p.compactVertexArray[p.compactIndexArray[f * 3]]), b = toD3(p.compactVertexArray[p.compactIndexArray[f * 3 + 1]]),
                             c = toD3(p.compactVertexArray[p.compactIndexArray[f * 3 + 2]]);
                    const D3 n = cross(sub(a, c), sub(b, a));
                    lit.push_back(n.x * light.x + n.y * light.y + n.z * light.z >= 0.0);
                    CHECK_EQ(static_cast<int>(p.compactFaceDotTestArray[f]), static_cast<int>(lit.back()));
                }
                int silhouette = 0, litFaces = 0;
                for (int f = 0; f < p.compactFaceCount; ++f)
                    litFaces += lit[static_cast<size_t>(f)] ? 1 : 0;
                for (int e = 0; e < p.compactEdgeCount; ++e)
                {
                    const ShadowVolume::Edge &edge = p.compactEdgeArray[e];
                    if (edge.numberOfFaces == 2 && lit[static_cast<size_t>(edge.face[0])] != lit[static_cast<size_t>(edge.face[1])])
                        ++silhouette;
                }
                CHECK_EQ(p.shadowFrontIndexCount, litFaces * 3);
                CHECK_EQ(p.shadowBackIndexCount, (12 - litFaces) * 3);
                CHECK_EQ(ShadowVolume::getShadowEdgeVertexCount(0), silhouette * 3);
                CHECK_EQ(ShadowVolume::getShadowEdgeIndexCount(0), silhouette * 3);
                // every extruded triangle: two corners of the mesh and the farPosition point -lightDirection * 256
                const SystemVertexBuffer *const edges = ShadowVolume::getShadowEdgeVertexBuffer(0);
                VertexBufferReadIterator it = edges->beginReadOnly();
                bool farOk = true;
                for (int t = 0; t < silhouette; ++t)
                {
                    ++it;
                    ++it;
                    const Vector &apex = it.getPosition();
                    farOk = farOk && apex.x == -(light.x * 256.0f) && apex.y == -(light.y * 256.0f) && apex.z == -(light.z * 256.0f);
                    ++it;
                }
                CHECK(farOk);
            }
            delete vb;
        }

        // addEdge: a third face on an edge starts a new edge
        ShadowVolume::Edge edges[4];
        int count = 0;
        ShadowVolume::addEdge(edges, count, 1, 2, 0);
        ShadowVolume::addEdge(edges, count, 2, 1, 1);
        CHECK_EQ(count, 1);
        CHECK_EQ(edges[0].numberOfFaces, 2);
        ShadowVolume::addEdge(edges, count, 1, 2, 2);
        CHECK_EQ(count, 2);
        // findOrAdd joins equal positions only
        Vector list[4];
        int vertexCount = 0;
        CHECK_EQ(static_cast<int>(ShadowVolume::findOrAdd(list, vertexCount, Vector(1, 2, 3))), 0);
        CHECK_EQ(static_cast<int>(ShadowVolume::findOrAdd(list, vertexCount, Vector(1, 2, 4))), 1);
        CHECK_EQ(static_cast<int>(ShadowVolume::findOrAdd(list, vertexCount, Vector(1, 2, 3))), 0);
        CHECK_EQ(vertexCount, 2);

        ShadowVolume::resetForTesting();
        shader->release();
    }

    // ---- the seams -----------------------------------------------------------------------------------------------------------------------------
    void testSeams()
    {
        const Shader *const shader = g_shaderTemplate->fetchShader();
        ShadowVolume::installForTesting(shader, shader, shader, shader, false, 4096);
        ShadowManager::resetForTesting();
        SetupClientObjectSpecial::bindClientObjectHost();
        const ClientObjectHost &host = ClientObjectHost::get();
        ShadowManager::setEnabled(true);
        CHECK(host.shadowRenderShadows());
        ShadowManager::setEnabled(false);
        CHECK(!host.shadowRenderShadows());
        ShadowManager::setAllowed(false);
        CHECK(!host.shadowManagerFlag());
        ShadowManager::setAllowed(true);
        CHECK(host.shadowManagerFlag());
        ShadowManager::setSkeletalShadowsNone(true);
        CHECK(host.shadowSkeletalShadowsIsZero() && !host.shadowSkeletalShadowsIsOne());
        ShadowManager::setSkeletalShadowsSimple(true);
        CHECK(!host.shadowSkeletalShadowsIsZero() && host.shadowSkeletalShadowsIsOne());
        ShadowManager::setMeshShadowsVolumetric(true);
        CHECK(host.shadowMeshShadows());

        void *const volume = host.shadowVolumeCreate(false, "seam");
        CHECK(volume != nullptr);
        CHECK_STR(static_cast<ShadowVolume *>(volume)->getDebugName(), "seam");
        CHECK(static_cast<ShadowVolume *>(volume)->getShaderType() == ShadowVolume::ST_fixedFunction);
        CHECK(static_cast<ShadowVolume *>(volume)->getPrimitiveType() == ShadowVolume::PT_static);
        host.shadowVolumeDestroy(volume);
        void *const vertexShaderVolume = host.shadowVolumeCreate(true, "seam2");
        CHECK(static_cast<ShadowVolume *>(vertexShaderVolume)->getShaderType() == ShadowVolume::ST_vertexShader);
        host.shadowVolumeDestroy(vertexShaderVolume);

        ClientObjectHost::reset();
        ShadowManager::resetForTesting();
        ShadowVolume::resetForTesting();
        shader->release();
    }

    // ---- ShadowBlobManager ---------------------------------------------------------------------------------------------------------------------
    void testShadowBlobPool()
    {
        using namespace ShadowBlobManagerNamespace;
        const int before = getPooledVertexListCount();
        VertexList *const list = createVertexList();
        list->push_back(Vertex());
        destroyVertexList(list);
        CHECK_EQ(getPooledVertexListCount(), before + 1);
        VertexList *const again = createVertexList();
        CHECK(again == list);                                   // recycled
        CHECK(again->empty());                                  // and emptied
        CHECK_EQ(getPooledVertexListCount(), before);
        destroyVertexList(again);
    }

    // ---- ObjectListCamera ----------------------------------------------------------------------------------------------------------------------
    void testObjectListCamera()
    {
        ObjectList listA(0), listB(0), listC(0);
        ObjectListCamera camera(3);
        camera.addObjectList(&listA);
        camera.addObjectList(&listB);
        camera.addObjectList(&listC);
        CHECK_EQ(camera.getNumberOfObjectLists(), 3);
        camera.removeObjectList(&listA);                        // the last list takes its place
        CHECK_EQ(camera.getNumberOfObjectLists(), 2);
        CHECK(camera.getObjectList(0) == &listC);
        CHECK(camera.getObjectList(1) == &listB);
        camera.removeObjectList(&listA);                        // not in the camera: nothing happens
        CHECK_EQ(camera.getNumberOfObjectLists(), 2);
        camera.removeObjectList(&listB);
        camera.removeObjectList(&listC);
        CHECK_EQ(camera.getNumberOfObjectLists(), 0);

        Object *const view = new Object;
        camera.setViewObject(view);
        CHECK(camera.getViewObject() == view);
        delete view;
        CHECK(camera.getViewObject() == nullptr);               // the watcher nulls itself
    }

    // ---- wind controllers ----------------------------------------------------------------------------------------------------------------------
    void testWindControllers()
    {
        BannerController banner(nullptr, 1.0f, 0.5f, 2.0f);
        // swing angle = -(wind.z * windScale * angleScale), clamped to +-pi/2
        CHECK(nearf(banner.swingAngle(Vector(0.0f, 0.0f, 2.0f)), -1.0f));
        CHECK(nearf(banner.swingAngle(Vector(5.0f, 5.0f, -0.5f)), 0.25f));
        CHECK(nearf(banner.swingAngle(Vector(0.0f, 0.0f, 100.0f)), -1.5707964f));
        CHECK(nearf(banner.swingAngle(Vector(0.0f, 0.0f, -100.0f)), 1.5707964f));
        // the strength is the length of the wind times the wind scale
        CHECK(nearf(banner.windStrength(Vector(1.0f, 2.0f, 2.0f)), 3.0f));
        BannerController doubled(nullptr, 2.0f, 0.5f, 2.0f);
        CHECK(nearf(doubled.windStrength(Vector(1.0f, 2.0f, 2.0f)), 6.0f));

        FlagController flag(nullptr, 1.0f, 3.0f);
        CHECK(nearf(flag.turnAngle(Vector(3.0f, 99.0f, 4.0f)), std::atan2(3.0f, 4.0f), 1e-6f));
        CHECK(nearf(flag.turnAngle(Vector(-3.0f, 0.0f, 4.0f)), -std::atan2(3.0f, 4.0f), 1e-6f));
        CHECK(nearf(flag.windStrength(Vector(3.0f, 99.0f, 4.0f)), 5.0f));    // the xz plane only

        // a banner follows the wind: the owner is turned about x by the swing angle
        Object *const parent = new Object;
        Object *const owner = new Object;
        parent->addChildObject_o(owner);
        BannerController *const controller = new BannerController(owner, 1.0f, 0.5f, 2.0f);
        ClientWind::setVelocityFunction([](Vector &v) { v = Vector(0.0f, 0.0f, 2.0f); });
        const float result = controller->realAlter(0.1f);
        CHECK(nearf(result, 0.0f));
        // pitch by -1 radian: the z axis (column 2) of the transform tilts: m12 = sin(1), m22 = cos(1) (sign by the Transform convention of pitch_l)
        const Transform &t = owner->getTransform_o2p();
        CHECK(nearf(std::fabs(t.matrix[1][2]), std::sin(1.0f), 1e-5f));
        CHECK(nearf(t.matrix[2][2], std::cos(1.0f), 1e-5f));
        // without a parent the controller asks to be killed
        Object *const orphan = new Object;
        BannerController *const orphanController = new BannerController(orphan, 1.0f, 0.5f, 2.0f);
        CHECK(orphanController->realAlter(0.1f) == AlterResult::cms_kill);
        BannerController *const ownerless = new BannerController(nullptr, 1.0f, 0.5f, 2.0f);
        CHECK(ownerless->realAlter(0.1f) == AlterResult::cms_kill);
        delete ownerless;
        delete orphanController;
        delete orphan;
        delete controller;
        owner->detachFromObject(Object::DF_none);
        delete owner;
        delete parent;
        ClientWind::setVelocityFunction(nullptr);
    }

    // ---- GlowAppearance ------------------------------------------------------------------------------------------------------------------------
    int  g_losCalls = 0;
    bool g_losBlocked = false;
    bool scriptedLineOfSight(const Object &, const Vector &, const Vector &)
    {
        ++g_losCalls;
        return g_losBlocked;
    }

    void testGlow()
    {
        Random::install(5);
        TestCamera *const camera = new TestCamera;
        Transform cameraTransform(Transform::IF_none);
        cameraTransform.resetRotateTranslate_l2p();
        cameraTransform.setPosition_p(Vector(0.0f, 0.0f, -10.0f));
        camera->setTransform_o2p(cameraTransform);
        camera->getTransform_o2w();
        ShaderPrimitiveSorter::setCurrentCamera(*camera);

        GlowAppearance *const glow = new GlowAppearance(g_shaderTemplate, g_shaderTemplate, VectorArgb::solidWhite, 1.0f, 2.0f, 3.0f);
        const float interval = glow->getVisibilityTestInterval();
        CHECK(interval >= 0.25f && interval <= 0.5f);           // random * 2^-33 + 0.25
        CHECK(glow->getFade() == 0.0f && !glow->isBlocked());
        CHECK(nearf(glow->getLocalShaderPrimitive()->getSphere().getRadius(), 3.0f));

        GlowAppearance::setLineOfSightFunction(&scriptedLineOfSight);
        // the glow faces +z (its transform is the identity), the camera is at z = -10: behind it: the camera is not in front, the test is not made
        Appearance::beginNewFrame();
        glow->setRenderedThisFrame();
        Appearance::beginNewFrame();
        g_losCalls = 0;
        glow->updateVisibility(1.0f);                           // the timer passed the interval, the glow was rendered last frame
        CHECK_EQ(g_losCalls, 0);
        CHECK(!glow->isBlocked());
        CHECK(nearf(glow->getFade(), 1.0f));                      // fading in at 8 per second, limited to 1

        // the camera in front of the glow (z = +10): the line of sight test runs, a blocked result fades the glow out at 4 per second
        cameraTransform.setPosition_p(Vector(0.0f, 0.0f, 10.0f));
        camera->setTransform_o2p(cameraTransform);
        camera->getTransform_o2w();
        Appearance::beginNewFrame();
        glow->setRenderedThisFrame();
        Appearance::beginNewFrame();
        g_losBlocked = true;
        glow->updateVisibility(0.0f);
        CHECK_EQ(g_losCalls, 1);
        CHECK(glow->isBlocked());
        glow->updateVisibility(0.125f);                         // 1 - 0.125 * 4 = 0.5
        CHECK(nearf(glow->getFade(), 0.5f));
        glow->updateVisibility(1.0f);
        CHECK(nearf(glow->getFade(), 0.0f));                      // limited to 0
        // not rendered last frame: blocked without a test, however long ago
        Appearance::beginNewFrame();
        Appearance::beginNewFrame();
        g_losCalls = 0;
        glow->updateVisibility(1.0f);
        CHECK_EQ(g_losCalls, 0);
        CHECK(glow->isBlocked());
        // visible again
        Appearance::beginNewFrame();
        glow->setRenderedThisFrame();
        Appearance::beginNewFrame();
        g_losBlocked = false;
        glow->updateVisibility(1.0f);
        CHECK(!glow->isBlocked());
        CHECK(nearf(glow->getFade(), 1.0f));
        glow->resetFade();
        CHECK(glow->getFade() == 0.0f);

        GlowAppearance::setLineOfSightFunction(nullptr);
        delete glow;
        ShaderPrimitiveSorter::clearCurrentCamera();
        delete camera;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        PerThreadData::install();
        Transform::install();
        MemoryBlockManager::install(false);
        PersistentCrcString::install();
        CrcLowerString::install();
        WatchedByList::install();
        FoundationDebug::setThrowOnFatal(true);
        Object::install(false);
        ExtentList::install();
        ObjectExternals::installCollisionExtentHooks();

        g_api = RecordingApi::make();
        g_api.createDynamicVertexBufferData = &ostest::hookCreateDynamicVertexBufferData;
        g_api.createDynamicIndexBufferData = &ostest::hookCreateDynamicIndexBufferData;
        Graphics::installApi(&g_api);
        SystemVertexBuffer::install();
        DynamicVertexBuffer::install();

        ShaderHost::resetToDefaults();
        ShaderHost::services().loadFile = [](const char *, std::vector<uint8_t> &out) { out = {'F','O','R','M',0,0,0,4,'T','S','T','1'}; return true; };
        ShaderHost::services().fileExists = [](const char *) { return true; };
        ShaderTemplateList::install();
        AppearanceTemplate::install();
        AppearanceTemplateList::install(false, false);
        TemporaryCrcString templateName("shader/test_counting.sht", true);
        g_shaderTemplate = new ostest::CountingShaderTemplate(templateName);
        g_shaderTemplate->fetch();

        struct Step { const char *name; void (*run)(); };
        const Step steps[] = {{"shadow manager", &testShadowManager}, {"shadow volume", &testShadowVolume}, {"seams", &testSeams}, {"shadow blob pool", &testShadowBlobPool},
                              {"object list camera", &testObjectListCamera}, {"wind controllers", &testWindControllers}, {"glow", &testGlow}};
        for (const Step &step : steps)
        {
            std::printf("step: %s\n", step.name);
            step.run();
        }
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("object_special_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
