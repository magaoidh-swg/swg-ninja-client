// see ClientStaticRadialFloraManager.h.  Addresses are those.
#include "ClientStaticRadialFloraManager.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "BaseExtent.h"
#include "DebugFlags.h"
#include "Extent.h"
#include "FileName.h"
#include "Object.h"
#include "Random.h"
#include "RenderWorld.h"
#include "ShaderPrimitiveSorter.h"
#include "Camera.h"
#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    // the part of CollisionInfo the flora code reads and writes (the sharedCollision class is opaque here): +0 object, +4 point, +0x10 normal, +0x1c distance
    struct FloraCollisionInfo
    {
        const Object *object;
        Vector        point;
        Vector        normal;
        float         distance;
    };
    static_assert(sizeof(FloraCollisionInfo) == 0x20, "CollisionInfo is 8 words");

    // CollideParameters::cms_default: quality 0, type 0
    struct DefaultCollideParameters { int quality; int type; };
    const DefaultCollideParameters s_defaultCollideParameters = { 0, 0 };

    const float kPiTimes2 = 6.2831855f;

    // DebugFlags "ClientTerrain/noRenderStaticFlora" and "renderDetailLevel"
    bool s_disableRender = false;
    bool s_renderDetailLevel = false;

    inline FloraCollisionInfo &info(CollisionInfo &result) { return reinterpret_cast<FloraCollisionInfo &>(result); }

    Vector divideByScale(const Vector &v, const Vector &scale) { return Vector(v.x / scale.x, v.y / scale.y, v.z / scale.z); }
}

// =====================================================================================================================================
// StaticFloraNode: one appearance template of the flora with a cache of unused appearances
// =====================================================================================================================================

class ClientStaticRadialFloraManager::StaticFloraNode
{
public:
    explicit StaticFloraNode(const ProceduralTerrainAppearance::StaticFloraData &staticFloraData)
    : m_staticFloraData(staticFloraData), m_appearanceTemplate(nullptr)
    {
        FileName baseName(FileName::P_appearance, staticFloraData.familyChildData->appearance.c_str(), nullptr);
        baseName.stripPathAndExt();
        const FileName aptName(FileName::P_appearance, baseName.getString(), "apt");
        if (AppearanceTemplateList::fileExists(aptName.getString()))
            m_appearanceTemplate = AppearanceTemplateList::fetch(aptName.getString());
        else
        {
            const FileName satName(FileName::P_appearance, baseName.getString(), "sat");
            if (AppearanceTemplateList::fileExists(satName.getString()))
                m_appearanceTemplate = AppearanceTemplateList::fetch(satName.getString());
            else
            {
                const FileName prtName(FileName::P_appearance, baseName.getString(), "prt");
                if (AppearanceTemplateList::fileExists(prtName.getString()))
                    m_appearanceTemplate = AppearanceTemplateList::fetch(prtName.getString());
                else
                    m_appearanceTemplate = AppearanceTemplateList::fetch("appearance/defaultappearance.apt");
            }
        }
    }

    ~StaticFloraNode()
    {
        while (!m_appearanceList.empty())
        {
            delete m_appearanceList.back();
            m_appearanceList.pop_back();
        }
        if (m_appearanceTemplate)
        {
            AppearanceTemplateList::release(m_appearanceTemplate);
            m_appearanceTemplate = nullptr;
        }
    }

    const ProceduralTerrainAppearance::StaticFloraData &getStaticFloraData() const { return m_staticFloraData; }

    Appearance *createAppearance() const
    {
        if (m_appearanceList.empty())
            return m_appearanceTemplate->createAppearance();
        Appearance *const appearance = m_appearanceList.back();
        m_appearanceList.pop_back();
        return appearance;
    }
    void destroyAppearance(Appearance *appearance) const { m_appearanceList.push_back(appearance); }

private:
    StaticFloraNode(const StaticFloraNode &);
    StaticFloraNode &operator=(const StaticFloraNode &);

    const ProceduralTerrainAppearance::StaticFloraData m_staticFloraData;
    mutable std::vector<Appearance *>                   m_appearanceList;
    const AppearanceTemplate                           *m_appearanceTemplate;
};

