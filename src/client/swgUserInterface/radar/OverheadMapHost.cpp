// OverheadMapHost.cpp -- see OverheadMapHost.h (OverheadMap).
#include "OverheadMapHost.h"

#include "Appearance.h"
#include "CameraMath.h"
#include "CellObject.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CreatureObject.h"
#include "CuiGameColorManager.h"
#include "CuiSoundManager.h"
#include "CuiTextManager.h"
#include "Fatal.h"
#include "Game.h"
#include "GroundScene.h"
#include "IndexedTriangleList.h"
#include "ObjectListCamera.h"
#include "PlanetMapManagerClient.h"
#include "PortalProperty.h"
#include "PortalPropertyTemplate.h"
#include "ShaderTemplateList.h"
#include "StringId.h"
#include "SwgCuiGroundRadarColors.h"
#include "Transform.h"
#include "UITypes.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "World.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/VertexBufferFormat.h"
#include "clientGraphics/VertexBufferIterator.h"

#include <cmath>
#include <set>
#include <string>

namespace
{
    // What is not drawn is logged once (never a made up success).
    void unimplemented(const char *what)
    {
        static std::set<std::string> s_logged;
        if (s_logged.insert(what).second)
            FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
    }

    const float cms_pitch = static_cast<float>(3.14159265358979323846) * 0.5f;   // float(pi) * 0.5f (fld pi, fmul 0.5f, fstp)
    const float cms_minimumRadarZoom = 25.0f;
    const float cms_radarZoomRange = 725.0f;                                     // 750 - 25
    const float cms_creatureHaloScale = 1.1f;
    const int cms_listTangible = 0;                                              // WOL_Tangible
    const int cms_listTangibleNotTargetable = 1;                                 // WOL_TangibleNotTargetable

