// SpaceTargetBracketOverlay.cpp -- see SpaceTargetBracketOverlay.h.
#include "SpaceTargetBracketOverlay.h"

#include "Appearance.h"
#include "AxialBox.h"
#include "CachedNetworkId.h"
#include "Camera.h"
#include "CameraMath.h"
#include "ClientObject.h"
#include "Colors.h"
#include "CrcStrings.h"
#include "CreatureObject.h"
#include "DebugFlags.h"
#include "DynamicVertexBuffer.h"
#include "ExitChain.h"
#include "Game.h"
#include "Graphics.h"
#include "GroundScene.h"
#include "GroupObject.h"
#include "InstallTimer.h"
#include "LocalMachineOptionManager.h"
#include "Rectangle2d.h"
#include "ShaderTemplateList.h"
#include "ShipComponentAttachmentManager.h"
#include "ShipObject.h"
#include "ShipObjectAttachments.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "Transform2d.h"
#include "Vector.h"
#include "Vector2d.h"
#include "VertexBufferFormat.h"
#include "VertexBufferIterator.h"
#include "World.h"
#include "X87Precision.h"

#include <algorithm>

namespace
{
    const char *const cs_section = "ClientGame/SpaceTargetBracketOverlay";

    bool s_installed = false;
    bool s_disabled = true;                      // initialised byte 1 in .data; DebugFlags reads "disable" from the configuration
    bool s_showTargetStatusForAllShips = false;
    float s_blinkPeriod = 0.5f;
    float s_blinkTimer = 0.0f;
    bool s_blinkPhase = false;
    DynamicVertexBuffer *s_vertexBuffer = nullptr;
    NetworkId s_targetId;
    std::vector<SpaceTargetBracketOverlay::Bracket> s_brackets;

    const int cms_space_station = 0x20000003;    // the game object type whose "bridge1" hardpoint is the bracket centre
    const int cms_noTargetSlot = 0x70;           // CreatureObject::getLookAtTargetSlot: no component

    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    // one vertex as the writers of the original fill it: position (x, y, 1), ooz 1 (descriptor byte 2), colour 0 (descriptor byte 5)
    inline void put(SpaceTargetBracketOverlay::Vertex *&out, float x, float y, uint32_t color)
    {
        out->x = x;
        out->y = y;
        out->z = 1.0f;
        out->ooz = 1.0f;
        out->color = color;
        ++out;
    }

    // the records into the locked dynamic vertex buffer (VertexBufferWriteIterator: setPosition, setOoz, setColor0, increment)
    void copyVertices(const SpaceTargetBracketOverlay::Vertex *vertices, int count, VertexBufferWriteIterator &v)
    {
        for (int i = 0; i < count; ++i, ++v)
        {
            v.setPosition(vertices[i].x, vertices[i].y, vertices[i].z);
            v.setOoz(vertices[i].ooz);
            v.setColor0(vertices[i].color);
        }
    }

    // head: the position in camera space as computes it (dx, dy stored, dz kept in the register for the z row)
    Vector toCameraSpace(const Camera &camera, const Vector &position_w)
    {
        return CameraMath::rotateTranslateP2L_429520(camera.getTransform_o2w(), position_w);
    }

    ShipObject *asShip(Object *object)
    {
        if (!object)
            return nullptr;
        ClientObject *const clientObject = object->asClientObject();          // vtable +0x40
        return clientObject ? clientObject->asShipObject() : nullptr;           // vtable +0x74
    }
}

// ======================================================================================================================================================
// life cycle
// ======================================================================================================================================================