// =====================================================================================================================================
// StaticRadialNode: a radial node that carries one Object
// =====================================================================================================================================

class ClientStaticRadialFloraManager::StaticRadialNode : public ClientRadialFloraManager::RadialNode
{
public:
    StaticRadialNode() : RadialNode(), m_object(new Object), m_deltaDirection(0.0f), m_scale(0.0f), m_staticFloraNode(nullptr), m_oldJ(Vector::unitY) {}
    virtual ~StaticRadialNode() { delete m_object; m_staticFloraNode = nullptr; }

    virtual void enabledChanged()
    {
        if (m_manager->isEnabled())
        {
            if (getHasFlora())
            {
                if (!m_object->isInWorld())
                    m_object->addToWorld();                                                                     // vtable +0xc? (slot 2 addToWorld)
            }
            else if (m_object->isInWorld())
                m_object->removeFromWorld();
        }
        else if (getHasFlora() && m_object->isInWorld())
            m_object->removeFromWorld();
    }
    virtual const Vector getPosition() const { return m_object->getPosition_w(); }
    virtual void setPosition(const Vector &position) { m_object->setPosition_p(position); }
    virtual bool shouldFloat() const { return m_staticFloraNode->getStaticFloraData().floats; }
    virtual bool shouldAlignToTerrain() const { return m_staticFloraNode->getStaticFloraData().familyChildData->alignToTerrain; }
    virtual const Transform &getTransform() const { return m_object->getTransform_o2w(); }
    virtual void setTransform(const Transform &transform)
    {
        m_object->setTransform_o2p(transform);
        m_oldJ = transform.getLocalFrameJ_p();
    }
    virtual void setHasFlora(bool hasFlora)
    {
        RadialNode::setHasFlora(hasFlora);
        if (m_manager->isEnabled())
        {
            if (!getHasFlora() && m_object->isInWorld())
                m_object->removeFromWorld();
            if (getHasFlora() && !m_object->isInWorld())
                m_object->addToWorld();
        }
    }

    void alter(float time)
    {
        if (getHasFlora() && m_object)
            m_object->alter(time);
    }
    void draw() const
    {
        if (!getHasFlora())
            return;
        const float alpha = getAlpha();
        m_object->getAppearance()->setAlpha(true, alpha, true, alpha);
    }

    StaticFloraNode *getStaticFloraNode() { return m_staticFloraNode; }
    const StaticFloraNode *getStaticFloraNode() const { return m_staticFloraNode; }
    void setStaticFloraNode(StaticFloraNode *staticFloraNode) { m_staticFloraNode = staticFloraNode; }

    Object *const m_object;               // +0x18
    float         m_deltaDirection;       // +0x1c
    float         m_scale;                // +0x20 (never used)

private:
    StaticRadialNode(const StaticRadialNode &);
    StaticRadialNode &operator=(const StaticRadialNode &);

    StaticFloraNode *m_staticFloraNode;   // +0x24
    Vector           m_oldJ;              // +0x28
};

// =====================================================================================================================================
// the manager
// =====================================================================================================================================

void ClientStaticRadialFloraManager::install()
{
    DebugFlags::registerFlag(s_disableRender, "ClientTerrain", "noRenderStaticFlora");
    DebugFlags::registerFlag(s_renderDetailLevel, "ClientTerrain", "renderDetailLevel");
}

void ClientStaticRadialFloraManager::remove()
{
    DebugFlags::unregisterFlag(s_disableRender);
    DebugFlags::unregisterFlag(s_renderDetailLevel);
}

ClientStaticRadialFloraManager::ClientStaticRadialFloraManager(const TerrainAppearance &terrainAppearance, const bool &enabled, float minimumDistance,
                                                               const float &maximumDistance, FindFloraFunction findFloraFunction)
: ClientRadialFloraManager(terrainAppearance, enabled, minimumDistance, maximumDistance), m_floraNodeList(), m_findFloraFunction(findFloraFunction)
{
}

