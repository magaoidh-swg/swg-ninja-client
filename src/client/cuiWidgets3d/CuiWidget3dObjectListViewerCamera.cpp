// CuiWidget3dObjectListViewerCamera.cpp -- the camera / extent half of CuiWidget3dObjectListViewer: extents of the shown objects, the fit distance, the orbit camera
// transform, picking and projection.  See CuiWidget3dObjectListViewer.h.
// x87: every expression is replayed in the machine-code order of the listed function; X87::Rounder q() rounds an intermediate to the precision control, F() is
// the fstp to a float.  fptan / fpatan are not affected by the precision control (the C library tan / atan2 stand in for them).
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "CuiWidget3dObjectListViewer.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AxialBox.h"
#include "BoxExtent.h"
#include "CameraMath.h"
#include "ClientObject.h"
#include "CuiLayerRenderer.h"
#include "CuiWidget3dCommon.h"
#include "CuiWidget3dLabel.h"
#include "Extent.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "Light.h"
#include "Object.h"
#include "ShaderTemplateList.h"
#include "SkeletalAppearance2.h"
#include "Skeleton.h"
#include "CrcStrings.h"
#include "UIClock.h"
#include "UIUtils.h"
#include "X87Precision.h"
#include "clientGraphics/Graphics.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <typeinfo>

typedef CuiWidget3dObjectListViewer Viewer;
using CuiWidget3d::F;

namespace
{
    // The appearances of effects that are not part of the extent of a hierarchy below its first object: FadingTextAppearance, RibbonAppearance,
    // ParticleEffectAppearance, SwooshAppearance and GlowAppearance (the five __RTDynamicCast targets, type descriptors
    // Compared by the RTTI name so this library does not link the five packages.
    bool isEffectAppearance(const Appearance *appearance)
    {
        const char *const name = typeid(*appearance).name();
        static const char *const effects[] = { "FadingTextAppearance", "RibbonAppearance", "ParticleEffectAppearance", "SwooshAppearance", "GlowAppearance" };
        for (size_t i = 0; i < sizeof(effects) / sizeof(effects[0]); ++i)
            if (std::strstr(name, effects[i]))
                return true;
        return false;
    }

    // is `node` the transform `ancestor` or one of its descendants (the parent chain of `node` reaches `ancestor`)?
    bool isDescendantOrSelf(const Skeleton &skeleton, int ancestor, int node)
    {
        if (ancestor == node)
            return true;
        int current = skeleton.getParentTransformIndex(node);
        while (current >= 0)
        {
            if (current == ancestor)
                return true;
            current = skeleton.getParentTransformIndex(current);
        }
        return false;
    }

    // the eight corners of a (min xyz, max xyz) box in the order
    void boxCorners(const float mn[3], const float mx[3], float c[8][3])
    {
        const float corners[8][3] = { { mn[0], mn[1], mn[2] }, { mx[0], mn[1], mn[2] }, { mx[0], mx[1], mn[2] }, { mn[0], mx[1], mn[2] },
                                      { mx[0], mn[1], mx[2] }, { mn[0], mn[1], mx[2] }, { mn[0], mx[1], mx[2] }, { mx[0], mx[1], mx[2] } };
        std::memcpy(c, corners, sizeof(corners));
    }

    // the eight corners of an AxialBox in the order of the inlined loops (min = a0..a2, max = a3..a5)
    // (a0 a1 a2) (a3 a1 a2) (a0 a1 a5) (a3 a1 a5) (a0 a4 a2) (a3 a4 a2) (a0 a4 a5) (a3 a4 a5)
    Vector axialCorner(const AxialBox &box, int i)
    {
        const Vector &mn = box.getMin();
        const Vector &mx = box.getMax();
        return Vector((i & 1) ? mx.x : mn.x, (i & 4) ? mx.y : mn.y, (i & 2) ? mx.z : mn.z);
    }

    float boxMin(const BoxExtent &b, int k) { return k == 0 ? b.getMin().x : (k == 1 ? b.getMin().y : b.getMin().z); }
    float boxMax(const BoxExtent &b, int k) { return k == 0 ? b.getMax().x : (k == 1 ? b.getMax().y : b.getMax().z); }
}

// ------------------------------------------------------------------------------------------------------------------------------------ extents

