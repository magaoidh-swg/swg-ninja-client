// see RenderWorld.h
// RenderWorld.cpp -- the control flow, the x87 operation order and the constants follow the original.  The globals are the file-scope statics of the
// original.  Floating point intermediates that stay on the x87 stack are modelled in double (the PC_53 convention).
#include "RenderWorld.h"

#include "Appearance.h"
#include "AxialBox.h"
#include "CellProperty.h"
#include "Colors.h"
#include "clientGraphics/ConfigClientGraphics.h"
#include "clientGraphics/RenderCpuStatistics.h"   // improvement: SWG_W33_01_STATS
#include "DpvsBridge.h"
#include "ExitChain.h"
#include "FastAlters.h"   // improvement: [ClientImprovements] fastObjectWork
#include "Fatal.h"
#include "IndexedTriangleList.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjectList.h"
#include "Portal.h"
#include "PortalAppearance.h"
#include "RenderWorldCommander.h"
#include "Sphere.h"
#include "Transform.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

using RenderWorldNamespace::PortalAppearance;

namespace
{
    bool s_installed = false;
    DPVS::Camera *s_dpvsCamera = nullptr;
    DPVS::Model *s_infiniteModel = nullptr;                     // unit sphere at the origin
    RenderWorldCommander *s_commander = nullptr;
    bool s_clearDepthAndStencil = false;
    bool s_dpvsCameraFlag = false;
    const bool s_ignoreConfiguredMinimumCoverage = true;        // a byte in .rdata whose value is 1: the configured coverage is never applied

    // the frame's camera
    CellProperty *s_cameraCellProperty = nullptr;
    const Object *s_cameraObject = nullptr;
    DPVS::Cell *s_cameraDpvsCell = nullptr;
    int s_lastDpvsFlags = 0;
    int s_lastDpvsHeight = 0;
    int s_lastDpvsWidth = 0;
    int s_cameraHeight = 0;
    int s_cameraWidth = 0;
    Transform s_cameraTransform;                                // static initialiser: identity
    Vector s_cameraFrustumVertex[8];

    RenderWorld::CellPropertyList s_visibleCells;
    std::vector<DPVS::Object *> s_hiddenDpvsObjects;
    ObjectList s_preSceneLights(0);
    ObjectList s_preSceneCameraObjects(0);
    ObjectList s_preSceneObjects(0);

    RenderWorld::CellNotification s_cellNotification;
    RenderWorld::OcclusionNotification s_occlusionNotification;

    // The exe's ShaderPrimitiveSorter calls CellProperty directly (reads the environment texture, the fog and fires the three render hook lists); in this
    // code base the sorter library does not link sharedObject, so RenderWorld::install hands it these accessors (the same CellProperty members, see
    // ShaderPrimitiveSorter::CellPropertyHooks).
    const Texture *sorterGetEnvironmentTexture(const CellProperty &cell) { return cell.getEnvironmentTexture(); }
    bool sorterIsFogEnabled(const CellProperty &cell) { return cell.isFogEnabled(); }
    const PackedArgb &sorterGetFogColor(const CellProperty &cell) { return cell.getFogColor(); }
    float sorterGetFogDensity(const CellProperty &cell) { return cell.getFogDensity(); }
    void sorterCallbackPushed(CellProperty &cell) { cell.callEnterRenderHookFunctions(); }
    void sorterCallbackLeft(CellProperty &cell) { cell.callPreDrawRenderHookFunctions(); }
    void sorterCallbackPopped(CellProperty &cell) { cell.callExitRenderHookFunctions(); }
    const ShaderPrimitiveSorter::CellPropertyHooks s_sorterCellHooks = { &sorterGetEnvironmentTexture, &sorterIsFogEnabled, &sorterGetFogColor, &sorterGetFogDensity,
                                                                          &sorterCallbackPushed, &sorterCallbackLeft, &sorterCallbackPopped };

    // the scale a notification hands to DPVS.  Skeletal appearances carry their scale in the mesh, so DPVS gets unit scale for them.
    const Vector &getNotificationScale(const Object &object)
    {
        const Appearance *appearance = object.getAppearance();
        if (appearance && appearance->asSkeletalAppearance2())
            return Vector::xyz111;
        return object.getScale();
    }

    void updateCellMatrix(Object &object)
    {
        DPVS::Matrix4x4 matrix;
        RenderWorld::transformToDpvsMatrix(object.getTransform_o2w(), Vector::xyz111, matrix, object);
        object.getCellProperty()->getDpvsCell()->setCellToWorldMatrix(matrix);
    }

