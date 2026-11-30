// GraphicsDebugDraw.cpp -- immediate-mode helpers (points, lines, circles, boxes, spheres ...) that build a DynamicVertexBuffer, bind it
// and issue one or more draw calls through the Graphics front end.  Every function follows the original:
// the vertex data and index data written to the plugin buffers are byte-identical.
//   2d helpers use format position|transformed|color0 (0xb): position (x, y, z = 1), ooz = 1, color0;
//   3d helpers use position|color0 (9).
#include "clientGraphics/Graphics.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/GraphicsHost.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/VertexBufferIterator.h"
#include "Colors.h"
#include "MathCommon.h"
#include "Rectangle2d.h"
#include "Transform.h"
#include "Vector.h"
#if defined(SWG_GRAPHICS_HAS_COLLISION)
#include "BoxExtent.h"
#endif

#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

namespace
{
    const float Z = 1.0f;
    const float OOZ = 1.0f;

    VertexBufferFormat format2d()
    {
        VertexBufferFormat format;
        format.setPosition();
        format.setTransformed();
        format.setColor0();
        return format;
    }

    VertexBufferFormat format3d()
    {
        VertexBufferFormat format;
        format.setPosition();
        format.setColor0();
        return format;
    }

    // PackedArgb(const VectorArgb &)
    PackedArgb pack(const VectorArgb &argb) { return PackedArgb(argb); }

    // The original evaluates these routines on the x87 FPU: intermediate results stay in extended registers (rounded to 53 bits by
    // the process' precision control) and only the stores to float locals round to single precision. The helpers below reproduce
    // that with doubles; sin/cos are the hardware fsin/fcos instructions, which differ from the C runtime in the last bits.
    inline double D(float f) { return static_cast<double>(f); }
#if defined(_M_IX86)
    double x87cos(double v)
    {
        double r;
        __asm { fld qword ptr [v]
                fcos
                fstp qword ptr [r] }
        return r;
    }
    double x87sin(double v)
    {
        double r;
        __asm { fld qword ptr [v]
                fsin
                fstp qword ptr [r] }
        return r;
    }
#else
    double x87cos(double v) { return std::cos(v); }
    double x87sin(double v) { return std::sin(v); }
#endif
    const float PI2 = SharedMath::PI_TIMES_2;      // float, set by the static initialiser: PI + PI
}

void Graphics::drawPoint(float x, float y, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format2d());
    vertexBuffer.lock(1);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(x, y, Z);
        v.setOoz(OOZ);
        v.setColor0(pack(diffuse));
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawPointList();
}

void Graphics::drawPoint(int x, int y, const VectorArgb &argb)
{
    drawPoint(static_cast<float>(x), static_cast<float>(y), argb);
}

void Graphics::drawLine(float x0, float y0, float x1, float y1, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format2d());
    vertexBuffer.lock(2);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(x0, y0, Z);
        v.setOoz(OOZ);
        v.setColor0(pack(diffuse));
        ++v;
        v.setPosition(x1, y1, Z);
        v.setOoz(OOZ);
        v.setColor0(pack(diffuse));
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawLineList();
}

void Graphics::drawLine(int x0, int y0, int x1, int y1, const VectorArgb &argb)
{
    drawLine(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1), static_cast<float>(y1), argb);
}