void SpaceTargetBracketOverlay::install()
{
    InstallTimer const installTimer("SpaceTargetBracketOverlay::install");
    DebugFlags::registerFlag(s_disabled, cs_section, "disable");
    CurrentUserOptionManager::registerOption(s_showTargetStatusForAllShips, cs_section, "showTargetStatusForAllShips");
    VertexBufferFormat format;                                                                       // 0xb
    format.setPosition();
    format.setTransformed();
    format.setColor0();
    s_vertexBuffer = new DynamicVertexBuffer(format);
    ExitChain::add(&SpaceTargetBracketOverlay::remove, "SpaceTargetBracketOverlayNamespace::remove");
    s_installed = true;
}

void SpaceTargetBracketOverlay::remove()
{
    DebugFlags::unregisterFlag(s_disabled);
    delete s_vertexBuffer;
    s_vertexBuffer = nullptr;
    s_installed = false;
}

bool SpaceTargetBracketOverlay::isInstalled() { return s_installed; }

// the object has no state (operator new(1))
SpaceTargetBracketOverlay::SpaceTargetBracketOverlay() {}

SpaceTargetBracketOverlay::~SpaceTargetBracketOverlay() {}

// fld timer; fadd elapsed; fst timer; fcomp period -- the comparison uses the register value
void SpaceTargetBracketOverlay::alter(float elapsedTime)
{
    X87::Rounder r;
    const double sum = r(D(s_blinkTimer) + elapsedTime);
    s_blinkTimer = F(sum);
    if (!(sum < s_blinkPeriod))
    {
        s_blinkPhase = !s_blinkPhase;
        s_blinkTimer = 0.0f;
    }
}

bool SpaceTargetBracketOverlay::getShowTargetStatusForAllShips() { return s_showTargetStatusForAllShips; }
void SpaceTargetBracketOverlay::setShowTargetStatusForAllShips(bool show) { s_showTargetStatusForAllShips = show; }
void SpaceTargetBracketOverlay::setTargetId(const NetworkId &id) { s_targetId = id; }
const NetworkId &SpaceTargetBracketOverlay::getTargetId() { return s_targetId; }
bool SpaceTargetBracketOverlay::isDisabled() { return s_disabled; }
void SpaceTargetBracketOverlay::setDisabled(bool disabled) { s_disabled = disabled; }

// ======================================================================================================================================================
// pure parts
// ======================================================================================================================================================

// ((active ? 6 : 0) + 4) * 4
int SpaceTargetBracketOverlay::getNumberOfLineVertices(const Bracket &bracket) { return ((bracket.active ? 6 : 0) + 4) * 4; }

int SpaceTargetBracketOverlay::getNumberOfTriangleVertices() { return 12; }

// head: fld size; fmul 0.33f; 10 when below 10, 20 when above 20
float SpaceTargetBracketOverlay::getDecorationSize(float size)
{
    const float scaled = size * 0.33f;
    if (!(scaled >= 10.0f))
        return 10.0f;
    if (scaled > 20.0f)
        return 20.0f;
    return scaled;
}

float SpaceTargetBracketOverlay::getBlinkFraction()
{
    if (s_blinkPeriod == 0.0f)
        return 0.0f;
    X87::Rounder r;
    if (s_blinkPhase)
        return F(r(D(s_blinkTimer) / s_blinkPeriod));
    return F(r(r(D(s_blinkPeriod) - s_blinkTimer) / s_blinkPeriod));
}

uint32_t SpaceTargetBracketOverlay::getBlinkColor(uint32_t color)
{
    PackedArgb from;
    from.setArgb(color);
    PackedArgb to;
    to.setArgb(cms_white);
    return PackedArgb::linearInterpolate(from, to, getBlinkFraction()).getArgb();
}

