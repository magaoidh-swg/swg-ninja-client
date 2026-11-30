// GlobalWaterMesh.cpp -- see GlobalWaterMesh.h.
#include "GlobalWaterMesh.h"

#include "X87Precision.h"
#include "ClientX87.h"   // the x87 sequences of this file as ml64 routines on x64

#include <cmath>

namespace GlobalWaterMesh
{
    namespace
    {
        typedef X87::Rounder Rounder;

        inline float fadd(const Rounder &r, float a, float b) { return static_cast<float>(r(static_cast<double>(a) + static_cast<double>(b))); }
        inline float fsub(const Rounder &r, float a, float b) { return static_cast<float>(r(static_cast<double>(a) - static_cast<double>(b))); }

        // `fcos; fmul dword [heightDelta]` and `fsin; fmul dword [heightDelta]`: the hardware instructions return an
        // extended precision value (not affected by the precision control, and different from the C runtime's cos / sin in the last bits); only the
        // product is rounded, once, by the precision control.  The argument is the register value (already rounded by the precision control,
        // so it fits a double exactly) and the rounded product fits a double exactly as well.
        inline double fcosTimes(double angle, float factor)
        {
            return ClientX87::waterFcosTimes(angle, factor);   // x64: the same instructions as an ml64 routine
        }
        inline double fsinTimes(double angle, float factor)
        {
            return ClientX87::waterFsinTimes(angle, factor);   // x64: the same instructions as an ml64 routine
        }

        // true when no vertex is behind the plane.  Asm order: ((c * z + b * y) + a * x) + d
        bool planeCull(const Rounder &r, float a, float b, float c, float d, const Vector *v, int count)
        {
            for (int i = 0; i < count; ++i)
            {
                double s = r(static_cast<double>(c) * v[i].z);
                s = r(s + r(static_cast<double>(b) * v[i].y));
                s = r(s + r(static_cast<double>(a) * v[i].x));
                s = r(s + static_cast<double>(d));
                if (s < 0.0)
                    return false;
            }
            return true;
        }
    }

    float posQuantize(float value)
    {
        Rounder r;
        double t = r(static_cast<double>(value) * 0.6666666666666666);
        t = r(t + 0.5);
        t = std::floor(t);
        return static_cast<float>(r(t * 1.5));
    }

    void tesselateStrip(std::vector<int> &out, int count1, const Vector *verts1, int offset1, int count2, const Vector *verts2, int offset2)
    {
        Rounder r;
        int i1 = 0, i2 = 0;
        for (;;)
        {
            const int inext1 = i1 + 1;
            const int inext2 = i2 + 1;
            if (inext1 < count1 && inext2 < count2)
            {
                const Vector &p1 = verts1[i1];
                const Vector &p1next = verts1[inext1];
                const Vector &p2 = verts2[i2];
                const Vector &p2next = verts2[inext2];

                const double a = r(static_cast<double>(p2next.x) - p1.x);
                const double b = r(static_cast<double>(p2next.z) - p1.z);
                const double mag1 = r(r(a * a) + r(b * b));
                const double c = r(static_cast<double>(p1next.x) - p2.x);
                const double d = r(static_cast<double>(p1next.z) - p2.z);
                const double mag2 = r(r(c * c) + r(d * d));

                out.push_back(i1 + offset1);
                out.push_back(i2 + offset2);
                if (mag1 <= mag2)
                {
                    out.push_back(inext2 + offset2);
                    ++i2;
                }
                else
                {
                    out.push_back(inext1 + offset1);
                    ++i1;
                }
            }
            else if (inext1 < count1)
            {
                out.push_back(i1 + offset1);
                out.push_back(i2 + offset2);
                out.push_back(inext1 + offset1);
                ++i1;
            }
            else if (inext2 < count2)
            {
                out.push_back(i1 + offset1);
                out.push_back(i2 + offset2);
                out.push_back(inext2 + offset2);
                ++i2;
            }
            else
                break;
        }
    }