    void updateObjectMatrix(Object &object)
    {
        const Object::DpvsObjects *dpvsObjects = object.getDpvsObjects();
        if (!dpvsObjects)
            return;
        FastAlters::countWork(FastAlters::WC_occlusionUpdates);   // measurement only
        DPVS::Matrix4x4 matrix;
        const Vector &scale = getNotificationScale(object);
        const Transform o2c = object.getTransform_o2c();
        RenderWorld::transformToDpvsMatrix(o2c, scale, matrix, object);
        for (Object::DpvsObjects::const_iterator i = dpvsObjects->begin(); i != dpvsObjects->end(); ++i)
            (*i)->setObjectToCellMatrix(matrix);
    }

    // the original's NaN check, one per element.  The format strings are the originals (Fatal's text carries the CRC of the format string); the original builds the
    // debug string of the object only when the check fails.
    void checkValid(float value, const char *format, const Object &object)
    {
        if (std::isnan(static_cast<double>(value)))
            Fatal(format, RenderWorld::getObjectDebugString(object).c_str());
    }

    // Improvement ([ClientImprovements] fastObjectWork; no original counterpart): std::isnan of the float's double as a bit test (exponent all ones, a mantissa bit
    // set: exactly the floats whose double is a NaN), inline
    inline bool isNanBits(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return (bits & 0x7f800000u) == 0x7f800000u && (bits & 0x007fffffu) != 0;
    }
}

// ======================================================================================================================================================================
// notifications

RenderWorld::CellNotification::CellNotification() : ObjectNotification() {}
RenderWorld::CellNotification::~CellNotification() {}

void RenderWorld::CellNotification::addToWorld(Object &object) const
{
    updateCellMatrix(object);
    const Object::DpvsObjects *dpvsObjects = object.getDpvsObjects();
    if (dpvsObjects)
    {
        DPVS::Cell *cell = object.getCellProperty()->getDpvsCell();
        for (Object::DpvsObjects::const_iterator i = dpvsObjects->begin(); i != dpvsObjects->end(); ++i)
            (*i)->setCell(cell);
    }
}

void RenderWorld::CellNotification::removeFromWorld(Object &object) const
{
    const Object::DpvsObjects *dpvsObjects = object.getDpvsObjects();
    if (dpvsObjects)
        for (Object::DpvsObjects::const_iterator i = dpvsObjects->begin(); i != dpvsObjects->end(); ++i)
            (*i)->setCell(nullptr);
}

bool RenderWorld::CellNotification::positionChanged(Object &object, bool, const Vector &) const
{
    updateCellMatrix(object);
    return true;
}

void RenderWorld::CellNotification::rotationChanged(Object &object, bool) const { updateCellMatrix(object); }

bool RenderWorld::CellNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    updateCellMatrix(object);
    return true;
}

RenderWorld::OcclusionNotification::OcclusionNotification() : ObjectNotification() {}
RenderWorld::OcclusionNotification::~OcclusionNotification() {}

int RenderWorld::OcclusionNotification::getPriority() const { return 5; }

// calls the virtual cellChanged(object, false)
void RenderWorld::OcclusionNotification::addToWorld(Object &object) const { cellChanged(object, false); }

void RenderWorld::OcclusionNotification::removeFromWorld(Object &object) const
{
    const Object::DpvsObjects *dpvsObjects = object.getDpvsObjects();
    if (dpvsObjects)
        for (Object::DpvsObjects::const_iterator i = dpvsObjects->begin(); i != dpvsObjects->end(); ++i)
            (*i)->setCell(nullptr);
}

bool RenderWorld::OcclusionNotification::positionChanged(Object &object, bool, const Vector &) const
{
    updateObjectMatrix(object);
    return true;
}

void RenderWorld::OcclusionNotification::rotationChanged(Object &object, bool) const { updateObjectMatrix(object); }

bool RenderWorld::OcclusionNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    updateObjectMatrix(object);
    return true;
}

void RenderWorld::OcclusionNotification::cellChanged(Object &object, bool) const
{
    const Object::DpvsObjects *dpvsObjects = object.getDpvsObjects();
    if (!dpvsObjects)
        return;
    FastAlters::countWork(FastAlters::WC_occlusionCellChanges);   // measurement only
    DPVS::Cell *cell = object.getParentCell()->getDpvsCell();
    DPVS::Matrix4x4 matrix;
    const Vector &scale = getNotificationScale(object);
    const Transform o2c = object.getTransform_o2c();
    RenderWorld::transformToDpvsMatrix(o2c, scale, matrix, object);
    for (Object::DpvsObjects::const_iterator i = dpvsObjects->begin(); i != dpvsObjects->end(); ++i)
    {
        DPVS::Object *dpvsObject = *i;
        dpvsObject->setCell(cell);
        dpvsObject->setObjectToCellMatrix(matrix);
    }
}