// midpoint circle plotted as points, clipped to the current viewport (strictly inside it)
void Graphics::drawCircle(int sx, int sy, int r, const VectorArgb &diffuse)
{
    int viewportX, viewportY, viewportWidth, viewportHeight;
    getViewport(viewportX, viewportY, viewportWidth, viewportHeight);

    std::vector<std::pair<int, int> > pointList;
    struct Adder
    {
        std::vector<std::pair<int, int> > &list;
        int vx, vy, vw, vh;
        void add(int px, int py)
        {
            if (px > vx && px < vx + vw && py > vy && py < vy + vh)
                list.push_back(std::make_pair(px, py));
        }
    } adder = {pointList, viewportX, viewportY, viewportWidth, viewportHeight};

    int x = 0;
    int y = r;
    int delta = 2 * (1 - r);
    const int limit = 0;
    adder.add(x + sx, y + sy);
    adder.add(-x + sx, y + sy);
    adder.add(x + sx, -y + sy);
    adder.add(-x + sx, -y + sy);
    while (y >= limit)
    {
        if (delta < 0)
        {
            const int lambda = 2 * delta + 2 * y - 1;
            if (lambda > 0)
            {
                x++;
                y--;
                delta += 2 * x - 2 * y + 2;
            }
            else
            {
                x++;
                delta += 2 * x + 1;
            }
        }
        else if (delta > 0)
        {
            const int lambda = 2 * delta - 2 * x - 1;
            if (lambda > 0)
            {
                y--;
                delta -= 2 * y + 1;
            }
            else
            {
                x++;
                y--;
                delta += 2 * x - 2 * y + 2;
            }
        }
        else
        {
            x++;
            y--;
            delta += 2 * x - 2 * y + 2;
        }
        adder.add(x + sx, y + sy);
        adder.add(-x + sx, y + sy);
        adder.add(x + sx, -y + sy);
        adder.add(-x + sx, -y + sy);
    }

    if (pointList.empty())
        return;

    DynamicVertexBuffer vertexBuffer(format2d());
    vertexBuffer.lock(static_cast<int>(pointList.size()));
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        for (size_t i = 0; i < pointList.size(); ++i)
        {
            v.setPosition(static_cast<float>(pointList[i].first), static_cast<float>(pointList[i].second), Z);
            v.setOoz(OOZ);
            v.setColor0(pack(diffuse));
            ++v;
        }
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawPointList();
}

void Graphics::drawRectangle(float x0, float y0, float x1, float y1, const VectorArgb &argb)
{
    Rectangle2d rectangle;
    rectangle.x0 = x0;
    rectangle.y0 = y0;
    rectangle.x1 = x1;
    rectangle.y1 = y1;
    drawRectangle(rectangle, argb);
}

void Graphics::drawRectangle(int x0, int y0, int x1, int y1, const VectorArgb &argb)
{
    drawRectangle(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1), static_cast<float>(y1), argb);
}

// closed line strip (5 vertices)
void Graphics::drawRectangle(const Rectangle2d &rectangle, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format2d());
    vertexBuffer.lock(5);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        const PackedArgb color = pack(diffuse);
        v.setPosition(rectangle.x0, rectangle.y0, Z); v.setOoz(OOZ); v.setColor0(color); ++v;
        v.setPosition(rectangle.x1, rectangle.y0, Z); v.setOoz(OOZ); v.setColor0(color); ++v;
        v.setPosition(rectangle.x1, rectangle.y1, Z); v.setOoz(OOZ); v.setColor0(color); ++v;
        v.setPosition(rectangle.x0, rectangle.y1, Z); v.setOoz(OOZ); v.setColor0(color); ++v;
        v.setPosition(rectangle.x0, rectangle.y0, Z); v.setOoz(OOZ); v.setColor0(color);
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawLineStrip();
}

void Graphics::drawPoint(const Vector &position, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    vertexBuffer.lock(1);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(position);
        v.setColor0(pack(diffuse));
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawPointList();
}

void Graphics::drawLine(const Vector &v0, const Vector &v1, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    vertexBuffer.lock(2);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(v0);
        v.setColor0(pack(diffuse));
        ++v;
        v.setPosition(v1);
        v.setColor0(pack(diffuse));
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawLineList();
}

// X axis red, Y axis green, Z axis blue (alpha as given)
void Graphics::drawFrame(float radius, uint8_t alpha)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb red(alpha, 255, 0, 0);
    const PackedArgb green(alpha, 0, 255, 0);
    const PackedArgb blue(alpha, 0, 0, 255);
    vertexBuffer.lock(6);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(Vector::zero); v.setColor0(red); ++v;
        v.setPosition(radius, 0.0f, 0.0f); v.setColor0(red); ++v;
        v.setPosition(Vector::zero); v.setColor0(green); ++v;
        v.setPosition(0.0f, radius, 0.0f); v.setColor0(green); ++v;
        v.setPosition(Vector::zero); v.setColor0(blue); ++v;
        v.setPosition(0.0f, 0.0f, radius); v.setColor0(blue);
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawLineList();
}