// the box (min xyz, max xyz) becomes the AABB of its eight corners transformed by the 3x4 matrix (rows: m0 m1 m2 m3 / m4 .. m7 / m8 .. m11)
void Viewer::transformBoxCorners(float box[6], const float m[12])
{
    const X87::Rounder q;
    float c[8][3];
    boxCorners(box, box + 3, c);
    float lo[3] = { Vector::maxXYZ.x, Vector::maxXYZ.y, Vector::maxXYZ.z };
    float hi[3] = { Vector::negativeMaxXYZ.x, Vector::negativeMaxXYZ.y, Vector::negativeMaxXYZ.z };
    for (int i = 0; i < 8; ++i)
    {
        const double x = c[i][0], y = c[i][1], z = c[i][2];
        // machine order: z * m2 + y * m1, + x * m0, + m3 (the z row first, as the arguments are pushed)
        const float p[3] = { F(q(q(q(q(z * m[2]) + q(y * m[1])) + q(m[0] * x)) + m[3])), F(q(q(q(q(z * m[6]) + q(y * m[5])) + q(m[4] * x)) + m[7])),
                             F(q(q(q(q(z * m[10]) + q(y * m[9])) + q(m[8] * x)) + m[11])) };
        for (int k = 0; k < 3; ++k)
            if (p[k] <= lo[k])
                lo[k] = p[k];
        if (!(p[0] < hi[0]))
            hi[0] = p[0];
        if (!(p[1] < hi[1]))
            hi[1] = p[1];
        if (hi[2] <= p[2])
            hi[2] = p[2];
    }
    box[0] = lo[0]; box[1] = lo[1]; box[2] = lo[2];
    box[3] = hi[0]; box[4] = hi[1]; box[5] = hi[2];
}

// the box that holds the named bone and every transform below it, made square around the bone in x and z (the half size is the larger of the +x side and
// |the smaller of the -x / -z sides|; the +z side does not take part, as in the original), then BoxExtent::calculateCenterAndRadius.
bool Viewer::computeBoneExtent(void *skeletalAppearance, BoxExtent &out) const
{
    const X87::Rounder q;
    SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(skeletalAppearance);
    Skeleton *const skeleton = skeletal->getDisplayLodSkeleton();
    int index = 0;
    bool found = false;
    if (skeleton)
    {
        TemporaryCrcString boneName(m_boneName.c_str(), true);
        skeleton->findTransformIndex(boneName, &index, &found);
    }
    if (!found || index < 0)
        return false;

    const int count = skeleton->getTransformCount();
    for (int i = 0; i < count; ++i)
        if (isDescendantOrSelf(*skeleton, index, i))
        {
            const Transform &t = skeleton->getJointToRootTransformArray()[i];
            out.grow(Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]), false);
        }

    const Transform &root = skeleton->getJointToRootTransformArray()[index];
    const float rx = root.matrix[0][3];
    const float ry = root.matrix[1][3];
    const float rz = root.matrix[2][3];
    const float lx = F(q(static_cast<double>(out.getMin().x) - rx));
    const float ly = F(q(static_cast<double>(out.getMin().y) - ry));
    const float lz = F(q(static_cast<double>(out.getMin().z) - rz));
    const float hx = F(q(static_cast<double>(out.getMax().x) - rx));
    const float hy = F(q(static_cast<double>(out.getMax().y) - ry));
    const float hz = F(q(static_cast<double>(out.getMax().z) - rz));
    const float a = (-hx < lx) ? -hx : lx;
    const float b = (-hz < lz) ? -hz : lz;
    const float m = (b < a) ? b : a;
    const float c = (hx < -m) ? -m : hx;
    const float d = (m < -m) ? -m : m;
    const float half = (c < d) ? d : c;
    AxialBox box;
    box.setMin(Vector(F(q(static_cast<double>(rx) + m)), F(q(static_cast<double>(ly) + ry)), F(q(static_cast<double>(rz) + m))));
    box.setMax(Vector(F(q(static_cast<double>(half) + rx)), F(q(static_cast<double>(hy) + ry)), F(q(static_cast<double>(rz) + half))));
    out.setBoxKeepSphere(box);
    out.calculateCenterAndRadius();
    return true;
}