void RenderWorld::OcclusionNotification::extentChanged(Object &object) const { updateObjectMatrix(object); }

const ObjectNotification &RenderWorld::getCellNotification() { return s_cellNotification; }
const ObjectNotification &RenderWorld::getOcclusionNotification() { return s_occlusionNotification; }

void RenderWorld::addObjectNotifications(Object &object)
{
    if (!object.hasNotification(s_cellNotification))
        object.addNotification(s_occlusionNotification);
}

void RenderWorld::addCellNotifications(Object &object) { object.addNotification(s_cellNotification); }

// ======================================================================================================================================================================
// the transform handed to DPVS

std::string RenderWorld::getObjectDebugString(const Object &object)
{
    const char *const nullText = "(null)";
    const char *appearanceTemplateName = nullText;
    if (object.getAppearance() && object.getAppearance()->getAppearanceTemplateName())
        appearanceTemplateName = object.getAppearance()->getAppearanceTemplateName();
    const char *objectTemplateName = object.getObjectTemplateName();
    if (!objectTemplateName)
        objectTemplateName = nullText;
    const std::string id = object.getNetworkId().getValueString();
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), "[ptr=%p, id=%s, ot=%s, at=%s]", static_cast<const void *>(&object), id.c_str(), objectTemplateName, appearanceTemplateName);
    return std::string(buffer);
}

void RenderWorld::transformToDpvsMatrix(const Transform &transform, const Vector &scale, DPVS::Matrix4x4 &matrix, const Object &object)
{
    static const char *const elementMessage[12] = {
        "matrix element 00 is invalid for %s", "matrix element 01 is invalid for %s", "matrix element 02 is invalid for %s", "matrix element 03 is invalid for %s",
        "matrix element 10 is invalid for %s", "matrix element 11 is invalid for %s", "matrix element 12 is invalid for %s", "matrix element 13 is invalid for %s",
        "matrix element 20 is invalid for %s", "matrix element 21 is invalid for %s", "matrix element 22 is invalid for %s", "matrix element 23 is invalid for %s" };
    const float *const m = &transform.matrix[0][0];
    FastAlters::countWork(FastAlters::WC_dpvsMatrices);   // measurement: a count with SWG_W35_01_COUNTS, nothing else
    // Improvement ([ClientImprovements] fastObjectWork): the fifteen checks as inline bit tests; only when one of them finds a NaN do the v1.0 checks run (in their order,
    // so the first NaN's Fatal is the same).  Off: the v1.0 checks.
    bool runChecks = true;
    if (FastAlters::isObjectWorkOn())
    {
        bool nan = isNanBits(scale.x) | isNanBits(scale.y) | isNanBits(scale.z);
        for (int i = 0; i < 12; ++i)
            nan |= isNanBits(m[i]);
        if (FastAlters::isObjectWorkVerifying())
        {
            bool nanV1 = std::isnan(static_cast<double>(scale.x)) || std::isnan(static_cast<double>(scale.y)) || std::isnan(static_cast<double>(scale.z));
            for (int i = 0; i < 12; ++i)
                nanV1 = nanV1 || std::isnan(static_cast<double>(m[i]));
            FastAlters::noteVerify(nan == nanV1, "RenderWorld::transformToDpvsMatrix checks");
        }
        runChecks = nan;
    }
    if (runChecks)
    {
        for (int i = 0; i < 12; ++i)
            checkValid(m[i], elementMessage[i], object);
        checkValid(scale.x, "scale.x is invalid for %s", object);
        checkValid(scale.y, "scale.y is invalid for %s", object);
        checkValid(scale.z, "scale.z is invalid for %s", object);
    }

    float *const out = &matrix.m[0][0];
    out[0] = m[0] * scale.x;
    out[1] = m[1] * scale.y;
    out[2] = scale.z * m[2];
    out[3] = m[3];
    out[4] = m[4] * scale.x;
    out[5] = m[5] * scale.y;
    out[6] = scale.z * m[6];
    out[7] = m[7];
    out[8] = m[8] * scale.x;
    out[9] = m[9] * scale.y;
    out[10] = m[10] * scale.z;
    out[11] = m[11];
    out[12] = 0.0f;
    out[13] = 0.0f;
    out[14] = 0.0f;
    out[15] = 1.0f;
}

// ======================================================================================================================================================================
// visible cell list

