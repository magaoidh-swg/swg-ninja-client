// LocalWaterMesh.cpp -- see LocalWaterMesh.h.
#include "LocalWaterMesh.h"

#include "Rectangle2d.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>

namespace
{
    typedef X87::Rounder Rounder;
    const float kEpsilon = 0.0000000001f;     // 1e-10f (Snip)

    // the midpoint: (a + b) * 0.5 per component, stored as float
    Vector midpoint(const Rounder &r, const Vector &a, const Vector &b)
    {
        return Vector(static_cast<float>(r(r(static_cast<double>(a.x) + b.x) * 0.5)), static_cast<float>(r(r(static_cast<double>(a.y) + b.y) * 0.5)),
                      static_cast<float>(r(r(static_cast<double>(a.z) + b.z) * 0.5)));
    }
    // squared distance as the asm of evaluates it: ((dz * dz + dy * dy) + dx * dx) in extended precision
    double distanceSquared(const Rounder &r, const Vector &a, const Vector &b)
    {
        const double dx = r(static_cast<double>(a.x) - b.x), dy = r(static_cast<double>(a.y) - b.y), dz = r(static_cast<double>(a.z) - b.z);
        return r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
    }
}

namespace Triangulate
{
    float Area(const Input &c)
    {
        Rounder r;
        const int n = static_cast<int>(c.size());
        double a = 0.0;
        if (n > 0)
        {
            int p = n - 1;
            for (int q = 0; q < n; p = q++)
                a = r(a + r(r(static_cast<double>(c[q].y) * c[p].x) - r(static_cast<double>(c[q].x) * c[p].y)));
        }
        return static_cast<float>(r(a * 0.5));
    }

    bool InsideTriangle(float Ax, float Ay, float Bx, float By, float Cx, float Cy, float Px, float Py)
    {
        Rounder r;
        auto sub = [&](float a, float b) { return r(static_cast<double>(a) - b); };
        if (!(0.0 <= r(r(sub(Py, By) * sub(Cx, Bx)) - r(sub(Cy, By) * sub(Px, Bx)))))
            return false;
        if (!(0.0 <= r(r(sub(Py, Cy) * sub(Ax, Cx)) - r(sub(Px, Cx) * sub(Ay, Cy)))))
            return false;
        return 0.0 <= r(r(sub(Py, Ay) * sub(Bx, Ax)) - r(sub(Px, Ax) * sub(By, Ay)));
    }

    bool Snip(const Input &c, int u, int v, int w, int n, const int *V)
    {
        Rounder r;
        const float Ax = c[V[u]].x, Ay = c[V[u]].y, Bx = c[V[v]].x, By = c[V[v]].y, Cx = c[V[w]].x, Cy = c[V[w]].y;
        auto sub = [&](float a, float b) { return r(static_cast<double>(a) - b); };
        const double area = r(r(sub(Bx, Ax) * sub(Cy, Ay)) - r(sub(By, Ay) * sub(Cx, Ax)));
        if (!(area >= static_cast<double>(kEpsilon)))
            return false;
        for (int p = 0; p < n; ++p)
        {
            if (p == u || p == v || p == w)
                continue;
            if (InsideTriangle(Ax, Ay, Bx, By, Cx, Cy, c[V[p]].x, c[V[p]].y))
                return false;
        }
        return true;
    }

    bool Process(const Input &contour, Output &result)
    {
        const int n = static_cast<int>(contour.size());
        if (n < 3)
            return false;
        std::vector<int> V(static_cast<size_t>(n));
        if (Area(contour) <= 0.0f)
            for (int v = 0; v < n; ++v)
                V[v] = (n - 1) - v;
        else
            for (int v = 0; v < n; ++v)
                V[v] = v;

        int nv = n;
        int count = 2 * nv;
        for (int v = nv - 1; nv > 2;)
        {
            if (0 >= (count--))
                return false;                   // non-simple polygon: the original gives up without a diagnostic
            int u = v;
            if (nv <= u)
                u = 0;
            v = u + 1;
            if (nv <= v)
                v = 0;
            int w = v + 1;
            if (nv <= w)
                w = 0;
            if (Snip(contour, u, v, w, nv, V.data()))
            {
                result.push_back(V[u]);
                result.push_back(V[v]);
                result.push_back(V[w]);
                for (int s = v, t = v + 1; t < nv; ++s, ++t)
                    V[s] = V[t];
                --nv;
                count = 2 * nv;
            }
        }
        return true;
    }
}

namespace LocalWaterMesh
{
    int findOrAdd(std::vector<Vector> &vertices, const Vector &vector)
    {
        const unsigned count = static_cast<unsigned>(vertices.size());
        for (unsigned i = 0; i < count; ++i)
            if (vertices[i].x == vector.x && vertices[i].y == vector.y && vertices[i].z == vector.z)
                return static_cast<int>(i);
        vertices.push_back(vector);
        return static_cast<int>(count);
    }