// per corner two lines of length size * 0.33 (starting one pixel off the corner), and for the active bracket a triangle outline pointing away
// from the centre (three lines, decoration size d = getDecorationSize, the far points at d and d / 2).  The active bracket blinks towards white.
int SpaceTargetBracketOverlay::writeLines(const Bracket &b, Vertex *out)
{
    Vertex *const start = out;
    const float length = b.size * 0.33f;                                    // [ebp-8] (fst before the clamp)
    const float d = getDecorationSize(b.size);                              // [ebp-4]
    const uint32_t color = b.active ? getBlinkColor(b.color) : b.color;

    // top left
    {
        const float x = b.x - b.size;
        const float y = b.y - b.size;
        put(out, x, y + 1.0f, color);
        put(out, x, y + length, color);
        put(out, x + 1.0f, y, color);
        put(out, x + length, y, color);
        if (b.active)
        {
            const float h = d * 0.5f;
            put(out, x, y, color);
            put(out, x - d, y - h, color);
            put(out, x - d, y - h, color);
            put(out, x - h, y - d, color);
            put(out, x - h, y - d, color);
            put(out, x, y, color);
        }
    }
    // top right
    {
        const float x = b.x + b.size;
        const float y = b.y - b.size;
        put(out, x - length, y, color);
        put(out, x - 1.0f, y, color);
        put(out, x, y + 1.0f, color);
        put(out, x, y + length, color);
        if (b.active)
        {
            const float h = d * 0.5f;
            put(out, x, y, color);
            put(out, h + x, y - d, color);
            put(out, h + x, y - d, color);
            put(out, x + d, y - h, color);
            put(out, x + d, y - h, color);
            put(out, x, y, color);
        }
    }
    // bottom right
    {
        const float x = b.x + b.size;
        const float y = b.y + b.size;
        put(out, x, y - length, color);
        put(out, x, y - 1.0f, color);
        put(out, x - length, y, color);
        put(out, x - 1.0f, y, color);
        if (b.active)
        {
            const float h = d * 0.5f;
            put(out, x, y, color);
            put(out, x + d, h + y, color);
            put(out, x + d, h + y, color);
            put(out, h + x, y + d, color);
            put(out, h + x, y + d, color);
            put(out, x, y, color);
        }
    }
    // bottom left
    {
        const float x = b.x - b.size;
        const float y = b.y + b.size;
        put(out, x, y - length, color);
        put(out, x, y - 1.0f, color);
        put(out, x + 1.0f, y, color);
        put(out, x + length, y, color);
        if (b.active)
        {
            const float h = d * 0.5f;
            put(out, x, y, color);
            put(out, x - h, y + d, color);
            put(out, x - h, y + d, color);
            put(out, x - d, h + y, color);
            put(out, x - d, h + y, color);
            put(out, x, y, color);
        }
    }
    return static_cast<int>(out - start);
}

// the four filled corner triangles of the active bracket in the colour minus 0x80000000
int SpaceTargetBracketOverlay::writeTriangles(const Bracket &b, Vertex *out)
{
    Vertex *const start = out;
    const float d = getDecorationSize(b.size);
    const uint32_t color = b.color - cms_fillAlphaDelta;
    const float h = d * 0.5f;
    {
        const float x = b.x - b.size;
        const float y = b.y - b.size;
        put(out, x, y, color);
        put(out, x - d, y - h, color);
        put(out, x - h, y - d, color);
    }
    {
        const float x = b.x + b.size;
        const float y = b.y - b.size;
        put(out, x, y, color);
        put(out, h + x, y - d, color);
        put(out, x + d, y - h, color);
    }
    {
        const float x = b.x + b.size;
        const float y = b.y + b.size;
        put(out, x, y, color);
        put(out, x + d, h + y, color);
        put(out, h + x, y + d, color);
    }
    {
        const float x = b.x - b.size;
        const float y = b.y + b.size;
        put(out, x, y, color);
        put(out, x - h, y + d, color);
        put(out, x - d, h + y, color);
    }
    return static_cast<int>(out - start);
}