void Viewer::computeObjectExtent(Object *object, BoxExtent &out, bool drawDebug) const
{
    const X87::Rounder q;
    if (!object->getAppearance())
    {
        Warning("CuiWidget3dObjectListViewer::computeTransformedBoxExtent with appearanceless object");
        return;
    }
    if (object->getAppearance()->asSkeletalAppearance2())
    {
        // the static work stack of (object, object-to-root transform) entries; it is cleared on entry
        struct Item { Object *object; Transform transform; };
        std::vector<Item> stack;
        Item first;
        first.object = object;
        first.transform = (m_flags & F_TransformToObject) ? Transform::identity : object->getTransform_o2w();
        stack.push_back(first);
        ClientObject *const clientObject = object->asClientObject();
        const bool creature = clientObject && clientObject->asCreatureObject();
        bool firstObject = true;
        while (!stack.empty())
        {
            const Item item = stack.back();
            stack.pop_back();
            if (!item.object)
                continue;
            for (int c = 0; c < item.object->getNumberOfChildObjects(); ++c)
            {
                Object *const child = item.object->getChildObject(c);
                if (!creature || child->asClientObject())
                {
                    Item next;
                    next.object = child;
                    next.transform.multiply(item.transform, child->getTransform_o2p());
                    stack.push_back(next);
                }
            }
            Appearance *const appearance = item.object->getAppearance();
            if (!appearance)
                continue;
            BoxExtent box;
            bool haveBox = false;
            SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2());
            if (!skeletal)
            {
                if (firstObject || !isEffectAppearance(appearance))
                {
                    const BoxExtent *const boxExtent = dynamic_cast<const BoxExtent *>(appearance->getExtent());
                    if (boxExtent)
                    {
                        box.copy(boxExtent);
                        haveBox = true;
                    }
                }
            }
            else if (!(m_flags & F_FitBone) || m_boneName.empty())
            {
                box.copy(&skeletal->getExactMeshExtent());
                haveBox = true;
            }
            else
                haveBox = computeBoneExtent(skeletal, box);
            if (haveBox)
            {
                // BoxExtent(box.getBox), its corners transformed, grown into the result
                float b[6] = { box.getMin().x, box.getMin().y, box.getMin().z, box.getMax().x, box.getMax().y, box.getMax().z };
                transformBoxCorners(b, &item.transform.matrix[0][0]);
                AxialBox transformed;
                transformed.setMin(Vector(b[0], b[1], b[2]));
                transformed.setMax(Vector(b[3], b[4], b[5]));
                BoxExtent part(transformed);
                out.grow(part);
                if (drawDebug)
                {
                    CuiLayerRenderer::flush();
                    Graphics::setObjectToWorldTransformAndScale((m_flags & F_TransformToObject) ? object->getTransform_o2w() : Transform::identity, Vector::xyz111);
                    Graphics::drawExtent(&part, firstObject ? VectorArgb::solidMagenta : VectorArgb::solidRed);
                }
            }
            firstObject = false;
        }
        out.calculateCenterAndRadius();
        return;
    }

    AxialBox box = object->getTangibleExtent();
    if (!box.isEmpty() && !(m_flags & F_TransformToObject))
    {
        const Transform &t = object->getTransform_o2w();
        AxialBox world;
        for (int i = 0; i < 8; ++i)
        {
            const Vector c = axialCorner(box, i);
            const double x = c.x, y = c.y, z = c.z;
            const Vector v(F(q(q(q(q(y * t.matrix[0][1]) + q(x * t.matrix[0][0])) + q(z * t.matrix[0][2])) + t.matrix[0][3])),
                           F(q(q(q(q(y * t.matrix[1][1]) + q(z * t.matrix[1][2])) + q(x * t.matrix[1][0])) + t.matrix[1][3])),
                           F(q(q(q(q(x * t.matrix[2][0]) + q(y * t.matrix[2][1])) + q(z * t.matrix[2][2])) + t.matrix[2][3])));
            world.add(v);
        }
        box = world;
    }
    out.setBox(box);
}

bool Viewer::computeObjectExtent(Object *object, float outMin[3], float outMax[3]) const
{
    BoxExtent extent;
    computeObjectExtent(object, extent, false);
    if (extent.getBox().isEmpty())
        return false;
    outMin[0] = extent.getMin().x; outMin[1] = extent.getMin().y; outMin[2] = extent.getMin().z;
    outMax[0] = extent.getMax().x; outMax[1] = extent.getMax().y; outMax[2] = extent.getMax().z;
    return true;
}

// every skeletal appearance of the shown objects (only the last one with a bone fit) has its mesh built
bool Viewer::allObjectsReady() const
{
    const int count = m_renderList->getNumberOfObjects();
    const bool onlyLast = (m_flags & F_FitBone) && !m_boneName.empty();
    for (int i = 0; i < count; ++i)
    {
        Object *const object = m_renderList->getObject(i);
        if (object && object->getAppearance() && (!onlyLast || count - 1 <= i))
            if (void *const skeletal = object->getAppearance()->asSkeletalAppearance2())
                if (!static_cast<SkeletalAppearance2 *>(skeletal)->rebuildIfDirtyAndAvailable())
                    return false;
    }
    return true;
}

// the eight corners of the extent of every shown object (only the last one with a bone fit), multiplied by the scale compensation when
// CameraCompensateScale is on and exactly four objects are in the render list; an object with an empty extent adds nothing
void Viewer::collectExtentCorners(std::vector<float> &corners, bool &ready)
{
    const int count = m_renderList->getNumberOfObjects();
    corners.reserve(static_cast<size_t>(count) * 24);
    m_flag1e8 = false;
    float scale = 1.0f;
    const bool compensate = (m_flags & F_CompensateScale) && count == 4;
    const bool onlyLast = (m_flags & F_FitBone) && !m_boneName.empty();
    for (int i = 0; i < count; ++i)
    {
        Object *const object = m_renderList->getObject(i);
        if (!object || !object->getAppearance() || (onlyLast && i < count - 1))
            continue;
        if (ready)
            if (void *const skeletal = object->getAppearance()->asSkeletalAppearance2())
                ready = static_cast<SkeletalAppearance2 *>(skeletal)->rebuildIfDirtyAndAvailable();
        if (compensate)
            scale = CuiWidget3d::animationScale(object, m_scaleMaxOverride);
        BoxExtent extent;
        computeObjectExtent(object, extent, false);
        if (extent.getBox().isEmpty())
            continue;
        const float mn[3] = { extent.getMin().x, extent.getMin().y, extent.getMin().z };
        const float mx[3] = { extent.getMax().x, extent.getMax().y, extent.getMax().z };
        float c[8][3];
        boxCorners(mn, mx, c);
        for (int k = 0; k < 8; ++k)
        {
            corners.push_back(scale * c[k][0]);
            corners.push_back(scale * c[k][1]);
            corners.push_back(scale * c[k][2]);
        }
    }
}

