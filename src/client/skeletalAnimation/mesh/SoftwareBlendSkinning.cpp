// SoftwareBlendSkinning.cpp -- see SoftwareBlendSkinning.h for the data layouts.
//
// x87 precision.  The original runs with the x87 precision control at 53 bits (control word 0x27f).  Each expression below follows the
// original: products of two floats are exact in `double`, the sums are formed in the order the original forms them (the association matters for the
// last bit and is NOT the same in every function), and values are rounded to `float` exactly where the original stores them (fstp dword / the float
// arguments of the Vector constructor).  The SSE kernels use the same intrinsics, in the same order, as the original.
#include "SoftwareBlendSkinning.h"
#include "BoxExtent.h"
#include "clientGraphics/VertexBufferIterator.h"

#include <emmintrin.h>
#include <xmmintrin.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float  F(double v) { return static_cast<float>(v); }
    inline double M(float a, float b) { return static_cast<double>(a) * static_cast<double>(b); }    // exact in double (24 + 24 bit mantissas)

    const float kFloatMax = 3.4028234663852886e+38f;       // 0x7f7fffff

    inline const float *flat(const PoseModelTransform &t) { return &t.matrix[0][0]; }
}

// ======================================================================================================================
// PoseModelTransform
// ======================================================================================================================

// fill_vb_work construct writes an identity PoseModelTransform
void PoseModelTransform::makeIdentity()
{
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r)
            matrix[c][r] = (c == r) ? 1.0f : 0.0f;
}

// x = ((m8*z + m4*y) + x*m0) + m12  y = ((m9*z + m1*x) + m5*y) + m13  z = ((m10*z + m2*x) + m6*y) + m14  (float stores)
Vector PoseModelTransform::rotateTranslate_l2p(const Vector &v) const
{
    const float *m = flat(*this);
    const float z = F(((M(m[10], v.z) + M(m[2], v.x)) + M(m[6], v.y)) + D(m[14]));
    const float y = F(((M(m[9], v.z) + M(m[1], v.x)) + M(m[5], v.y)) + D(m[13]));
    const float x = F(((M(m[8], v.z) + M(m[4], v.y)) + M(v.x, m[0])) + D(m[12]));
    return Vector(x, y, z);
}

Vector PoseModelTransform::rotate_l2p(const Vector &v) const
{
    const float *m = flat(*this);
    const float z = F((M(m[10], v.z) + M(m[2], v.x)) + M(m[6], v.y));
    const float y = F((M(m[9], v.z) + M(m[1], v.x)) + M(m[5], v.y));
    const float x = F((M(m[8], v.z) + M(m[4], v.y)) + M(v.x, m[0]));
    return Vector(x, y, z);
}

namespace SoftwareBlend
{
    // ==================================================================================================================
    // work area
    // ==================================================================================================================

    // hard branch: zero the 0xc0 work bytes, identity xf, min/max, pointers
    void constructWork(FillVbWork &w, int vertexCount, const SourceVertex *sourceVectors, const Dot3Vector *sourceDot3Vectors, const PoseModelTransform *transformArray,
                       int vertexSize, uint8_t *viter, uint8_t *dot3viter)
    {
        std::memset(&w, 0, sizeof(w));
        w.xf.makeIdentity();
        w.minVector[0] = w.minVector[1] = w.minVector[2] = kFloatMax;
        w.maxVector[0] = w.maxVector[1] = w.maxVector[2] = -kFloatMax;
        w.vertexCount = vertexCount;
        w.transformArray = transformArray;
        w.vertexSize = vertexSize;
        w.viter = viter;
        w.dot3viter = dot3viter;
        w.sourceVectors = sourceVectors;
        w.sourceVectorsEnd = sourceVectors + vertexCount;
        w.sourceDot3Vectors = sourceDot3Vectors;
        w.sourceDot3VectorsEnd = sourceDot3Vectors ? sourceDot3Vectors + vertexCount : nullptr;
        w.sourceVectorPrefetch = sourceVectors;             // 0xa0: src + 0x100 in the original (prefetch hint only, never dereferenced)
        w.sourceDot3Prefetch = sourceDot3Vectors;
    }

