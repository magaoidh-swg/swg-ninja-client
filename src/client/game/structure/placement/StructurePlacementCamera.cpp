// StructurePlacementCamera.cpp -- see StructurePlacementCamera.h.
#include "StructurePlacementCamera.h"

#include "Appearance.h"
#include "CellProperty.h"
#include "ClientProceduralTerrainAppearance.h"
#include "CollisionInfo.h"
#include "Colors.h"
#include "DebugFlags.h"
#include "Light.h"
#include "LotManager.h"
#include "MessageQueue.h"
#include "Object.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "ShadowManager.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "World.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cstddef>

const float StructurePlacementCamera::c_glassWallRadius = 32.0f;       // 0x42000000
const float StructurePlacementCamera::c_zoom = 50.0f;                  // 0x42480000

namespace
{
    // DebugFlags "ClientGame/renderLotManager" starts true, "ClientGame/alwaysAllowStructurePlacement" false
    bool s_renderLotManager = true;
    bool s_alwaysAllowStructurePlacement = false;

    const float kPitchOffset = 0.09817477f;        // SharedMath::PI / 32, the literal

    // one lot of the footprint -- the terrain lot gets the allowed / disallowed shader when the footprint cell is hard or a structure, and the border of the cell
    // is drawn in white along the sides the footprint says are its edge
    void drawLot(bool canPlace, int x, int z, float chunkWidthInMeters, const StructureFootprint &footprint, int sx, int sz, RotationType rotation,
                 const Shader *allowedFootprintShader, const Shader *disallowedFootprintShader)
    {
        TerrainObject *const terrainObject = TerrainObject::getInstance();
        if (!terrainObject)
            return;

        // fild / fmul / fadd 0.05f in the x87 registers, one rounding to float at the store (double keeps the product exact and rounds the sum once)
        const double chunk = static_cast<double>(chunkWidthInMeters);
        const float x0 = static_cast<float>(static_cast<double>(x) * chunk + static_cast<double>(0.05f));
        const float x1 = static_cast<float>(static_cast<double>(x + 1) * chunk + static_cast<double>(0.05f));
        const float z0 = static_cast<float>(static_cast<double>(z) * chunk + static_cast<double>(0.05f));
        const float z1 = static_cast<float>(static_cast<double>(z + 1) * chunk + static_cast<double>(0.05f));

        Vector corners[4];
        corners[0] = Vector(x0, 0.0f, z0);
        terrainObject->getHeight(corners[0], corners[0].y);
        corners[1] = Vector(x0, 0.0f, z1);
        terrainObject->getHeight(corners[1], corners[1].y);
        corners[2] = Vector(x1, 0.0f, z1);
        terrainObject->getHeight(corners[2], corners[2].y);
        corners[3] = Vector(x1, 0.0f, z0);
        terrainObject->getHeight(corners[3], corners[3].y);

        const LotType lotType = footprint.getLotType(sx, sz);
        if (lotType == LT_hard || lotType == LT_structure)
        {
            const Shader *const shader = canPlace ? allowedFootprintShader : disallowedFootprintShader;
            if (shader)
            {
                ClientProceduralTerrainAppearance *const cpta = dynamic_cast<ClientProceduralTerrainAppearance *>(terrainObject->getAppearance());
                if (cpta)
                    cpta->setChunkExtraShader(x, z, shader);
            }
        }

        bool top = false;
        bool bottom = false;
        bool left = false;
        bool right = false;
        footprint.getBorder(sx, sz, top, bottom, left, right);

        Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorStaticShader(), 0);

        const VectorArgb &white = VectorArgb::solidWhite;
        switch (rotation)
        {
        case RT_0:
            if (top) Graphics::drawLine(corners[1], corners[2], white);
            if (bottom) Graphics::drawLine(corners[0], corners[3], white);
            if (left) Graphics::drawLine(corners[1], corners[0], white);
            if (right) Graphics::drawLine(corners[2], corners[3], white);
            break;
        case RT_90:
            if (top) Graphics::drawLine(corners[2], corners[3], white);
            if (bottom) Graphics::drawLine(corners[1], corners[0], white);
            if (left) Graphics::drawLine(corners[2], corners[1], white);
            if (right) Graphics::drawLine(corners[3], corners[0], white);
            break;
        case RT_180:
            if (top) Graphics::drawLine(corners[3], corners[0], white);
            if (bottom) Graphics::drawLine(corners[2], corners[1], white);
            if (left) Graphics::drawLine(corners[3], corners[2], white);
            if (right) Graphics::drawLine(corners[0], corners[1], white);
            break;
        case RT_270:
            if (top) Graphics::drawLine(corners[0], corners[1], white);
            if (bottom) Graphics::drawLine(corners[3], corners[2], white);
            if (left) Graphics::drawLine(corners[0], corners[3], white);
            if (right) Graphics::drawLine(corners[1], corners[2], white);
            break;
        }
    }
}