double Viewer::computeFitDistance(bool &ready)
{
    const X87::Rounder q;
    const double kPercentToFraction = static_cast<double>(0.01f);
    const double kHalf = 0.5;
    const double kOne = 1.0;
    // the horizontal and vertical fractions of the widget the FitRect covers, scaled by the deformation of the canvas
    const double fitH = q(q(static_cast<double>((m_fitRect.right - m_fitRect.left) * GetWidth()) * m_deformScale[0]) * kPercentToFraction);
    const double fitV = q(q(static_cast<double>((m_fitRect.bottom - m_fitRect.top) * GetHeight()) * m_deformScale[1]) * kPercentToFraction);
    const double angleV = q(q(static_cast<double>(m_camera->getVerticalFieldOfView()) * kHalf) / static_cast<double>(GetHeight()));
    const float tanV = F(std::tan(q(std::atan2(q(std::tan(angleV) * fitV), 1.0) * kOne)));
    const double angleH = q(q(static_cast<double>(m_camera->getHorizontalFieldOfView()) * kHalf) / static_cast<double>(GetWidth()));
    const double tanH = std::tan(q(std::atan2(q(std::tan(angleH) * fitH), 1.0) * kOne));
    const float invV = tanV != 0.0f ? F(q(1.0 / static_cast<double>(tanV))) : 0.0f;
    const float invH = tanH != 0.0 ? F(q(1.0 / tanH)) : 0.0f;

    // the orbit transform: identity, moved to the look-at target, yawed and pitched
    Transform t = Transform::identity;
    const Vector offset = CameraMath::rotateL2P_4361f0(t, m_lookAtTarget);
    t.matrix[0][3] = F(q(static_cast<double>(t.matrix[0][3]) + offset.x));
    t.matrix[1][3] = F(q(static_cast<double>(t.matrix[1][3]) + offset.y));
    t.matrix[2][3] = F(q(static_cast<double>(t.matrix[2][3]) + offset.z));
    t.yaw_l(m_yaw);
    t.pitch_l(m_pitch);

    std::vector<float> corners;                                                // the static, cleared on entry
    collectExtentCorners(corners, ready);
    float best = -100000.0f;                                                   // 0xc7c35000
    for (size_t i = 0; i + 2 < corners.size(); i += 3)
    {
        const double dx = q(static_cast<double>(corners[i]) - t.matrix[0][3]);
        const double dy = q(static_cast<double>(corners[i + 1]) - t.matrix[1][3]);
        const double dz = q(static_cast<double>(corners[i + 2]) - t.matrix[2][3]);
        // the point in the orbit frame (transposed rotation; z first in the machine code)
        const float x = F(q(q(q(t.matrix[2][0] * dz) + q(t.matrix[1][0] * dy)) + q(t.matrix[0][0] * dx)));
        const float y = F(q(q(q(t.matrix[2][1] * dz) + q(t.matrix[1][1] * dy)) + q(t.matrix[0][1] * dx)));
        const double z = q(q(q(t.matrix[2][2] * dz) + q(t.matrix[1][2] * dy)) + q(t.matrix[0][2] * dx));
        double a = q(static_cast<double>(y) * invV);
        if (y < 0.0f)
            a = -a;
        const float candidateV = F(q(a - z));
        if (best < candidateV)
            best = candidateV;
        double b = q(static_cast<double>(x) * invH);
        if (x < 0.0f)
            b = -b;
        const float candidateH = F(q(b - z));
        if (best < candidateH)
            best = candidateH;
    }
    return q(static_cast<double>(best) * m_fitDistanceFactor);
}

// ------------------------------------------------------------------------------------------------------------------------------------ camera state

void Viewer::setCameraYaw(float radians, bool stopRotation)
{
    m_yaw = CuiWidget3d::wrapAngle(radians);
    m_targetYaw = m_yaw;
    if (stopRotation)
        setRotateSpeed(0.0f);
}

void Viewer::setCameraTargetYaw(float radians, bool stopRotation)
{
    m_targetYaw = CuiWidget3d::wrapAngle(radians);
    if (stopRotation)
        setRotateSpeed(0.0f);
}

void Viewer::setCameraPitch(float radians)
{
    m_pitch = CuiWidget3d::wrapAngle(radians);
    m_targetPitch = m_pitch;
}

