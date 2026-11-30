// SwgCuiPlanetMapMath.h -- the coordinate arithmetic of the planet map screen, as free functions so that they can be compared with the original machine code.
//
// The planet map shows a page ("pagePlanet") whose scroll extent is the size of the map picture.  A world position (x, z) in metres is converted to a pixel of that
// picture with the planet's map size W x H (m_mapWidth / m_mapHeight, +0xd0 / +0xd4: the planet is centred on the origin, z grows upwards, the pixel y downwards); the zoom
// is kept as the fraction of the extent that the centre of the visible rectangle sits at (m_scaleX / m_scaleY, +0xa0 / +0xa4).  Every function reproduces the x87
// instruction sequence of its original (rounding to the precision control after each operation, an int load or a float load exact, __ftol truncating):
//   pointToScale scrollTarget worldToMap mapToWorld lerpSize
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIPLANETMAPMATH_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIPLANETMAPMATH_H

#include "SwgCuiDatapadUtil.h"
#include "Vector.h"
#include "X87Precision.h"

namespace SwgCuiPlanetMapMath
{
    struct Extent
    {
        Extent() : x(0), y(0) {}
        Extent(int ax, int ay) : x(ax), y(ay) {}
        int x, y;
    };

    namespace detail
    {
        inline double mul(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::mul24(a, b) : a * b; }
        inline double div(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::div24(a, b) : a / b; }
        inline double add(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::add24(a, b) : a + b; }
        inline double sub(const X87::Rounder &q, double a, double b) { return q.pc24() ? X87::sub24(a, b) : a - b; }
    }

    // the point (px, py) of the page as a fraction of the extent; an axis whose extent is 0 keeps its value
    inline void pointToScale(const int point[2], const Extent &extent, float &scaleX, float &scaleY)
    {
        const X87::Rounder q;
        if (extent.x != 0)
            scaleX = static_cast<float>(detail::div(q, static_cast<double>(point[0]), static_cast<double>(extent.x)));     // fild / fidiv / fstp dword
        if (extent.y != 0)
            scaleY = static_cast<float>(detail::div(q, static_cast<double>(point[1]), static_cast<double>(extent.y)));
    }

    // the scroll location that puts the remembered fraction at the centre of the visible rectangle (the offset is the pixel distance of the target from it)
    inline void scrollTarget(const Extent &extent, float scaleX, float scaleY, int pageWidth, int pageHeight, int offsetX, int offsetY, int out[2])
    {
        const X87::Rounder q;
        const int x = SwgCuiDatapadUtil::ftolTruncate(detail::mul(q, static_cast<double>(extent.x), static_cast<double>(scaleX)));     // fild / fmul dword / __ftol
        const int y = SwgCuiDatapadUtil::ftolTruncate(detail::mul(q, static_cast<double>(extent.y), static_cast<double>(scaleY)));
        out[0] = x - (offsetX + pageWidth / 2);
        out[1] = y - (offsetY + pageHeight / 2);
    }

    // a world position to a pixel of the map picture
    inline void worldToMap(const Extent &extent, float mapWidth, float mapHeight, const Vector &position, int out[2])
    {
        const X87::Rounder q;
        const double half = 0.5;
        const float fx = static_cast<float>(detail::add(q, detail::mul(q, static_cast<double>(mapWidth), half), static_cast<double>(position.x)));    // fstp dword [ebp-0x14]
        const float fz = static_cast<float>(detail::add(q, detail::mul(q, static_cast<double>(mapHeight), half), static_cast<double>(position.z)));   // fstp dword [ebp-0xc]
        const int ox = SwgCuiDatapadUtil::ftolTruncate(detail::mul(q, detail::div(q, static_cast<double>(fx), static_cast<double>(mapWidth)), static_cast<double>(extent.x)));
        const int oy = SwgCuiDatapadUtil::ftolTruncate(detail::mul(q, detail::div(q, static_cast<double>(fz), static_cast<double>(mapHeight)), static_cast<double>(extent.y)));
        out[0] = ox;
        out[1] = extent.y - oy;
    }

    // a pixel of the map picture to a world position (y is 0)
    inline void mapToWorld(const Extent &extent, float mapWidth, float mapHeight, const int point[2], float out[3])
    {
        const X87::Rounder q;
        const double half = 0.5;
        const double ratioX = extent.x != 0 ? detail::div(q, static_cast<double>(point[0]), static_cast<double>(extent.x)) : 0.0;   // fild / fidiv (kept in the register)
        float ratioZ = 0.0f;
        if (extent.y != 0)
            ratioZ = static_cast<float>(detail::div(q, static_cast<double>(extent.y - point[1]), static_cast<double>(extent.y)));    // fidiv, fstp dword
        const double x = detail::mul(q, ratioX, static_cast<double>(mapWidth));
        const double z = detail::mul(q, static_cast<double>(ratioZ), static_cast<double>(mapHeight));
        out[0] = static_cast<float>(detail::sub(q, x, detail::mul(q, static_cast<double>(mapWidth), half)));                          // fsubr st(2); fstp dword
        out[1] = 0.0f;
        out[2] = static_cast<float>(detail::sub(q, z, detail::mul(q, static_cast<double>(mapHeight), half)));
    }

    // a + ftol((b - a) * t) per component (the size of the map at a zoom factor t between the page size a and the full size b)
    inline void lerpSize(const int a[2], const int b[2], float t, int out[2])
    {
        const X87::Rounder q;
        out[0] = SwgCuiDatapadUtil::ftolTruncate(detail::mul(q, static_cast<double>(b[0] - a[0]), static_cast<double>(t))) + a[0];
        out[1] = SwgCuiDatapadUtil::ftolTruncate(detail::mul(q, static_cast<double>(b[1] - a[1]), static_cast<double>(t))) + a[1];
    }

    // the zoom factor t = float(fild(10 - slider value) * 0.1f)  (0.1f = 0x3dcccccd)
    inline float zoomFactor(int sliderValue)
    {
        const X87::Rounder q;
        return static_cast<float>(detail::mul(q, static_cast<double>(10 - sliderValue), static_cast<double>(0.1f)));
    }
}

#endif