    // the drawing needs the vertices without height; the original writes y = 0 into every vertex
    void setupTransform(const Transform &transform, const Vector &scale)
    {
        Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorAStaticShader());
        Transform t(transform);
        if (!Game::isSpace())
        {
            const Vector position = transform.getPosition_p();
            t.setPosition_p(Vector(position.x, 0.0f, position.z));
        }
        Graphics::setObjectToWorldTransformAndScale(t, scale);
    }

    void fillVertexBuffer(const std::vector<Vector> &vertices, const VectorArgb &color)
    {
        VertexBufferFormat format;
        format.setPosition();
        format.setColor0();
        DynamicVertexBuffer vertexBuffer(format);
        vertexBuffer.lock(static_cast<int>(vertices.size()));
        VertexBufferWriteIterator v = vertexBuffer.begin();
        const PackedArgb packed(color);
        for (size_t i = 0; i < vertices.size(); ++i, ++v)
        {
            v.setPosition(Vector(vertices[i].x, 0.0f, vertices[i].z));
            v.setColor0(packed);
        }
        vertexBuffer.unlock();
        Graphics::setVertexBuffer(vertexBuffer);
    }

    // the objects of one list that have a radar shape
    void renderObjectList(const Camera &camera, int listIndex, const VectorArgb &color)
    {
        for (int i = 0; i < World::getNumberOfObjects(listIndex); ++i)
        {
            const Object *const object = World::getObject(listIndex, i);
            if (!object)
                continue;
            const Appearance *const appearance = object->getAppearance();                   // +0x28
            if (!appearance)
                continue;
            const IndexedTriangleList *const shape = appearance->getRadarShape();           // vtable +0x70
            if (!shape)
                continue;

            const Sphere *const sphere = appearance->getSphere();                           // vtable +8
            if (sphere && camera.testVisibility_w(object->rotateTranslate_o2w(*sphere)))
                OverheadMapHost::renderIndexedTriangleList(object->getTransform_o2w(), object->getScale(), *shape, color);

            //-- a building: its outline
            const Property *const property = object->getPortalProperty();
            if (property)
            {
                const PortalProperty *const portal = static_cast<const PortalProperty *>(property);
                const std::vector<Vector> *const outline = portal->getPortalPropertyTemplate().getRadarPortalGeometry();
                if (outline)
                    OverheadMapHost::renderLineList(portal->getOwner().getTransform_o2w(), *outline, OverheadMapHost::colorBuildingOutline);
            }
        }
    }

    // a creature (and what it rides or what rides it) as a coloured arrow
    void renderCreature(const OverheadMap &map, const CreatureObject *creature, const Vector &scale)
    {
        const IndexedTriangleList *const marker = map.getCreatureIndexedTriangleList();
        if (!marker)
            return;
        do
        {
            const Transform &transform = creature->getTransform_o2w();
            const CreatureObject *const next = creature->getRider();
            if (creature == Game::getPlayer())
            {
                const Vector doubled(scale.x + scale.x, scale.y + scale.y, scale.z + scale.z);
                OverheadMapHost::renderIndexedTriangleList(transform, doubled, *marker, OverheadMapHost::colorPlayerBorder);
                const Vector halo(scale.x * cms_creatureHaloScale, scale.y * cms_creatureHaloScale, scale.z * cms_creatureHaloScale);
                OverheadMapHost::renderIndexedTriangleList(transform, halo, *marker, OverheadMapHost::colorPlayer);
                creature = next;
            }
            else
            {
                // the colour of the creature for the player; alpha 0xc0: (((r | 0xffffc000) << 8 | g) << 8) | b
                const UIColor &uiColor = CuiGameColorManager::getColorForType(SwgCuiGroundRadarColors::findTypeForObject(*creature, true));
                const VectorArgb color(PackedArgb(0xc0, uiColor.r, uiColor.g, uiColor.b));
                if (!next)
                {
                    OverheadMapHost::renderIndexedTriangleList(transform, scale, *marker, color);
                    return;
                }
                const Vector doubled(scale.x + scale.x, scale.y + scale.y, scale.z + scale.z);
                OverheadMapHost::renderIndexedTriangleList(transform, doubled, *marker, color);
                creature = next;
            }
        } while (creature);
    }

    class Impl : public OverheadMap::Host
    {
    public:
        void *createRadarCamera() override { return new ObjectListCamera(1); }
        void destroyRadarCamera(void *camera) override { delete static_cast<ObjectListCamera *>(camera); }
        void requestEntries() override { PlanetMapManagerClient::requestEntries(); }
        void playZoomSound(OverheadMap::ZoomSound sound) override
        {
            if (sound == OverheadMap::ZS_zoomIn)
                CuiSoundManager::play("item_zoom_in_st");
            else if (sound == OverheadMap::ZS_zoomOut)
                CuiSoundManager::play("item_zoom_out_st");
        }

        void refreshLocationList(OverheadMap &map) override
        {
            OverheadMap::LocationList &locations = map.getLocationList();
            for (size_t i = 0; i < locations.size(); ++i)
                delete locations[i];
            locations.clear();

            static PlanetMapManagerClient::CategoryVector categories;
            categories.clear();
            PlanetMapManagerClient::getCategories(categories);

            static const Unicode::String separator = Unicode::narrowToWide(" - ");
            for (size_t i = 0; i < categories.size(); ++i)
            {
                const PlanetMapManagerClient::MapLocationVector &mapLocations = PlanetMapManagerClient::getMapLocations(categories[i]);
                for (size_t j = 0; j < mapLocations.size(); ++j)
                {
                    const PlanetMapManagerClient::MapLocation &location = mapLocations[j];
                    const Vector position(location.m_location.x, 0.0f, location.m_location.y);
                    const Unicode::String decoded = StringId::decodeString(location.m_locationName);
                    Unicode::String name = PlanetMapManagerClient::findCategoryString(location.m_category);
                    name += separator;
                    name += decoded;
                    locations.push_back(new OverheadMap::Location(position, name));
                }
            }
        }

        void render(OverheadMap &map) override
        {
            if (!map.getRenderMap())
                return;
            ObjectListCamera *const radarCamera = static_cast<ObjectListCamera *>(map.getRadarCamera());
            if (!radarCamera)
            {
                unimplemented("OverheadMap::render: the map has no radar camera");
                return;
            }
            Object *const player = Game::getPlayer();
            GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
            if (!player || !scene)
                return;
            const Object *const chaseCamera = scene->getCamera(2);                              // the camera index 2, the chase camera

            //-- every 16 metres the planet map locations are read again
            const Transform &playerTransform = player->getTransform_o2w();
            const Vector playerPosition(playerTransform.matrix[0][3], 0.0f, playerTransform.matrix[2][3]);
            {
                const Vector &last = map.getLastPlayerPosition_w();
                const float dx = playerPosition.x - last.x;
                const float dz = playerPosition.z - last.z;
                const float xx = dx * dx;
                const float yy = (-last.y) * (-last.y);
                const float zz = dz * dz;
                const float distanceSquared = (xx + yy) + zz;
                if (256.0f < distanceSquared)
                {
                    map.setLastPlayerPosition_w(playerPosition);
                    refreshLocationList(map);
                }
            }

            //-- the camera: above the player looking down, the heading of the chase camera when the debug flag allows it
            radarCamera->resetRotate_o2p();                                                     // rotations = 0, rotationChanged
            if (!Game::isSpace())
            {
                if (OverheadMap::getAllowRotate() && chaseCamera)
                {
                    const Vector k = chaseCamera->getTransform_o2w().getLocalFrameK_p();
                    radarCamera->yaw_o(CameraMath::x87Atan2(k.x, k.z));                         // fpatan
                }
                radarCamera->setPosition_p(playerPosition);                                     // the three stores + positionChanged (slot 20)
            }
            else if (!player->isInWorldCell())
            {
                //-- space: inside the cell of a ship (a ship with an interior) the camera takes the ship's transform and stands over the player; a pilot in the world
                //   cell (a fighter's seat) leaves the camera where the reset put it.  The heading is the chase camera's, turned into the ship's frame.
                const CellProperty *const cell = player->getParentCell();
                const PortalProperty *const portal = cell ? cell->getPortalProperty() : nullptr; // +0x20
                if (portal)
                {
                    const Object &ship = portal->getOwner();                                    // +4
                    radarCamera->setTransform_o2w(ship.getTransform_o2w());
                    if (OverheadMap::getAllowRotate() && chaseCamera)
                    {
                        const Vector k = chaseCamera->getTransform_o2w().getLocalFrameK_p();
                        const Vector inShip = CameraMath::rotateP2L_571cb0(ship.getTransform_o2w(), k);
                        const float yaw = CameraMath::x87Atan2(inShip.x, inShip.z);             // fpatan
                        if (yaw != 0.0f)
                            radarCamera->yaw_o(yaw);                                            // the rotation count, slot 0x54
                    }
                    // the player's world position (the y kept), moved into the space of the camera's parent when it has one, becomes the camera's position
                    const Vector position_w = playerTransform.getPosition_p();
                    const Object *const parent = radarCamera->getAttachedTo();
                    radarCamera->setPosition_p(parent ? parent->getTransform_o2w().rotateTranslate_p2l(position_w) : position_w);
                }
            }
            radarCamera->pitch_o(cms_pitch);
            {
                const float zoom = map.getRadarZoom();
                const Vector back(zoom * Vector::negativeUnitZ.x, zoom * Vector::negativeUnitZ.y, zoom * Vector::negativeUnitZ.z);
                radarCamera->move_p(CameraMath::rotateL2P_4361f0(radarCamera->getTransform_o2p(), back));
            }
            radarCamera->applyState();

            if (!player->isInWorldCell())
            {
                //-- inside: the floors and the free edges of every cell of the building
                OverheadMap::CellPropertyList &cells = map.getRadarCellListForUpdate();
                cells.clear();
                const CellProperty *const cell = player->getParentCell();
                if (cell)
                {
                    cells.push_back(cell);
                    const PortalProperty *const portal = cell->getPortalProperty();             // +0x20
                    if (portal)
                    {
                        for (int i = 1; i < portal->getNumberOfCells(); ++i)
                            if (const CellProperty *const other = portal->getCell(i))
                                cells.push_back(other);
                    }
                    for (size_t i = 0; i < cells.size(); ++i)
                    {
                        const CellProperty *const current = cells[i];
                        if (!current)
                            continue;
                        const Object &owner = current->getOwner();
                        const CellObject *const cellObject = dynamic_cast<const CellObject *>(&owner);
                        if (!cellObject)
                            continue;
                        if (const IndexedTriangleList *const floor = cellObject->getFloorTriangles())
                            OverheadMapHost::renderIndexedTriangleList(owner.getTransform_o2w(), owner.getScale(), *floor, OverheadMapHost::colorCellFloor);
                        if (const std::vector<Vector> *const edges = cellObject->getFloorFreeEdges())
                            OverheadMapHost::renderLineList(owner.getTransform_o2w(), *edges, OverheadMapHost::colorCellEdges);
                    }
                    if (portal)
                    {
                        if (const std::vector<Vector> *const outline = portal->getPortalPropertyTemplate().getRadarPortalGeometry())
                            OverheadMapHost::renderLineList(portal->getOwner().getTransform_o2w(), *outline, OverheadMapHost::colorBuildingOutline);
                    }
                }
            }
            else
            {
                //-- outside: the radar shapes of the objects, the client path and the planet map locations
                renderObjectList(*radarCamera, cms_listTangible, OverheadMapHost::colorTangibleObjects);
                renderObjectList(*radarCamera, cms_listTangibleNotTargetable, OverheadMapHost::colorOtherObjects);
                if (!map.getClientPathList().empty())
                    OverheadMapHost::renderLineStrip(Transform::identity, map.getClientPathList(), OverheadMapHost::colorClientPath);

                OverheadMap::LocationList &locations = map.getLocationList();
                for (size_t i = 0; i < locations.size(); ++i)
                {
                    const OverheadMap::Location &location = *locations[i];
                    const Vector inCamera = CameraMath::rotateTranslateP2L_429520(radarCamera->getTransform_o2w(), location.getPosition_w());
                    float x = 0.0f, y = 0.0f, z = 0.0f;
                    if (radarCamera->projectInCameraSpace(inCamera, &x, &y, &z, true))
                    {
                        Vector screen(x, y, z);
                        map.avoidScreenOverlap(screen);
                        CuiTextManager::TextEnqueueInfo info;
                        info.screenVect = screen;
                        info.backgroundOpacity = 0.0f;
                        info.textSize = 0.5f;
                        info.textColor = UIColor::white;
                        CuiTextManager::enqueueText(location.getName(), info);
                    }
                }
                map.resetScreenOverlapLocations();
            }

            //-- the active way points flash between a quarter and full opacity
            const float zoomFactor = OverheadMapHost::getWaypointScale(map.getRadarZoom());
            const Vector zoomVector(zoomFactor * Vector::xyz111.x, zoomFactor * Vector::xyz111.y, zoomFactor * Vector::xyz111.z);
            const float opacity = OverheadMapHost::getWaypointOpacity(Game::getElapsedTime());
            {
                PlanetMapManagerClient::WaypointVector waypoints;
                PlanetMapManagerClient::getPlayerWaypoints(waypoints);
                const IndexedTriangleList *const marker = map.getWaypointIndexedTriangleList();
                for (size_t i = 0; i < waypoints.size(); ++i)
                {
                    ClientWaypointObject *const waypoint = waypoints[i].getPointer();
                    if (!waypoint || !waypoint->isWaypointActive())                                          // +0x2ac
                        continue;
                    const ClientWaypointObject *const worldObject = waypoint->getWorldObject();              // +0x394
                    if (!worldObject || !marker)
                        continue;

                    VectorArgb color = waypoint->getColorArgb();
                    color.a = opacity;
                    const Transform &transform = worldObject->getTransform_o2w();
                    OverheadMapHost::renderIndexedTriangleList(transform, zoomVector, *marker, color);

                    const Vector position(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
                    const Vector inCamera = CameraMath::rotateTranslateP2L_429520(radarCamera->getTransform_o2w(), position);
                    float x = 0.0f, y = 0.0f, z = 0.0f;
                    if (radarCamera->projectInCameraSpace(inCamera, &x, &y, &z, true))
                    {
                        CuiTextManager::TextEnqueueInfo info;
                        info.screenVect = Vector(x, y, z);
                        info.backgroundOpacity = 0.0f;
                        info.textSize = 0.5f;
                        info.textColor = UIColor::white;
                        CuiTextManager::enqueueText(waypoint->getLocalizedName(), info);
                    }
                }
            }

            //-- every living creature of the player's surroundings (inside a building only those of the same building)
            const bool playerInside = !player->isInWorldCell();
            for (int i = 0; i < World::getNumberOfObjects(cms_listTangible); ++i)
            {
                Object *const object = World::getObject(cms_listTangible, i);
                ClientObject *const clientObject = object ? object->asClientObject() : nullptr;           // vtable +0x40
                CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;   // vtable +0x5c
                if (!creature || creature->isDead())                                                      // posture 0x0e
                    continue;
                if (playerInside)
                {
                    const CellProperty *const objectCell = object->getParentCell();
                    if (objectCell != CellProperty::getWorldCellProperty())
                    {
                        const CellProperty *const playerCell = player->getParentCell();
                        if (!playerCell || !objectCell || playerCell->getPortalProperty() != objectCell->getPortalProperty())
                            continue;
                    }
                }
                renderCreature(map, creature, zoomVector);
            }
        }
    };
}