void RenderWorld::addVisibleCell(const CellProperty *cell)
{
    if (!cell->wasVisible())
    {
        s_visibleCells.push_back(cell);
        cell->setVisible(true);
    }
}

void RenderWorld::removeVisibleCell(const CellProperty *cell)
{
    CellPropertyList::iterator i = std::find(s_visibleCells.begin(), s_visibleCells.end(), cell);
    cell->setVisible(false);
    // the original assumes the cell is in the list (CellProperty calls the hook only for cells whose visible flag is set); for a cell that is not in the list
    // it would move memory below the vector -- here nothing is erased
    if (i != s_visibleCells.end())
        s_visibleCells.erase(i);
}

void RenderWorld::clearVisibleCells()
{
    for (CellPropertyList::iterator i = s_visibleCells.begin(); i != s_visibleCells.end(); ++i)
        (*i)->setVisible(false);
    s_visibleCells.clear();
}

const RenderWorld::CellPropertyList &RenderWorld::getVisibleCells() { return s_visibleCells; }

// ======================================================================================================================================================================
// pre scene lists

void RenderWorld::addPreSceneObject(Object &object) { s_preSceneObjects.addObject(&object); }
void RenderWorld::addPreSceneCameraObject(Object &object) { s_preSceneCameraObjects.addObject(&object); }
void RenderWorld::removePreSceneObject(Object &object)
{
    s_preSceneObjects.removeObject(&object);
    s_preSceneCameraObjects.removeObject(&object);
}
void RenderWorld::addPreSceneLight(Object &light) { s_preSceneLights.addObject(&light); }
void RenderWorld::removePreSceneLight(Object &light) { s_preSceneLights.removeObject(&light); }

// ======================================================================================================================================================================
// small accessors

void RenderWorld::setClearDepthAndStencilBeforeResolve(bool enable) { s_clearDepthAndStencil = enable; }
void RenderWorld::setDpvsCameraFlag(bool flag) { s_dpvsCameraFlag = flag; }
int RenderWorld::getCurrentCameraViewportX0() { return static_cast<const Camera *>(s_cameraObject)->getViewportX0(); }
int RenderWorld::getCurrentCameraViewportY0() { return static_cast<const Camera *>(s_cameraObject)->getViewportY0(); }
bool RenderWorld::isInstalled() { return s_installed; }
DPVS::Camera *RenderWorld::getDpvsCamera() { return s_dpvsCamera; }
DPVS::Commander *RenderWorld::getDpvsCommander() { return s_commander; }

// x, y, z of the frame's camera transform (the translation column)
void RenderWorld::getCurrentCameraPosition_w(Vector &position)
{
    position = s_cameraTransform.getPosition_p();
}

// ======================================================================================================================================================================
// DPVS models and objects

DPVS::Model *RenderWorld::getInfiniteModel()
{
    s_infiniteModel->addReference();
    return s_infiniteModel;
}

// a radius below or equal to zero becomes 0.1; a NaN or a positive radius is kept, as the original's x87 compare does
DPVS::Model *RenderWorld::createSphereModel(float radius)
{
    if (radius <= 0.0f)
        radius = 0.1f;                                                              // 0x3dcccccd
    const DPVS::Vector3 center = { 0.0f, 0.0f, 0.0f };
    return DPVS::SphereModel::create(center, radius);
}

DPVS::Model *RenderWorld::createSphereModel(const Sphere &sphere)
{
    float radius = sphere.getRadius();
    const DPVS::Vector3 center = { sphere.getCenter().x, sphere.getCenter().y, sphere.getCenter().z };
    if (radius <= 0.0f)
        radius = 0.1f;
    return DPVS::SphereModel::create(center, radius);
}

DPVS::Model *RenderWorld::createObbModel(const AxialBox &box)
{
    Vector minimum = box.getMin();
    Vector maximum = box.getMax();
    // the invalid case is taken only for an ordered "less" (a NaN never takes it): maximum < minimum on any axis
    if (maximum.x < minimum.x || maximum.y < minimum.y || maximum.z < minimum.z)
    {
        minimum = Vector(-0.05f, -0.05f, -0.05f);                                    // 0xbd4ccccd
        maximum = Vector(0.05f, 0.05f, 0.05f);                                       // 0x3d4ccccd
    }
    else
    {
        // ordered and equal operands (a NaN never compares equal): a flat box gets a thickness (only the minimum moves)
        const double thickness = static_cast<double>(0.05f);
        if (minimum.x == maximum.x)
            minimum.x = static_cast<float>(static_cast<double>(minimum.x) - thickness);
        if (minimum.y == maximum.y)
            minimum.y = static_cast<float>(static_cast<double>(minimum.y) - thickness);
        if (minimum.z == maximum.z)
            minimum.z = static_cast<float>(static_cast<double>(minimum.z) - thickness);
    }
    const DPVS::Vector3 low = { minimum.x, minimum.y, minimum.z };
    const DPVS::Vector3 high = { maximum.x, maximum.y, maximum.z };
    return DPVS::OBBModel::create(low, high);
}