    namespace
    {
        // the strict `>` / `<` updates of the x87 kernels (fcomp + status word tests: NaN never updates)
        inline void updateMinMax(FillVbWork &w)
        {
            for (int i = 0; i < 3; ++i)
                if (w.position[i] > w.maxVector[i])
                    w.maxVector[i] = w.position[i];
            for (int i = 0; i < 3; ++i)
                if (w.position[i] < w.minVector[i])
                    w.minVector[i] = w.position[i];
        }

        inline void storePositionNormal(FillVbWork &w)
        {
            std::memcpy(w.viter, w.position, 12);
            std::memcpy(w.viter + 12, w.normal, 12);
        }
    }

    // ==================================================================================================================
    // hard skinning kernels
    // ==================================================================================================================

    void fillVertexBufferHard_x87(FillVbWork &w)
    {
        while (w.sourceVectors != w.sourceVectorsEnd)
        {
            const SourceVertex &sv = *w.sourceVectors;
            const float *m = flat(w.transformArray[sv.m_firstTransformData.m_transformIndex]);
            w.xfPointer = &w.transformArray[sv.m_firstTransformData.m_transformIndex];
            const float px = sv.m_position.x, py = sv.m_position.y, pz = sv.m_position.z;
            w.position[0] = F(((M(m[8], pz) + M(m[4], py)) + M(px, m[0])) + D(m[12]));
            w.position[1] = F(((M(m[9], pz) + M(m[5], py)) + M(m[1], px)) + D(m[13]));
            w.position[2] = F(((M(m[10], pz) + M(m[6], py)) + M(m[2], px)) + D(m[14]));
            const float nx = sv.m_normal.x, ny = sv.m_normal.y, nz = sv.m_normal.z;
            w.normal[0] = F((M(m[8], nz) + M(m[4], ny)) + M(nx, m[0]));
            w.normal[1] = F((M(m[9], nz) + M(m[1], nx)) + M(m[5], ny));
            w.normal[2] = F((M(m[10], nz) + M(m[2], nx)) + M(m[6], ny));
            updateMinMax(w);
            storePositionNormal(w);
            w.viter += w.vertexSize;
            ++w.sourceVectors;
        }
    }

    void fillDot3VertexBufferHard_x87(FillVbWork &w)
    {
        while (w.sourceVectors != w.sourceVectorsEnd)
        {
            const SourceVertex &sv = *w.sourceVectors;
            const float *m = flat(w.transformArray[sv.m_firstTransformData.m_transformIndex]);
            w.xfPointer = &w.transformArray[sv.m_firstTransformData.m_transformIndex];
            const float px = sv.m_position.x, py = sv.m_position.y, pz = sv.m_position.z;
            w.position[0] = F(((M(m[8], pz) + M(m[4], py)) + M(px, m[0])) + D(m[12]));
            w.position[1] = F(((M(m[1], px) + M(m[9], pz)) + M(m[5], py)) + D(m[13]));
            w.position[2] = F(((M(m[2], px) + M(m[10], pz)) + M(m[6], py)) + D(m[14]));
            const float nx = sv.m_normal.x, ny = sv.m_normal.y, nz = sv.m_normal.z;
            w.normal[0] = F((M(m[8], nz) + M(m[4], ny)) + M(nx, m[0]));
            w.normal[1] = F((M(m[9], nz) + M(m[1], nx)) + M(m[5], ny));
            w.normal[2] = F((M(m[10], nz) + M(m[2], nx)) + M(m[6], ny));
            const Dot3Vector &d3 = *w.sourceDot3Vectors;
            const float dx = d3.m_dot3Vector.x, dy = d3.m_dot3Vector.y, dz = d3.m_dot3Vector.z;
            w.dot3[0] = F((M(m[4], dy) + M(m[8], dz)) + M(dx, m[0]));
            w.dot3[1] = F((M(m[5], dy) + M(m[1], dx)) + M(m[9], dz));
            w.dot3[2] = F((M(m[6], dy) + M(m[2], dx)) + M(m[10], dz));
            updateMinMax(w);
            storePositionNormal(w);
            std::memcpy(w.dot3viter, w.dot3, 12);
            std::memcpy(w.dot3viter + 12, &d3.m_flipState, 4);
            ++w.sourceDot3Vectors;
            w.viter += w.vertexSize;
            w.dot3viter += w.vertexSize;
            ++w.sourceVectors;
        }
    }