const VectorArgb OverheadMapHost::colorTangibleObjects(0.33f, 0.0f, 1.0f, 0.0f);
const VectorArgb OverheadMapHost::colorOtherObjects(0.33f, 0.5f, 1.0f, 0.0f);
const VectorArgb OverheadMapHost::colorCellFloor(0.25f, 1.0f, 1.0f, 1.0f);
const VectorArgb OverheadMapHost::colorCellEdges(0.5f, 1.0f, 1.0f, 0.0f);
const VectorArgb OverheadMapHost::colorBuildingOutline(1.0f, 0.0f, 0.0f, 1.0f);
const VectorArgb OverheadMapHost::colorClientPath(0.7f, 1.0f, 1.0f, 0.0f);
const VectorArgb OverheadMapHost::colorPlayerBorder(1.0f, 1.0f, 1.0f, 1.0f);
const VectorArgb OverheadMapHost::colorPlayer(0.7f, 0.0f, 0.2f, 1.0f);

void OverheadMapHost::install()
{
    if (OverheadMap::getHost() == nullptr)
        OverheadMap::setHost(&get());
}

OverheadMap::Host &OverheadMapHost::get()
{
    static Impl s_instance;
    return s_instance;
}

float OverheadMapHost::getCameraPitch() { return cms_pitch; }