    void tesselate(std::vector<Vector> &vertexArray, std::vector<int> &indexArray, float height, const Vector &ref, float fieldOfView, float farPlane,
                   float resolution, unsigned quadrants)
    {
        Rounder r;
        std::vector<Vector> verts1, verts2;
        const float pixelAngle = static_cast<float>(r(static_cast<double>(fieldOfView) / static_cast<double>(resolution)));
        const float xref = posQuantize(ref.x);
        const float zref = posQuantize(ref.z);

        for (int quadrant = 0; quadrant < 4; ++quadrant)
        {
            if (!(quadrants & (1u << quadrant)))
                continue;

            double y = 0.0;
            verts1.clear();
            verts1.push_back(Vector(xref, height, zref));
            int indexOffset1 = -1;
            double last = 0.75;
            int newTris = 0;

            do
            {
                // meters per pixel at altitude 2: cos = 2 / sqrt(y * y + 4)
                double cosAngle = r(2.0 / r(std::sqrt(r(r(y * y) + 4.0))));
                double inv = r(1.0 / r(cosAngle * cosAngle));
                double ystep = r(r(r(inv + inv) * static_cast<double>(pixelAngle)) * 64.0);
                if (y < 32.0)
                    ystep = 1.5;
                else if (ystep <= 1.5)
                    ystep = 1.5;

                const double twice = r(last + last);
                if (!(ystep < twice) && (newTris & 3) == 0)
                {
                    newTris = newTris / 2 + 2;
                    y = r(twice + y);
                    last = twice;
                }
                else
                {
                    y = r(last + y);
                    newTris += 2;
                }

                const float vy = static_cast<float>(y);
                const float xwidth = static_cast<float>(r(y + y));
                const float xstep = static_cast<float>(r(static_cast<double>(xwidth) / static_cast<double>(newTris)));
                const float half = static_cast<float>(r(static_cast<double>(xwidth) * 0.5f));
                float vx = static_cast<float>(r(static_cast<double>(xwidth) * -0.5f));

                verts2.clear();
                switch (quadrant)
                {
                case 0:
                {
                    const float z = fadd(r, vy, zref);
                    for (int i = 0; i < newTris; ++i, vx = fadd(r, vx, xstep))
                        verts2.push_back(Vector(fadd(r, vx, xref), height, z));
                    verts2.push_back(Vector(fadd(r, half, xref), height, z));
                    break;
                }
                case 1:
                {
                    const float x = fadd(r, vy, xref);
                    for (int i = 0; i < newTris; ++i, vx = fadd(r, vx, xstep))
                        verts2.push_back(Vector(x, height, fsub(r, zref, vx)));
                    verts2.push_back(Vector(x, height, fsub(r, zref, half)));
                    break;
                }
                case 2:
                {
                    const float z = fsub(r, zref, vy);
                    for (int i = 0; i < newTris; ++i, vx = fadd(r, vx, xstep))
                        verts2.push_back(Vector(fsub(r, xref, vx), height, z));
                    verts2.push_back(Vector(fsub(r, xref, half), height, z));
                    break;
                }
                default:
                {
                    const float x = fsub(r, xref, vy);
                    for (int i = 0; i < newTris; ++i, vx = fadd(r, vx, xstep))
                        verts2.push_back(Vector(x, height, fadd(r, vx, zref)));
                    verts2.push_back(Vector(x, height, fadd(r, half, zref)));
                    break;
                }
                }

                if (indexOffset1 < 0)
                {
                    indexOffset1 = static_cast<int>(vertexArray.size());
                    vertexArray.insert(vertexArray.end(), verts1.begin(), verts1.end());
                }
                const int indexOffset2 = static_cast<int>(vertexArray.size());
                vertexArray.insert(vertexArray.end(), verts2.begin(), verts2.end());

                tesselateStrip(indexArray, static_cast<int>(verts1.size()), verts1.data(), indexOffset1, static_cast<int>(verts2.size()), verts2.data(), indexOffset2);

                verts1.swap(verts2);
                indexOffset1 = indexOffset2;
            } while (y < static_cast<double>(farPlane));
        }
    }

