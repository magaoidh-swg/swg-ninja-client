// NebulaShellShaderPrimitive.cpp -- see NebulaShellShaderPrimitive.h.  The float expressions keep the operand order of the original.
#include "NebulaShellShaderPrimitive.h"

#include "Camera.h"
#include "Colors.h"
#include "DebugFlags.h"
#include "DynamicVertexBuffer.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Graphics.h"
#include "IndexBuffers.h"
#include "InstallTimer.h"
#include "MemoryBlockManager.h"
#include "NebulaVisualQuad.h"
#include "Shader.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Transform.h"
#include "Vector.h"
#include "VertexBufferIterator.h"

#include <cmath>
#include <map>
#include <string>

namespace
{
    using QuadList = NebulaVisualQuadShaderGroup::NebulaVisualQuadVector;

    bool s_showFrames = false;
    bool s_solid = false;
    MemoryBlockManager *s_blocks = nullptr;

    // near shader template -> its "_no_z" twin, used for shells past the far plane (drawn without the z test).  Like the original
    // (whose map destructor is an atexit handler that only frees the nodes) the templates are never released.
    std::map<ShaderTemplate const *, ShaderTemplate const *> &noZTwins()
    {
        static std::map<ShaderTemplate const *, ShaderTemplate const *> twins;
        return twins;
    }

    // a fetched shader of the near shader's "_no_z" twin; the first request of a template fetches it (and keeps the near template
    // referenced) and files the pair
    Shader const *fetchNoZShader(Shader const &nearShader)
    {
        ShaderTemplate const &nearTemplate = nearShader.getShaderTemplate();
        auto const cached = noZTwins().find(&nearTemplate);
        if (cached != noZTwins().end())
            return cached->second->fetchShader();

        nearTemplate.fetch();
        std::string const nearName(nearTemplate.getName().getString());
        std::string::size_type const suffix = nearName.find(".sht");
        if (suffix == std::string::npos)
            Warning("NebulaShellShaderPrimitive invalid near shader template name [%s]", nearName.c_str());
        std::string twinName(nearName, 0, suffix);
        twinName += "_no_z.sht";

        ShaderTemplate const *const twin = ShaderTemplateList::fetch(twinName.c_str());
        noZTwins().insert(std::make_pair(&nearTemplate, twin));
        return twin->fetchShader();
    }

    float clampUnit(float value)
    {
        if (value < 0.0f)
            return 0.0f;
        if (value > 1.0f)
            return 1.0f;
        return value;
    }

    // What the first pass of prepareToDraw keeps per camera: the position, the frame K and the far shell scale.
    struct View
    {
        Vector eye_w;
        Vector forward;
        float shellScale;
    };

    // The first pass for one quad: its render transform, alpha and facing.  False when the quad is not drawn this frame.  `toQuad` is the
    // normalized eye -> quad direction, `fromQuad` the unnormalized quad -> eye offset (both as the original keeps them on its stack).
    bool placeQuad(NebulaVisualQuad const &quad, View const &view, bool outsideFarPlane, Transform &place, float &alpha, bool &front)
    {
        Vector const &center = quad.getSphere().getCenter();
        bool const oriented = quad.isOriented();

        // quad -> eye, computed z, y, x
        float const dz = view.eye_w.z - center.z;
        float const dy = view.eye_w.y - center.y;
        float const dx = view.eye_w.x - center.x;
        Vector toQuad(-dx, -dy, -dz);
        toQuad.approximateNormalize();

        float facing = 1.0f;
        place = Transform::identity;
        if (oriented)
        {
            // a fixed rotation in world space: yaw, pitch, roll from the quad's rotation vector
            Vector const &angles = quad.getRotation();
            place.yaw_l(angles.x);
            place.pitch_l(angles.y);
            place.roll_l(angles.z);
        }
        else
        {
            // a billboard: too close to the eye to orient it means it is skipped
            Vector towardEye(dx, dy, dz);
            if (!towardEye.approximateNormalize())
                return false;

            // halfway between the eye direction and the camera's -K, z first, then y, then x
            float const kz = ((-view.forward.z) - towardEye.z) * 0.5f + towardEye.z;
            float const ky = ((-view.forward.y) - towardEye.y) * 0.5f + towardEye.y;
            float const kx = ((-view.forward.x) - towardEye.x) * 0.5f + towardEye.x;
            Vector blendedK(kx, ky, kz);
            if (!blendedK.approximateNormalize())
                return false;

            // the up vector of a billboard is its rotation vector; seen along it the quad fades: (1 - |dot|)^2, the dot summed y, x, z
            Vector const &up = quad.getRotation();
            float const along = toQuad.y * up.y + toQuad.x * up.x + toQuad.z * up.z;
            float const edge = clampUnit(1.0f - std::fabs(along));
            facing = edge * edge;

            if (blendedK.cross(up).withinEpsilon(Vector::zero, 0.0001f))
                return false;
            place.setLocalFrameKJ_p(blendedK, up);
        }
        place.setPosition_p(center);

        // the quad's normal is the K column of the transform; the dot is summed x, z, y
        float const normalDot = place.matrix[0][2] * toQuad.x + place.matrix[2][2] * toQuad.z + place.matrix[1][2] * toQuad.y;
        front = normalDot < 0.0f;
        // a billboard seen from behind is not drawn (oriented quads are two sided)
        if (!front && !oriented)
            return false;

        // the |dot| is stored as a float before it is clamped
        float const seen = std::fabs(normalDot);
        alpha = (clampUnit(seen) * (s_solid ? 0.5f : 1.0f)) * facing;
        if (alpha <= 0.01f)
            return false;

        // past the far plane the quad is pulled toward the eye so it fits in the depth range
        if (outsideFarPlane)
        {
            float const pull = 1.0f - view.shellScale;
            place.matrix[0][3] = place.matrix[0][3] + dx * pull;
            place.matrix[1][3] = place.matrix[1][3] + dy * pull;
            place.matrix[2][3] = place.matrix[2][3] + dz * pull;
        }
        return true;
    }