void OverheadMapHost::renderIndexedTriangleList(const Transform &transform, const Vector &scale, const IndexedTriangleList &list, const VectorArgb &color)
{
    setupTransform(transform, scale);
    fillVertexBuffer(list.getVertices(), color);

    const std::vector<int32_t> indices = list.getIndices();
    DynamicIndexBuffer indexBuffer;
    indexBuffer.lock(static_cast<int>(indices.size()));
    Index *ii = indexBuffer.begin();
    for (size_t i = 0; i < indices.size(); ++i, ++ii)
        *ii = static_cast<Index>(indices[i]);
    indexBuffer.unlock();
    Graphics::setIndexBuffer(indexBuffer);
    Graphics::drawIndexedTriangleList();
}

void OverheadMapHost::renderLineList(const Transform &transform, const std::vector<Vector> &vertices, const VectorArgb &color)
{
    setupTransform(transform, Vector::xyz111);
    fillVertexBuffer(vertices, color);
    Graphics::drawLineList();
}

void OverheadMapHost::renderLineStrip(const Transform &transform, const std::vector<Vector> &vertices, const VectorArgb &color)
{
    setupTransform(transform, Vector::xyz111);
    fillVertexBuffer(vertices, color);
    Graphics::drawLineStrip();
}

// fraction = fmod(elapsed, 1) (x87 fprem, exact); the flash is a triangle wave of the fraction scaled by 1.5 plus 0.25, every step rounded to a float (PC_24)
float OverheadMapHost::getWaypointOpacity(float elapsedTime)
{
    float fraction = std::fmod(elapsedTime, 1.0f);
    if (0.5f <= fraction)
        fraction = 1.0f - fraction;
    const float scaled = fraction * 1.5f;
    return scaled + 0.25f;
}

// the waypoint scale: (zoom - 25) / 725 clamped to 0 .. 1, plus one
float OverheadMapHost::getWaypointScale(float radarZoom)
{
    float fraction = (radarZoom - cms_minimumRadarZoom) / cms_radarZoomRange;
    if (0.0f <= fraction)
    {
        if (1.0f < fraction)
            fraction = 1.0f;
    }
    else
        fraction = 0.0f;
    return fraction + 1.0f;
}