bool &StructurePlacementCamera::renderLotManagerFlag() { return s_renderLotManager; }
bool &StructurePlacementCamera::alwaysAllowStructurePlacementFlag() { return s_alwaysAllowStructurePlacement; }

StructurePlacementCamera::StructurePlacementCamera()
: GameCamera(),
  m_queue(nullptr),
  m_target(),
  m_pivot(0.0f, 0.0f, 0.0f),
  m_zoom(0.0f),
  m_mouseX(Graphics::getCurrentRenderTargetWidth() >> 1),
  m_mouseY(Graphics::getCurrentRenderTargetHeight() >> 1),
  m_structureFootprint(nullptr),
  m_structureObject(nullptr),
  m_createLocation(0.0f, 0.0f, 0.0f),
  m_rotationType(RT_0),
  m_lodThreshold(0.0f),
  m_highLodThreshold(0.0f),
  m_fov(SharedMath::PI_OVER_2),
  m_light(new Light(Light::T_ambient, VectorArgb::solidWhite)),
  m_lotOccupiedShader(ShaderTemplateList::fetchShader("shader/placement_yellow.sht")),
  m_allowedFootprintShader(ShaderTemplateList::fetchShader("shader/placement_green.sht")),
  m_disallowedFootprintShader(ShaderTemplateList::fetchShader("shader/placement_red.sht"))
{
    for (int i = 0; i < K_COUNT; ++i)
        m_keys[i] = false;

    DebugFlags::registerFlag(s_renderLotManager, "ClientGame", "renderLotManager");
    DebugFlags::registerFlag(s_alwaysAllowStructurePlacement, "ClientGame", "alwaysAllowStructurePlacement");
}

StructurePlacementCamera::~StructurePlacementCamera()
{
    m_queue = nullptr;
    m_target = static_cast<const Object *>(nullptr);
    m_structureFootprint = nullptr;
    m_structureObject = nullptr;

    delete m_light;                                                                // (*vtable)(1)
    m_light = nullptr;

    m_lotOccupiedShader->release();
    m_allowedFootprintShader->release();
    m_disallowedFootprintShader->release();

    DebugFlags::unregisterFlag(s_renderLotManager);
    DebugFlags::unregisterFlag(s_alwaysAllowStructurePlacement);
}

// activating remembers the terrain level of detail thresholds and the field of view and sets the placement values (1.0 / 12.0 / 90 degrees), deactivating
// clears the lot shaders of the terrain and restores them
void StructurePlacementCamera::setActive(bool active)
{
    const bool wasActive = isActive();
    if (!active)
    {
        if (wasActive)
        {
            TerrainObject *const terrainObject = TerrainObject::getInstance();
            if (terrainObject)
            {
                ClientProceduralTerrainAppearance *const cpta = dynamic_cast<ClientProceduralTerrainAppearance *>(terrainObject->getAppearance());
                if (cpta)
                    cpta->clearAllChunkExtraShaders();
                if (m_lodThreshold > 0.0f)
                    TerrainObject::setLevelOfDetailThreshold(m_lodThreshold);
                if (m_highLodThreshold > 0.0f)
                    TerrainObject::setHighLevelOfDetailThreshold(m_highLodThreshold);
            }
            setHorizontalFieldOfView(m_fov);
            Graphics::setFillMode(GFM_solid);
        }
    }
    else if (!wasActive)
    {
        m_pivot = m_target.getPointer()->getTransform_o2w().getPosition_p();      // the target's world position (+0xc, +0x1c, +0x2c of its o2w transform)

        TerrainObject *const terrainObject = TerrainObject::getInstance();
        if (terrainObject)
        {
            m_lodThreshold = TerrainObject::getLevelOfDetailThreshold();
            TerrainObject::setLevelOfDetailThreshold(1.0f);
            m_highLodThreshold = TerrainObject::getHighLevelOfDetailThreshold();
            TerrainObject::setHighLevelOfDetailThreshold(12.0f);
        }

        m_rotationType = RT_0;
        m_fov = getHorizontalFieldOfView();                                        // [this + 0x100]
        setHorizontalFieldOfView(SharedMath::PI_OVER_2);
    }

    GameCamera::setActive(active);
}