void Graphics::drawCube(const Vector &point, float radius, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb color = pack(diffuse);
    vertexBuffer.lock(8);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(point - Vector(-radius, radius, radius)); v.setColor0(color); ++v;
        v.setPosition(point - Vector(radius, radius, radius)); v.setColor0(color); ++v;
        v.setPosition(point - Vector(radius, radius, -radius)); v.setColor0(color); ++v;
        v.setPosition(point - Vector(-radius, radius, -radius)); v.setColor0(color); ++v;
        v.setPosition(point - Vector(-radius, -radius, radius)); v.setColor0(color); ++v;
        v.setPosition(point - Vector(radius, -radius, radius)); v.setColor0(color); ++v;
        v.setPosition(point - Vector(radius, -radius, -radius)); v.setColor0(color); ++v;
        v.setPosition(point - Vector(-radius, -radius, -radius)); v.setColor0(color);
    }
    vertexBuffer.unlock();

    static const Index indices[24] = {0, 1, 0, 3, 0, 4, 2, 1, 2, 3, 2, 6, 5, 1, 5, 4, 5, 6, 7, 3, 7, 6, 7, 4};
    DynamicIndexBuffer indexBuffer;
    indexBuffer.lock(24);
    std::memcpy(indexBuffer.begin(), indices, sizeof(indices));
    indexBuffer.unlock();

    setVertexBuffer(vertexBuffer);
    setIndexBuffer(indexBuffer);
    drawIndexedLineList();
}

// the "circle" is a box around the sphere (the original never implemented the circle)
void Graphics::drawCircle(const Vector &center, const Vector &normal, float radius, int segments, const VectorArgb &argb)
{
    (void)normal;
    (void)segments;
    const float width = radius * 2;
    drawBox(center + Vector(-radius, -radius, -radius), width, width, width, argb);
}