// fld (enlarged ? 5 : 0); the radius clamped to 10 .. 100; fadd; fstp
SpaceTargetBracketOverlay::Bracket SpaceTargetBracketOverlay::makeBracket(float screenX, float screenY, float screenRadius, uint32_t color, bool active, bool enlarged)
{
    const float add = enlarged ? 5.0f : 0.0f;
    float radius = screenRadius;
    if (!(radius >= 10.0f))
        radius = 10.0f;
    else if (radius > 100.0f)
        radius = 100.0f;
    Bracket b;
    b.x = screenX;
    b.y = screenY;
    b.size = radius + add;
    b.color = color;
    b.active = active;
    return b;
}

void SpaceTargetBracketOverlay::clipToRectangle(const Rectangle2d &rect, const Vector2d &center, float &x, float &y)
{
    X87::Rounder r;
    // x against x0 / x1: f = (edge - cx) / (x - cx); x = (x - cx) * f + cx; y = (y - cy) * f + cy
    if (x < rect.x0 || x > rect.x1)
    {
        const float edge = x < rect.x0 ? rect.x0 : rect.x1;
        const double dx = r(D(x) - center.x);                            // fsub [ecx] (kept in st(1))
        const double f = r(r(D(edge) - center.x) / dx);                  // fld edge; fsub cx; fdiv st(1)
        const float nx = F(r(r(dx * f) + center.x));                     // fxch; fmul st(1); fadd cx; fstp
        const float ny = F(r(r(r(D(y) - center.y) * f) + center.y));
        x = nx;
        y = ny;
    }
    // y against y0 / y1 (with the clipped x)
    if (y < rect.y0 || y > rect.y1)
    {
        const float edge = y < rect.y0 ? rect.y0 : rect.y1;
        const double f = r(r(D(edge) - center.y) / r(D(y) - center.y));  // fld edge; fsub cy; fld y; fsub cy; fdivp
        const float nx = F(r(r(r(D(x) - center.x) * f) + center.x));
        const float ny = F(r(r(r(D(y) - center.y) * f) + center.y));
        x = nx;
        y = ny;
    }
}

// the diamond as a triangle fan (top, right, bottom, left) in the colour minus 0x80000000
void SpaceTargetBracketOverlay::writeArrowFill(float x, float y, float size, uint32_t color, Vertex out[4])
{
    const float s = size * 0.75f;
    const uint32_t c = color - cms_fillAlphaDelta;
    Vertex *p = out;
    put(p, x, y - s, c);
    put(p, s + x, y, c);
    put(p, x, s + y, c);
    put(p, x - s, y, c);
}

// the outline of the diamond (four lines) in the blink colour
void SpaceTargetBracketOverlay::writeArrowOutline(float x, float y, float size, uint32_t color, Vertex out[8])
{
    const float s = size * 0.75f;
    const uint32_t c = getBlinkColor(color);
    const float top = y - s;
    const float right = s + x;
    const float bottom = s + y;
    const float left = x - s;
    Vertex *p = out;
    put(p, x, top, c);
    put(p, right, y, c);
    put(p, right, y, c);
    put(p, x, bottom, c);
    put(p, x, bottom, c);
    put(p, left, y, c);
    put(p, left, y, c);
    put(p, x, top, c);
}

uint32_t SpaceTargetBracketOverlay::selectColor(const ColorInputs &in)
{
    if (!in.hasPlayer)
        return cms_blue;
    if (in.isEnemy)
        return in.isMissionCritical ? cms_orange : cms_red;
    if (in.isMissionCritical)
        return cms_cyan;
    if (in.isGroupLeader)
        return cms_purple;
    if (in.isGroupMember)
        return cms_green;
    return cms_blue;
}

void SpaceTargetBracketOverlay::setBlinkState(float period, float timer, bool phase)
{
    s_blinkPeriod = period;
    s_blinkTimer = timer;
    s_blinkPhase = phase;
}

void SpaceTargetBracketOverlay::getBlinkState(float &period, float &timer, bool &phase)
{
    period = s_blinkPeriod;
    timer = s_blinkTimer;
    phase = s_blinkPhase;
}