    namespace
    {
        // col0*x.x.x.x etc.: the SSE multiply-add chain of the original (columns of the 16-byte aligned PoseModelTransform)
        inline __m128 transformPoint(const float *m, const Vector &v)
        {
            __m128 c0 = _mm_load_ps(m), c1 = _mm_load_ps(m + 4), c2 = _mm_load_ps(m + 8), c3 = _mm_load_ps(m + 12);
            const __m128 x = _mm_shuffle_ps(_mm_load_ss(&v.x), _mm_load_ss(&v.x), 0);
            const __m128 y = _mm_shuffle_ps(_mm_load_ss(&v.y), _mm_load_ss(&v.y), 0);
            const __m128 z = _mm_shuffle_ps(_mm_load_ss(&v.z), _mm_load_ss(&v.z), 0);
            c0 = _mm_mul_ps(c0, x);
            c1 = _mm_mul_ps(c1, y);
            c2 = _mm_mul_ps(c2, z);
            c0 = _mm_add_ps(c0, c1);
            c2 = _mm_add_ps(c2, c3);
            return _mm_add_ps(c0, c2);                 // (col0*x + col1*y) + (col2*z + col3)
        }

        inline __m128 transformVector(const float *m, const Vector &v)
        {
            __m128 c0 = _mm_load_ps(m), c1 = _mm_load_ps(m + 4), c2 = _mm_load_ps(m + 8);
            const __m128 x = _mm_shuffle_ps(_mm_load_ss(&v.x), _mm_load_ss(&v.x), 0);
            const __m128 y = _mm_shuffle_ps(_mm_load_ss(&v.y), _mm_load_ss(&v.y), 0);
            const __m128 z = _mm_shuffle_ps(_mm_load_ss(&v.z), _mm_load_ss(&v.z), 0);
            c0 = _mm_mul_ps(c0, x);
            c1 = _mm_mul_ps(c1, y);
            c2 = _mm_mul_ps(c2, z);
            c0 = _mm_add_ps(c0, c1);
            return _mm_add_ps(c0, c2);                 // (col0*x + col1*y) + col2*z
        }

        // MXCSR |= 0x9d00 (flush to zero, precision / underflow / overflow / denormal masks) around the loop
        struct MxcsrGuard
        {
            MxcsrGuard() : saved(_mm_getcsr()) { _mm_setcsr(saved | 0x9d00u); }
            ~MxcsrGuard() { _mm_setcsr(saved); }
            unsigned saved;
        };
    }

    void fillVertexBufferHard_sse(FillVbWork &w)
    {
        const MxcsrGuard guard;
        __m128 maxV = _mm_load_ps(w.maxVector);
        __m128 minV = _mm_load_ps(w.minVector);
        while (w.sourceVectors != w.sourceVectorsEnd)
        {
            const SourceVertex &sv = *w.sourceVectors;
            const float *m = flat(w.transformArray[sv.m_firstTransformData.m_transformIndex]);
            const __m128 pos = transformPoint(m, sv.m_position);
            _mm_store_ps(w.position, pos);
            maxV = _mm_max_ps(pos, maxV);
            minV = _mm_min_ps(pos, minV);
            _mm_store_ps(w.maxVector, maxV);
            _mm_store_ps(w.minVector, minV);
            _mm_store_ps(w.normal, transformVector(m, sv.m_normal));
            storePositionNormal(w);
            w.viter += w.vertexSize;
            ++w.sourceVectors;
        }
    }

    void fillDot3VertexBufferHard_sse(FillVbWork &w)
    {
        const MxcsrGuard guard;
        __m128 maxV = _mm_load_ps(w.maxVector);
        __m128 minV = _mm_load_ps(w.minVector);
        while (w.sourceVectors != w.sourceVectorsEnd)
        {
            const SourceVertex &sv = *w.sourceVectors;
            const float *m = flat(w.transformArray[sv.m_firstTransformData.m_transformIndex]);
            const __m128 pos = transformPoint(m, sv.m_position);
            _mm_store_ps(w.position, pos);
            maxV = _mm_max_ps(pos, maxV);
            minV = _mm_min_ps(pos, minV);
            _mm_store_ps(w.maxVector, maxV);
            _mm_store_ps(w.minVector, minV);
            _mm_store_ps(w.normal, transformVector(m, sv.m_normal));
            _mm_store_ps(w.dot3, transformVector(m, w.sourceDot3Vectors->m_dot3Vector));
            storePositionNormal(w);
            std::memcpy(w.dot3viter, w.dot3, 12);
            std::memcpy(w.dot3viter + 12, &w.sourceDot3Vectors->m_flipState, 4);
            w.viter += w.vertexSize;
            w.dot3viter += w.vertexSize;
            ++w.sourceDot3Vectors;
            ++w.sourceVectors;
        }
    }