void Viewer::setCameraRoll(float radians)
{
    m_roll = CuiWidget3d::wrapAngle(radians);
}

void Viewer::setCameraLookAt(const Vector &lookAt, bool stopRotation)
{
    m_lookAt = lookAt;
    m_lookAtTarget = lookAt;
    if (stopRotation)
        setRotateSpeed(0.0f);
    setViewDirty(true);
}

// the camera's k axis (the third column of its rotation)
Vector Viewer::getCameraForward() const
{
    const Transform &t = m_camera->getTransform_o2p();
    return Vector(t.matrix[0][2], t.matrix[1][2], t.matrix[2][2]);
}

void Viewer::setCameraLookAtBone(const std::string &boneName)
{
    if (&boneName != &m_boneName)
        m_boneName = boneName;
    setCameraDirty(true);
    setViewDirty(true);
}

void Viewer::setFitRect(const UIRect &rect)
{
    m_fitRect = rect;
    setViewDirty(true);
}

void Viewer::setFitDistanceFactor(float factor)
{
    m_fitDistanceFactor = factor;
    setViewDirty(true);
}

void Viewer::setCameraLodBias(float bias)
{
    m_cameraLodBias = bias;
    setViewDirty(true);
}

void Viewer::setCameraLodBiasOverride(bool b)
{
    setFlag(F_LodBiasOverride, b);
    setViewDirty(true);
}

// `dirty` stamps the frame number; clearing only takes effect two frames after the last stamp (Graphics::getFrameNumber)
void Viewer::setViewDirty(bool dirty)
{
    const int frame = Graphics::getFrameNumber();
    if (dirty)
    {
        setFlag(F_ViewDirty, true);
        m_dirtyFrame = frame;
        return;
    }
    if (m_dirtyFrame + 2 < frame)
    {
        m_dirtyFrame = 0;
        setFlag(F_ViewDirty, false);
    }
}

void Viewer::setCameraDirty(bool dirty)
{
    const int frame = Graphics::getFrameNumber();
    if (dirty)
    {
        setFlag(F_CameraDirty, true);
        m_dirtyFrame = frame;
        return;
    }
    if (m_dirtyFrame + 2 < frame)
    {
        m_dirtyFrame = 0;
        setFlag(F_CameraDirty, false);
    }
}

// the maximum desired skeletal detail level (3, or 1 when an object's game object type is of 0x200000) and the pitch limit: the drag minimum unless an
// object is a building / installation or of the types 0x4000 / 5 / 0x2006 / 0x200b (then pi / 32 and the pitch is raised to it)
void Viewer::updatePitchLimit()
{
    m_maxDetailLevel = 3;
    bool wholeList = true;
    for (size_t i = 0; i < m_entries->size() && wholeList; ++i)
    {
        Object *const renderObject = (*m_entries)[i].renderObject.getPointer();
        if (!renderObject)
            continue;
        ClientObject *const clientObject = renderObject->asClientObject();
        if (!clientObject)
            continue;
        if (CuiWidget3d::isBuildingOrInstallation(clientObject))
            wholeList = false;
        else
        {
            const int type = clientObject->getGameObjectType();
            wholeList = !(GameObjectTypes::isTypeOf(type, GameObjectTypes::GOT_terminal) || GameObjectTypes::isTypeOf(type, GameObjectTypes::GOT_static) ||
                          type == GameObjectTypes::GOT_misc_crafting_station || type == GameObjectTypes::GOT_misc_furniture);
        }
        if (GameObjectTypes::isTypeOf(clientObject->getGameObjectType(), GameObjectTypes::GOT_jewelry))
            m_maxDetailLevel = 1;
    }
    if (wholeList)
    {
        m_pitchLimit = m_dragPitchMin;
        return;
    }
    m_pitchLimit = 0.09817477f;                                                // pi / 32
    const float pitch = (m_pitchLimit < m_pitch) ? m_pitch : m_pitchLimit;
    m_targetPitch = pitch;
    m_pitch = pitch;
}

