// dpvs.dll: the objects in the visibility query (their boxes kept up to date, their tests and lists)
// DpvsObjectQuery.cpp
//
#include "DpvsVisibility.h"

#include "DpvsMath.h"

namespace dpvs
{
    i32 g_boundsWork = 0;

    namespace
    {
        using X87::Ext;

        // the cache (64 entries {matrix, object, camera frame})
        struct ObjectCameraEntry
        {
            Matrix3x4 matrix;              // +0x00
            ImpObject *object;             // +0x30
            u32 frame;                     // +0x34
            u32 pad[2];
        };
        SWG_ORIGINAL_LAYOUT(sizeof(ObjectCameraEntry) == 0x40, "the object-camera cache entry");
        ObjectCameraEntry g_objectCamera[64];
        struct CacheRegistration
        {
            CacheRegistration() { registerOriginalRange(g_objectCamera, sizeof(g_objectCamera), 0x61a41964, "the object-to-camera cache"); }
        } s_cacheRegistration;
    }

    bool cellTest(PublicObject *cell, int property)
    {
        enter();
        const ImpCell *const c = implementationOf<ImpCell>(cell);
        bool result = false;
        if (property == 0)
            result = (c->flags & 1) != 0;
        else if (property == 1)
            result = ((c->flags >> 1) & 1) != 0;
        leave();
        return result;
    }

    // out = b * a (3x4, the rows of b with the columns of a)
    void multiply3x4(Matrix3x4 &out, const Matrix3x4 &a, const Matrix3x4 &b)
    {
        const X87::Rounder r;
        const float *const A = a.m;
        const float *const B = b.m;
        float o[12];
        for (int row = 0; row < 3; ++row)
        {
            const double x = B[4 * row], y = B[4 * row + 1], z = B[4 * row + 2];
            for (int c = 0; c < 4; ++c)
            {
                Ext v = (r.e(z) * A[8 + c] + r.e(y) * A[4 + c]) + r.e(x) * A[c];
                if (c == 3)
                    v = v + B[4 * row + 3];
                o[4 * row + c] = v.toFloat();
            }
        }
        std::memcpy(out.m, o, sizeof(o));
    }

    // the camera's position in the object (-M^-1 t by cofactors, scaled by -1 / det)
    float *eyeInObject(float out[3], const Matrix3x4 &matrix)
    {
        const X87::Rounder r;
        const float *const M = matrix.m;
        const float c0 = (r.e(M[10]) * M[5] - r.e(M[9]) * M[6]).toFloat();
        const float c1 = (r.e(M[8]) * M[6] - r.e(M[10]) * M[4]).toFloat();
        // the third cofactor enters the determinant as the x87 value (fst keeps it on the stack), the out[2] term as the stored float -- the same at
        // the 24-bit precision control, not at 53 (the eyes the mesh silhouettes keep in their cache blocks depend on it)
        const Ext c2e = r.e(M[9]) * M[4] - r.e(M[8]) * M[5];
        const float c2 = c2e.toFloat();
        const float s = (-1.0 / ((c2e * M[2] + r.e(c1) * M[1]) + r.e(c0) * M[0])).toFloat();
        out[0] = ((((r.e(M[9]) * M[2] - r.e(M[10]) * M[1]) * M[7] + (r.e(M[6]) * M[1] - r.e(M[5]) * M[2]) * M[11]) + r.e(c0) * M[3]) * s).toFloat();
        out[1] = ((((r.e(M[10]) * M[0] - r.e(M[8]) * M[2]) * M[7] + (r.e(M[4]) * M[2] - r.e(M[6]) * M[0]) * M[11]) + r.e(c1) * M[3]) * s).toFloat();
        out[2] = ((((r.e(M[8]) * M[1] - r.e(M[9]) * M[0]) * M[7] + (r.e(M[5]) * M[0] - r.e(M[4]) * M[1]) * M[11]) + r.e(c2) * M[3]) * s).toFloat();
        return out;
    }