float StructurePlacementCamera::alter(float elapsedTime)
{
    if (!isActive())
        return 0.0f;
    if (!m_target.getPointer())
        return 0.0f;

    for (int i = 0; i < K_COUNT; ++i)
        m_keys[i] = false;

    if (m_queue)
    {
        const int count = m_queue->getNumberOfMessages();
        for (int i = 0; i < count; ++i)
        {
            int message = 0;
            float value = 0.0f;
            m_queue->getMessage(i, &message, &value, static_cast<uint32_t *>(nullptr));
            switch (message)
            {
            case MSG_left: m_keys[K_left] = true; break;
            case MSG_right: m_keys[K_right] = true; break;
            case MSG_down: m_keys[K_down] = true; break;
            case MSG_up: m_keys[K_up] = true; break;
            default: break;
            }
        }
    }

    m_zoom = c_zoom;

    const Vector x(Vector::unitX.x + Vector::unitX.x, Vector::unitX.y + Vector::unitX.y, Vector::unitX.z + Vector::unitX.z);
    const Vector z(Vector::unitZ.x + Vector::unitZ.x, Vector::unitZ.y + Vector::unitZ.y, Vector::unitZ.z + Vector::unitZ.z);
    const Vector target = m_target.getPointer()->getTransform_o2w().getPosition_p();
    const double wall = static_cast<double>(c_glassWallRadius);

    // the comparisons use the sums in x87 registers (no rounding to float before the compare)
    if (static_cast<double>(z.z) + static_cast<double>(m_pivot.z) < static_cast<double>(target.z) + wall && (m_keys[K_up] || m_mouseY < 1))
    {
        m_pivot.x = z.x + m_pivot.x;
        m_pivot.y = z.y + m_pivot.y;
        m_pivot.z = z.z + m_pivot.z;
    }
    if (static_cast<double>(target.z) - wall < static_cast<double>(m_pivot.z) - static_cast<double>(z.z)
        && (m_keys[K_down] || Graphics::getCurrentRenderTargetHeight() - 3 < m_mouseY))
    {
        m_pivot.x = m_pivot.x - z.x;
        m_pivot.y = m_pivot.y - z.y;
        m_pivot.z = m_pivot.z - z.z;
    }
    if (static_cast<double>(target.x) - wall < static_cast<double>(m_pivot.x) - static_cast<double>(x.x) && (m_keys[K_left] || m_mouseX < 1))
    {
        m_pivot.x = m_pivot.x - x.x;
        m_pivot.y = m_pivot.y - x.y;
        m_pivot.z = m_pivot.z - x.z;
    }
    if (static_cast<double>(x.x) + static_cast<double>(m_pivot.x) < static_cast<double>(target.x) + wall
        && (m_keys[K_right] || Graphics::getCurrentRenderTargetWidth() - 3 < m_mouseX))
    {
        m_pivot.x = x.x + m_pivot.x;
        m_pivot.y = x.y + m_pivot.y;
        m_pivot.z = x.z + m_pivot.z;
    }

    const TerrainObject *const terrain = TerrainObject::getConstInstance();
    if (terrain)
        terrain->getHeight(m_pivot, m_pivot.y);

    Transform t;
    t.setPosition_p(m_pivot);
    t.pitch_l(SharedMath::PI_OVER_2 - kPitchOffset);
    t.move_l(Vector(0.0f, 0.0f, -m_zoom));
    setTransform_o2p(t);                                                        // the 12 floats into +0x50 and vtable +0x58

    return GameCamera::alter(elapsedTime);
}

void StructurePlacementCamera::setMessageQueue(const MessageQueue *queue)
{
    m_queue = queue;
}

// the watcher assignment
void StructurePlacementCamera::setTarget(const Object *target)
{
    m_target = target;
}

void StructurePlacementCamera::setMouseCoordinates(int x, int y)
{
    m_mouseX = x;
    m_mouseY = y;
}

void StructurePlacementCamera::setStructureFootprint(const StructureFootprint *footprint)
{
    m_structureFootprint = footprint;
}

void StructurePlacementCamera::setStructureObject(Object *structureObject)
{
    m_structureObject = structureObject;
}

void StructurePlacementCamera::setRotation(RotationType rotationType)
{
    m_rotationType = rotationType;

    float rotation = 0.0f;
    switch (rotationType)
    {
    case RT_90: rotation = SharedMath::PI_OVER_2; break;
    case RT_180: rotation = SharedMath::PI; break;
    case RT_270: rotation = -SharedMath::PI_OVER_2; break;
    default: break;
    }

    if (m_structureObject)
    {
        m_structureObject->resetRotate_o2p();                                   // the identity rotation, counter 0, vtable +0x54
        if (rotation != 0.0f)
            m_structureObject->yaw_o(rotation);                                 // the re-orthonormalisation every 255 yaws
    }
}

