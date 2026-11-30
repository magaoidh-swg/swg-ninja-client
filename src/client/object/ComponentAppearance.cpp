// ComponentAppearance.cpp -- see ComponentAppearance.h.
#include "ComponentAppearance.h"

#include "AppearanceAccess.h"
#include "AxialBox.h"
#include "BoxExtent.h"
#include "ClientObjectServices.h"
#include "ComponentAppearanceTemplate.h"
#include "ObjectExternals.h"
#include "ObjectList.h"
#include "Object.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "X87Precision.h"

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // the eight corners of an axial box in the order of the switch
    Vector corner(const AxialBox &box, int index)
    {
        const Vector &mn = box.getMin();
        const Vector &mx = box.getMax();
        switch (index)
        {
            case 0: return Vector(mn.x, mn.y, mn.z);
            case 1: return Vector(mx.x, mn.y, mn.z);
            case 2: return Vector(mn.x, mn.y, mx.z);
            case 3: return Vector(mx.x, mn.y, mx.z);
            case 4: return Vector(mn.x, mx.y, mn.z);
            case 5: return Vector(mx.x, mx.y, mn.z);
            case 6: return Vector(mn.x, mx.y, mx.z);
            default: return Vector(mx.x, mx.y, mx.z);
        }
    }
}

ComponentAppearance::ComponentAppearance(const ComponentAppearanceTemplate *appearanceTemplate)
: Appearance(appearanceTemplate),
  m_extentPending(true),
  m_dpvsObject(nullptr),
  m_objectList(nullptr)
{
    const int count = appearanceTemplate->getNumberOfParts();
    m_objectList = new ObjectList(count);
    for (int i = 0; i < count; ++i)
    {
        Object *const object = new Object;
        ClientObjectHost::get().renderWorldAddObjectNotification(object);
        object->setAppearance(appearanceTemplate->getPartAppearanceTemplate(i)->createAppearance());
        m_objectList->addObject(object);
    }

    DPVS::Model *const model = createTestModel(appearanceTemplate);
    m_dpvsObject = ClientObjectDpvs::createObject(this, model);
    ClientObjectDpvs::release(model);
    ClientObjectDpvs::setProperty(m_dpvsObject, 1, false);
    for (int i = 0; i < count; ++i)
        ClientObjectDpvs::setVisibilityParent(AppearanceDpvsAccess::get(m_objectList->getObject(i)->getAppearance()), m_dpvsObject);
}

ComponentAppearance::~ComponentAppearance()
{
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
    m_objectList->removeAll(true);
    delete m_objectList;
    m_objectList = nullptr;
}

const ComponentAppearanceTemplate *ComponentAppearance::getComponentAppearanceTemplate() const
{
    return static_cast<const ComponentAppearanceTemplate *>(getAppearanceTemplate());
}

DPVS::Model *ComponentAppearance::createTestModel(const ComponentAppearanceTemplate *appearanceTemplate)
{
    if (!appearanceTemplate)
        return nullptr;
    DPVS::Model *model = appearanceTemplate->getTestModel();
    if (!model)
    {
        BoxExtent *const extent = createExtent();
        if (!extent)
            return ClientObjectDpvs::getEmptyModel();
        const_cast<ComponentAppearanceTemplate *>(appearanceTemplate)->setExtent(ObjectExternals::hooks().extentFetch(extent));
        m_extentPending = false;
        model = ClientObjectDpvs::createBoxModel(extent->getBox());
        appearanceTemplate->setTestModel(model);
    }
    return model;
}

bool ComponentAppearance::isLoaded() const
{
    for (int i = 0; i < m_objectList->getNumberOfObjects(); ++i)
        if (!m_objectList->getObject(i)->getAppearance()->isLoaded())                  // slot 1
            return false;
    return true;
}

bool ComponentAppearance::implementsCollide() const
{
    return true;
}

const Extent *ComponentAppearance::getExtent() const
{
    return getAppearanceTemplate()->getExtent();
}