// vertices = IndexedTriangleList::getVertices (12 byte elements), indices = getIndices; triangles are index triples
DPVS::Model *RenderWorld::createMeshModel(const IndexedTriangleList &list, bool backfaceCulling)
{
    const std::vector<Vector> &vertices = list.getVertices();
    const std::vector<int32_t> &indices = list.getIndices();
    return DPVS::MeshModel::create(reinterpret_cast<const DPVS::Vector3 *>(vertices.data()), reinterpret_cast<const DPVS::Vector3i *>(indices.data()),
                                   static_cast<int>(vertices.size()), static_cast<int>(indices.size() / 3), backfaceCulling);
}

DPVS::Object *RenderWorld::createObject(void *userPointer, DPVS::Model *model)
{
    DPVS::Object *object = DPVS::Object::create(model);
    object->setUserPointer(userPointer);
    return object;
}

DPVS::Object *RenderWorld::createObject(void *userPointer, float radius)
{
    DPVS::Model *model = createSphereModel(radius);
    DPVS::Object *object = createObject(userPointer, model);
    model->release();
    return object;
}

DPVS::Object *RenderWorld::createObject(void *userPointer, const AxialBox &box)
{
    DPVS::Model *model = createObbModel(box);
    DPVS::Object *object = createObject(userPointer, model);
    model->release();
    return object;
}

DPVS::Object *RenderWorld::createObject(void *userPointer, DPVS::Model *testModel, DPVS::Model *writeModel)
{
    DPVS::Object *object = createObject(userPointer, testModel);
    if (writeModel)
        object->setWriteModel(writeModel);
    return object;
}

DPVS::Object *RenderWorld::createGlobalObject(void *userPointer)
{
    DPVS::Model *model = getInfiniteModel();
    DPVS::Object *object = createObject(userPointer, model);
    object->set(DPVS::Object::PROPERTY_7, true);
    model->release();
    return object;
}

DPVS::RegionOfInfluence *RenderWorld::createRegionOfInfluence(void *userPointer, DPVS::Model *model)
{
    DPVS::RegionOfInfluence *region = DPVS::RegionOfInfluence::create(model);
    region->setUserPointer(userPointer);
    return region;
}

DPVS::RegionOfInfluence *RenderWorld::createRegionOfInfluence(void *userPointer, float radius)
{
    DPVS::Model *model = createSphereModel(radius);
    DPVS::RegionOfInfluence *region = createRegionOfInfluence(userPointer, model);
    model->release();
    return region;
}

DPVS::RegionOfInfluence *RenderWorld::createRegionOfInfluence(void *userPointer)
{
    DPVS::Model *model = getInfiniteModel();
    DPVS::RegionOfInfluence *region = createRegionOfInfluence(userPointer, model);
    region->set(DPVS::Object::PROPERTY_7, true);
    model->release();
    return region;
}

// ======================================================================================================================================================================
// DPVS object bookkeeping and the sharedObject hooks

void RenderWorld::addDpvsObjectToWorld(DPVS::Object *dpvsObject, Object *owner) { inWorldAddDpvsObject(owner, dpvsObject); }
void RenderWorld::removeDpvsObjectFromWorld(DPVS::Object *dpvsObject)
{
    if (dpvsObject)
        dpvsObject->setCell(nullptr);
}
bool RenderWorld::isDpvsObjectInWorld(DPVS::Object *dpvsObject)
{
    return dpvsObject && dpvsObject->getCell() != nullptr;
}

void RenderWorld::inWorldAddDpvsObject(Object *object, DPVS::Object *dpvsObject)
{
    if (!object || !dpvsObject)
        return;
    CellProperty *cellProperty = object->getParentCell();
    if (!cellProperty)
        return;
    DPVS::Cell *cell = cellProperty->getDpvsCell();
    if (!cell)
        return;
    const Transform o2c = object->getTransform_o2c();
    DPVS::Matrix4x4 matrix;
    transformToDpvsMatrix(o2c, object->getScale(), matrix, *object);
    dpvsObject->setCell(cell);
    dpvsObject->setObjectToCellMatrix(matrix);
}