// Rings around X (ring 0 red, ring 5 blue, others grey) then rings around Z (ring 5 green, others grey), each a line
// strip. The vertex positions are the inline matrix expression of the original (row sums evaluated in extended precision, one float
// store per component), added to the centre in single precision.
void Graphics::drawSphere(const Vector &center, const float radius, const int rings, const int segments)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const float segmentStep = static_cast<float>(D(PI2) / static_cast<double>(segments));
    const float ringStep = static_cast<float>(D(SharedMath::PI) / static_cast<double>(rings));
    Transform transform;

    if (rings > 0)
    {
        const float closeSin = static_cast<float>(x87sin(0.0) * D(radius));
        const float closeCos = static_cast<float>(x87cos(0.0) * D(radius));
        for (int ring = 0; ring < rings; ++ring)
        {
            vertexBuffer.lock(segments + 1);
            VertexBufferWriteIterator vbi = vertexBuffer.begin();
            float angle = 0.0f;
            uint32_t color = PackedArgb::solidRed.getArgb();
            if (ring != 0)
            {
                color = 0xff808080u;
                if (ring == 5)
                    color = PackedArgb::solidBlue.getArgb();
            }
            const float(*m)[4] = transform.matrix;
            for (int n = segments; n > 0; --n)
            {
                const double cr = x87cos(D(angle)) * D(radius);
                const double sr = x87sin(D(angle)) * D(radius);
                const float lx = static_cast<float>(((D(m[0][1]) * 0.0 + D(m[0][0]) * cr) + D(m[0][2]) * sr) + D(m[0][3]));
                const float ly = static_cast<float>(((D(m[1][1]) * 0.0 + D(m[1][2]) * sr) + D(m[1][0]) * cr) + D(m[1][3]));
                const float lz = static_cast<float>(((D(m[2][1]) * 0.0 + D(m[2][2]) * sr) + D(m[2][0]) * cr) + D(m[2][3]));
                vbi.setPosition(lx + center.x, ly + center.y, lz + center.z);
                vbi.setColor0(color);
                ++vbi;
                angle = angle + segmentStep;
            }
            const float cx = static_cast<float>(((D(m[0][1]) * 0.0 + D(closeCos) * D(m[0][0])) + D(m[0][2]) * D(closeSin)) + D(m[0][3]));
            const float cy = static_cast<float>(((D(m[1][1]) * 0.0 + D(m[1][2]) * D(closeSin)) + D(m[1][0]) * D(closeCos)) + D(m[1][3]));
            const float cz = static_cast<float>(((D(m[2][1]) * 0.0 + D(m[2][2]) * D(closeSin)) + D(m[2][0]) * D(closeCos)) + D(m[2][3]));
            vbi.setPosition(cx + center.x, cy + center.y, cz + center.z);
            vbi.setColor0(color);
            vertexBuffer.unlock();
            setVertexBuffer(vertexBuffer);
            drawLineStrip();
            transform.pitch_l(ringStep);
        }
    }

    transform.resetRotateTranslate_l2p();
    transform.roll_l(ringStep);
    if (rings > 1)
    {
        const float closeSin = static_cast<float>(x87sin(0.0) * D(radius));
        const float closeCos = static_cast<float>(x87cos(0.0) * D(radius));
        for (int ring = 1; ring < rings; ++ring)
        {
            vertexBuffer.lock(segments + 1);
            VertexBufferWriteIterator vbi = vertexBuffer.begin();
            float angle = 0.0f;
            uint32_t color = 0xff808080u;
            if (ring == 5)
                color = PackedArgb::solidGreen.getArgb();
            const float(*m)[4] = transform.matrix;
            for (int n = segments; n > 0; --n)
            {
                const double cr = x87cos(D(angle)) * D(radius);
                const double sr = x87sin(D(angle)) * D(radius);
                const float lx = static_cast<float>(((D(m[0][1]) * 0.0 + cr * D(m[0][0])) + D(m[0][2]) * sr) + D(m[0][3]));
                const float ly = static_cast<float>(((D(m[1][1]) * 0.0 + D(m[1][2]) * sr) + D(m[1][0]) * cr) + D(m[1][3]));
                const float lz = static_cast<float>(((D(m[2][1]) * 0.0 + D(m[2][2]) * sr) + D(m[2][0]) * cr) + D(m[2][3]));
                vbi.setPosition(lx + center.x, ly + center.y, lz + center.z);
                vbi.setColor0(color);
                ++vbi;
                angle = angle + segmentStep;
            }
            vbi.setPosition(center + transform.rotateTranslate_l2p(Vector(closeCos, 0.0f, closeSin)));
            vbi.setColor0(color);
            vertexBuffer.unlock();
            setVertexBuffer(vertexBuffer);
            drawLineStrip();
            transform.roll_l(ringStep);
        }
    }
}