DPVS::Object *ComponentAppearance::getDpvsObject() const
{
    return m_dpvsObject;
}

const IndexedTriangleList *ComponentAppearance::getRadarShape() const
{
    return getComponentAppearanceTemplate()->getRadarShape();
}

void *ComponentAppearance::asComponentAppearance() { return this; }
const void *ComponentAppearance::asComponentAppearance() const { return this; }

void ComponentAppearance::setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha)
{
    for (int i = 0; i < m_objectList->getNumberOfObjects(); ++i)
    {
        Appearance *const appearance = m_objectList->getObject(i)->getAppearance();
        if (appearance)
            appearance->setAlpha(opaqueEnabled, opaqueAlpha, alphaEnabled, alphaAlpha);   // slot 9
    }
}

// every part is placed at (component transform * part transform) and rendered
void ComponentAppearance::objectListCameraRender() const
{
    const ComponentAppearanceTemplate *const appearanceTemplate = getComponentAppearanceTemplate();
    for (int i = 0; i < m_objectList->getNumberOfObjects(); ++i)
    {
        Appearance *const appearance = const_cast<Object *>(m_objectList->getObject(i))->getAppearance();
        if (appearance)
        {
            Transform transform(Transform::IF_none);
            transform.multiply(getTransform_w(), appearanceTemplate->getPartTransform(i));
            appearance->setTransform_w(transform);
            appearance->objectListCameraRender();                                            // slot 24
        }
    }
}

void ComponentAppearance::addToWorld()
{
    m_objectList->addToWorld();
    Appearance::addToWorld();
}

void ComponentAppearance::removeFromWorld()
{
    m_objectList->removeFromWorld();
    Appearance::removeFromWorld();
}

void ComponentAppearance::setTexture(uint32_t tag, const Texture &texture)
{
    for (int i = 0; i < m_objectList->getNumberOfObjects(); ++i)
    {
        Appearance *const appearance = m_objectList->getObject(i)->getAppearance();
        if (appearance)
            appearance->setTexture(tag, texture);                                      // slot 25
    }
}

void ComponentAppearance::setShadowBlobAllowed()
{
    Appearance::setShadowBlobAllowed();
    for (int i = 0; i < m_objectList->getNumberOfObjects(); ++i)
    {
        Appearance *const appearance = m_objectList->getObject(i)->getAppearance();
        if (appearance)
            appearance->setShadowBlobAllowed();                                        // slot 26
    }
}

// parts follow the owner: attached to it (as attached, not child, objects) or, without an owner, detached
void ComponentAppearance::setOwner(Object *newOwner)
{
    Appearance::setOwner(newOwner);
    const ComponentAppearanceTemplate *const appearanceTemplate = getComponentAppearanceTemplate();
    const int count = m_objectList->getNumberOfObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const object = m_objectList->getObject(i);
        if (!newOwner)
        {
            if (object->getAttachedTo())
                object->detachFromObjectKeepCell();                                    // Object slot 14
        }
        else
            object->attachToObject_p(newOwner, false);
        object->setTransform_o2p(appearanceTemplate->getPartTransform(i));             // copy + positionAndRotationChanged (slot 22)
    }
}

// the first alter after creation tries to finish the test model
float ComponentAppearance::alter(float time)
{
    if (m_extentPending)
        updateTestModel();
    Appearance::alter(time);                                                           // the result is dropped
    m_objectList->prepareToAlter();
    return m_objectList->alter(time);
}