    // the object-to-camera matrix (cellToCamera * objectToCell), cached per object and camera frame
    Matrix3x4 *objectToCamera(ImpObject *object, ImpCamera *camera)
    {
        const u32 o = static_cast<u32>(reinterpret_cast<uptr>(object));
        const u32 slot = ((((o >> 8) * 0xfffffff1u) & 0x3f) ^ ((o >> 16) & 0x3f));
        ObjectCameraEntry &e = g_objectCamera[slot];
        if (e.object != object || e.frame != camera->objectStamp)
        {
            ++statistic(kStatObjectCameraMatrices);
            e.object = object;
            e.frame = camera->objectStamp;
            multiply3x4(e.matrix, object->objectToCell, camera->cellToCamera);
        }
        return &e.matrix;
    }

    // the model's box; a model without a fixed box (a mesh) is brought up to date one call in 128
    const Matrix3x4 *modelBox(ImpModel *model)
    {
        if ((model->flags & 4) == 0 && (g_random.next() & 0x7f) == 0)
            model->vtable->update(model);
        return &model->obb;
    }

    // the object's box in the cell (the model's box moved by the object's matrix)
    void objectBounds(ImpObject *object, float out[6])
    {
        const X87::Rounder r;
        const float *const B = modelBox(object->model)->m;
        const float *const A = object->objectToCell.m;
        const Ext cx = ((r.e(B[7]) * A[1] + r.e(B[3]) * A[0]) + r.e(A[2]) * B[11]) + A[3];
        const float cy = (((r.e(A[6]) * B[11] + r.e(B[3]) * A[4]) + r.e(A[5]) * B[7]) + A[7]).toFloat();
        const float cz = (((r.e(B[7]) * A[9] + r.e(A[10]) * B[11]) + r.e(A[8]) * B[3]) + A[11]).toFloat();
        const auto magnitude = [](const Ext &v) {
            Ext a = v;
            a.v = std::fabs(a.v);
            return a;
        };
        const Ext ex = (magnitude((r.e(B[10]) * A[2] + r.e(B[2]) * A[0]) + r.e(B[6]) * A[1]) + magnitude((r.e(B[9]) * A[2] + r.e(B[1]) * A[0]) + r.e(B[5]) * A[1])) +
                       magnitude((r.e(B[4]) * A[1] + r.e(A[0]) * B[0]) + r.e(B[8]) * A[2]);
        const float ey = ((magnitude((r.e(B[2]) * A[4] + r.e(A[6]) * B[10]) + r.e(A[5]) * B[6]) + magnitude((r.e(B[1]) * A[4] + r.e(A[6]) * B[9]) + r.e(A[5]) * B[5])) +
                          magnitude((r.e(A[6]) * B[8] + r.e(A[5]) * B[4]) + r.e(B[0]) * A[4])).toFloat();
        const float ez = ((magnitude((r.e(A[8]) * B[2] + r.e(A[10]) * B[10]) + r.e(A[9]) * B[6]) + magnitude((r.e(A[8]) * B[1] + r.e(A[10]) * B[9]) + r.e(A[9]) * B[5])) +
                          magnitude((r.e(A[10]) * B[8] + r.e(A[9]) * B[4]) + r.e(A[8]) * B[0])).toFloat();
        out[2] = (r.e(cz) - ez).toFloat();
        out[0] = (cx - ex).toFloat();
        out[1] = (r.e(cy) - ey).toFloat();
        out[4] = (r.e(ey) + cy).toFloat();
        out[5] = (r.e(ez) + cz).toFloat();
        out[3] = (cx + ex).toFloat();
    }

    // the exact box (a mesh's vertices moved by the object's matrix, else the model's box), its degenerate sides opened
    void objectBoundsExact(ImpObject *object)
    {
        ModelVertices counts = {nullptr, 0};
        object->model->vtable->getCounts(object->model, &counts);
        float *const box = reinterpret_cast<float *>(object->cellBox);
        if (counts.count > 0)
        {
            boxOfTransformedPoints(box, counts.vertices, object->objectToCell, counts.count);
            g_boundsWork += counts.count;
        }
        else
            objectBounds(object, box);
        fixDegenerateBox(box);
    }

