// w29_02_unit_test -- ship destruction and debris.  Behaviour tests without client assets (expectations derived
// by hand): the pieces of a cut (DynamicMeshAppearance from MeshSplitter data: sphere, box, the alpha the sorter sees), DynamicDebrisObject::splitObject
// (the two pieces, a child that is not cut moves to the piece on its side, a creature-less child keeps its transform), splitObjectByPlanes
// (every plane cuts every piece, the cut pieces' slots cleared), setAlpha (over the tree), the motion of a piece (the push
// clamp at 30, the spin clamp at 4, the spin-up of a still piece) and the fade of DynamicDebrisObject::alter in its last second.
#include "W2902Support.h"

#include "DynamicDebrisObject.h"
#include "DynamicMeshAppearance.h"
#include "MeshSplitter.h"
#include "Plane.h"
#include "Random.h"
#include "ShipDebrisSplit.h"
#include "Sphere.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace w2902;

namespace
{
    int g_checks = 0;
    int g_failures = 0;
#define CHECK(cond)                                                                                                                                  \
    do                                                                                                                                               \
    {                                                                                                                                                \
        ++g_checks;                                                                                                                                  \
        if (!(cond))                                                                                                                                 \
        {                                                                                                                                            \
            ++g_failures;                                                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                                              \
        }                                                                                                                                            \
    } while (0)

    // a closed box mesh of 12 triangles (8 corners, position / normal / one 2d texture coordinate set) centered at `center`
    StaticVertexBuffer *makeBox(const Vector &center, float half, StaticIndexBuffer *&ib)
    {
        VertexBufferFormat format;
        format.setFlags(formatFlags(0));
        StaticVertexBuffer *const vb = new StaticVertexBuffer(format, 8);
        vb->lock();
        uint8_t *data = static_cast<uint8_t *>(vb->begin().getDataPointer());
        const VertexBufferDescriptor &d = vb->getVertexDescriptor();
        for (int i = 0; i < 8; ++i, data += d.vertexSize)
        {
            const Vector p(center.x + ((i & 1) ? half : -half), center.y + ((i & 2) ? half : -half), center.z + ((i & 4) ? half : -half));
            Vector n(p.x - center.x, p.y - center.y, p.z - center.z);
            n.normalize();
            const float uv[2] = { (i & 1) ? 1.0f : 0.0f, (i & 2) ? 1.0f : 0.0f };
            std::memcpy(data + d.offsetPosition, &p, 12);
            std::memcpy(data + d.offsetNormal, &n, 12);
            std::memcpy(data + d.offsetTextureCoordinateSet[0], uv, 8);
        }
        vb->unlock();
        static const Index faces[36] = { 0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3 };
        ib = new StaticIndexBuffer(36);
        ib->lock();
        std::memcpy(ib->begin(), faces, sizeof(faces));
        ib->unlock();
        return vb;
    }

    DynamicMeshAppearance *makeBoxAppearance(const TestShaderTemplate &shaderTemplate, const Vector &center, float half)
    {
        StaticIndexBuffer *ib = 0;
        StaticVertexBuffer *const vb = makeBox(center, half, ib);
        std::vector<Index> indices(36);
        ib->lockReadOnly();
        std::memcpy(indices.data(), ib->beginReadOnly(), sizeof(Index) * 36);
        ib->unlock();
        DynamicMeshAppearance::PrimitiveDataList list;
        list.push_back(new MeshSplitter::PrimitiveData(shaderTemplate.shader(), *vb, indices));
        delete vb;
        delete ib;
        return new DynamicMeshAppearance(list);
    }

    // every vertex position of a piece
    std::vector<Vector> positions(const DynamicMeshAppearance &appearance)
    {
        std::vector<Vector> result;
        for (int p = 0; p < appearance.getNumberOfLocalShaderPrimitives(); ++p)
        {
            const StaticVertexBuffer &vb = *appearance.getLocalShaderPrimitive(p).getPrimitiveData()->getVertexBuffer();
            const std::vector<uint8_t> bytes = vertexBytes(vb);
            const VertexBufferDescriptor &d = vb.getVertexDescriptor();
            for (int i = 0; i < vb.getNumberOfVertices(); ++i)
            {
                Vector v;
                std::memcpy(&v, bytes.data() + static_cast<size_t>(i) * static_cast<size_t>(d.vertexSize) + static_cast<size_t>(d.offsetPosition), 12);
                result.push_back(v);
            }
        }
        return result;
    }