void ComponentAppearance::updateTestModel()
{
    if (!m_extentPending)
        return;
    const ComponentAppearanceTemplate *const appearanceTemplate = getComponentAppearanceTemplate();
    DPVS::Model *const existing = appearanceTemplate->getTestModel();
    if (existing)
    {
        const BoxExtent *const boxExtent = dynamic_cast<const BoxExtent *>(appearanceTemplate->getExtent());
        DPVS::Model *const model = boxExtent ? ClientObjectDpvs::createBoxModel(boxExtent->getBox()) : nullptr;
        ClientObjectDpvs::setTestModel(m_dpvsObject, model);
        ClientObjectDpvs::release(model);
        m_extentPending = false;
        ClientObjectDpvs::release(existing);
        return;
    }
    BoxExtent *const extent = createExtent();
    if (extent)
    {
        const_cast<ComponentAppearanceTemplate *>(appearanceTemplate)->setExtent(ObjectExternals::hooks().extentFetch(extent));
        m_extentPending = false;
        DPVS::Model *const model = ClientObjectDpvs::createBoxModel(extent->getBox());
        appearanceTemplate->setTestModel(model);
        ClientObjectDpvs::setTestModel(m_dpvsObject, model);
        ClientObjectDpvs::release(model);
    }
}

// the union of the parts' extents moved by the parts' translations (rotations are ignored, like the original)
BoxExtent *ComponentAppearance::createExtent()
{
    if (!isLoaded())
        return nullptr;

    BoxExtent *const box = new BoxExtent;                                              // the box starts empty
    const ComponentAppearanceTemplate *const appearanceTemplate = getComponentAppearanceTemplate();
    bool any = false;
    const int count = m_objectList->getNumberOfObjects();
    for (int i = 0; i < count; ++i)
    {
        Appearance *const appearance = m_objectList->getObject(i)->getAppearance();
        const Transform &partTransform = appearanceTemplate->getPartTransform(i);
        const float px = partTransform.matrix[0][3];
        const float py = partTransform.matrix[1][3];
        const float pz = partTransform.matrix[2][3];
        const Extent *const extent = appearance->getExtent();                          // slot 5
        if (!extent)
            continue;
        const BoxExtent *const boxExtent = dynamic_cast<const BoxExtent *>(extent);
        Vector a, b;
        if (!boxExtent)
        {
            const Sphere &sphere = extent->getSphere();
            const float radius = sphere.getRadius();
            a = Vector((sphere.getCenter().x - radius) + px, (sphere.getCenter().y - radius) + py, (sphere.getCenter().z - radius) + pz);
            b = Vector(radius + sphere.getCenter().x + px, radius + sphere.getCenter().y + py, radius + sphere.getCenter().z + pz);
        }
        else
        {
            a = Vector(px + boxExtent->getMin().x, py + boxExtent->getMin().y, pz + boxExtent->getMin().z);
            b = Vector(px + boxExtent->getMax().x, py + boxExtent->getMax().y, pz + boxExtent->getMax().z);
        }
        box->updateMinAndMax(a);
        box->updateMinAndMax(b);
        any = true;
    }
    if (!any)
        box->setBox(AxialBox(Vector(-1.0f, -1.0f, -1.0f), Vector(1.0f, 1.0f, 1.0f)));  // -xyz111 .. xyz111 (setBox also recomputes the sphere, as the final step does)
    box->calculateCenterAndRadius();
    return box;
}

// union of the parts' tangible extents (the eight corners of each, moved by the part object's transform)
AxialBox ComponentAppearance::getTangibleExtent() const
{
    const X87::Rounder rd;
    AxialBox result;
    if (isLoaded())
    {
        for (int i = 0; i < m_objectList->getNumberOfObjects(); ++i)
        {
            const Object *const object = m_objectList->getObject(i);
            const AxialBox partBox = object->getTangibleExtent();
            if (!partBox.isEmpty())
            {
                const Transform &t = object->getTransform_o2p();
                const float (*m)[4] = t.matrix;
                for (int c = 0; c < 8; ++c)
                {
                    const Vector v = corner(partBox, c);
                    // the original's x87 evaluation order
                    const Vector moved(f(rd(rd(rd(rd(d(v.y) * m[0][1]) + rd(d(v.x) * m[0][0])) + rd(d(v.z) * m[0][2])) + m[0][3])),
                                       f(rd(rd(rd(rd(d(v.z) * m[1][2]) + rd(d(v.y) * m[1][1])) + rd(d(v.x) * m[1][0])) + m[1][3])),
                                       f(rd(rd(rd(rd(d(v.x) * m[2][0]) + rd(d(v.z) * m[2][2])) + rd(d(v.y) * m[2][1])) + m[2][3])));
                    result.add(moved);
                }
            }
        }
    }
    return result;
}