    // the two triangles of a quad's front (0 1 3, 1 2 3) and of its back (3 2 1, 3 1 0)
    void emitQuadIndices(Index *&out, int first, bool front, bool back)
    {
        static int const frontOrder[6] = { 0, 1, 3, 1, 2, 3 };
        static int const backOrder[6] = { 3, 2, 1, 3, 1, 0 };
        if (front)
            for (int corner : frontOrder)
                *out++ = static_cast<Index>(first + corner);
        if (back)
            for (int corner : backOrder)
                *out++ = static_cast<Index>(first + corner);
    }

    // the four corners of a quad (upper left, lower left, lower right, upper right), scaled for a far shell, in world space; the normal is the
    // render transform's K column, the alpha of each corner colour is multiplied by the render alpha
    void emitQuadVertices(VertexBufferWriteIterator &out, NebulaVisualQuad const &quad, bool outsideFarPlane, float shellScale)
    {
        float const r = quad.getSphere().getRadius();
        Vector corners[4] = { Vector(-r, r, 0.0f), Vector(-r, -r, 0.0f), Vector(r, -r, 0.0f), Vector(r, r, 0.0f) };
        if (outsideFarPlane)
        {
            for (Vector &corner : corners)
            {
                corner.x = corner.x * shellScale;
                corner.y = corner.y * shellScale;
                corner.z = corner.z * shellScale;
            }
        }

        Transform const &place = quad.getRenderTransform();
        Vector const normal(place.matrix[0][2], place.matrix[1][2], place.matrix[2][2]);
        place.rotateTranslate_l2p(corners, corners, 4);

        VectorArgb const *const colours = quad.getVertexColors();
        float const *uv = quad.getCornerUvsForStyle();
        float const fade = quad.getRenderAlpha();
        for (int corner = 0; corner < 4; ++corner, ++out, uv += 2)
        {
            out.setPosition(corners[corner]);
            out.setNormal(normal);
            VectorArgb tinted = colours[corner];
            tinted.a = tinted.a * fade;
            out.setColor0(PackedArgb(tinted));
            out.setTextureCoordinates(0, uv[0], uv[1]);
        }
    }
}

// position, normal, colour 0 and one 2d texture coordinate set (format flags 0x110d)
VertexBufferFormat NebulaShellShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat result;
    result.setPosition();
    result.setNormal();
    result.setColor0();
    result.setNumberOfTextureCoordinateSets(1);
    result.setTextureCoordinateSetDimension(0, 2);
    return result;
}

// a shared block manager of 0x2c byte elements
void NebulaShellShaderPrimitive::installMemoryBlockManager()
{
    s_blocks = new MemoryBlockManager("NebulaShellShaderPrimitive memoryBlockManager", true, sizeof(NebulaShellShaderPrimitive), 0, 0, 0);
}

void NebulaShellShaderPrimitive::removeMemoryBlockManager()
{
    delete s_blocks;
    s_blocks = nullptr;
}

void NebulaShellShaderPrimitive::install()
{
    InstallTimer const timer("NebulaShellShaderPrimitive::install");
    DebugFlags::registerFlag(s_showFrames, "ClientGame/NebulaManagerClient", "showNebulaQuadFrames");
    DebugFlags::registerFlag(s_solid, "ClientGame/NebulaManagerClient", "nebulaQuadSolid");
    installMemoryBlockManager();
    ExitChain::add(&NebulaShellShaderPrimitive::remove, "NebulaShellShaderPrimitive::remove");
}

void NebulaShellShaderPrimitive::remove()
{
    removeMemoryBlockManager();
}

void NebulaShellShaderPrimitive::setShowNebulaQuadFrames(bool value) { s_showFrames = value; }
void NebulaShellShaderPrimitive::setNebulaQuadSolid(bool value) { s_solid = value; }
bool NebulaShellShaderPrimitive::getNebulaQuadSolid() { return s_solid; }
int NebulaShellShaderPrimitive::getFarShaderTemplateCount() { return static_cast<int>(noZTwins().size()); }

void *NebulaShellShaderPrimitive::operator new(size_t) { return s_blocks->allocate(false); }
void *NebulaShellShaderPrimitive::operator new(size_t, void *place) { return place; }