void Viewer::updateCameraTransform(bool forPicking)
{
    const X87::Rounder q;
    m_camera->resetRotateTranslate_o2p();                                      // positionAndRotationChanged
    Object *const last = getLastRenderObject();
    if (!last)
        return;

    if (m_flags & F_CameraDirty)
    {
        Appearance *const appearance = last->getAppearance();
        bool ready = true;
        bool tail = false;
        if (m_boneName.empty())
        {
            if (m_flags & F_LookAtCenter)
            {
                if (appearance)
                {
                    BoxExtent extent;
                    computeObjectExtent(last, extent, false);
                    m_lookAtTarget = extent.getSphere().getCenter();          // the BoxExtent's sphere centre (+8)
                }
                tail = true;
            }
        }
        else
        {
            if (appearance)
                if (void *const skeletalPointer = appearance->asSkeletalAppearance2())
                {
                    SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(skeletalPointer);
                    int index = 0;
                    bool found = false;
                    ready = skeletal->rebuildIfDirtyAndAvailable();
                    Skeleton *const skeleton = skeletal->getDisplayLodSkeleton();
                    if (skeleton)
                    {
                        TemporaryCrcString boneName(m_boneName.c_str(), true);
                        skeleton->findTransformIndex(boneName, &index, &found);
                    }
                    if (found && index >= 0)
                    {
                        const Transform &bone = skeleton->getJointToRootTransformArray()[index];
                        m_lookAtTarget = Vector(bone.matrix[0][3], bone.matrix[1][3], bone.matrix[2][3]);
                    }
                }
            tail = true;
        }
        if (tail)
        {
            if (!(m_flags & F_LookAtCenter))
            {
                if (m_flags & F_LookAtBoneOnlyY)
                {
                    m_lookAtTarget.z = 0.0f;
                    m_lookAtTarget.x = 0.0f;
                }
                if (m_flags & F_CompensateScale)
                {
                    const double s = CuiWidget3d::animationScale(last, m_scaleMaxOverride);
                    m_lookAtTarget.x = F(q(s * m_lookAtTarget.x));
                    m_lookAtTarget.y = F(q(s * m_lookAtTarget.y));
                    m_lookAtTarget.z = F(q(s * m_lookAtTarget.z));
                }
            }
            if (m_flags & F_ForceTarget)
                m_lookAt = m_lookAtTarget;
        }
        setCameraDirty(!ready);
    }

    if (m_flags & F_TransformToObject)
        m_camera->setTransform_o2p(last->getTransform_o2w());                  // the copy + positionAndRotationChanged
    Vector offset;
    if (!forPicking)
    {
        // the inlined rotation of the look-at point by the camera's (reset or object) rotation
        const Transform &t = m_camera->getTransform_o2p();
        const double x = m_lookAt.x, y = m_lookAt.y, z = m_lookAt.z;
        offset = Vector(F(q(q(q(x * t.matrix[0][0]) + q(t.matrix[0][1] * y)) + q(t.matrix[0][2] * z))),
                        F(q(q(q(t.matrix[1][1] * y) + q(t.matrix[1][0] * x)) + q(t.matrix[1][2] * z))),
                        F(q(q(q(t.matrix[2][1] * y) + q(t.matrix[2][0] * x)) + q(t.matrix[2][2] * z))));
    }
    else
        offset = CameraMath::rotateL2P_4361f0(m_camera->getTransform_o2p(), m_lookAtTarget);
    m_camera->move_p(offset);
    if (m_yaw != 0.0f)
        m_camera->yaw_o(m_yaw);
    if (m_pitch != 0.0f)
        m_camera->pitch_o(m_pitch);
    if (m_roll != 0.0f)
        m_camera->roll_o(m_roll);
}

void Viewer::updateCamera()
{
    const X87::Rounder q;
    updateCameraTransform(true);
    bool ready = true;
    if (!(m_flags & F_AutoZoom))
        m_targetDistance = m_fitDistanceFactor;
    else
    {
        const double distance = q(computeFitDistance(ready) + static_cast<double>(0.2f));
        if (!(m_flags & F_AutoZoomOutOnly) || (m_flags & F_RecomputeCamera))
            m_targetDistance = F(distance);
        else if (distance > m_targetDistance)
            m_targetDistance = F(distance);
        if (!ready)
            m_targetDistance = 0.0f;
    }

    // the view direction through the centre of the FitRect
    // improvement uiScale (UiScale.h): the widget-local point in interface pixels -> window pixels, as m_renderRect (100 %: the same)
    const int px = UiScale::edgeToPixels(UIFtol(q(static_cast<double>((m_fitRect.right + m_fitRect.left) * GetWidth()) * static_cast<double>(0.005f))));
    const int py = UiScale::edgeToPixels(UIFtol(q(static_cast<double>((m_fitRect.bottom + m_fitRect.top) * GetHeight()) * static_cast<double>(0.005f))));
    const Vector dir = m_camera->reverseProjectInViewportSpace((m_renderRect.left + px) - m_camera->getViewportX0(), (m_renderRect.top + py) - m_camera->getViewportY0());
    m_mouseYaw = F(-std::atan2(static_cast<double>(dir.x), static_cast<double>(dir.z)));
    const double horizontal = q(std::sqrt(q(q(static_cast<double>(dir.z) * dir.z) + q(static_cast<double>(dir.x) * dir.x))));
    m_mousePitch = F(-std::atan2(-static_cast<double>(dir.y), horizontal));
    if (m_flags & F_ForceTarget)
        m_distance = m_targetDistance;
    setFlag(F_RecomputeCamera, false);
    setViewDirty(!ready);
    setCameraDirty(!ready);
    updateClipPlanes();
}