// nLongitudes half-circles from pole to pole, then nLatitudes full circles (arithmetic order of the 2005 code)
void Graphics::drawSphere2(const Vector &center, const float radius, const int tessTheta, const int nLongitudes, const int nLatitudes, const VectorArgb &color)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb packed = pack(color);

    if (nLongitudes > 0)
    {
        const float longitudeStep = static_cast<float>(1.0 / D(static_cast<float>(nLongitudes)));
        const int tessPhi = tessTheta / 2;
        for (int j = 0; j < nLongitudes; ++j)
        {
            const float theta = static_cast<float>(D(longitudeStep) * D(PI2) * D(static_cast<float>(j)));
            vertexBuffer.lock(tessPhi + 1);
            VertexBufferWriteIterator vbi = vertexBuffer.begin();
            if (tessPhi >= 0)
            {
                const float phiStep = static_cast<float>(1.0 / D(static_cast<float>(tessPhi)));
                const float cosTheta = static_cast<float>(x87cos(D(theta)));
                const float sinTheta = static_cast<float>(x87sin(D(theta)));
                for (int i = 0; i <= tessPhi; ++i)
                {
                    const double phi = D(phiStep) * D(SharedMath::PI) * static_cast<double>(i);
                    const double sinPhi = x87sin(phi);
                    const float xOffset = static_cast<float>(D(cosTheta) * sinPhi * D(radius));
                    const double cosPhi = x87cos(phi);
                    const float y = static_cast<float>(cosPhi * D(radius)) + center.y;
                    const float x = xOffset + center.x;
                    const float z = static_cast<float>(sinPhi * D(sinTheta) * D(radius) + D(center.z));
                    vbi.setPosition(x, y, z);
                    vbi.setColor0(packed);
                    ++vbi;
                }
            }
            vertexBuffer.unlock();
            setVertexBuffer(vertexBuffer);
            drawLineStrip();
        }
    }

    const int latitudes = nLatitudes + 1;
    if (latitudes > 1)
    {
        const float latitudeStep = static_cast<float>(1.0 / D(static_cast<float>(latitudes)));
        for (int j = 1; j < latitudes; ++j)
        {
            vertexBuffer.lock(tessTheta + 1);
            VertexBufferWriteIterator vbi = vertexBuffer.begin();
            if (tessTheta >= 0)
            {
                const float thetaStep = static_cast<float>(1.0 / D(static_cast<float>(tessTheta)));
                const double phi = D(static_cast<float>(D(latitudeStep) * D(SharedMath::PI) * static_cast<double>(j)));
                const double cosPhiD = x87cos(phi);
                const float yOffset = static_cast<float>(cosPhiD * D(radius));
                const double sinPhiD = x87sin(phi);
                for (int i = 0; i <= tessTheta; ++i)
                {
                    const double theta = D(thetaStep) * D(PI2) * static_cast<double>(i);
                    const double cosT = x87cos(theta);
                    const double sinT = x87sin(theta);
                    const float y = yOffset + center.y;
                    const float x = static_cast<float>(D(static_cast<float>(sinPhiD)) * cosT * D(radius)) + center.x;
                    const float z = static_cast<float>(sinT * D(static_cast<float>(sinPhiD)) * D(radius) + D(center.z));
                    vbi.setPosition(x, y, z);
                    vbi.setColor0(packed);
                    ++vbi;
                }
            }
            vertexBuffer.unlock();
            setVertexBuffer(vertexBuffer);
            drawLineStrip();
        }
    }
}

// follows the x87 sequence of the original
void Graphics::drawXZCircle(const Vector &center, const float radius, const int tessTheta, const VectorArgb &color)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb packed = pack(color);
    vertexBuffer.lock(tessTheta + 1);
    VertexBufferWriteIterator vbi = vertexBuffer.begin();
    if (tessTheta >= 0)
    {
        const float step = static_cast<float>(1.0 / static_cast<double>(tessTheta));
        for (int i = 0; i <= tessTheta; ++i)
        {
            const double theta = D(step) * D(PI2) * static_cast<double>(i);
            const float cosScaled = static_cast<float>(x87cos(theta) * D(radius));
            const double sinScaled = x87sin(theta) * D(radius);
            const float x = static_cast<float>(D(cosScaled) + D(center.x));
            const float z = static_cast<float>(sinScaled + D(center.z));
            vbi.setPosition(x, center.y, z);
            vbi.setColor0(packed);
            ++vbi;
        }
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawLineStrip();
}

void Graphics::drawOctahedron(const Vector &center, const float radius, const VectorArgb &color)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb packed = pack(color);
    const Vector dX(radius, 0.0f, 0.0f);
    const Vector dY(0.0f, radius, 0.0f);
    const Vector dZ(0.0f, 0.0f, radius);
    vertexBuffer.lock(24);
    VertexBufferWriteIterator vbi = vertexBuffer.begin();
    const Vector points[24] = {
        center + dX, center + dY, center + dX, center - dY, center - dX, center + dY, center - dX, center - dY,    // X-Y plane
        center + dX, center + dZ, center + dX, center - dZ, center - dX, center + dZ, center - dX, center - dZ,    // X-Z plane
        center + dY, center + dZ, center + dY, center - dZ, center - dY, center + dZ, center - dY, center - dZ};   // Y-Z plane
    for (int i = 0; i < 24; ++i)
    {
        vbi.setPosition(points[i]);
        vbi.setColor0(packed);
        ++vbi;
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawLineList();
}