void RenderWorld::inWorldRemoveDpvsObject(DPVS::Object *dpvsObject) { removeDpvsObjectFromWorld(dpvsObject); }
void RenderWorld::leakedDpvsObject(DPVS::Object *dpvsObject) { dpvsObject->set(DPVS::Object::PROPERTY_0, false); }

DPVS::Cell *RenderWorld::createDpvsCell(CellProperty *owner)
{
    DPVS::Cell *cell = DPVS::Cell::create();
    cell->set(DPVS::Cell::PROPERTY_1, true);
    cell->setUserPointer(owner);
    return cell;
}

void RenderWorld::destroyDpvsCell(DPVS::Cell *cell) { cell->release(); }

DPVS::Object *RenderWorld::createDpvsPortal(Portal *portal)
{
    DPVS::Model *model = createMeshModel(portal->getGeometry(), portal->isGeometryWindingOrderClockwise());
    model->set(DPVS::Model::PROPERTY_1, true);
    DPVS::Cell *targetCell = nullptr;
    if (!portal->isDisabled())
        targetCell = portal->getNeighbor()->getParentCell()->getDpvsCell();
    DPVS::PhysicalPortal *dpvsPortal = DPVS::PhysicalPortal::create(model, targetCell);
    model->autoRelease();
    dpvsPortal->set(DPVS::Object::PROPERTY_3, true);
    dpvsPortal->set(DPVS::Object::PROPERTY_4, true);
    dpvsPortal->set(DPVS::Object::PROPERTY_9, true);
    Object *door = portal->getNeighbor()->getDoorObject();
    if (door)
    {
        PortalAppearance *appearance = new PortalAppearance(door);
        dpvsPortal->set(DPVS::Object::PROPERTY_6, true);
        portal->setAppearance(appearance);
        dpvsPortal->setUserPointer(appearance);
    }
    return dpvsPortal;
}

void RenderWorld::destroyDpvsPortal(DPVS::Object *portal) { portal->release(); }

// a closed portal is disabled
void RenderWorld::portalClosedStateChanged(Portal &portal)
{
    portal.getDpvsObject()->set(DPVS::Object::PROPERTY_0, !portal.isClosed());
}

void RenderWorld::hideDpvsObject(DPVS::Object *dpvsObject)
{
    if (dpvsObject->test(DPVS::Object::PROPERTY_0))
    {
        dpvsObject->set(DPVS::Object::PROPERTY_0, false);
        s_hiddenDpvsObjects.push_back(dpvsObject);
    }
}

void RenderWorld::hideObjectAndChildren(Object *object)
{
    const Object::DpvsObjects *dpvsObjects = object->getDpvsObjects();
    if (dpvsObjects)
        for (Object::DpvsObjects::const_iterator i = dpvsObjects->begin(); i != dpvsObjects->end(); ++i)
            hideDpvsObject(*i);
    const int children = object->getNumberOfChildObjects();
    for (int i = 0; i < children; ++i)
        hideObjectAndChildren(object->getChildObject(i));
}

void RenderWorld::renderObjectTree(Object &object)
{
    if (!object.isActive())
        return;
    Appearance *appearance = object.getAppearance();
    if (appearance)
    {
        appearance->setTransform_w(object.getTransform_o2w());
        appearance->render();
        appearance->setRenderedThisFrame();
    }
    for (int i = 0; i < object.getNumberOfChildObjects(); ++i)
        renderObjectTree(*object.getChildObject(i));
}

// ======================================================================================================================================================================
// install / remove