const std::vector<SpaceTargetBracketOverlay::Bracket> &SpaceTargetBracketOverlay::getLastBrackets() { return s_brackets; }

namespace
{
    SpaceTargetBracketOverlay::Arrow s_lastArrow = { 0.0f, 0.0f, 0u, 0.0f, 0 };   // test support, not in the original
}

const SpaceTargetBracketOverlay::Arrow &SpaceTargetBracketOverlay::getLastArrow() { return s_lastArrow; }

void SpaceTargetBracketOverlay::clearLastArrow()
{
    const Arrow cleared = { 0.0f, 0.0f, 0u, 0.0f, 0 };
    s_lastArrow = cleared;
}

// ======================================================================================================================================================
// world parts
// ======================================================================================================================================================

// Game::getPlayerCreature; the object as TangibleObject (isEnemyFlagSet reads the pvp flags); the group through the player's
// m_group id (+0x7b8, CachedNetworkId::getObject): the leader or a member (findMember != 0)
uint32_t SpaceTargetBracketOverlay::computeColor(const Object &object)
{
    ColorInputs in = {};
    const CreatureObject *const player = Game::getPlayerCreature();
    in.hasPlayer = player != nullptr;
    if (player)
    {
        const NetworkId &id = object.getNetworkId();
        const ClientObject *const clientObject = object.asClientObject();
        const TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;
        in.isEnemy = tangible && tangible->isEnemyFlagSet();
        in.isMissionCritical = player->isGroupMissionCriticalObject(id);       // the player's set, the second id of each pair
        if (!in.isEnemy && !in.isMissionCritical)
        {
            if (const GroupObject *const group = dynamic_cast<const GroupObject *>(player->getGroup().getObject()))
            {
                in.isGroupLeader = group->getLeader() == id;
                bool isLeader = false;
                in.isGroupMember = !in.isGroupLeader && group->findMember(id, isLeader) != nullptr;
            }
        }
    }
    return selectColor(in);
}

// camera space (pattern), in front of the near plane, projected inside the screen (with testSides), the radius in screen
// space, then the record of makeBracket pushed onto the vector
void SpaceTargetBracketOverlay::addBracket(const Camera &camera, const Vector &position_w, float radius, uint32_t color, bool active, bool enlarged,
                                           std::vector<Bracket> &brackets)
{
    const Vector position_c = toCameraSpace(camera, position_w);
    if (!(position_c.z > camera.getNearPlane()))
        return;
    float screenX = 0.0f;
    float screenY = 0.0f;
    if (!camera.projectInCameraSpace(position_c, &screenX, &screenY, nullptr, true))
        return;
    float screenRadius = 0.0f;
    if (!camera.computeRadiusInScreenSpace(position_c, radius, screenRadius))
        return;
    brackets.push_back(makeBracket(screenX, screenY, screenRadius, color, active, enlarged));
}