// spokes, rings along the height, cap rays, cap rings (the 2005 order and arithmetic)
void Graphics::drawCylinder(const Vector &base, const float radius, const float height, const int tessTheta, const int tessRho, const int tessZ, int nSpokes, const VectorArgb &color)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb packed = pack(color);

    // vertical lines (two vertices per spoke: bottom, top)
    vertexBuffer.lock(nSpokes * 2);
    {
        VertexBufferWriteIterator vbi = vertexBuffer.begin();
        for (int i = 0; i < nSpokes; ++i)
        {
            const double angle = D(static_cast<float>(1.0 / D(static_cast<float>(nSpokes)))) * D(PI2) * static_cast<double>(i);
            const double cosA = x87cos(angle);
            const float cosScaled = static_cast<float>(cosA * D(radius));
            const double sinA = x87sin(angle);
            vbi.setPosition(cosScaled + base.x, base.y, static_cast<float>(sinA * D(radius) + D(base.z)));
            vbi.setColor0(packed);
            ++vbi;
            vbi.setPosition(cosScaled + base.x, height + base.y, static_cast<float>(sinA * D(radius)) + base.z);
            vbi.setColor0(packed);
            ++vbi;
        }
    }
    vertexBuffer.unlock();
    setVertexBuffer(vertexBuffer);
    drawLineList();

    // rings along the height
    for (int j = 0; j <= tessZ; ++j)
    {
        vertexBuffer.lock(tessTheta + 1);
        VertexBufferWriteIterator vbi = vertexBuffer.begin();
        if (tessTheta >= 0)
        {
            const float yOffset = static_cast<float>((D(height) / D(static_cast<float>(tessZ))) * D(static_cast<float>(j)));
            for (int i = 0; i <= tessTheta; ++i)
            {
                const double angle = D(static_cast<float>(1.0 / D(static_cast<float>(tessTheta)))) * D(PI2) * static_cast<double>(i);
                const double cosA = x87cos(angle);
                const double sinA = x87sin(angle);
                vbi.setPosition(static_cast<float>(cosA * D(radius) + D(base.x)), yOffset + base.y, static_cast<float>(sinA * D(radius) + D(base.z)));
                vbi.setColor0(packed);
                ++vbi;
            }
        }
        vertexBuffer.unlock();
        setVertexBuffer(vertexBuffer);
        drawLineStrip();
    }

    // cap rays (four vertices per spoke), bottom cap then top cap
    for (int k = 0; k < 2; ++k)
    {
        const float capY = static_cast<float>(k) * height;
        vertexBuffer.lock(nSpokes * 4);
        VertexBufferWriteIterator vbi = vertexBuffer.begin();
        for (int i = 0; i < nSpokes; ++i)
        {
            const double angle = D(static_cast<float>(1.0 / D(static_cast<float>(nSpokes)))) * D(PI2) * static_cast<double>(i);
            const double cosA = x87cos(angle);
            const float cosScaled = static_cast<float>(cosA * D(radius));
            const double sinA = x87sin(angle);
            vbi.setPosition(base.x, base.y, base.z); vbi.setColor0(packed); ++vbi;
            vbi.setPosition(cosScaled + base.x, base.y, static_cast<float>(sinA * D(radius)) + base.z); vbi.setColor0(packed); ++vbi;
            vbi.setPosition(base.x, capY + base.y, base.z); vbi.setColor0(packed); ++vbi;
            vbi.setPosition(cosScaled + base.x, capY + base.y, static_cast<float>(sinA * D(radius)) + base.z); vbi.setColor0(packed); ++vbi;
        }
        vertexBuffer.unlock();
        setVertexBuffer(vertexBuffer);
        drawLineList();
    }

    // cap rings
    for (int k = 0; k < 2; ++k)
    {
        const float capY = static_cast<float>(k) * height;
        if (tessRho > 1)
        {
            const float rhoStep = radius / static_cast<float>(tessRho);
            for (int j = 1; j < tessRho; ++j)
            {
                const float rho = static_cast<float>(j) * rhoStep;
                vertexBuffer.lock(tessTheta + 1);
                VertexBufferWriteIterator vbi = vertexBuffer.begin();
                if (tessTheta >= 0)
                {
                    for (int i = 0; i <= tessTheta; ++i)
                    {
                        const double angle = D(static_cast<float>(1.0 / D(static_cast<float>(tessTheta)))) * D(PI2) * static_cast<double>(i);
                        const double cosA = x87cos(angle);
                        const double sinA = x87sin(angle);
                        vbi.setPosition(static_cast<float>(cosA * D(rho) + D(base.x)), capY + base.y, static_cast<float>(sinA * D(rho) + D(base.z)));
                        vbi.setColor0(packed);
                        ++vbi;
                    }
                }
                vertexBuffer.unlock();
                setVertexBuffer(vertexBuffer);
                drawLineStrip();
            }
        }
    }
}