void RenderWorld::install()
{
    s_installed = true;
    CellProperty::setDeleteVisibleCellProperty(&RenderWorld::removeVisibleCell);
    ShaderPrimitiveSorter::setCellPropertyHooks(&s_sorterCellHooks);                                // wiring (direct calls in the original exe)

    if (!DpvsBridge::initialize())                                                                  // new RenderWorldServices + DPVS::Library::init(1, services)
        Fatal("RenderWorld::install: dpvs.dll is not loaded (DpvsBridge::load)");
    s_commander = new RenderWorldCommander;

    // the six info strings are read in index order before the line is printed
    const char *const info0 = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_0);
    const char *const info1 = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_1);
    const char *const info2 = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_2);
    const char *const info3 = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_3);
    const char *const info4 = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_4);
    const char *const info5 = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_5);
    FoundationDebug::reportf(FoundationDebug::RF_log, "%s built %s\n%s\n%s for %s\n%s\n", info0, info2, info1, info3, info4, info5);

    s_dpvsCamera = DPVS::Camera::create();
    s_dpvsCamera->setPixelCenter(0.0f, 0.0f);
    const float width = ConfigClientGraphics::getDpvsMinimumObjectWidth();
    const float height = ConfigClientGraphics::getDpvsMinimumObjectHeight();
    const float opacity = ConfigClientGraphics::getDpvsMinimumObjectOpacity();
    s_dpvsCamera->setObjectMinimumCoverage(width, height, opacity);                                 // the calls are made in the order opacity, height, width
    const DPVS::Vector3 origin = { 0.0f, 0.0f, 0.0f };
    s_infiniteModel = DPVS::SphereModel::create(origin, 1.0f);

    Object::setDpvsObjectHookFunctions(&RenderWorld::inWorldAddDpvsObject, &RenderWorld::inWorldRemoveDpvsObject, &RenderWorld::leakedDpvsObject);
    CellProperty::setCreateAndDestroyDpvsCellHookFunctions(&RenderWorld::createDpvsCell, &RenderWorld::destroyDpvsCell);
    Portal::setHookFunctions(&RenderWorld::createDpvsPortal, &RenderWorld::destroyDpvsPortal, &RenderWorld::portalClosedStateChanged, true);

    CellProperty *worldCell = CellProperty::getWorldCellProperty();
    worldCell->m_dpvsCell = createDpvsCell(worldCell);

    if (s_visibleCells.capacity() < 128)
        s_visibleCells.reserve(128);
    ExitChain::add(&RenderWorld::remove, "RenderWorld::Remove", 0, false);
}

void RenderWorld::remove()
{
    if (!s_installed)
        return;                                                                                     // (the original has no guard, a second call would crash)
    clearVisibleCells();
    s_infiniteModel->release();
    s_infiniteModel = nullptr;
    CellProperty *worldCell = CellProperty::getWorldCellProperty();
    destroyDpvsCell(worldCell->m_dpvsCell);
    worldCell->m_dpvsCell = nullptr;
    s_dpvsCamera->release();
    delete s_commander;
    s_dpvsCamera = nullptr;
    s_commander = nullptr;
    s_lastDpvsFlags = s_lastDpvsWidth = s_lastDpvsHeight = 0;     // (hygiene: the next DPVS camera has no parameters yet; the original never installs twice)
    DpvsBridge::shutdown();                                                                         // DPVS::Library::exit + delete services
    // (hygiene: the original exits right after this; a second install must not find hooks that create DPVS objects before the library is initialised)
    Object::setDpvsObjectHookFunctions(nullptr, nullptr, nullptr);
    CellProperty::setCreateAndDestroyDpvsCellHookFunctions(nullptr, nullptr);
    Portal::setHookFunctions(nullptr, nullptr, nullptr, false);
    CellProperty::setDeleteVisibleCellProperty(nullptr);
    ShaderPrimitiveSorter::setCellPropertyHooks(nullptr);
    s_installed = false;
}

// ======================================================================================================================================================================
// drawScene

// The two loops of that move the camera relative pre scene objects: the position floats of the object-to-parent transform are written in place
// (x87: float + float, stored as float) and the virtual positionChanged (slot 20) is called with the old position.
void RenderWorld::moveObjectByCameraPosition(Object &object, bool add)
{
    const Vector &cameraPosition = ShaderPrimitiveSorter::getCurrentCameraPosition();    // the original reads directly
    const Vector oldPosition = object.m_objectToParent.getPosition_p();
    Vector newPosition;
    if (add)
    {
        newPosition.x = static_cast<float>(static_cast<double>(oldPosition.x) + static_cast<double>(cameraPosition.x));
        newPosition.y = static_cast<float>(static_cast<double>(oldPosition.y) + static_cast<double>(cameraPosition.y));
        newPosition.z = static_cast<float>(static_cast<double>(oldPosition.z) + static_cast<double>(cameraPosition.z));
    }
    else
    {
        newPosition.x = static_cast<float>(static_cast<double>(oldPosition.x) - static_cast<double>(cameraPosition.x));
        newPosition.y = static_cast<float>(static_cast<double>(oldPosition.y) - static_cast<double>(cameraPosition.y));
        newPosition.z = static_cast<float>(static_cast<double>(oldPosition.z) - static_cast<double>(cameraPosition.z));
    }
    object.m_objectToParent.setPosition_p(newPosition);
    object.positionChanged(false, oldPosition);
}