void SpaceTargetBracketOverlay::addObjectBrackets(const Camera &camera, Object *object, std::vector<Bracket> &brackets)
{
    const ShipObject *const playerShip = ShipObject::getPlayerContainingShip();
    if (!object || !object->getAppearance())
        return;
    ShipObject *const ship = asShip(object);
    if (!ship || ship == playerShip)
        return;

    const AxialBox box = ship->getTangibleExtent();
    if (box.isEmpty())
        return;

    const CreatureObject *const player = Game::getPlayerCreature();
    const bool isLookAtTarget = player && player->getLookAtTarget() == ship->getNetworkId();         // on +0x598

    // the centre of the box in the world and a sixth of the summed box dimensions as the radius
    X87::Rounder r;
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const Vector sum(F(r(D(mx.x) + mn.x)), F(r(D(mn.y) + mx.y)), F(r(D(mn.z) + mx.z)));
    const float half = F(r(1.0 / 2.0));
    const Vector center_o(F(r(D(half) * sum.x)), F(r(D(half) * sum.y)), F(r(D(half) * sum.z)));
    Vector position_w = CameraMath::rotateTranslateL2P_53dda0(ship->getTransform_o2w(), center_o);
    const float radius = F(r(r(r(r(D(mx.z) - mn.z) + r(D(mx.y) - mn.y)) + r(D(mx.x) - mn.x)) * D(0.16666667f)));

    // a space station: the centre is its "bridge1" hardpoint
    if (ship->getGameObjectType() == cms_space_station)
    {
        Transform hardpoint;
        if (ship->getAppearance()->findHardpoint(ConstCharCrcString("bridge1"), hardpoint))          // vtable +0x38
        {
            const Vector h = hardpoint.getPosition_p();
            const float(&m)[3][4] = ship->getTransform_o2w().matrix;
            const double z = r(r(r(r(D(h.z) * m[2][2]) + r(D(h.y) * m[2][1])) + r(D(h.x) * m[2][0])) + m[2][3]);
            const double y = r(r(r(r(D(h.z) * m[1][2]) + r(D(h.y) * m[1][1])) + r(D(h.x) * m[1][0])) + m[1][3]);
            const double x = r(r(r(r(D(h.z) * m[0][2]) + r(D(h.y) * m[0][1])) + r(D(h.x) * m[0][0])) + m[0][3]);
            position_w = Vector(F(x), F(y), F(z));
        }
    }

    addBracket(camera, position_w, radius, computeColor(*ship), isLookAtTarget, false, brackets);
    if (ship->getNetworkId() == s_targetId)
        addBracket(camera, position_w, radius, cms_white, false, true, brackets);

    // the targeted component of the look-at target
    if (isLookAtTarget)
    {
        const int slot = player->getLookAtTargetFlags();                                              // the targeted chassis slot
        if (slot != cms_noTargetSlot)
        {
            Vector componentPosition_w(0.0f, 0.0f, 0.0f);
            if (ship->getShipObjectAttachments().getFirstComponentPosition_w(slot, componentPosition_w))
            {
                const float hitRange = ShipComponentAttachmentManager::getComponentHitRange(ship->getChassisType(), ship->getComponentCrc(slot), slot);
                addBracket(camera, componentPosition_w, hitRange, cms_yellow, false, false, brackets);
            }
        }
    }
}

// the look-at target only, or every object of the tangible list (World list 0)
void SpaceTargetBracketOverlay::collectBrackets(const Camera &camera, std::vector<Bracket> &brackets)
{
    if (!s_showTargetStatusForAllShips)
    {
        const CreatureObject *const player = Game::getPlayerCreature();
        if (player)
            addObjectBrackets(camera, player->getLookAtTarget().getObject(), brackets);
        return;
    }
    const int count = World::getNumberOfObjects(0);
    for (int i = 0; i < count; ++i)
        addObjectBrackets(camera, World::getObject(0, i), brackets);
}

void SpaceTargetBracketOverlay::drawOffScreenArrow(const Rectangle2d &rectangle, const Vector2d &center, float x, float y, uint32_t color, float size)
{
    clipToRectangle(rectangle, center, x, y);
    s_lastArrow.x = x;                                                                               // test support
    s_lastArrow.y = y;
    s_lastArrow.color = color;
    s_lastArrow.size = size;
    ++s_lastArrow.count;
    Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorAStaticShader(), 0);
    if (!s_vertexBuffer)
        return;

    Vertex fill[4];
    writeArrowFill(x, y, size, color, fill);
    s_vertexBuffer->lock(4);
    {
        VertexBufferWriteIterator v = s_vertexBuffer->begin();
        copyVertices(fill, 4, v);
    }
    s_vertexBuffer->unlock();
    Graphics::setVertexBuffer(*s_vertexBuffer);
    Graphics::drawTriangleFan();

    Vertex outline[8];
    writeArrowOutline(x, y, size, color, outline);
    s_vertexBuffer->lock(8);
    {
        VertexBufferWriteIterator v = s_vertexBuffer->begin();
        copyVertices(outline, 8, v);
    }
    s_vertexBuffer->unlock();
    Graphics::setVertexBuffer(*s_vertexBuffer);
    Graphics::drawLineList();
}

