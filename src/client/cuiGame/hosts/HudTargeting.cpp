// HudTargeting.cpp -- see HudTargeting.h.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "HudTargeting.h"

#include "Camera.h"
#include "CombatHudHost.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "CreatureObject.h"
#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "CuiMediatorFactory.h"
#include "CuiObjectTextManager.h"
#include "CuiWorkspace.h"
#include "CuiOverlayHost.h"
#include "CuiMenuInfoTable.h"
#include "CuiRadialMenuManager.h"
#include "GameObjectTypes.h"
#include "UICursor.h"
#include "UIManager.h"
#include "UITypeID.h"
#include "Game.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiExamine.h"
#include "SwgCuiStatusGround.h"
#include "SwgCuiStatusSpace.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace
{
    bool s_installed = false;

    // the x87 evaluation of the corner transform in the original's order of operations, every operation rounded to the
    // precision control: the x and z rows are ((z * m2 + m0 * x) + y * m1) + t, the y row is ((z * m2 + m1 * y) + m0 * x) + t
    float transformComponentXZ(const X87::Rounder &r, const float *row, const Vector &c)
    {
        return static_cast<float>(r(r(r(r(static_cast<double>(c.z) * row[2]) + r(static_cast<double>(row[0]) * c.x)) + r(static_cast<double>(c.y) * row[1])) + row[3]));
    }
    float transformComponentY(const X87::Rounder &r, const float *row, const Vector &c)
    {
        return static_cast<float>(r(r(r(r(static_cast<double>(c.z) * row[2]) + r(static_cast<double>(row[1]) * c.y)) + r(static_cast<double>(row[0]) * c.x)) + row[3]));
    }

    // min / max updates (fld acc; fcomp value; test ah,5; jnp keep): the accumulator stays only while it is strictly below (min) / above (max) the value, so an
    // unordered compare takes the value
    void takeMin(float &accumulator, float value) { accumulator = accumulator < value ? accumulator : value; }
    void takeMax(float &accumulator, float value) { accumulator = value < accumulator ? accumulator : value; }

    // the axis rule of the branch where the projection exists but the corner is not inside the view: `ndc` is the normalised coordinate, `screen`
    // the pixel coordinate; outside the view the accumulator is pinned to +-10000 on that side (x: low side -> min, high side -> max; y: below -> max, above -> min).
    // "outside" is ndc < -1 or not ndc <= 1 (an unordered ndc is outside and pins nothing)
    void accumulateOutsideX(float ndc, float screen, float &minX, float &maxX)
    {
        if (ndc < -1.0f || !(ndc <= 1.0f))
        {
            if (ndc < -1.0f)
                minX = -10000.0f;
            else if (ndc > 1.0f)
                maxX = 10000.0f;
        }
        else
        {
            takeMin(minX, screen);
            takeMax(maxX, screen);
        }
    }

    void accumulateOutsideY(float ndc, float screen, float &minY, float &maxY)
    {
        if (ndc < -1.0f || !(ndc <= 1.0f))
        {
            if (ndc < -1.0f)
                maxY = 10000.0f;
            else if (ndc > 1.0f)
                minY = -10000.0f;
        }
        else
        {
            takeMin(minY, screen);
            takeMax(maxY, screen);
        }
    }

    const Object *objectOf(const NetworkId &id)
    {
        return id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
    }

    // The status screen of the target window (SwgCuiTargets' "pagestatus", built by as SwgCuiStatusGround on the ground): the virtual slots SwgCuiTargets
    // drives it through are the ones of the reconstructed SwgCuiStatusGround.  The original object IS the mediator; here this thin shell forwards to it (SwgCuiTargets never
    // deletes it: the small shell stays, the mediator is released by SwgCuiTargets through getMediator()).
    class GroundTargetStatusPanel : public CombatHud::TargetStatusPanel
    {
    public:
        explicit GroundTargetStatusPanel(UIPage &page) : m_status(new SwgCuiStatusGround(page)) {}
        virtual CuiMediator *getMediator() { return m_status; }
        virtual CombatHud::ObjectId getTargetId() { return m_status->getTargetId().getValue(); }
        virtual void setTarget(CombatHud::ObjectId id) { m_status->setTarget(NetworkId(id)); }
        virtual void setFullStatus(bool on) { m_status->setShowDistance(on); }
        virtual void setBarsVisible(bool health, bool action, bool mind) { m_status->setShow(health, action, mind); }
        virtual void updateNow() { m_status->update(0.0f); }                                                         // slot 4 with a frame time of 0
    private:
        SwgCuiStatusGround *m_status;
    };

    // the space status screen SwgCuiStatusSpace driven through the same slots (13 setTarget: the tangible of the id, as slot 12 resolves it
    // 19 setShowDistance; 21 setShow (shows the page); 4 update)
    class SpaceTargetStatusPanel : public CombatHud::TargetStatusPanel
    {
    public:
        explicit SpaceTargetStatusPanel(UIPage &page) : m_status(new SwgCuiStatusSpace(page)) {}
        virtual CuiMediator *getMediator() { return m_status; }
        virtual CombatHud::ObjectId getTargetId() { return m_status->getTargetId().getValue(); }
        virtual void setTarget(CombatHud::ObjectId id) { m_status->setTargetId(NetworkId(id)); }
        virtual void setFullStatus(bool on) { m_status->setShowDistance(on); }
        virtual void setBarsVisible(bool health, bool action, bool mind) { m_status->setShow(health, action, mind); }
        virtual void updateNow() { m_status->update(0.0f); }                                                         // slot 4 with a frame time of 0
    private:
        SwgCuiStatusSpace *m_status;
    };

    // scene type 1 (the space interface) builds SwgCuiStatusSpace (operator new(0x108)), any other SwgCuiStatusGround (operator new(0xf8))
    CombatHud::TargetStatusPanel *createStatusPanel(bool space, UIPage &page)
    {
        if (space)
            return new SpaceTargetStatusPanel(page);
        return new GroundTargetStatusPanel(page);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// after the best-fit box.  minX / minY / maxX / maxY start at 100000 / 1e6 / 0 / 0, as in the original.
bool HudTargeting::projectBox(const Camera &camera, const Transform &o2w, const Vector &boxMin, const Vector &boxMax,
                              const std::function<bool(const Vector &, float &)> &terrainHeight, ScreenRect &rect)
{
    // the eight corners of the box (the order of the stores; the result does not depend on it)
    const Vector corners[8] = {
        Vector(boxMin.x, boxMin.y, boxMin.z), Vector(boxMax.x, boxMin.y, boxMin.z), Vector(boxMax.x, boxMax.y, boxMin.z), Vector(boxMin.x, boxMax.y, boxMin.z),
        Vector(boxMax.x, boxMin.y, boxMax.z), Vector(boxMin.x, boxMin.y, boxMax.z), Vector(boxMin.x, boxMax.y, boxMax.z), Vector(boxMax.x, boxMax.y, boxMax.z) };

    float minX = 100000.0f;
    float minY = 1000000.0f;
    float maxX = 0.0f;
    float maxY = 0.0f;
    bool any = false;
    const X87::Rounder r;

    for (int i = 0; i < 8; ++i)
    {
        Vector world(transformComponentXZ(r, o2w.matrix[0], corners[i]), transformComponentY(r, o2w.matrix[1], corners[i]), transformComponentXZ(r, o2w.matrix[2], corners[i]));
        if (terrainHeight)
        {
            float height = 0.0f;
            if (terrainHeight(world, height))
                world.y = world.y < height ? height : world.y;            // fld y; fcomp height; test ah,5; jnp -> the height while y is strictly below it
        }

        float screenX = 0.0f;
        float screenY = 0.0f;
        float ndcX = 0.0f;
        float ndcY = 0.0f;
        bool projectionExists = false;
        const bool inView = camera.projectInWorldSpace(world, screenX, screenY, nullptr, ndcX, ndcY, projectionExists);
        if (inView)
        {
            takeMin(minX, screenX);
            takeMin(minY, screenY);
            takeMax(maxX, screenX);
            takeMax(maxY, screenY);
            any = true;
        }
        else if (projectionExists)
        {
            accumulateOutsideX(ndcX, screenX, minX, maxX);
            accumulateOutsideY(ndcY, screenY, minY, maxY);
            any = true;
        }
    }

    if (!any)
        return false;
    rect.left = static_cast<int>(minX) - kPadX;           // __ftol (truncation)
    rect.top = static_cast<int>(minY) - kPadY;
    rect.right = static_cast<int>(maxX) + kPadX;
    rect.bottom = static_cast<int>(maxY) + kPadY;
    return true;
}

bool HudTargeting::projectObjectBounds(const Camera &camera, const Object &object, ScreenRect &rect)
{
    if (!object.getAppearance())
        return false;
    CuiOverlay::ObjectExtentInfo extent;
    if (!CuiOverlay::CuiOverlayHost::get().describeExtent(&object, extent))
        return false;
    CuiObjectTextManager::Box box;
    CuiObjectTextManager::computeBestFitBoxExtent(extent, box);

    // the terrain clamp: outside the space scene (Game::isSpace) while the object's parent cell is the world cell
    std::function<bool(const Vector &, float &)> terrainHeight;
    if (!Game::isSpace() && object.getParentCell() == CellProperty::getWorldCellProperty())
        if (const TerrainObject *const terrain = TerrainObject::getInstance())
            terrainHeight = [terrain](const Vector &position, float &height) { return terrain->getHeight(position, height); };
    return projectBox(camera, object.getTransform_o2w(), box.min, box.max, terrainHeight, rect);
}

bool HudTargeting::projectObjectBounds(const NetworkId &id, ScreenRect &rect)
{
    const Object *const object = objectOf(id);
    const Camera *const camera = dynamic_cast<const Camera *>(Game::getCamera());               // hands the ground scene's camera over
    if (!object || !camera || !TerrainObject::getInstance())
        return false;
    if (!projectObjectBounds(*camera, *object, rect))
        return false;
    // improvement ([ClientImprovements] uiScale, UiScale.h): the HUD places its boxes and menus with this rectangle on the UI's root page, in interface pixels
    // (100 %: the window pixels of v1.0)
    if (UiScale::isActive())
    {
        rect.left = UiScale::toInterface(rect.left);
        rect.top = UiScale::toInterface(rect.top);
        rect.right = UiScale::toInterface(rect.right);
        rect.bottom = UiScale::toInterface(rect.bottom);
    }
    return true;
}

bool HudTargeting::getRectCenter(const ScreenRect &rect, UIPoint &position)
{
    // y = (bottom - top) / 2 + top, x = (right - left) / 2 + left (integer divisions)
    const int y = (rect.bottom - rect.top) / 2 + rect.top;
    const int x = (rect.right - rect.left) / 2 + rect.left;
    position.x = x;
    position.y = y;
    return true;
}

bool HudTargeting::projectObjectCenter(const NetworkId &id, UIPoint &position)
{
    const Object *const object = objectOf(id);
    if (!object)
        return false;
    float timeFactor = 0.0f;
    if (!CuiObjectTextManager::canSee(object, timeFactor))
        return false;
    ScreenRect rect;
    if (!projectObjectBounds(id, rect))
        return false;
    return getRectCenter(rect, position);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
Unicode::String HudTargeting::firstToken(const Unicode::String &params)
{
    size_t begin = 0;
    while (begin < params.size() && (params[begin] == ' ' || params[begin] == '\t' || params[begin] == '\n' || params[begin] == '\r'))
        ++begin;
    size_t end = begin;
    while (end < params.size() && !(params[end] == ' ' || params[end] == '\t' || params[end] == '\n' || params[end] == '\r'))
        ++end;
    return params.substr(begin, end - begin);
}

NetworkId HudTargeting::findObjectForAction(const Unicode::String &params, bool useLookAtTarget)
{
    CreatureObject *const playerCreature = Game::getPlayerCreature();
    if (!playerCreature)
        return NetworkId::cms_invalid;

    NetworkId lookAt = NetworkId::cms_invalid;
    {
        const NetworkId target(playerCreature->getLookAtTarget().getValue());                   // CachedNetworkId::getObject (+0x598)
        if (objectOf(target))
            lookAt = target;
    }

    if (params.empty())
        return useLookAtTarget ? lookAt : NetworkId::cms_invalid;

    const Unicode::String token = firstToken(params);
    const Object *found = nullptr;
    if (!token.empty())
    {
        if (token[0] >= '0' && token[0] <= '9')                                                  // isdigit
        {
            found = objectOf(NetworkId(Unicode::wideToNarrow(token)));
        }
        else if (token[0] == '@')                                                                // the unique id of a client object
        {
            const std::string digits = Unicode::wideToNarrow(token.substr(1));
            found = ClientObject::findClientObjectByUniqueId(static_cast<uint32_t>(std::strtol(digits.c_str(), nullptr, 10)));
        }
        else if (const Object *const player = Game::getPlayer())
            found = ClientWorld::findObjectByLocalizedAbbrev(player->getTransform_o2w().getPosition_p(), token, -1.0f, false);
    }
    if (found)
        return found->getNetworkId();
    return useLookAtTarget ? lookAt : NetworkId::cms_invalid;
}

// the examine route: CuiMediatorFactory::activateInWorkspace("WS_Examine", false, true), SwgCuiExamine::setObject
bool HudTargeting::examineObject(const NetworkId &id)
{
    Object *const object = id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
    if (!object)
        return false;
    // CuiMediatorFactory::activateInWorkspace reaches the game workspace through the mediator host service, which CuiWorkspace::setGameWorkspace (SwgCuiHud's
    // constructor) points at the global for good.
    CuiMediator *const mediator = CuiMediatorFactory::activateInWorkspace(SwgCuiExamine::MediatorName, false, true);
    // activateInWorkspace only schedules the opening for the next frame, and CuiMediator::open needs the workspace service again; open it now, while
    // the service is there: the workspace takes its reference and the window is active when the frame update comes
    if (mediator && !mediator->isActive())
        mediator->open();
    SwgCuiExamine *const examine = dynamic_cast<SwgCuiExamine *>(mediator);
    if (!examine)
    {
        CuiMediatorHost::reportUnimplemented("HudTargeting::examineObject: WS_Examine could not be created in the game workspace (the mediator is not registered, or its page /pda.examine is missing)");
        return false;
    }
    examine->setObject(object);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void HudTargeting::install()
{

    SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
    s.projectObjectBounds = [](const NetworkId &id, SwgCuiHudServices::ScreenRect &rect) { return HudTargeting::projectObjectBounds(id, rect); };
    s.projectObjectCenter = [](const NetworkId &id, UIPoint &position) { return HudTargeting::projectObjectCenter(id, position); };
    s.findActionObject = [](const UIString &params, bool useLookAtTarget) { return HudTargeting::findObjectForAction(Unicode::String(params.begin(), params.end()), useLookAtTarget); };
    s.examineObject = [](const NetworkId &id) { return HudTargeting::examineObject(id); };
    s.findCursor = [](const std::string &path) -> UIBaseObject * {
        return UIManager::gUIManager().GetObjectFromPath(path.c_str(), TUICursor);
    };
    s.showHoveredObjectName = [](const NetworkId &id) {
        Object *const object = id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject)
            return;
        const float timeIn = GameObjectTypes::isTypeOf(static_cast<unsigned int>(clientObject->getGameObjectType()), GameObjectTypes::GOT_misc_furniture) ? 2.0f : 0.0f;             // the bits 0x40000000
        CuiObjectTextManager::setNameRender(static_cast<const Object *>(clientObject), true, timeIn, 1.0f, false);
    };
    s.showTargetObjectName = [](const NetworkId &id) {
        Object *const object = id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
        if (object)
            CuiObjectTextManager::setNameRender(static_cast<const Object *>(object), true, 0.0f, 1.0f, false);
    };
    s.setObjectHeadPointMaxY = [](const NetworkId &id, int top) { CuiObjectTextManager::setObjectHeadPointMaxY(id.getValue(), top); };
    s.getObjectCursor = [](const NetworkId &id) -> UIBaseObject * {
        Object *const object = id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
        if (!object)
            return nullptr;
        UIBaseObject *const cursor = ScreenHostsInternal::findDefaultCursor(*object);                                                                       // IconScreenHost.cpp
        return cursor;
    };
    if (!CombatHud::services().createStatusPanel)
        CombatHud::services().createStatusPanel = &createStatusPanel;
    s_installed = true;
}

void HudTargeting::remove()
{
    SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
    s.projectObjectBounds = nullptr;
    s.projectObjectCenter = nullptr;
    s.findActionObject = nullptr;
    s.examineObject = nullptr;
    s.findCursor = nullptr;
    s.showHoveredObjectName = nullptr;
    s.showTargetObjectName = nullptr;
    s.setObjectHeadPointMaxY = nullptr;
    s.getObjectCursor = nullptr;
    if (CombatHud::services().createStatusPanel.target<CombatHud::TargetStatusPanel *(*)(bool, UIPage &)>())
        CombatHud::services().createStatusPanel = nullptr;
    s_installed = false;
}

bool HudTargeting::isInstalled() { return s_installed; }

void ScreenHostsInternal::installTargetingHost() { HudTargeting::install(); }
void ScreenHostsInternal::removeTargetingHost() { HudTargeting::remove(); }
bool ScreenHostsInternal::isTargetingHostInstalled() { return HudTargeting::isInstalled(); }