    void fillFfp(const std::vector<Vector> &vertexArray, const std::vector<int> &indexArray, const VertexBufferDescriptor &descriptor, uint8_t *vertexData,
                 uint16_t *indexData, const Vector &normal, float shaderSize, double time, float heightDelta, const Rectangle2d &clip)
    {
        Rounder r;
        const float inverseShaderSize = static_cast<float>(r(1.0 / static_cast<double>(shaderSize)));
        const float stime = static_cast<float>(r(time + time));
        uint8_t *vertexOut = vertexData;
        for (size_t i = 0; i < vertexArray.size(); ++i, vertexOut += descriptor.vertexSize)
        {
            float x = vertexArray[i].x;
            const float y = vertexArray[i].y;
            float z = vertexArray[i].z;
            if (x < clip.x0)
                x = clip.x0;
            else if (x > clip.x1)
                x = clip.x1;
            if (z < clip.y0)
                z = clip.y0;
            else if (z > clip.y1)
                z = clip.y1;

            const double turn = r(r(static_cast<double>(z) + x) + stime);
            const double du = fcosTimes(turn, heightDelta);

            float *positionOut = reinterpret_cast<float *>(vertexOut + descriptor.offsetPosition);
            positionOut[0] = x;
            positionOut[1] = static_cast<float>(r(static_cast<double>(y) + du));
            positionOut[2] = z;

            const double u0 = -r(static_cast<double>(x) * inverseShaderSize);
            const float v0 = static_cast<float>(r(static_cast<double>(z) * inverseShaderSize));
            float *normalOut = reinterpret_cast<float *>(vertexOut + descriptor.offsetNormal);
            normalOut[0] = normal.x;
            normalOut[1] = normal.y;
            normalOut[2] = normal.z;
            const float dv = static_cast<float>(fsinTimes(turn, heightDelta));
            float *textureOut = reinterpret_cast<float *>(vertexOut + descriptor.offsetTextureCoordinateSet[0]);
            textureOut[0] = static_cast<float>(r(u0 + du));
            textureOut[1] = static_cast<float>(r(static_cast<double>(dv) + v0));
        }
        for (size_t i = 0; i < indexArray.size(); ++i)
            indexData[i] = static_cast<uint16_t>(indexArray[i]);
    }

    void fillVs(const std::vector<Vector> &vertexArray, const std::vector<int> &indexArray, const VertexBufferDescriptor &descriptor, uint8_t *vertexData,
                uint16_t *indexData)
    {
        uint8_t *vertexOut = vertexData;
        for (size_t i = 0; i < vertexArray.size(); ++i, vertexOut += descriptor.vertexSize)
            *reinterpret_cast<Vector *>(vertexOut + descriptor.offsetPosition) = vertexArray[i];
        for (size_t i = 0; i < indexArray.size(); ++i)
            indexData[i] = static_cast<uint16_t>(indexArray[i]);
    }