ClientStaticRadialFloraManager::~ClientStaticRadialFloraManager()
{
    for (size_t i = 0; i < m_floraNodeList.size(); ++i)
        delete m_floraNodeList[i];
    m_floraNodeList.clear();
    m_findFloraFunction = nullptr;
}

// the base first (it restarts the node list), then every cached StaticFloraNode goes
void ClientStaticRadialFloraManager::maximumDistanceChanged()
{
    ClientRadialFloraManager::maximumDistanceChanged();
    for (size_t i = 0; i < m_floraNodeList.size(); ++i)
        delete m_floraNodeList[i];
    m_floraNodeList.clear();
}

void ClientStaticRadialFloraManager::alter(float elapsedTime)
{
    if (m_terrainAppearance.getRenderedThisFrame())
    {
        if (const Object *const reference = FloraManager::getReferenceObject())
            update(reference->getTransform_o2w().getPosition_p());
        clearRegionList();
    }
    ClientRadialFloraManager::alter(elapsedTime);
    if (!isEnabled())
        return;
    for (size_t i = 0; i < m_radialNodeList.size(); ++i)
        static_cast<StaticRadialNode *>(m_radialNodeList[i].nodePointer)->alter(elapsedTime);   // vtable +0x24 of the node's Object chain
}

void ClientStaticRadialFloraManager::draw() const
{
    if (!isEnabled())
        return;
    const Object *const reference = FloraManager::getReferenceObject();
    const Vector referencePosition = reference ? reference->getTransform_o2w().getPosition_p() : ShaderPrimitiveSorter::getCurrentCamera().getPosition_w();
    for (size_t i = 0; i < m_radialNodeList.size(); ++i)
    {
        StaticRadialNode *const node = static_cast<StaticRadialNode *>(m_radialNodeList[i].nodePointer);
        const Vector position = node->getPosition();
        const float dx = referencePosition.x - position.x;
        const float dy = referencePosition.y - position.y;
        const float dz = referencePosition.z - position.z;
        const float depth = std::sqrt(dx * dx + dy * dy + dz * dz);
        node->setAlpha(computeFadeAlpha(m_minimumDistance, depth, m_maximumDistance));
        node->draw();
    }
}

bool ClientStaticRadialFloraManager::collide(const Vector &start_w, const Vector &end_w, CollisionInfo &result) const
{
    if (!(start_w.magnitudeBetween(end_w) > 0.0f))
        return false;
    FloraCollisionInfo &out = info(result);
    out.point = end_w;
    bool collided = false;
    for (size_t i = 0; i < m_radialNodeList.size(); ++i)
    {
        const StaticRadialNode *const node = static_cast<const StaticRadialNode *>(m_radialNodeList[i].nodePointer);
        if (!node->getHasFlora())
            continue;
        const Object *const object = node->m_object;
        const Vector &scale = object->getScale();
        const Vector start_o = divideByScale(object->rotateTranslate_w2o(start_w), scale);
        const Vector end_o = divideByScale(object->rotateTranslate_w2o(out.point), scale);
        if (object->getAppearance()->collide(start_o, end_o, &s_defaultCollideParameters, &result))
        {
            collided = true;
            const Vector point_o(out.point.x * scale.x, out.point.y * scale.y, out.point.z * scale.z);
            out.object = object;
            out.point = object->rotateTranslate_o2w(point_o);
            out.normal = object->rotate_o2w(out.normal);
        }
    }
    return collided;
}

bool ClientStaticRadialFloraManager::approximateCollide(const Vector &start_w, const Vector &end_w, CollisionInfo &result) const
{
    FloraCollisionInfo &out = info(result);
    out.point = end_w;
    bool collided = false;
    for (size_t i = 0; i < m_radialNodeList.size(); ++i)
    {
        const StaticRadialNode *const node = static_cast<const StaticRadialNode *>(m_radialNodeList[i].nodePointer);
        if (!node->getHasFlora())
            continue;
        const Object *const object = node->m_object;
        const Vector start_o = object->rotateTranslate_w2o(start_w);
        const Vector end_o = object->rotateTranslate_w2o(out.point);
        const Extent *const extent = object->getAppearance()->getExtent();              // vtable +0x14
        float t = 1.0f;
        if (extent && extent->intersect(start_o, end_o, &t))
        {
            collided = true;
            const Vector point_o((end_o.x - start_o.x) * t + start_o.x, (end_o.y - start_o.y) * t + start_o.y, (end_o.z - start_o.z) * t + start_o.z);
            Vector normal_o(point_o.x - extent->getSphere().getCenter().x, point_o.y - extent->getSphere().getCenter().y, point_o.z - extent->getSphere().getCenter().z);
            normal_o.normalize();
            out.object = object;
            out.point = object->rotateTranslate_o2w(point_o);
            out.normal = object->rotate_o2w(normal_o);
        }
    }
    return collided;
}