const Vector &StructurePlacementCamera::getCreateLocation() const
{
    return m_createLocation;
}

void StructurePlacementCamera::drawScene() const
{
    GameCamera::drawScene();

    if (!m_structureObject || !m_structureFootprint)
        return;

    // the wire frame of the structure
    {
        const GlFillMode fillMode = Graphics::getFillMode();
        Graphics::setFillMode(GFM_wire);
        const bool shadowsEnabled = ShadowManager::getEnabled();
        ShadowManager::setEnabled(false);
        ShaderPrimitiveSorter::pushCell(*CellProperty::getWorldCellProperty());
        ShaderPrimitiveSorter::enableLight(*m_light);
        Appearance *const appearance = m_structureObject->getAppearance();
        if (appearance)
        {
            appearance->setTransform_w(m_structureObject->getTransform_o2w());
            appearance->objectListCameraRender();                               // vtable +0x60
        }
        ShaderPrimitiveSorter::disableLight(*m_light);
        ShaderPrimitiveSorter::popCell();
        Graphics::setFillMode(fillMode);
        ShadowManager::setEnabled(shadowsEnabled);
    }

    TerrainObject *const terrainObject = TerrainObject::getInstance();
    if (!terrainObject)
        return;
    const float chunkWidthInMeters = terrainObject->getChunkWidthInMeters();

    // the ray under the mouse
    const Vector start_w = getPosition_w();
    const Vector direction = reverseProjectInViewportSpace(m_mouseX - getViewportX0(), m_mouseY - getViewportY0());
    // end = start + (o2w(direction) - start) * 10000: the transform, the difference and the product stay in the x87 registers and are rounded to float once (the
    // float locals), then the sum with the start is rounded again
    const Transform::matrix_t &m = getTransform_o2w().matrix;
    const auto rayEnd = [&direction, &m](int row, float start) -> float
    {
        const double p = static_cast<double>(direction.x) * m[row][0] + static_cast<double>(direction.y) * m[row][1] + static_cast<double>(direction.z) * m[row][2]
                         + static_cast<double>(m[row][3]);
        const float delta = static_cast<float>((p - static_cast<double>(start)) * 10000.0);
        return static_cast<float>(static_cast<double>(start) + static_cast<double>(delta));
    };
    const Vector end_w(rayEnd(0, start_w.x), rayEnd(1, start_w.y), rayEnd(2, start_w.z));

    CollisionInfo result;
    if (!terrainObject->collide(start_w, end_w, &result))
        return;

    const int x = terrainObject->calculateChunkX(result.m_point);
    const int z = terrainObject->calculateChunkZ(result.m_point);

    LotManager *const lotManager = World::getLotManager();
    float height_w = 0.0f;
    bool canPlace = s_alwaysAllowStructurePlacement;
    if (!canPlace && lotManager)
        canPlace = lotManager->canPlace(m_structureFootprint, x, z, m_rotationType, height_w, false);

    if (s_renderLotManager && lotManager)
    {
        ClientProceduralTerrainAppearance *const cpta = dynamic_cast<ClientProceduralTerrainAppearance *>(terrainObject->getAppearance());
        if (cpta)
        {
            for (int j = z - 15; j < z + 15; ++j)
                for (int i = x - 15; i < x + 15; ++i)
                    if (lotManager->getLotType(i, j) == LT_illegal || terrainObject->getWater(i, j))
                        cpta->setChunkExtraShader(i, j, m_lotOccupiedShader);
        }
    }

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);

    const StructureFootprint &footprint = *m_structureFootprint;
    forEachFootprintLot(footprint, x, z, m_rotationType, [&](int lotX, int lotZ, int footprintX, int footprintZ)
    {
        drawLot(canPlace, lotX, lotZ, chunkWidthInMeters, footprint, footprintX, footprintZ, m_rotationType, m_allowedFootprintShader, m_disallowedFootprintShader);
    });

    // the creation location: just inside the lot under the mouse (0.51 / 0.49 and not 0.5 because 0.5 misses collisions)
    // fmul 0.51f / fild / fmul / faddp in the x87 registers, one rounding at the store
    const double chunk = static_cast<double>(chunkWidthInMeters);
    m_createLocation.x = static_cast<float>(chunk * static_cast<double>(0.51f) + static_cast<double>(x) * chunk);
    m_createLocation.y = 0.0f;
    m_createLocation.z = static_cast<float>(chunk * static_cast<double>(0.49f) + static_cast<double>(z) * chunk);
    terrainObject->getHeight(m_createLocation, m_createLocation.y);
    if (canPlace)
        m_createLocation.y = height_w;

    m_structureObject->setPosition_w(m_createLocation);                                                                 // the parent / world conversion
}