    void testAppearance(const TestShaderTemplate &shaderTemplate)
    {
        std::printf("-- DynamicMeshAppearance\n");
        DynamicMeshAppearance *const box = makeBoxAppearance(shaderTemplate, Vector(1.0f, 2.0f, 3.0f), 2.0f);
        CHECK(box->getNumberOfLocalShaderPrimitives() == 1);
        CHECK(box->getAlpha() == 1.0f);
        const AxialBox extent = box->getTangibleExtent();
        CHECK(extent.getMin() == Vector(-1.0f, 0.0f, 1.0f) && extent.getMax() == Vector(3.0f, 4.0f, 5.0f));
        // the center (max + min) / 2, the radius |(max - min) / 2|
        CHECK(box->getSphere()->getCenter() == Vector(1.0f, 2.0f, 3.0f));
        CHECK(std::fabs(box->getSphere()->getRadius() - std::sqrt(12.0f)) < 1e-6f);
        CHECK(box->implementsCollide());
        CHECK(box->getHardpointCount() == 0);
        box->setAlpha(0.25f);
        CHECK(box->getAlpha() == 0.25f);

        // the split of a DynamicMeshAppearance through its middle: two pieces, each on its side, the cut center on the plane
        DynamicMeshAppearance *front = 0, *back = 0;
        const Plane plane(Vector::unitX, -1.0f);                                         // x = 1
        CHECK(DynamicMeshAppearance::splitAppearance(*box, plane, Vector::zero, front, back, -1.0f));
        CHECK(front != 0 && back != 0);
        if (front && back)
        {
            const std::vector<Vector> f = positions(*front), b = positions(*back);
            bool frontOk = !f.empty(), backOk = !b.empty();
            for (size_t i = 0; i < f.size(); ++i)
                frontOk = frontOk && f[i].x >= 1.0f - 1e-4f;
            for (size_t i = 0; i < b.size(); ++i)
                backOk = backOk && b[i].x <= 1.0f + 1e-4f;
            CHECK(frontOk);
            CHECK(backOk);
            CHECK(std::fabs(front->getSplitCenter().x - 1.0f) < 1e-5f);
            CHECK(front->getTangibleExtent().getMin().x >= 1.0f - 1e-4f && back->getTangibleExtent().getMax().x <= 1.0f + 1e-4f);
        }
        // a plane that misses the mesh: everything on one side
        DynamicMeshAppearance *front2 = 0, *back2 = 0;
        CHECK(DynamicMeshAppearance::splitAppearance(*box, Plane(Vector::unitX, 10.0f), Vector::zero, front2, back2, -1.0f));
        CHECK(front2 != 0 && back2 == 0);
        delete front;
        delete back;
        delete front2;
        delete box;
    }

    void testDebrisSplit(const TestShaderTemplate &shaderTemplate)
    {
        std::printf("-- DynamicDebrisObject::splitObject / splitObjectByPlanes / setAlpha\n");
        Object object;
        object.setAppearance(makeBoxAppearance(shaderTemplate, Vector::zero, 2.0f));
        // child A: a mesh entirely in front of x = 0 -- it is "cut" into one piece (a copy) that becomes a child of the front piece; A stays where it is
        Object *const childA = new Object();
        childA->setAppearance(makeBoxAppearance(shaderTemplate, Vector::zero, 0.25f));
        Transform ta;
        ta.setPosition_p(Vector(1.5f, 0.0f, 0.0f));
        childA->setTransform_o2p(ta);
        object.addChildObject_o(childA);
        // child B: an appearance that cannot be cut, behind x = 0 -- it moves to the back piece with its transform
        Object *const childB = new Object();
        childB->setAppearance(new Appearance(0));
        Transform tb;
        tb.setPosition_p(Vector(-1.5f, 0.5f, 0.0f));
        childB->setTransform_o2p(tb);
        object.addChildObject_o(childB);

        DynamicDebrisObject *front = 0, *back = 0;
        CHECK(DynamicDebrisObject::splitObject(object, Plane(Vector::unitX, 0.0f), front, back, -1.0f));
        CHECK(front != 0 && back != 0);
        CHECK(object.getNumberOfChildObjects() == 1 && object.getChildObject(0) == childA);   // B left the object, A stayed
        if (front && back)
        {
            CHECK(dynamic_cast<DynamicMeshAppearance *>(front->getAppearance()) != 0);
            CHECK(front->getNumberOfChildObjects() == 1);
            DynamicDebrisObject *const copyOfA = front->getNumberOfChildObjects() == 1 ? dynamic_cast<DynamicDebrisObject *>(front->getChildObject(0)) : 0;
            CHECK(copyOfA != 0 && copyOfA->getTransform_o2p().getPosition_p() == Vector(1.5f, 0.0f, 0.0f));
            CHECK(back->getNumberOfChildObjects() == 1 && back->getChildObject(0) == childB);
            CHECK(childB->getTransform_o2p().getPosition_p() == Vector(-1.5f, 0.5f, 0.0f));
            DynamicDebrisObject::setAlpha(*front, 0.5f);                                 // over the tree
            CHECK(static_cast<DynamicMeshAppearance *>(front->getAppearance())->getAlpha() == 0.5f);
            if (copyOfA)
                CHECK(static_cast<DynamicMeshAppearance *>(copyOfA->getAppearance())->getAlpha() == 0.5f);
            CHECK(static_cast<DynamicMeshAppearance *>(childA->getAppearance())->getAlpha() == 1.0f);
        }
        delete front;
        delete back;

        // two planes: the second cuts both pieces of the first (their slots cleared, four new pieces at the end)
        Object object2;
        object2.setAppearance(makeBoxAppearance(shaderTemplate, Vector::zero, 2.0f));
        std::vector<Plane> planes;
        planes.push_back(Plane(Vector::unitX, 0.0f));
        planes.push_back(Plane(Vector::unitY, 0.0f));
        std::vector<DynamicDebrisObject *> debris;
        CHECK(DynamicDebrisObject::splitObjectByPlanes(object2, planes, debris, -1.0f));
        CHECK(debris.size() == 6);
        int live = 0;
        for (size_t i = 0; i < debris.size(); ++i)
            if (debris[i])
                ++live;
        CHECK(live == 4);
        CHECK(debris.size() == 6 && debris[0] == 0 && debris[1] == 0);
        for (size_t i = 0; i < debris.size(); ++i)
            delete debris[i];
        std::vector<DynamicDebrisObject *> none;
        CHECK(!DynamicDebrisObject::splitObjectByPlanes(object2, std::vector<Plane>(), none, -1.0f));
    }