    void retriangulate(std::vector<Vector> &vertices, std::vector<int> &indices, float maximumLength)
    {
        Rounder r;
        std::vector<char> faceList(indices.size() / 3, 1);
        const float maximumLengthSquared = static_cast<float>(r(static_cast<double>(maximumLength) * maximumLength));
        for (size_t faceIndex = 0; faceIndex < indices.size() / 3; ++faceIndex)
        {
            const int i0 = indices[faceIndex * 3 + 0], i1 = indices[faceIndex * 3 + 1], i2 = indices[faceIndex * 3 + 2];
            const Vector v0 = vertices[static_cast<unsigned>(i0)], v1 = vertices[static_cast<unsigned>(i1)], v2 = vertices[static_cast<unsigned>(i2)];

            const float e01 = static_cast<float>(distanceSquared(r, v0, v1));
            float best = maximumLengthSquared;
            int split = 0;
            if (maximumLengthSquared < e01)
            {
                best = e01;
                split = 1;
            }
            const float e12 = static_cast<float>(distanceSquared(r, v1, v2));
            if (best < e12)
            {
                best = e12;
                split = 2;
            }
            const double e20 = distanceSquared(r, v2, v0);
            if (!(e20 <= static_cast<double>(best)))
                split = 3;

            if (split == 1)
            {
                const int n = static_cast<int>(vertices.size());
                vertices.push_back(midpoint(r, v1, v0));
                indices.push_back(i0); indices.push_back(n); indices.push_back(i2); faceList.push_back(1);
                indices.push_back(n); indices.push_back(i1); indices.push_back(i2); faceList.push_back(1);
                faceList[faceIndex] = 0;
            }
            else if (split == 2)
            {
                const int n = static_cast<int>(vertices.size());
                vertices.push_back(midpoint(r, v2, v1));
                indices.push_back(i0); indices.push_back(i1); indices.push_back(n); faceList.push_back(1);
                indices.push_back(i0); indices.push_back(n); indices.push_back(i2); faceList.push_back(1);
                faceList[faceIndex] = 0;
            }
            else if (split == 3)
            {
                const int n = static_cast<int>(vertices.size());
                vertices.push_back(midpoint(r, v2, v0));
                indices.push_back(i0); indices.push_back(i1); indices.push_back(n); faceList.push_back(1);
                indices.push_back(n); indices.push_back(i1); indices.push_back(i2); faceList.push_back(1);
                faceList[faceIndex] = 0;
            }
        }

        std::vector<int> compactIndices;
        std::vector<Vector> compactVertices;
        for (size_t i = 0; i < faceList.size(); ++i)
            if (faceList[i])
            {
                compactIndices.push_back(findOrAdd(compactVertices, vertices[static_cast<unsigned>(indices[i * 3 + 0])]));
                compactIndices.push_back(findOrAdd(compactVertices, vertices[static_cast<unsigned>(indices[i * 3 + 1])]));
                compactIndices.push_back(findOrAdd(compactVertices, vertices[static_cast<unsigned>(indices[i * 3 + 2])]));
            }
        vertices.swap(compactVertices);
        indices.swap(compactIndices);
    }

    float maximumLengthFor(const std::vector<Vector2d> &pointList, int shaderCapability)
    {
        float maximumLength = 1024.0f;
        if (0x100 < shaderCapability)
        {
            Rounder r;
            Rectangle2d extent(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
            for (size_t i = 0; i < pointList.size(); ++i)
                extent.expand(pointList[i]);
            const Vector2d c = extent.getCenter();
            const double dx = r(static_cast<double>(c.x) - extent.x0), dy = r(static_cast<double>(c.y) - extent.y0);
            const double length = r(std::sqrt(r(r(dy * dy) + r(dx * dx))) * 0.0625);
            if (2.0 <= length)
                maximumLength = (length <= 64.0) ? static_cast<float>(length) : 64.0f;
            else
                maximumLength = 2.0f;
        }
        return maximumLength;
    }

    bool polygonToMesh(const std::vector<Vector2d> &pointList, float height, int shaderCapability, std::vector<Vector> &vertices, std::vector<int> &indices)
    {
        if (pointList.size() < 3)
            return false;
        const float maximumLength = maximumLengthFor(pointList, shaderCapability);
        indices.clear();
        vertices.clear();
        Triangulate::Process(pointList, indices);
        for (size_t i = 0; i < pointList.size(); ++i)
            vertices.push_back(Vector(pointList[i].x, height, pointList[i].y));
        retriangulate(vertices, indices, maximumLength);
        return true;
    }
}