// the ray is moved into every part's frame, the nearest hit is mapped back
bool ComponentAppearance::collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfoPointer) const
{
    const ComponentAppearanceTemplate *const appearanceTemplate = getComponentAppearanceTemplate();
    if (!appearanceTemplate)
        return false;

    const X87::Rounder rd;
    CollisionInfo &info = *static_cast<CollisionInfo *>(collisionInfoPointer);
    info.m_point = end_o;
    bool hit = false;
    const int count = m_objectList->getNumberOfObjects();
    for (int i = 0; i < count; ++i)
    {
        Object *const object = const_cast<Object *>(m_objectList->getObject(i));
        const Transform &t = appearanceTemplate->getPartTransform(i);
        const float *const m = &t.matrix[0][0];

        // The original's x87 evaluation order is kept: the differences are stored as
        // floats, every product / sum is rounded to the precision control and only the resulting components are stored
        const float sx = start_o.x - m[3];
        const float sy = start_o.y - m[7];
        const float sz = start_o.z - m[0xb];
        const Vector localStart(f(rd(rd(rd(d(sx) * m[0]) + rd(d(sz) * m[8])) + rd(d(sy) * m[4]))),
                                f(rd(rd(rd(d(sx) * m[1]) + rd(d(sz) * m[9])) + rd(d(sy) * m[5]))),
                                f(rd(rd(rd(d(sx) * m[2]) + rd(d(sz) * m[10])) + rd(d(sy) * m[6]))));

        const float ex = info.m_point.x - m[3];
        const float ey = info.m_point.y - m[7];
        const float ez = info.m_point.z - m[0xb];
        const Vector localEnd(f(rd(rd(rd(d(ex) * m[0]) + rd(d(ez) * m[8])) + rd(d(ey) * m[4]))),
                              f(rd(rd(rd(d(ex) * m[1]) + rd(d(ez) * m[9])) + rd(d(ey) * m[5]))),
                              f(rd(rd(rd(d(ex) * m[2]) + rd(d(ez) * m[10])) + rd(d(ey) * m[6]))));

        Appearance *const appearance = object ? object->getAppearance() : nullptr;
        if (appearance && appearance->collide(localStart, localEnd, collideParameters, collisionInfoPointer))   // slot 3
        {
            hit = true;
            const float px = info.m_point.x;
            const float py = info.m_point.y;
            const float pz = info.m_point.z;
            info.m_point = Vector(f(rd(rd(rd(rd(d(m[1]) * py) + rd(d(m[0]) * px)) + rd(d(m[2]) * pz)) + m[3])),
                                  f(rd(rd(rd(rd(d(m[5]) * py) + rd(d(px) * m[4])) + rd(d(pz) * m[6])) + m[7])),
                                  f(rd(rd(rd(rd(d(m[9]) * py) + rd(d(px) * m[8])) + rd(d(pz) * m[10])) + m[0xb])));
            const float nx = info.m_normal.x;
            const float ny = info.m_normal.y;
            const float nz = info.m_normal.z;
            info.m_normal = Vector(f(rd(rd(rd(d(nx) * m[0]) + rd(d(nz) * m[2])) + rd(d(ny) * m[1]))),
                                   f(rd(rd(rd(d(nz) * m[6]) + rd(d(ny) * m[5])) + rd(d(nx) * m[4]))),
                                   f(rd(rd(rd(d(nz) * m[10]) + rd(d(ny) * m[9])) + rd(d(nx) * m[8]))));
        }
    }
    return hit;
}