    namespace
    {
        // the motion block (+0xc0, 0x20 bytes): the box's growth factor, the time, the last position and the velocity (Object::setObjectToCellMatrix keeps them)
        void resetMotion(ImpObject *o, float *m)
        {
            const float x = o->objectToCell.m[3], y = o->objectToCell.m[7], z = o->objectToCell.m[11];
            m[3] = y;
            m[4] = z;
            m[2] = x;
            m[1] = g_currentTime;
            m[5] = 0.0f;
            m[6] = 0.0f;
            m[7] = 0.0f;
            m[0] = asFloat(kFloat0_6Bits);
        }

        // the box of a dirty object: exact for the young (seen within 10 queries) and the few, else grown ahead of its motion; the database links follow
        void objectUpdate(ImpObject *o)
        {
            if (!o->cell || !(o->flags & 0x40))
                return;
            o->flags |= 0x100;
            DatabaseHandle *const database = implementationOf<ImpCell>(o->cell)->database;
            const bool young = databaseAge(database, o) < 10;
            const u32 f = o->flags;
            bool moved = false;
            if ((f & 0x80000) || (f & 0x10) || ((f & 0x20) && young && g_boundsWork < 10000))
            {
                objectBoundsExact(o);
                if (o->flags & 0x100000)
                {
                    if (o->motion)
                        release(o->motion);
                    o->motion = nullptr;
                    o->flags &= 0xffefffffu;
                }
                databaseUpdateObject(database, o);
                o->flags &= 0xffffffefu;
                return;
            }
            if (!(f & 0x100000))
            {
                float *const m = static_cast<float *>(allocate(0x20));
                if (m)
                    std::memset(m + 2, 0, 0x18);
                o->motion = m;
                resetMotion(o, m);
                o->flags |= 0x100000;
            }
            const X87::Rounder r;
            bool grow = !belowEqualOrUnordered(o->motion[0], asFloat(kFloat0_6Bits)) && young;
            float box[6] = {0, 0, 0, 0, 0, 0};
            objectBounds(o, box);
            const float *const ob = reinterpret_cast<const float *>(o->cellBox);
            if (!grow)
            {
                if (belowOrUnordered(box[0], ob[0]) || !belowEqualOrUnordered(box[3], ob[3]) || belowOrUnordered(box[1], ob[1]) ||
                    !belowEqualOrUnordered(box[4], ob[4]) || belowOrUnordered(box[2], ob[2]) || !belowEqualOrUnordered(box[5], ob[5]))
                    grow = true;
            }
            if (grow)
            {
                moved = true;
                float *const m = o->motion;
                m[0] = (r.e(young ? 0.75 : static_cast<double>(asFloat(kFloat1_4Bits))) * m[0]).toFloat();
                if (!belowOrUnordered((r.e(asFloat(kFloat0_6Bits)) + static_cast<double>(asFloat(kFloat0_03Bits))).v, m[0]))
                    m[0] = asFloat(kFloat0_6Bits);
                if (young)
                {
                    if (!belowEqualOrUnordered(m[0], 10.0))
                        m[0] = 10.0f;
                }
                else if (!belowEqualOrUnordered(m[0], 180.0))
                    m[0] = 180.0f;
                const double k = o->motion[0];
                const float vx = (r.e(k) * o->motion[5]).toFloat();
                const float vy = (r.e(k) * o->motion[6]).toFloat();
                const float vz = (r.e(k) * o->motion[7]).toFloat();
                const Ext ex = r.e(box[3]) - box[0];
                const float ey = (r.e(box[4]) - box[1]).toFloat();
                const float ez = (r.e(box[5]) - box[2]).toFloat();
                const double speed = ((r.e(vy) * vy + r.e(vz) * vz) + r.e(vx) * vx).v;
                const double size = (((r.e(ez) * ez + r.e(ey) * ey) + ex * ex) * 100.0).v;
                float *const out = reinterpret_cast<float *>(o->cellBox);
                if (!belowEqualOrUnordered(size, speed))
                {
                    const float cx = ((r.e(box[3]) + box[0]) * 0.5).toFloat();
                    const float cy = ((r.e(box[4]) + box[1]) * 0.5).toFloat();
                    const float cz = ((r.e(box[5]) + box[2]) * 0.5).toFloat();
                    // half the box grown by 1.2 around its centre, then stretched by the velocity on the side it moves to
                    const double grow12 = asFloat(kFloat1_2Bits);
                    const Ext hx = (ex * 0.5) * grow12;                              // in the register (and stored as a float)
                    const float hy0 = (r.e(ey) * 0.5).toFloat();
                    const float hz0 = (r.e(ez) * 0.5).toFloat();
                    const float hy = (r.e(hy0) * grow12).toFloat();
                    const float hz = (r.e(hz0) * grow12).toFloat();
                    Ext loX = r.e(cx) - hx;
                    Ext loY = r.e(cy) - hy;
                    Ext loZ = r.e(cz) - hz;
                    Ext hiX = r.e((r.e(hx.toFloat()) + cx).toFloat());
                    Ext hiY = r.e((r.e(hy) + cy).toFloat());
                    Ext hiZ = r.e(hz) + cz;
                    if (belowOrUnordered(vx, 0.0))
                        loX = loX + vx;
                    else
                        hiX = hiX + vx;
                    if (belowOrUnordered(vy, 0.0))
                        loY = loY + vy;
                    else
                        hiY = hiY + vy;
                    if (belowOrUnordered(vz, 0.0))
                        loZ = loZ + vz;
                    else
                        hiZ = hiZ + vz;
                    out[0] = loX.toFloat();
                    out[1] = loY.toFloat();
                    out[2] = loZ.toFloat();
                    out[3] = hiX.toFloat();
                    out[4] = hiY.toFloat();
                    out[5] = hiZ.toFloat();
                }
                else
                {
                    resetMotion(o, m);
                    std::memcpy(out, box, sizeof(box));
                }
                fixDegenerateBox(out);
            }
            // to the end of the cell's dirty list, due again a time unit later
            ImpCell *const cell = implementationOf<ImpCell>(o->cell);
            o->flags |= 8;
            o->dirtyPrevious = cell->dirtyTail;
            o->dirtyNext = nullptr;
            if (cell->dirtyTail)
                cell->dirtyTail->dirtyNext = o;
            else
                cell->dirtyHead = o;
            cell->dirtyTail = o;
            o->dirtyTime = (r.e(1.0) + g_currentTime).toFloat();
            o->flags = (o->flags & 0xfffffeffu) | 0x20u;
            if (moved)
            {
                databaseUpdateObject(database, o);
                o->flags &= 0xffffffefu;
            }
        }
    }