    void testMotion()
    {
        std::printf("-- ShipDebrisSplit::computeMotion\n");
        Random::setSeed(29);
        int pushClamped = 0, spunUp = 0;
        for (int i = 0; i < 2000; ++i)
        {
            const Vector shipVelocity(0.0f, 0.0f, static_cast<float>(i % 50));
            const float scale = (i % 3 == 0) ? 200.0f : 5.0f;
            const Vector offset(static_cast<float>((i * 7) % 11 - 5) * scale, static_cast<float>((i * 3) % 13 - 6), static_cast<float>((i * 5) % 9 - 4));
            const Vector center(static_cast<float>(i % 5) - 2.0f, 0.5f, -1.0f);
            const Vector sphereCenter = (i % 4 == 0) ? Vector(0.01f, 0.0f, 0.0f) : Vector(static_cast<float>(i % 7) - 3.0f, 1.0f, 2.0f);
            Vector velocity, spin;
            ShipDebrisSplit::computeMotion(shipVelocity, offset, center, sphereCenter, 10.0f, velocity, spin);
            const Vector push(velocity.x - shipVelocity.x, velocity.y - shipVelocity.y, velocity.z - shipVelocity.z);
            CHECK(std::fabs(push.x) <= 30.0f + 1e-4f && std::fabs(push.y) <= 30.0f + 1e-4f && std::fabs(push.z) <= 30.0f + 1e-4f);
            CHECK(std::fabs(spin.x) <= 4.0f && std::fabs(spin.y) <= 4.0f && std::fabs(spin.z) <= 4.0f);
            if (std::fabs(push.x) >= 30.0f - 1e-4f)
                ++pushClamped;
            // a still piece (0.01 / 10 * up to 8 is far below sqrt(0.05)) spins up by up to 4 on x
            if (i % 4 == 0)
            {
                CHECK(spin.x >= 0.001f && spin.x <= 4.0f + 0.01f);
                if (spin.x > 0.1f)
                    ++spunUp;
            }
        }
        CHECK(pushClamped > 0);
        CHECK(spunUp > 0);
    }

    void testFade(const TestShaderTemplate &shaderTemplate)
    {
        std::printf("-- DynamicDebrisObject::alter fade\n");
        DynamicDebrisObject debris;
        debris.setAppearance(makeBoxAppearance(shaderTemplate, Vector::zero, 1.0f));
        debris.setup(1.5f, Vector::zero, Vector::zero);
        static_cast<void>(debris.alter(0.25f));                                          // 1.25 s left: no fade yet
        CHECK(static_cast<DynamicMeshAppearance *>(debris.getAppearance())->getAlpha() == 1.0f);
        static_cast<void>(debris.alter(0.5f));                                           // 0.75 s left
        CHECK(static_cast<DynamicMeshAppearance *>(debris.getAppearance())->getAlpha() == 0.75f);
        const float result = debris.alter(1.0f);                                         // ran out: killed (3.4e38)
        CHECK(result > 1e38f);
        DynamicDebrisObject forever;
        forever.setAppearance(makeBoxAppearance(shaderTemplate, Vector::zero, 1.0f));
        forever.setup(0.5f, Vector::zero, Vector::zero);
        forever.setInfiniteLifetime(true);
        static_cast<void>(forever.alter(0.25f));
        CHECK(static_cast<DynamicMeshAppearance *>(forever.getAppearance())->getAlpha() == 1.0f);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    installEnvironment();
    Random::install(29);
    const TestShaderTemplate shaderTemplate;
    testAppearance(shaderTemplate);
    testDebrisSplit(shaderTemplate);
    testMotion();
    testFade(shaderTemplate);
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