bool ClientStaticRadialFloraManager::createFlora(float positionX, float positionZ, RadialNode *radialNode, bool &floraAllowed) const
{
    ProceduralTerrainAppearance::StaticFloraData staticFloraData;
    if (!m_findFloraFunction(m_terrainAppearance, positionX, positionZ, staticFloraData, floraAllowed))
        return false;

    StaticRadialNode *const staticRadialNode = static_cast<StaticRadialNode *>(radialNode);

    //-- find the flora node of that appearance.  The original compares the template name POINTERS (child +8), which the flora family duplicates per child: one
    //   StaticFloraNode per flora child (its StaticFloraData decides shouldFloat / shouldAlignToTerrain), even when two children name the same appearance
    size_t i = 0;
    for (; i < m_floraNodeList.size(); ++i)
        if (&m_floraNodeList[i]->getStaticFloraData().familyChildData->appearance == &staticFloraData.familyChildData->appearance)
            break;
    if (i == m_floraNodeList.size())
        m_floraNodeList.push_back(new StaticFloraNode(staticFloraData));

    //-- the node does not show that appearance yet
    if (staticRadialNode->getStaticFloraNode() != m_floraNodeList[i])
    {
        Object *const object = staticRadialNode->m_object;
        object->resetRotate_o2p();
        if (positionX + positionZ != 0.0f)
            object->yaw_o(positionX + positionZ);

        StaticFloraNode *const newStaticFloraNode = m_floraNodeList[i];
        if (object->getAppearance())
            staticRadialNode->getStaticFloraNode()->destroyAppearance(object->stealAppearance());

        Appearance *const appearance = newStaticFloraNode->createAppearance();
        appearance->setKeepAlive(true);                                                                 // vtable +0x34
        object->setAppearance(appearance);
        staticRadialNode->setStaticFloraNode(newStaticFloraNode);

        Vector scale = Vector::xyz111;
        if (staticFloraData.familyChildData->scale)
        {
            // fild random; fld max; fsub min; fmulp; fmul 2^-31; fadd min; the scale stays in the register for the three products with
            // Vector::xyz111 (every operation rounds to the precision control, RandomGenerator::randomReal(min, max) would not)
            const X87::Rounder rd;
            const double minScale = staticFloraData.familyChildData->minScale;
            const double maxScale = staticFloraData.familyChildData->maxScale;
            const double s = rd(rd(rd(rd(maxScale - minScale) * static_cast<double>(Random::random())) * 4.656613e-10f) + minScale);
            scale = Vector(static_cast<float>(rd(Vector::xyz111.x * s)), static_cast<float>(rd(Vector::xyz111.y * s)), static_cast<float>(rd(Vector::xyz111.z * s)));
        }
        object->setScale(scale);
    }
    return true;
}

ClientRadialFloraManager::RadialNode *ClientStaticRadialFloraManager::createRadialNode(const Vector &position) const
{
    const float offset = position.x + position.z;
    StaticRadialNode *const node = new StaticRadialNode;
    node->m_object->setPosition_p(position);
    if (offset != 0.0f)
        node->m_object->yaw_o(offset);
    // fild random; fmul dword 2 pi; fmul dword 2^-31; fstp +0x1c: each product rounds to the precision control
    const X87::Rounder rd;
    node->m_deltaDirection = static_cast<float>(rd(rd(static_cast<double>(Random::random()) * kPiTimes2) * 4.656613e-10f));
    RenderWorld::addObjectNotifications(*node->m_object);
    return node;
}