    // tail of skinData: box = [min, max], centre = (max + min) * 0.5 (the z sum is stored as a float before the 0.5 multiply)
    // radius = float(sqrt((dz^2 + dy^2) + dx^2) * 0.5)
    Bounds computeBounds(const float minVector[3], const float maxVector[3])
    {
        const double A = D(maxVector[0]) - D(minVector[0]);
        const double B = D(maxVector[1]) - D(minVector[1]);
        const double C = D(maxVector[2]) - D(minVector[2]);
        const double sumX = D(maxVector[0]) + D(minVector[0]);
        const double sumY = D(maxVector[1]) + D(minVector[1]);
        const float  sumZ = F(D(maxVector[2]) + D(minVector[2]));
        Bounds b;
        b.min = Vector(minVector[0], minVector[1], minVector[2]);
        b.max = Vector(maxVector[0], maxVector[1], maxVector[2]);
        const double half = 0.5;
        b.center = Vector(F(sumX * half), F(sumY * half), F(D(sumZ) * half));
        const double sum = (C * C + B * B) + A * A;
        b.radius = F(std::sqrt(sum) * half);
        return b;
    }

    bool canDoSse() { return IsProcessorFeaturePresent(PF_XMMI_INSTRUCTIONS_AVAILABLE) != 0; }

    // hard branch of skinData
    Bounds skinHard(int vertexCount, const SourceVertex *sourceVectors, const Dot3Vector *sourceDot3Vectors, const PoseModelTransform *transformArray, int vertexSize,
                    uint8_t *viter, uint8_t *dot3viter, bool useSse)
    {
        FillVbWork w;
        constructWork(w, vertexCount, sourceVectors, sourceDot3Vectors, transformArray, vertexSize, viter, dot3viter);
        if (sourceDot3Vectors)
        {
            if (useSse)
                fillDot3VertexBufferHard_sse(w);
            else
                fillDot3VertexBufferHard_x87(w);
        }
        else
        {
            if (useSse)
                fillVertexBufferHard_sse(w);
            else
                fillVertexBufferHard_x87(w);
        }
        return computeBounds(w.minVector, w.maxVector);
    }

    // ==================================================================================================================
    // soft skinning
    // ==================================================================================================================

    namespace
    {
        // Vector * float: each component float(w * v)
        inline Vector scaled(const Vector &v, float w) { return Vector(F(M(w, v.x)), F(M(w, v.y)), F(M(w, v.z))); }
        // Vector +=: dest = float(src + dest)
        inline void accumulate(Vector &dest, const Vector &src)
        {
            dest.x = F(D(src.x) + D(dest.x));
            dest.y = F(D(src.y) + D(dest.y));
            dest.z = F(D(src.z) + D(dest.z));
        }
    }