    unsigned getPotentiallyVisibleQuadrants(const CameraView &camera, float height, float heightDelta)
    {
        Rounder r;
        const Vector *fv = camera.frustumVertices_w;
        const float X = posQuantize(camera.positionX);
        const float Z = posQuantize(camera.positionZ);
        const float F = camera.farPlane;
        const float c = 0.70710677f;

        if (planeCull(r, 0.0f, 1.0f, 0.0f, -fadd(r, heightDelta, height), fv, 8))
            return 0;
        if (planeCull(r, 0.0f, -1.0f, 0.0f, fsub(r, height, heightDelta), fv, 8))
            return 0;

        const float hi = fadd(r, heightDelta, height);
        const float lo = fsub(r, height, heightDelta);
        Vector ext[6];
        ext[0] = Vector(X, hi, Z);
        ext[1] = Vector(X, lo, Z);

        const float xt = static_cast<float>(r(static_cast<double>(X) * c));
        const double ztD = r(static_cast<double>(Z) * -c);                            // z * -c, kept in the register
        const float zt = static_cast<float>(ztD);
        const float xmt = static_cast<float>(r(static_cast<double>(X) * -c));         // X * -c
        const double zcD = r(static_cast<double>(Z) * c);
        const float zc = static_cast<float>(zcD);                                      // Z * c

        // d of the planes (see the asm)
        const float dZ1 = static_cast<float>(-r(ztD + xt));                // n = ( c, 0, -c)   +z wedge / -x wedge
        const float dZ2 = static_cast<float>(-r(r(static_cast<double>(X) * -c) + zt));       // n = (-c, 0, -c)
        const float dZ3 = static_cast<float>(-r(r(static_cast<double>(Z) * -1.0f) + r(static_cast<double>(X) * 0.0f)));   // n = (0, 0, -1)
        const float dX1 = static_cast<float>(-r(zcD + xmt));                // n = (-c, 0, c)    +x wedge / -z wedge
        const float dX2 = static_cast<float>(-r(static_cast<double>(xmt) + zt));              // n = (-c, 0, -c)  (+x wedge second plane)
        const float dX3 = static_cast<float>(-r(r(static_cast<double>(Z) * 0.0f) + r(static_cast<double>(X) * -1.0f)));  // n = (-1, 0, 0)
        const float dN2 = static_cast<float>(-r(static_cast<double>(zc) + xt));               // n = ( c, 0, c)
        const float dN3 = static_cast<float>(-r(r(static_cast<double>(X) * 0.0f) + Z));       // n = (0, 0, 1)
        const float dM3 = static_cast<float>(-r(r(static_cast<double>(Z) * 0.0f) + X));       // n = (1, 0, 0)

        unsigned result = 0;

        // +z wedge
        if (!planeCull(r, c, 0.0f, -c, dZ1, fv, 8) && !planeCull(r, -c, 0.0f, -c, dZ2, fv, 8) && !planeCull(r, 0.0f, 0.0f, -1.0f, dZ3, fv, 8))
        {
            const float fx = fadd(r, F, X), fz = fadd(r, F, Z), mx = fsub(r, X, F);
            ext[2] = Vector(fx, hi, fz);
            ext[3] = Vector(fx, lo, fz);
            ext[4] = Vector(mx, hi, fz);
            ext[5] = Vector(mx, lo, fz);
            if (!camera.frustum_w->fastConservativeExcludes(ext, 6))
                result |= Z_QUADRANT;
        }
        // +x wedge
        if (!planeCull(r, -c, 0.0f, c, dX1, fv, 8) && !planeCull(r, -c, 0.0f, -c, dX2, fv, 8) && !planeCull(r, -1.0f, 0.0f, 0.0f, dX3, fv, 8))
        {
            const float fx = fadd(r, F, X), fz = fadd(r, F, Z), mz = fsub(r, Z, F);
            ext[2] = Vector(fx, hi, fz);
            ext[3] = Vector(fx, lo, fz);
            ext[4] = Vector(fx, hi, mz);
            ext[5] = Vector(fx, lo, mz);
            if (!camera.frustum_w->fastConservativeExcludes(ext, 6))
                result |= X_QUADRANT;
        }
        // -z wedge
        if (!planeCull(r, -c, 0.0f, c, dX1, fv, 8) && !planeCull(r, c, 0.0f, c, dN2, fv, 8) && !planeCull(r, 0.0f, 0.0f, 1.0f, dN3, fv, 8))
        {
            const float fx = fadd(r, F, X), mz = fsub(r, Z, F), mx = fsub(r, X, F);
            ext[2] = Vector(fx, hi, mz);
            ext[3] = Vector(fx, lo, mz);
            ext[4] = Vector(mx, hi, mz);
            ext[5] = Vector(mx, lo, mz);
            if (!camera.frustum_w->fastConservativeExcludes(ext, 6))
                result |= NZ_QUADRANT;
        }
        // -x wedge
        if (!planeCull(r, c, 0.0f, -c, dZ1, fv, 8) && !planeCull(r, c, 0.0f, c, dN2, fv, 8) && !planeCull(r, 1.0f, 0.0f, 0.0f, dM3, fv, 8))
        {
            const float mx = fsub(r, X, F), fz = fadd(r, F, Z), mz = fsub(r, Z, F);
            ext[2] = Vector(mx, hi, fz);
            ext[3] = Vector(mx, lo, fz);
            ext[4] = Vector(mx, hi, mz);
            ext[5] = Vector(mx, lo, mz);
            if (!camera.frustum_w->fastConservativeExcludes(ext, 6))
                result |= NX_QUADRANT;
        }
        return result;
    }

    bool isPotentiallyVisible(const Volume &frustum, bool usesClip, const Rectangle2d &clipRegion, float height, float heightDelta)
    {
        if (!usesClip)
            return true;
        Rounder r;
        const float hi = fadd(r, heightDelta, height);
        const float lo = fsub(r, height, heightDelta);
        Vector corners[8] = { Vector(clipRegion.x0, hi, clipRegion.y0), Vector(clipRegion.x0, lo, clipRegion.y0),
                              Vector(clipRegion.x0, hi, clipRegion.y1), Vector(clipRegion.x0, lo, clipRegion.y1),
                              Vector(clipRegion.x1, hi, clipRegion.y1), Vector(clipRegion.x1, lo, clipRegion.y1),
                              Vector(clipRegion.x1, hi, clipRegion.y0), Vector(clipRegion.x1, lo, clipRegion.y0) };
        return !frustum.fastConservativeExcludes(corners, 8);
    }
}