// near / far planes around the world boxes of every shown object (0.1 / 1024 without one; near within 0.01 .. 2, far at least near + 1 and at most 16384)
void Viewer::updateClipPlanes()
{
    const X87::Rounder q;
    const int count = m_renderList->getNumberOfObjects();
    AxialBox total;
    for (int i = 0; i < count; ++i)
    {
        Object *const object = m_renderList->getObject(i);
        if (!object || !object->getAppearance())
            continue;
        const AxialBox box = object->getTangibleExtent();
        if (box.isEmpty())
            continue;
        for (int corner = 0; corner < 8; ++corner)
        {
            const Vector c = axialCorner(box, corner);
            const double x = c.x, y = c.y, z = c.z;
            const Transform &t = object->getTransform_o2w();
            const float wz = F(q(q(q(q(z * t.matrix[2][2]) + q(y * t.matrix[2][1])) + q(x * t.matrix[2][0])) + t.matrix[2][3]));
            const float wy = F(q(q(q(q(z * t.matrix[1][2]) + q(y * t.matrix[1][1])) + q(x * t.matrix[1][0])) + t.matrix[1][3]));
            const float wx = F(q(q(q(q(z * t.matrix[0][2]) + q(y * t.matrix[0][1])) + q(x * t.matrix[0][0])) + t.matrix[0][3]));
            total.add(Vector(wx, wy, wz));
        }
    }
    if (total.isEmpty())
    {
        m_camera->setNearPlane(0.1f);
        m_camera->setFarPlane(1024.0f);
        return;
    }
    // the half diagonal of the box (max - min * (1 / 2), the squared length, z first)
    const Vector half(F(q(static_cast<double>(F(q(static_cast<double>(total.getMax().x) - total.getMin().x))) * 0.5)),
                      F(q(static_cast<double>(F(q(static_cast<double>(total.getMax().y) - total.getMin().y))) * 0.5)),
                      F(q(static_cast<double>(F(q(static_cast<double>(total.getMax().z) - total.getMin().z))) * 0.5)));
    const double radius = q(std::sqrt(q(q(q(static_cast<double>(half.z) * half.z) + q(static_cast<double>(half.x) * half.x)) + q(static_cast<double>(half.y) * half.y))));
    const double nearDistance = q(q(static_cast<double>(m_distance) - radius) * 0.5);
    float nearPlane;
    if (nearDistance < static_cast<double>(0.01f))
        nearPlane = 0.01f;
    else if (nearDistance > 2.0)
        nearPlane = 2.0f;
    else
        nearPlane = F(nearDistance);
    float farPlane = F(q(radius + m_distance));
    const double minimumFar = q(static_cast<double>(nearPlane) + 1.0);
    if (farPlane < minimumFar)
        farPlane = F(minimumFar);
    else if (farPlane > 16384.0f)
        farPlane = 16384.0f;
    m_camera->setNearPlane(nearPlane);
    m_camera->setFarPlane(farPlane);
}

// ------------------------------------------------------------------------------------------------------------------------------------ picking and projection

bool Viewer::computePickRay(const UIPoint &point, Vector &start, Vector &end)
{
    const X87::Rounder q;
    const int width = m_renderRect.right - m_renderRect.left;
    const int height = m_renderRect.bottom - m_renderRect.top;
    if (width <= 0 || height <= 0)
        return false;
    m_camera->setViewport(m_renderRect.left, m_renderRect.top, width, height);
    start = m_camera->getTransform_o2w().getPosition_p();
    // improvement uiScale: `point` is widget-local in interface pixels, m_renderRect in window pixels (100 %: the v1.0 sum)
    const int pointX = UiScale::edgeToPixels(static_cast<int>(point.x));
    const int pointY = UiScale::edgeToPixels(static_cast<int>(point.y));
    const Vector d = m_camera->reverseProjectInViewportSpace((pointX + m_renderRect.left) - m_camera->getViewportX0(), (pointY + m_renderRect.top) - m_camera->getViewportY0());
    const Transform &t = m_camera->getTransform_o2w();
    const double dx = d.x, dy = d.y, dz = d.z;
    const double x = q(q(q(dz * t.matrix[0][2]) + q(dy * t.matrix[0][1])) + q(dx * t.matrix[0][0]));
    const double y = q(q(q(dz * t.matrix[1][2]) + q(dy * t.matrix[1][1])) + q(dx * t.matrix[1][0]));
    const float z = F(q(q(q(dz * t.matrix[2][2]) + q(dy * t.matrix[2][1])) + q(dx * t.matrix[2][0])));
    const double kFar = 10000.0;
    const float x10000 = F(q(x * kFar));
    end.x = F(q(static_cast<double>(x10000) + start.x));
    end.y = F(q(q(y * kFar) + start.y));
    end.z = F(q(q(static_cast<double>(z) * kFar) + start.z));
    Graphics::setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(), 0.0f, 1.0f);
    return true;
}