    // `boxExtent` non-null = the appearance's "update extents" bit ([[this+8]+0x10] & 1): the extent is reset first (BoxExtent::setNegative
    // every odd vertex is added and the centre / radius are recomputed at the end, all inside the original function.
    void fillVertexBufferSoft(int vertexCount, const SourceVertex *sourceVectors, const TransformData *extraTransformData, const Dot3Vector *sourceDot3Vectors,
                              int dot3TextureCoordinateSetIndex, const PoseModelTransform *transformArray, VertexBufferWriteIterator &destVertexIt, BoxExtent *boxExtent)
    {
        if (boxExtent)
            boxExtent->setNegative();
        const TransformData *transformData = extraTransformData;
        if (!sourceDot3Vectors)
        {
            for (int i = 0; i < vertexCount; ++i, ++destVertexIt)
            {
                const SourceVertex &sv = sourceVectors[i];
                const PoseModelTransform &first = transformArray[sv.m_firstTransformData.m_transformIndex];
                const float w = sv.m_firstTransformData.m_transformWeight;
                Vector accPosition = scaled(first.rotateTranslate_l2p(sv.m_position), w);
                Vector accNormal = scaled(first.rotate_l2p(sv.m_normal), w);
                for (int j = sv.m_extraTransformDataCount; j > 0; --j, ++transformData)
                {
                    const PoseModelTransform &xf = transformArray[transformData->m_transformIndex];
                    accumulate(accPosition, scaled(xf.rotateTranslate_l2p(sv.m_position), transformData->m_transformWeight));
                    accumulate(accNormal, scaled(xf.rotate_l2p(sv.m_normal), transformData->m_transformWeight));
                }
                destVertexIt.setPosition(accPosition);
                destVertexIt.setNormal(accNormal);
                if (boxExtent && (i & 1))
                    boxExtent->updateMinAndMax(accPosition);
            }
        }
        else
        {
            for (int i = 0; i < vertexCount; ++i, ++destVertexIt)
            {
                const SourceVertex &sv = sourceVectors[i];
                const Dot3Vector &d3 = sourceDot3Vectors[i];
                const float *m = flat(transformArray[sv.m_firstTransformData.m_transformIndex]);
                const float w = sv.m_firstTransformData.m_transformWeight;
                const float px = sv.m_position.x, py = sv.m_position.y, pz = sv.m_position.z;
                const float nx = sv.m_normal.x, ny = sv.m_normal.y, nz = sv.m_normal.z;
                const float dx = d3.m_dot3Vector.x, dy = d3.m_dot3Vector.y, dz = d3.m_dot3Vector.z;

                // position: X, Y stay unrounded into the multiply; Z is spilled to a float first ([ebp-0xa4])
                const double X = ((M(m[8], pz) + M(py, m[4])) + M(m[0], px)) + D(m[12]);
                const double Y = ((M(py, m[5]) + M(m[1], px)) + M(pz, m[9])) + D(m[13]);
                const float  Zf = F(((M(m[10], pz) + M(m[6], py)) + M(px, m[2])) + D(m[14]));
                Vector accPosition(F(X * D(w)), F(Y * D(w)), F(D(Zf) * D(w)));

                // normal (rounded to float by the Vector constructor call), then scaled
                const Vector n(F((M(nz, m[8]) + M(m[0], nx)) + M(m[4], ny)), F((M(nz, m[9]) + M(m[5], ny)) + M(nx, m[1])), F((M(m[6], ny) + M(nx, m[2])) + M(m[10], nz)));
                Vector accNormal = scaled(n, w);
                // dot3
                const Vector d(F((M(m[8], dz) + M(m[4], dy)) + M(m[0], dx)), F((M(m[1], dx) + M(m[9], dz)) + M(m[5], dy)), F((M(m[10], dz) + M(m[6], dy)) + M(dx, m[2])));
                Vector accDot3 = scaled(d, w);

                for (int j = sv.m_extraTransformDataCount; j > 0; --j, ++transformData)
                {
                    const float *m2 = flat(transformArray[transformData->m_transformIndex]);
                    const float w2 = transformData->m_transformWeight;
                    const Vector p(F(((M(m2[8], pz) + M(m2[4], py)) + M(m2[0], px)) + D(m2[12])), F(((M(m2[9], pz) + M(py, m2[5])) + M(m2[1], px)) + D(m2[13])),
                                   F(((M(m2[10], pz) + M(m2[6], py)) + M(px, m2[2])) + D(m2[14])));
                    accumulate(accPosition, scaled(p, w2));
                    const Vector n2(F((M(m2[0], nx) + M(m2[8], nz)) + M(m2[4], ny)), F((M(nz, m2[9]) + M(ny, m2[5])) + M(m2[1], nx)), F((M(nx, m2[2]) + M(m2[10], nz)) + M(m2[6], ny)));
                    accumulate(accNormal, scaled(n2, w2));
                    const Vector d2(F((M(m2[4], dy) + M(m2[0], dx)) + M(m2[8], dz)), F((M(m2[9], dz) + M(m2[1], dx)) + M(m2[5], dy)), F((M(m2[6], dy) + M(dx, m2[2])) + M(m2[10], dz)));
                    accumulate(accDot3, scaled(d2, w2));
                }
                destVertexIt.setPosition(accPosition);
                destVertexIt.setNormal(accNormal);
                destVertexIt.setTextureCoordinates(dot3TextureCoordinateSetIndex, accDot3.x, accDot3.y, accDot3.z, d3.m_flipState);
                if (boxExtent && (i & 1))
                    boxExtent->updateMinAndMax(accPosition);
            }
        }
        if (boxExtent)
            boxExtent->calculateCenterAndRadius();
    }