// the eight corners of a Camera::getFrustumVertices result
void Graphics::drawFrustum(const Vector *frustumVertices, const PackedArgb &color)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    vertexBuffer.lock(8);
    {
        VertexBufferWriteIterator vbi = vertexBuffer.begin();
        for (int i = 0; i < 8; ++i, ++vbi)
        {
            vbi.setPosition(frustumVertices[i]);
            vbi.setColor0(color);
        }
    }
    vertexBuffer.unlock();

    static const Index indices[24] = {0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 4, 0, 4, 1, 5, 2, 6, 3, 7};
    DynamicIndexBuffer indexBuffer;
    indexBuffer.lock(24);
    for (int i = 0; i < 24; ++i)
        indexBuffer.begin()[i] = indices[i];
    indexBuffer.unlock();

    setVertexBuffer(vertexBuffer);
    setIndexBuffer(indexBuffer);
    drawIndexedLineList();
}

void Graphics::drawBox(const Vector &leftRearBottomCorner, float height, float width, float depth, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb color = pack(diffuse);
    //   6---7
    //  /|  /|
    // 2-+-3 |
    // | 4-+-5  <----back (larger z)
    // |/  |/
    // 0---1  <----rear (smaller z)
    vertexBuffer.lock(8);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(leftRearBottomCorner.x, leftRearBottomCorner.y, leftRearBottomCorner.z); v.setColor0(color); ++v;
        v.setPosition(leftRearBottomCorner.x + width, leftRearBottomCorner.y, leftRearBottomCorner.z); v.setColor0(color); ++v;
        v.setPosition(leftRearBottomCorner.x, leftRearBottomCorner.y + height, leftRearBottomCorner.z); v.setColor0(color); ++v;
        v.setPosition(leftRearBottomCorner.x + width, leftRearBottomCorner.y + height, leftRearBottomCorner.z); v.setColor0(color); ++v;
        v.setPosition(leftRearBottomCorner.x, leftRearBottomCorner.y, leftRearBottomCorner.z + depth); v.setColor0(color); ++v;
        v.setPosition(leftRearBottomCorner.x + width, leftRearBottomCorner.y, leftRearBottomCorner.z + depth); v.setColor0(color); ++v;
        v.setPosition(leftRearBottomCorner.x, leftRearBottomCorner.y + height, leftRearBottomCorner.z + depth); v.setColor0(color); ++v;
        v.setPosition(leftRearBottomCorner.x + width, leftRearBottomCorner.y + height, leftRearBottomCorner.z + depth); v.setColor0(color);
    }
    vertexBuffer.unlock();

    static const Index indices[24] = {0, 1, 0, 2, 0, 4, 1, 3, 1, 5, 2, 3, 2, 6, 4, 5, 4, 6, 7, 3, 7, 5, 7, 6};
    DynamicIndexBuffer indexBuffer;
    indexBuffer.lock(24);
    std::memcpy(indexBuffer.begin(), indices, sizeof(indices));
    indexBuffer.unlock();

    setVertexBuffer(vertexBuffer);
    setIndexBuffer(indexBuffer);
    drawIndexedLineList();
}