void RenderWorld::drawScene(const Camera &camera)
{
    const RenderCpuStatistics::Scope statistics(RenderCpuStatistics::S_worldScene);   // statistics only (SWG_W33_01_STATS)
    s_cameraObject = &camera;
    s_cameraCellProperty = camera.getParentCell();
    s_cameraDpvsCell = s_cameraCellProperty->getDpvsCell();
    s_cameraTransform = camera.getTransform_o2w();
    s_cameraWidth = camera.getViewportWidth();
    s_cameraHeight = camera.getViewportHeight();
    for (int i = 0; i < Camera::FV_Max; ++i)
        s_cameraFrustumVertex[i] = camera.getFrustumVertex(static_cast<Camera::FrustumVertex>(i));

    RenderWorldCommander::setCurrentCamera(&camera, s_cameraCellProperty, s_cameraTransform);

    s_dpvsCamera->setCell(s_cameraDpvsCell);
    {
        const Transform o2c = camera.getTransform_o2c();
        DPVS::Matrix4x4 matrix;
        transformToDpvsMatrix(o2c, Vector::xyz111, matrix, camera);
        s_dpvsCamera->setCameraToCellMatrix(matrix);
    }

    DPVS::Frustum frustum;
    frustum.left = s_cameraFrustumVertex[Camera::FV_NearUpperLeft].x;
    frustum.right = s_cameraFrustumVertex[Camera::FV_NearLowerRight].x;
    frustum.top = s_cameraFrustumVertex[Camera::FV_NearUpperLeft].y;
    frustum.bottom = s_cameraFrustumVertex[Camera::FV_NearLowerRight].y;
    frustum.zNear = s_cameraFrustumVertex[Camera::FV_NearUpperLeft].z;
    frustum.zFar = s_cameraFrustumVertex[Camera::FV_FarUpperLeft].z;
    frustum.type = 0;
    s_dpvsCamera->setFrustum(frustum);

    const int flags = s_dpvsCameraFlag ? 1 : 3;
    if (s_cameraWidth != s_lastDpvsWidth || s_cameraHeight != s_lastDpvsHeight || flags != s_lastDpvsFlags)
    {
        s_lastDpvsWidth = s_cameraWidth;
        s_lastDpvsHeight = s_cameraHeight;
        s_lastDpvsFlags = flags;
        const float imageScale = ConfigClientGraphics::getDpvsImageScale();
        s_dpvsCamera->setParameters(s_cameraWidth, s_cameraHeight, static_cast<unsigned int>(flags), imageScale, imageScale);
    }

    if (!s_ignoreConfiguredMinimumCoverage)
    {
        const float opacity = ConfigClientGraphics::getDpvsMinimumObjectOpacity();
        const float height = ConfigClientGraphics::getDpvsMinimumObjectHeight();
        const float width = ConfigClientGraphics::getDpvsMinimumObjectWidth();
        s_dpvsCamera->setObjectMinimumCoverage(width, height, opacity);
    }
    else
        s_dpvsCamera->setObjectMinimumCoverage(0.0f, 0.0f, 1.0f);

    // ---- the pre scene objects (sky) are rendered into the world cell -------------------------------------------------------------------------------------------
    int count = s_preSceneCameraObjects.getNumberOfObjects();
    for (int i = 0; i < count; ++i)
        moveObjectByCameraPosition(*s_preSceneCameraObjects[i], true);

    ShaderPrimitiveSorter::pushCell(*CellProperty::getWorldCellProperty());

    count = s_preSceneLights.getNumberOfObjects();
    for (int i = 0; i < count; ++i)
        s_preSceneLights[i]->setRegionOfInfluenceEnabled(true);

    count = s_preSceneObjects.getNumberOfObjects();
    for (int i = 0; i < count; ++i)
        renderObjectTree(*s_preSceneObjects[i]);

    count = s_preSceneCameraObjects.getNumberOfObjects();
    for (int i = 0; i < count; ++i)
        renderObjectTree(*s_preSceneCameraObjects[i]);

    count = s_preSceneLights.getNumberOfObjects();
    for (int i = 0; i < count; ++i)
        s_preSceneLights[i]->setRegionOfInfluenceEnabled(false);

    ShaderPrimitiveSorter::popCell();

    count = s_preSceneCameraObjects.getNumberOfObjects();
    for (int i = 0; i < count; ++i)
        moveObjectByCameraPosition(*s_preSceneCameraObjects[i], false);

    if (s_clearDepthAndStencil)
        Graphics::clearViewport(false, 0, true, 1.0f, true, 0);

    clearVisibleCells();
    s_dpvsCamera->resolveVisibility(s_commander, 8, 0.0f);

    for (std::vector<DPVS::Object *>::const_iterator i = s_hiddenDpvsObjects.begin(); i != s_hiddenDpvsObjects.end(); ++i)
        (*i)->set(DPVS::Object::PROPERTY_0, true);
    s_hiddenDpvsObjects.clear();
    s_cameraObject = nullptr;
}