    void calculateBoundingBox(int vertexCount, const SourceVertex *sourceVectors, const TransformData *extraTransformData, const PoseModelTransform *transformArray,
                              Vector &minVector, Vector &maxVector)
    {
        minVector = Vector(kFloatMax, kFloatMax, kFloatMax);
        maxVector = Vector(-kFloatMax, -kFloatMax, -kFloatMax);
        const TransformData *transformData = extraTransformData;
        for (int i = 0; i < vertexCount; ++i)
        {
            const SourceVertex &sv = sourceVectors[i];
            const float *m = flat(transformArray[sv.m_firstTransformData.m_transformIndex]);
            const float w = sv.m_firstTransformData.m_transformWeight;
            const float px = sv.m_position.x, py = sv.m_position.y, pz = sv.m_position.z;
            const double X = ((M(m[4], py) + M(m[8], pz)) + M(m[0], px)) + D(m[12]);
            const double Y = ((M(m[5], py) + M(m[1], px)) + M(m[9], pz)) + D(m[13]);
            const float  Zf = F(((M(m[6], py) + M(m[2], px)) + M(m[10], pz)) + D(m[14]));
            Vector v(F(X * D(w)), F(Y * D(w)), F(D(Zf) * D(w)));
            for (int j = sv.m_extraTransformDataCount; j > 0; --j, ++transformData)
            {
                const float *m2 = flat(transformArray[transformData->m_transformIndex]);
                const Vector p(F(((M(m2[4], py) + M(m2[8], pz)) + M(m2[0], px)) + D(m2[12])), F(((M(m2[5], py) + M(m2[1], px)) + M(m2[9], pz)) + D(m2[13])),
                               F(((M(m2[6], py) + M(m2[2], px)) + M(m2[10], pz)) + D(m2[14])));
                accumulate(v, scaled(p, transformData->m_transformWeight));
            }
            if (v.z < minVector.z) minVector.z = v.z;
            if (v.y < minVector.y) minVector.y = v.y;
            if (v.x < minVector.x) minVector.x = v.x;
            if (maxVector.z < v.z) maxVector.z = v.z;
            if (maxVector.y < v.y) maxVector.y = v.y;
            if (maxVector.x < v.x) maxVector.x = v.x;
        }
    }

    // ==================================================================================================================
    // Mesh (data of the primitive)
    // ==================================================================================================================

    namespace
    {
        struct IndexedTriangle
        {
            int i[3];
            bool operator<(const IndexedTriangle &o) const
            {
                if (i[0] != o.i[0]) return i[0] < o.i[0];
                if (i[1] != o.i[1]) return i[1] < o.i[1];
                return i[2] < o.i[2];
            }
        };
    }