    void cellUpdate(ImpCell *cell)
    {
        for (ObjectCameraEntry &e : g_objectCamera)
            e.object = nullptr;
        g_boundsWork = 0;
        const float now = g_currentTime;
        for (ImpObject *o = cell->dirtyHead; o && belowEqualOrUnordered(o->dirtyTime, now); o = cell->dirtyHead)
        {
            ImpObject *const next = o->dirtyNext;
            cell->dirtyHead = next;
            if (!next)
                cell->dirtyTail = nullptr;
            else
                next->dirtyPrevious = nullptr;
            o->dirtyPrevious = nullptr;
            o->dirtyNext = nullptr;
            o->flags &= 0xfffffff7u;
            objectUpdate(o);
        }
    }

    // the model's own test (vtable slot 1) with the camera's position in the object (a portal or region: in its box's frame)
    bool objectModelTest(ImpObject *object, ImpCamera *camera)
    {
        if (((object->flags >> 22) & 1) && !g_view.orthographic)
        {
            Matrix3x4 inverse = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
            inverse3x4(inverse, object->objectToCell);
            Matrix4x4f product = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f}};
            multiply4x4(product, camera->cameraToCell, inverse);
            const float eye[4] = {product.m[3], product.m[7], product.m[11], 1.0f};
            return object->model->vtable->slot1(object->model, eye);
        }
        const Matrix3x4 *const m = objectToCamera(object, camera);
        float v[4] = {0, 0, 0, 0};
        if (!g_view.orthographic)
        {
            float eye[3];
            const float *const p = eyeInObject(eye, *m);
            v[0] = p[0];
            v[1] = p[1];
            v[2] = p[2];
            v[3] = 1.0f;
        }
        else
        {
            Matrix3x4 inverse;
            inverse3x4(inverse, *m);
            v[0] = -inverse.m[2];
            v[1] = -inverse.m[6];
            v[2] = -inverse.m[10];
            v[3] = 0.0f;
        }
        return object->model->vtable->slot1(object->model, v);
    }

    // ---- the lists of the query --------------------------------------------------------------------------------------------------------------------------------------
    void spanAppend(SpanList &list, void *item)
    {
        const u32 level = static_cast<u32>(list.level);
        ++list.appendCount;
        reserveIndex(list.spans, level);
        ++list.spans.data[level].count;
        const u32 at = static_cast<u32>(list.itemCount++);
        reservePlain(list.items, list.itemCapacity, at);
        list.items[at] = item;
    }

    // the object g_view.object is visible: by its type into the lists (objects 1, regions 2, portals 3 / 4)
    void objectVisible(CameraQuery *q, u32 mask)
    {
        ImpObject *const o = g_view.object;
        o->created = g_currentTime;
        switch ((o->flags >> 23) & 7)
        {
        case 1:
            if ((o->flags >> 10) & 1)
            {
                spanAppend(q->objects, o);
                spanAppend(q->masks, reinterpret_cast<void *>(static_cast<uptr>(mask)));
            }
            {
                const i32 n = ++q->visibleObjects;
                if ((q->flags & 2) && n > 0x13 && ((q->averageVisibleObjects * 3) >> 1) <= n && !q->firstFrames && q->cameras.current < 1)
                    occlusionFlush(q);
            }
            break;
        case 2:
            spanAppend(q->regions, o);
            break;
        case 3:
        case 4:
            portalVisible(q, mask);
            break;
        default:
            break;
        }
    }

    // the visibility test of g_view.object for the camera (a visibility parent hidden this frame, the model's own test, occlusion)
    bool objectTestVisible(CameraQuery *q, bool wasVisible)
    {
        ImpCamera *const camera = g_view.camera;
        ImpObject *const o = g_view.object;
        const auto hidden = [&]() {
            o->flags |= 2;
            o->hiddenStamp = camera->objectStamp;
            return false;
        };
        if (o->flags & 1)
        {
            ImpObject *const parent = o->parentLink ? o->parentLink->parent : nullptr;
            if (parent->hiddenStamp == camera->objectStamp)
                return hidden();
        }
        if ((o->model->flags & 1) || ((o->flags >> 22) & 1))
        {
            ++statistic(kStatModelTests);
            if (!objectModelTest(o, camera))
            {
                ++statistic(kStatModelTestsHidden);
                return hidden();
            }
        }
        if ((g_view.flags & 0x400) == 0x400)
        {
            if (!objectOccluded(q, wasVisible))
                return hidden();
        }
        if ((o->flags >> 21) & 1)
        {
            ImpCommanderHeader *const c = activeCommander();
            c->instanceObject = o;
            sendCommand(c, 0x32);
            c->instanceObject = nullptr;
        }
        return true;
    }

    // ---- the sample point of the refined plane test, the sphere of a region -----------------------------------------------------------------------------------------
    // a new sample point of the object (+0x90): a random point of a random triangle of three random vertices of its mesh (the library's generator
    // three indices then two weights), moved into the cell; the object's position when its model has no vertices
    void objectSamplePointUpdate(ImpObject *o)
    {
        ++statistic(kStatSamplePointsPicked);
        o->flags &= ~kObjectNewSamplePoint;
        ModelVertices v = {nullptr, 0};
        o->model->vtable->getCounts(o->model, &v);
        float *const out = objectSamplePoint(o);
        const float *const M = o->objectToCell.m;
        if (!v.vertices)
        {
            out[0] = M[3];
            out[1] = M[7];
            out[2] = M[11];
            return;
        }
        u32 index[3];
        for (u32 &i : index)
            i = (g_random.next() & 0x7fffffffu) % static_cast<u32>(v.count);
        const X87::Rounder r;
        const float u = g_random.nextUnit();
        const Ext oneMinusU = r.e(1.0) - u;
        const float *const A = v.vertices + 3 * index[1];
        const float *const B = v.vertices + 3 * index[0];
        const float a0 = (oneMinusU * A[0]).toFloat();
        const float a1 = (oneMinusU * A[1]).toFloat();
        const float a2 = (oneMinusU * A[2]).toFloat();
        const float b0 = (r.e(u) * B[0]).toFloat();
        const float b1 = (r.e(u) * B[1]).toFloat();
        const Ext b2 = r.e(u) * B[2];
        const float px = (r.e(b0) + a0).toFloat();
        const float py = (r.e(b1) + a1).toFloat();
        const float pz = (b2 + a2).toFloat();
        const float w = g_random.nextUnit();
        const Ext oneMinusW = r.e(1.0) - w;
        const float *const C = v.vertices + 3 * index[2];
        const float c0 = (oneMinusW * C[0]).toFloat();
        const float c1 = (oneMinusW * C[1]).toFloat();
        const float c2 = (oneMinusW * C[2]).toFloat();
        const float q0 = (r.e(px) * w).toFloat();
        const float q1 = (r.e(py) * w).toFloat();
        const Ext q2 = r.e(pz) * w;
        const float qx = (r.e(q0) + c0).toFloat();
        const float qy = (r.e(q1) + c1).toFloat();
        const Ext qz = q2 + c2;                    // also stored as a float: the z row uses the x87 value, the y and x rows the stored float
        const float qzf = qz.toFloat();
        const float z = (((qz * M[10] + r.e(qy) * M[9]) + r.e(qx) * M[8]) + M[11]).toFloat();
        const float y = (((r.e(qzf) * M[6] + r.e(qy) * M[5]) + r.e(qx) * M[4]) + M[7]).toFloat();
        const float x = (((r.e(qzf) * M[2] + r.e(qy) * M[1]) + r.e(qx) * M[0]) + M[3]).toFloat();
        out[0] = x;
        out[1] = y;
        out[2] = z;
    }

    // the bounding sphere of an object in the cell (its model's sphere moved by its matrix, the radius scaled by the longest axis); returns `out`
    const float *objectSphere(ImpObject *o, float out[4])
    {
        const X87::Rounder r;
        const float *const m = o->objectToCell.m;
        const float *const s = o->model->sphere;
        const Ext x = ((r.e(m[1]) * s[1] + r.e(m[2]) * s[2]) + r.e(m[0]) * s[0]) + m[3];
        const Ext y = ((r.e(m[4]) * s[0] + r.e(m[5]) * s[1]) + r.e(m[6]) * s[2]) + m[7];
        const float z = (((r.e(m[8]) * s[0] + r.e(m[9]) * s[1]) + r.e(m[10]) * s[2]) + m[11]).toFloat();
        const auto axis = [&](int c) { return (r.e(m[c]) * m[c] + r.e(m[c + 4]) * m[c + 4]) + r.e(m[c + 8]) * m[c + 8]; };
        Ext largest = axis(0);
        const float l1 = axis(1).toFloat();
        const float l2 = axis(2).toFloat();
        if (belowEqualOrUnordered(largest.v, l1))
            largest = r.e(l1);
        if (belowEqualOrUnordered(largest.v, l2))
            largest = r.e(l2);
        out[0] = x.toFloat();
        out[2] = z;
        out[1] = y.toFloat();
        out[3] = (r.sqrt(largest) * s[3]).toFloat();
        return out;
    }
}