void NebulaShellShaderPrimitive::operator delete(void *pointer)
{
    if (pointer != nullptr)
        s_blocks->free(pointer);
}

void NebulaShellShaderPrimitive::operator delete(void *, void *)
{
}

// the group's shader, sphere (recomputed first when the group is dirty) and quad vector; a far shell swaps the shader for its "_no_z"
// twin, a near one just references it
NebulaShellShaderPrimitive::NebulaShellShaderPrimitive(NebulaVisualQuadShaderGroup const &group, int first, int last, float sortKey, bool outsideFarPlane)
    : ShaderPrimitive(),
      m_shader(&group.getShader()),
      m_sphere(group.getSphere()),
      m_depthSquaredSortKey(sortKey),
      m_nebulaVisualQuadVector(group.getNebulaVisualQuads()),
      m_quadBegin(first),
      m_quadEnd(last),
      m_isOutsideFarPlane(outsideFarPlane),
      m_canDraw(false)
{
    if (!m_isOutsideFarPlane)
    {
        m_shader->fetch();
        return;
    }
    m_shader = fetchNoZShader(*m_shader);
}

NebulaShellShaderPrimitive::~NebulaShellShaderPrimitive()
{
    m_shader->release();
    m_shader = nullptr;
}

// the debug "solid" switch draws with the vertex colour shader instead
StaticShader const &NebulaShellShaderPrimitive::prepareToView() const
{
    if (!s_solid)
        return m_shader->prepareToView();
    return ShaderTemplateList::get3dVertexColorAZStaticShader().prepareToView();
}

Vector const NebulaShellShaderPrimitive::getPosition_w() const { return m_sphere.getCenter(); }
float NebulaShellShaderPrimitive::getDepthSquaredSortKey() const { return m_depthSquaredSortKey; }
int NebulaShellShaderPrimitive::getVertexBufferSortKey() const { return 0; }

void NebulaShellShaderPrimitive::draw() const
{
    if (!m_canDraw)
        return;
    Graphics::drawIndexedTriangleList();
}

// pass one places every quad of the run (and counts the vertices / indices it needs), pass two fills one dynamic vertex buffer and one
// dynamic index buffer with the placed quads.  Every operation rounds to a float (the retail x87 precision control is 24 bits), as plain float
// arithmetic does.
void NebulaShellShaderPrimitive::prepareToDraw() const
{
    m_canDraw = false;

    Camera const &camera = ShaderPrimitiveSorter::getCurrentCamera();
    View view;
    view.eye_w = camera.getPosition_w();
    view.forward = camera.getObjectFrameK_p();
    // 2^-15: far plane / 32768.  The original uses the far plane for the near ratio as well, so the scale is (n - f) + f.
    float const nearRatio = camera.getFarPlane() * 3.0517578e-05f;
    float const farRatio = camera.getFarPlane() * 3.0517578e-05f;
    view.shellScale = (nearRatio - farRatio) + farRatio;

    NebulaVisualQuad const *const *const runBegin = &m_nebulaVisualQuadVector[0] + m_quadBegin;
    NebulaVisualQuad const *const *const runEnd = &m_nebulaVisualQuadVector[0] + m_quadEnd;

    int vertices = 0;
    int indices = 0;
    for (NebulaVisualQuad const *const *slot = runBegin; slot != runEnd; ++slot)
    {
        NebulaVisualQuad const &quad = **slot;
        quad.setRenderThisFrame(false);

        Transform place;
        float alpha = 0.0f;
        bool front = false;
        if (!placeQuad(quad, view, m_isOutsideFarPlane, place, alpha, front))
            continue;

        if (front)
            indices += 6;
        if (quad.isOriented())
            indices += 6;
        vertices += 4;

        quad.setRenderThisFrame(true);
        quad.setRenderTransform(place);
        quad.setRenderAlpha(alpha);
        quad.setRenderShowFront(front);
    }

    if (vertices <= 0 || indices <= 0)
        return;
    m_canDraw = true;

    DynamicVertexBuffer vertexBuffer(getVertexBufferFormat());
    DynamicIndexBuffer indexBuffer;
    vertexBuffer.lock(vertices, false);
    indexBuffer.lock(indices);
    VertexBufferWriteIterator vertexOut = vertexBuffer.begin();
    Index *indexOut = indexBuffer.begin();

    int firstVertex = 0;
    for (NebulaVisualQuad const *const *slot = runBegin; slot != runEnd; ++slot)
    {
        NebulaVisualQuad const &quad = **slot;
        if (!quad.getRenderThisFrame())
            continue;
        emitQuadIndices(indexOut, firstVertex, quad.getRenderShowFront(), quad.isOriented());
        firstVertex += 4;
        emitQuadVertices(vertexOut, quad, m_isOutsideFarPlane, view.shellScale);
    }

    vertexBuffer.unlock();
    indexBuffer.unlock();

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
    Graphics::setVertexBuffer(vertexBuffer);
    Graphics::setIndexBuffer(indexBuffer);
}