    bool Mesh::build(const MeshConstructionHelper &mesh, int shaderIndex, bool useMultiStreamVertexBuffers)
    {
        const MeshConstructionHelper::PerShaderData *const psd = mesh.getPerShaderData(shaderIndex);
        if (!psd)
            return false;
        const unsigned inputFormat = mesh.getVertexFormat(psd);
        hasArgb = (inputFormat & MeshConstructionHelper::SVF_argb) != 0;
        const int tcSetCount = mesh.getTextureCoordinateSets(psd);
        shaderTemplateName = mesh.getShaderTemplateName(psd).getString();
        vertexCount = mesh.getVertexCount(psd);

        hasDot3Vector = false;
        dot3TextureCoordinateSetIndex = 0;
        std::vector<int> dims;
        for (int i = 0; i < tcSetCount; ++i)
        {
            const int dimensionality = mesh.getTextureCoordinateDimensionality(psd, i);
            dims.push_back(dimensionality);
            if (dimensionality == 4)
            {
                hasDot3Vector = true;
                dot3TextureCoordinateSetIndex = useMultiStreamVertexBuffers ? 0 : i;
            }
        }

        // source vertices, the extra weighted transforms of every vertex, the dot3 vectors (filled below)
        sourceVectors.assign(static_cast<size_t>(vertexCount), SourceVertex());
        sourceDot3Vectors.assign(hasDot3Vector ? static_cast<size_t>(vertexCount) : 0u, Dot3Vector());
        extraTransformData.clear();
        std::memset(sourceVectors.data(), 0, sourceVectors.size() * sizeof(SourceVertex));
        for (int vertexIndex = 0; vertexIndex < vertexCount; ++vertexIndex)
        {
            const MeshConstructionHelper::VertexData &vertexData = mesh.getVertexData(psd, vertexIndex);
            SourceVertex &sourceVertex = sourceVectors[static_cast<size_t>(vertexIndex)];
            sourceVertex.m_position = mesh.getPosition(vertexData);
            sourceVertex.m_normal = mesh.getNormal(vertexData);
            const int localVertexTransformCount = mesh.getVertexTransformCount(vertexData);
            if (localVertexTransformCount < 1)
            {
                sourceVertex.m_firstTransformData.m_transformIndex = 0;
                sourceVertex.m_firstTransformData.m_transformWeight = 0.0f;
            }
            else
            {
                const MeshConstructionHelper::TransformData &first = mesh.getVertexTransformData(vertexData, 0);
                sourceVertex.m_firstTransformData.m_transformIndex = first.m_transformIndex;
                sourceVertex.m_firstTransformData.m_transformWeight = first.m_transformWeight;
                sourceVertex.m_extraTransformDataCount = localVertexTransformCount - 1;
                for (int j = 1; j < localVertexTransformCount; ++j)
                {
                    const MeshConstructionHelper::TransformData &extra = mesh.getVertexTransformData(vertexData, j);
                    TransformData t;
                    t.m_transformIndex = extra.m_transformIndex;
                    t.m_transformWeight = extra.m_transformWeight;
                    extraTransformData.push_back(t);
                }
            }
        }

        // constant vertex data: colour when the input has argb, every 2D set copied, the 4D set into the dot3 vectors; other dimensionalities are not written
        diffuseColors.clear();
        constantTextureCoordinateSets.clear();
        if (hasArgb)
            diffuseColors.assign(static_cast<size_t>(vertexCount), 0u);
        for (int i = 0; i < tcSetCount; ++i)
            if (dims[static_cast<size_t>(i)] != 4)
            {
                TextureCoordinateSet set;
                set.dimensionality = dims[static_cast<size_t>(i)];
                set.data.assign(static_cast<size_t>(vertexCount) * static_cast<size_t>(set.dimensionality), 0.0f);
                constantTextureCoordinateSets.push_back(set);
            }
        for (int vertexIndex = 0; vertexIndex < vertexCount; ++vertexIndex)
        {
            const MeshConstructionHelper::VertexData &vertexData = mesh.getVertexData(psd, vertexIndex);
            if (hasArgb)
                diffuseColors[static_cast<size_t>(vertexIndex)] = mesh.getDiffuseColor(vertexData).getArgb();
            size_t constantIndex = 0;
            for (int tcSetIndex = 0; tcSetIndex < tcSetCount; ++tcSetIndex)
            {
                const int dimensionality = dims[static_cast<size_t>(tcSetIndex)];
                if (dimensionality == 2)
                {
                    float t0, t1;
                    mesh.getTextureCoordinates(psd, vertexData, tcSetIndex, t0, t1);
                    float *dest = &constantTextureCoordinateSets[constantIndex].data[static_cast<size_t>(vertexIndex) * 2];
                    dest[0] = t0;
                    dest[1] = t1;
                }
                else if (dimensionality == 4)
                {
                    float t0, t1, t2, t3;
                    mesh.getTextureCoordinates(psd, vertexData, tcSetIndex, t0, t1, t2, t3);
                    Dot3Vector &d3 = sourceDot3Vectors[static_cast<size_t>(vertexIndex)];
                    d3.m_dot3Vector = Vector(t0, t1, t2);
                    d3.m_flipState = t3;
                }
                if (dimensionality != 4)
                    ++constantIndex;
            }
        }

        // index buffer + render commands: tri lists first (triangles sorted lexicographically), then tri strips
        indices.assign(static_cast<size_t>(mesh.getNumberOfWeightedPrimitiveIndices(psd)), 0);
        renderCommands.clear();
        int currentIndex = 0;
        const int triListCount = mesh.getTriListCount(psd);
        for (int triListIndex = 0; triListIndex < triListCount; ++triListIndex)
        {
            const MeshConstructionHelper::TriListHeader &triListHeader = mesh.getTriList(psd, triListIndex);
            const int triCount = mesh.getTriListTriangleCount(triListHeader);
            const int firstTriListIndex = currentIndex;
            std::vector<IndexedTriangle> triangles;
            triangles.reserve(static_cast<size_t>(triCount));
            uint16_t minVbIndex = 0, maxVbIndex = 0;
            for (int triIndex = 0; triIndex < triCount; ++triIndex)
            {
                IndexedTriangle t;
                mesh.getTriListTriangle(psd, triListHeader, triIndex, t.i[0], t.i[1], t.i[2]);
                if (triIndex == 0)
                    minVbIndex = maxVbIndex = static_cast<uint16_t>(t.i[0]);
                triangles.push_back(t);
                for (int k = 0; k < 3; ++k)
                {
                    const uint16_t v = static_cast<uint16_t>(t.i[k]);
                    minVbIndex = std::min(minVbIndex, v);
                    maxVbIndex = std::max(maxVbIndex, v);
                }
            }
            std::sort(triangles.begin(), triangles.end());
            for (size_t i = 0; i < triangles.size(); ++i)
                for (int k = 0; k < 3; ++k)
                    indices[static_cast<size_t>(currentIndex++)] = static_cast<uint16_t>(triangles[i].i[k]);
            RenderCommand rc;
            rc.isTriStrip = false;
            rc.minimumVertexIndex = minVbIndex;
            rc.vertexCount = (maxVbIndex - minVbIndex) + 1;
            rc.firstIndex = firstTriListIndex;
            rc.primitiveCount = triCount;
            rc.flipCullMode = false;
            renderCommands.push_back(rc);
        }
        const int triStripCount = mesh.getTriStripCount(psd);
        for (int triStripIndex = 0; triStripIndex < triStripCount; ++triStripIndex)
        {
            const MeshConstructionHelper::TriStripHeader &header = mesh.getTriStrip(psd, triStripIndex);
            const int stripVertexCount = mesh.getTriStripVertexCount(header);
            const int firstTriStripIndex = currentIndex;
            uint16_t minVbIndex = static_cast<uint16_t>(mesh.getTriStripVertexIndex(header, 0));
            uint16_t maxVbIndex = minVbIndex;
            for (int j = 0; j < stripVertexCount; ++j, ++currentIndex)
            {
                const uint16_t v = static_cast<uint16_t>(mesh.getTriStripVertexIndex(header, j));
                indices[static_cast<size_t>(currentIndex)] = v;
                minVbIndex = std::min(minVbIndex, v);
                maxVbIndex = std::max(maxVbIndex, v);
            }
            RenderCommand rc;
            rc.isTriStrip = true;
            rc.minimumVertexIndex = minVbIndex;
            rc.vertexCount = (maxVbIndex - minVbIndex) + 1;
            rc.firstIndex = firstTriStripIndex;
            rc.primitiveCount = stripVertexCount;
            rc.flipCullMode = mesh.getTriStripCullModeFlipped(header);
            renderCommands.push_back(rc);
        }
        return true;
    }

    void Mesh::skinSoft(const PoseModelTransform *transformArray, VertexBufferWriteIterator &destVertexIt, BoxExtent *boxExtent) const
    {
        fillVertexBufferSoft(vertexCount, sourceVectors.data(), extraTransformData.data(), hasDot3Vector ? sourceDot3Vectors.data() : nullptr, dot3TextureCoordinateSetIndex,
                             transformArray, destVertexIt, boxExtent);
    }

    Bounds Mesh::skinHard(const PoseModelTransform *transformArray, int vertexSize, uint8_t *viter, uint8_t *dot3viter, bool useSse) const
    {
        return SoftwareBlend::skinHard(vertexCount, sourceVectors.data(), hasDot3Vector ? sourceDot3Vectors.data() : nullptr, transformArray, vertexSize, viter, dot3viter, useSse);
    }
}