void Graphics::drawBox(const Vector &extentMin, const Vector &extentMax, const VectorArgb &diffuse)
{
    DynamicVertexBuffer vertexBuffer(format3d());
    const PackedArgb color = pack(diffuse);
    // 0---1     .
    // |\  |\    .
    // | 4-+-5   .
    // 3-+-2 |   .
    //  \|  \|   .
    //   7---6   .
    const float left = extentMin.x;
    const float right = extentMax.x;
    const float top = extentMax.y;
    const float bottom = extentMin.y;
    const float front = extentMax.z;
    const float back = extentMin.z;
    vertexBuffer.lock(8);
    {
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(left, top, front); v.setColor0(color); ++v;
        v.setPosition(right, top, front); v.setColor0(color); ++v;
        v.setPosition(right, bottom, front); v.setColor0(color); ++v;
        v.setPosition(left, bottom, front); v.setColor0(color); ++v;
        v.setPosition(left, top, back); v.setColor0(color); ++v;
        v.setPosition(right, top, back); v.setColor0(color); ++v;
        v.setPosition(right, bottom, back); v.setColor0(color); ++v;
        v.setPosition(left, bottom, back); v.setColor0(color);
    }
    vertexBuffer.unlock();

    static const Index indices[24] = {0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 4, 0, 4, 1, 5, 2, 6, 3, 7};
    DynamicIndexBuffer indexBuffer;
    indexBuffer.lock(24);
    std::memcpy(indexBuffer.begin(), indices, sizeof(indices));
    indexBuffer.unlock();

    setVertexBuffer(vertexBuffer);
    setIndexBuffer(indexBuffer);
    drawIndexedLineList();
}

// every normal as a line (argbLine) with a point on its tip (argbEndpoint)
void Graphics::drawVertexNormals(VertexBufferReadIterator first, const VertexBufferReadIterator &last, float scale, const VectorArgb &argbLine, const VectorArgb &argbEndpoint)
{
    for (; first != last; ++first)
    {
        const Vector pos = first.getPosition();
        const Vector normal = first.getNormal();
        const Vector scaled(normal.x * scale, normal.y * scale, normal.z * scale);
        drawLine(pos, pos + scaled, argbLine);
        drawPoint(pos + scaled, argbEndpoint);
    }
}

// tangent frame of vertices whose last texture set is 4d (tangent xyz + handedness w)
void Graphics::drawVertexMatrixFrames(VertexBufferReadIterator first, const VertexBufferReadIterator &last, float scale)
{
    const int useTextureCoordinateSet = first.getNumberOfTextureCoordinateSets() - 1;
    if (useTextureCoordinateSet < 0 || first.getTextureCoordinateSetDimension(useTextureCoordinateSet) != 4)
        return;

    for (; first != last; ++first)
    {
        const Vector pos = first.getPosition();
        Vector i, j, k;
        float flip;
        first.getTextureCoordinates(useTextureCoordinateSet, i.x, i.y, i.z, flip);
        k = first.getNormal();
        j = k.cross(i) * flip;
        drawLine(pos, pos + i * scale, VectorArgb::solidRed);
        drawLine(pos, pos + j * scale, VectorArgb::solidGreen);
        drawLine(pos, pos + k * scale, (flip >= 0) ? VectorArgb::solidBlue : VectorArgb::solidCyan);
    }
}

// __RTDynamicCast to BoxExtent -> drawBox(min, max); otherwise the bounding sphere of the Extent (+8: centre, +0x14: radius)
// drawn as three circles about the unit X, Y and Z axes with 0x14 segments (which draws a box).
void Graphics::drawExtent(const Extent *extent, const VectorArgb &color)
{
#if defined(SWG_GRAPHICS_HAS_COLLISION)
    if (!extent)
        return;
    if (const BoxExtent *box = dynamic_cast<const BoxExtent *>(extent))
    {
        drawBox(box->getMin(), box->getMax(), color);
        return;
    }
    const Sphere &sphere = extent->getSphere();
    drawCircle(sphere.getCenter(), Vector::unitX, sphere.getRadius(), 0x14, color);
    drawCircle(sphere.getCenter(), Vector::unitY, sphere.getRadius(), 0x14, color);
    drawCircle(sphere.getCenter(), Vector::unitZ, sphere.getRadius(), 0x14, color);
#else
    (void)extent;
    (void)color;
    GraphicsHostServices::unimplemented("Graphics::drawExtent: built without the collision library (Extent / BoxExtent)");
#endif
}