void SpaceTargetBracketOverlay::draw() const
{
    if (s_disabled)
        return;
    const GroundScene *const scene = dynamic_cast<const GroundScene *>(Game::getScene());           // __RTDynamicCast
    if (!scene)
        return;
    const int cameraIndex = scene->getCurrentCameraIndex();
    if (cameraIndex != 0 && cameraIndex != 1)
        return;
    const Camera *const camera = dynamic_cast<const Camera *>(scene->getCurrentCamera());
    if (!camera)
        return;
    if (!Game::getPlayer() || !ShipObject::getPlayerContainingShip())
        return;

    s_brackets.clear();
    collectBrackets(*camera, s_brackets);

    if (!s_brackets.empty())
    {
        const size_t count = s_brackets.size();
        int lineVertices = 0;
        size_t active = count;
        for (size_t i = 0; i < count; ++i)
        {
            lineVertices += getNumberOfLineVertices(s_brackets[i]);
            if (s_brackets[i].active)
                active = i;
        }
        Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorAStaticShader(), 0);
        if (s_vertexBuffer)
        {
            if (active != count)
            {
                Vertex triangles[12];
                const int n = writeTriangles(s_brackets[active], triangles);
                s_vertexBuffer->lock(getNumberOfTriangleVertices());
                {
                    VertexBufferWriteIterator v = s_vertexBuffer->begin();
                    copyVertices(triangles, n, v);
                }
                s_vertexBuffer->unlock();
                Graphics::setVertexBuffer(*s_vertexBuffer);
                Graphics::drawTriangleList();
            }
            std::vector<Vertex> lines(static_cast<size_t>(lineVertices));
            Vertex *out = lines.data();
            for (size_t i = 0; i < count; ++i)
                out += writeLines(s_brackets[i], out);
            s_vertexBuffer->lock(lineVertices);
            {
                VertexBufferWriteIterator v = s_vertexBuffer->begin();
                copyVertices(lines.data(), lineVertices, v);
            }
            s_vertexBuffer->unlock();
            Graphics::setVertexBuffer(*s_vertexBuffer);
            Graphics::drawLineList();
        }
    }

    // the arrow towards a look-at target that is not on screen
    const CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;
    Object *const targetObject = player->getLookAtTarget().getObject();
    if (!targetObject || !targetObject->getAppearance())
        return;
    ShipObject *const target = asShip(targetObject);
    if (!target)
        return;
    const Vector position_w = target->getTransform_o2w().getPosition_p();
    Vector v = CameraMath::rotateTranslateP2L_429520(camera->getTransform_o2w(), position_w);
    float screenX = 0.0f;
    float screenY = 0.0f;
    if (camera->projectInCameraSpace(v, &screenX, &screenY, nullptr, true))
        return;
    v.normalize();
    v.z = -v.y;
    const float angle = CameraMath::x87Atan2(v.x, v.z);                                              // fld x; fld -y; fpatan
    Transform2d transform;
    transform.yaw_l(angle);
    const int width = Graphics::getCurrentRenderTargetWidth();
    const int height = Graphics::getCurrentRenderTargetHeight();
    const Rectangle2d rectangle(20.0f, 20.0f, F(static_cast<double>(width) - 20.0), F(static_cast<double>(height) - 20.0));
    const Vector2d center = rectangle.getCenter();
    const Vector2d direction = transform.rotate_l2p(Vector2d(0.0f, static_cast<float>(width)));
    const float x = center.x + direction.x;
    const float y = center.y + direction.y;
    drawOffScreenArrow(rectangle, center, x, y, computeColor(*target), 20.0f);
}