// the ray of against the extent of every client object of the render list; the distance compared is the one between the hit point in the OBJECT's
// space and the ray start in world space (as the original computes it), the closest one wins (initial limit 100000)
Object *Viewer::pickObject(const UIPoint &point)
{
    const X87::Rounder q;
    Vector start, end;
    if (!computePickRay(point, start, end))
        return nullptr;
    Object *best = nullptr;
    float bestDistance = 100000.0f;
    const int count = m_renderList->getNumberOfObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const object = m_renderList->getObject(i);
        if (!object)
            continue;
        ClientObject *const clientObject = object->asClientObject();
        if (!clientObject || !clientObject->getAppearance())
            continue;
        const Transform &t = clientObject->getTransform_o2w();
        const auto toLocal = [&](const Vector &v) {                            // the transposed rotation of (v - position), x / y / z rows of the inverse
            const double dx = q(static_cast<double>(v.x) - t.matrix[0][3]);
            const double dy = q(static_cast<double>(v.y) - t.matrix[1][3]);
            const double dz = q(static_cast<double>(v.z) - t.matrix[2][3]);
            return Vector(F(q(q(q(dx * t.matrix[0][0]) + q(dy * t.matrix[1][0])) + q(dz * t.matrix[2][0]))),
                          F(q(q(q(dx * t.matrix[0][1]) + q(dy * t.matrix[1][1])) + q(dz * t.matrix[2][1]))),
                          F(q(q(q(dx * t.matrix[0][2]) + q(dy * t.matrix[1][2])) + q(dz * t.matrix[2][2]))));
        };
        const Vector begin = toLocal(start);
        const Vector finish = toLocal(end);
        const Extent *const extent = clientObject->getAppearance()->getExtent();
        float time = 0.0f;
        if (!extent || !extent->intersect(begin, finish, &time))
            continue;
        const double hx = q(q(q(q(static_cast<double>(finish.x) - begin.x) * time) + begin.x) - start.x);
        const double hy = q(q(q(q(static_cast<double>(finish.y) - begin.y) * time) + begin.y) - start.y);
        const double hz = q(q(q(q(static_cast<double>(finish.z) - begin.z) * time) + begin.z) - start.z);
        const double distance = q(q(q(hx * hx) + q(hy * hy)) + q(hz * hz));
        if (!best || !(bestDistance <= distance))
        {
            best = clientObject;
            bestDistance = F(distance);
        }
    }
    return best;
}

bool Viewer::projectObjectPoint(Object *object, const float point[3], UIPoint &out)
{
    const X87::Rounder q;
    if (!m_renderList->find(object))
        return false;
    const int width = m_renderRect.right - m_renderRect.left;
    const int height = m_renderRect.bottom - m_renderRect.top;
    if (width <= 0 || height == 0 || height < 0)
        return false;
    m_camera->setViewport(m_renderRect.left, m_renderRect.top, width, height);
    const Transform &o = object->getTransform_o2w();
    const double p0 = point[0], p1 = point[1], p2 = point[2];
    const float wx = F(q(q(q(q(o.matrix[0][1] * p1) + q(o.matrix[0][2] * p2)) + q(o.matrix[0][0] * p0)) + o.matrix[0][3]));
    const float wy = F(q(q(q(q(o.matrix[1][0] * p0) + q(o.matrix[1][1] * p1)) + q(o.matrix[1][2] * p2)) + o.matrix[1][3]));
    const float wz = F(q(q(q(q(o.matrix[2][0] * p0) + q(o.matrix[2][1] * p1)) + q(o.matrix[2][2] * p2)) + o.matrix[2][3]));
    const Transform &c = m_camera->getTransform_o2w();
    const double dx = F(q(static_cast<double>(wx) - c.matrix[0][3]));
    const double dy = F(q(static_cast<double>(wy) - c.matrix[1][3]));
    const double dz = F(q(static_cast<double>(wz) - c.matrix[2][3]));
    const Vector inCamera(F(q(q(q(dz * c.matrix[2][0]) + q(dy * c.matrix[1][0])) + q(dx * c.matrix[0][0]))),
                          F(q(q(q(dz * c.matrix[2][1]) + q(dy * c.matrix[1][1])) + q(dx * c.matrix[0][1]))),
                          F(q(q(q(dz * c.matrix[2][2]) + q(dy * c.matrix[1][2])) + q(dx * c.matrix[0][2]))));
    float x = 0.0f, y = 0.0f;
    const bool visible = m_camera->projectInCameraSpace(inCamera, &x, &y, nullptr, true);
    Graphics::setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(), 0.0f, 1.0f);
    if (!visible)
        return false;
    out.x = UIFtol(q(static_cast<double>(x) - static_cast<double>(m_renderRect.left)));
    out.y = UIFtol(q(static_cast<double>(y) - static_cast<double>(m_renderRect.top)));
    out.x = UiScale::edgeToInterface(static_cast<int>(out.x));              // improvement uiScale: window pixels -> widget-local interface pixels (100 %: out)
    out.y = UiScale::edgeToInterface(static_cast<int>(out.y));
    return true;
}
