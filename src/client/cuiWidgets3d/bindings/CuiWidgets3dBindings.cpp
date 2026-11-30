// CuiWidgets3dBindings.cpp -- see CuiWidgets3dBindings.h.
#include "CuiWidgets3dBindings.h"
#include "CuiWidgets3dBoundWidgets.h"

#include "ClientObject.h"
#include "CuiGenericRenderer.h"
#include "CuiIconHost.h"
#include "CuiInventoryManager.h"
#include "CuiInventoryState.h"
#include "CuiManagerManager.h"
#include "CuiWidgets3dSetup.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiProviderHost.h"
#include "UICursor.h"
#include "UILoaderSetup.h"
#include "UIRectangleStyle.h"
#include "Vector.h"

#if defined(SWG_CUI_WIDGETS3D_BIND_GAME)
#include "Game.h"
#endif

// ======================================================================================================================================== list viewer

CuiWidget3dObjectListViewerBound::CuiWidget3dObjectListViewerBound() : CuiWidget3dObjectListViewer() {}
CuiWidget3dObjectListViewerBound::~CuiWidget3dObjectListViewerBound() {}

UIBaseObject *CuiWidget3dObjectListViewerBound::Clone() const { return new CuiWidget3dObjectListViewerBound; }

UIWidget &CuiWidget3dObjectListViewerBound::widget() { return *this; }
float CuiWidget3dObjectListViewerBound::getCameraPitch() const { return CuiWidget3dObjectListViewer::getCameraPitch(); }
float CuiWidget3dObjectListViewerBound::getCameraPitch() { return CuiWidget3dObjectListViewer::getCameraPitch(); }
void CuiWidget3dObjectListViewerBound::addObject(Object &object) { CuiWidget3dObjectListViewer::addObject(&object); }
void CuiWidget3dObjectListViewerBound::clearObjects() { CuiWidget3dObjectListViewer::clearObjects(); }
void CuiWidget3dObjectListViewerBound::setObject(Object *object) { CuiWidget3dObjectListViewer::setSingleObject(object); }
void CuiWidget3dObjectListViewerBound::setAlterObjects(bool b) { CuiWidget3dObjectListViewer::setAlterObjects(b); }
void CuiWidget3dObjectListViewerBound::setCameraPitch(float pitch) { CuiWidget3dObjectListViewer::setCameraPitch(pitch); }
void CuiWidget3dObjectListViewerBound::setCameraLookAtCenter(bool b) { CuiWidget3dObjectListViewer::setCameraLookAtCenter(b); }
void CuiWidget3dObjectListViewerBound::setDragYawOk(bool b) { CuiWidget3dObjectListViewer::setDragYawOk(b); }
void CuiWidget3dObjectListViewerBound::setPaused(bool b) { CuiWidget3dObjectListViewer::setPaused(b); }
void CuiWidget3dObjectListViewerBound::setRotateSpeed(float speed) { CuiWidget3dObjectListViewer::setRotateSpeed(speed); }
void CuiWidget3dObjectListViewerBound::setCameraLodBias(float bias) { CuiWidget3dObjectListViewer::setCameraLodBias(bias); }
void CuiWidget3dObjectListViewerBound::setCameraForceTarget(bool b) { CuiWidget3dObjectListViewer::setCameraForceTarget(b); }
void CuiWidget3dObjectListViewerBound::setAutoZoomOutOnly(bool b) { CuiWidget3dObjectListViewer::setAutoZoomOutOnly(b); }
void CuiWidget3dObjectListViewerBound::setCameraTransformToObj(bool b) { CuiWidget3dObjectListViewer::setCameraTransformToObj(b); }
void CuiWidget3dObjectListViewerBound::setCameraLodBiasOverride(bool b) { CuiWidget3dObjectListViewer::setCameraLodBiasOverride(b); }
void CuiWidget3dObjectListViewerBound::setCameraZoomInWhileTurn(bool b) { CuiWidget3dObjectListViewer::setCameraZoomInWhileTurn(b); }
void CuiWidget3dObjectListViewerBound::recomputeZoom() { CuiWidget3dObjectListViewer::recomputeZoom(); }

Object *CuiWidget3dObjectListViewerBound::getLastObject() const { return CuiWidget3dObjectListViewer::getLastObject(); }
void CuiWidget3dObjectListViewerBound::setText(CuiIconViewer::TextOrigin origin, const Unicode::String &text, const UIColor &color) { setLabelText(static_cast<int>(origin), text, color); }
void CuiWidget3dObjectListViewerBound::setOverlay(UIRectangleStyle *overlay) { setRStyleOverlay(overlay); }
void CuiWidget3dObjectListViewerBound::setMouseCursor(UICursor *cursor) { SetCursor(cursor); }
void CuiWidget3dObjectListViewerBound::setCustomDragWidget(CuiIconViewer *dragWidget) { SetCustomDragWidget(dragWidget ? &dragWidget->widget() : nullptr); }
void CuiWidget3dObjectListViewerBound::setDrawName(bool b) { CuiWidget3dObjectListViewer::setDrawName(b); }

void CuiWidget3dObjectListViewerBound::setDragPitchOk(bool b) { CuiWidget3dObjectListViewer::setDragPitchOk(b); }
void CuiWidget3dObjectListViewerBound::setTextFadeOut(int origin, bool fadeOut) { CuiWidget3dObjectListViewer::setTextFadeOut(origin, fadeOut); }

void CuiWidget3dObjectListViewerBound::setViewDirty(bool dirty) { CuiWidget3dObjectListViewer::setViewDirty(dirty); }
void CuiWidget3dObjectListViewerBound::removeObject(Object &object) { CuiWidget3dObjectListViewer::removeObject(&object); }
void CuiWidget3dObjectListViewerBound::setUseOverrideShader(const std::string &name, bool use) { setOverrideTexture(name, use); }

void CuiWidget3dObjectListViewerBound::setLocalTooltip(const Unicode::String &text) { SetLocalTooltip(text); }
void CuiWidget3dObjectListViewerBound::setDragable(bool b) { SetDragable(b); }
void CuiWidget3dObjectListViewerBound::setContextCapable(bool a, bool b) { SetContextCapable(a, b); }
void CuiWidget3dObjectListViewerBound::setCameraTransformToObject(bool b) { CuiWidget3dObjectListViewer::setCameraTransformToObj(b); }

// SwgCuiImageDesignerViewer -- the calls SwgCuiImageDesignerRecipient makes on its "viewerBefore" / "viewerAfter"
float CuiWidget3dObjectListViewerBound::getCameraYaw() const { return CuiWidget3dObjectListViewer::getCameraYaw(); }
void CuiWidget3dObjectListViewerBound::setCameraYaw(float yaw, bool immediate) { CuiWidget3dObjectListViewer::setCameraYaw(yaw, immediate); }
void CuiWidget3dObjectListViewerBound::setCameraLookAtBone(const std::string &bone) { CuiWidget3dObjectListViewer::setCameraLookAtBone(bone); }
void CuiWidget3dObjectListViewerBound::setFitDistanceFactor(float factor) { CuiWidget3dObjectListViewer::setFitDistanceFactor(factor); }
void CuiWidget3dObjectListViewerBound::setCameraCompensateScale(bool compensate) { CuiWidget3dObjectListViewer::setCameraCompensateScale(compensate); }
void CuiWidget3dObjectListViewerBound::setCameraLookAtBoneDirty(bool dirty) { CuiWidget3dObjectListViewer::setCameraDirty(dirty); }

Object *CuiWidget3dObjectListViewerBound::getDragSourceObject() const { return CuiWidget3dObjectListViewer::getLastObject(); }

// ======================================================================================================================================== paperdoll

CuiWidget3dPaperdollBound::CuiWidget3dPaperdollBound() : CuiWidget3dPaperdoll() {}
CuiWidget3dPaperdollBound::~CuiWidget3dPaperdollBound() {}

UIBaseObject *CuiWidget3dPaperdollBound::Clone() const { return new CuiWidget3dPaperdollBound; }

UIWidget &CuiWidget3dPaperdollBound::widget() { return *this; }
float CuiWidget3dPaperdollBound::getObjectYaw() const { return getYaw(); }
float CuiWidget3dPaperdollBound::getTargetZoom() const { return getZoomTarget(); }
void CuiWidget3dPaperdollBound::setPaused(bool b) { setListening(b); }
void CuiWidget3dPaperdollBound::setAutoComputeMinimumVectorFromExtent(bool b) { setAutoComputeView(b); }
void CuiWidget3dPaperdollBound::setAlterObject(bool b) { CuiWidget3dPaperdoll::setAlterObject(b); }
void CuiWidget3dPaperdollBound::setTargetZoom(float zoom) { setZoomTarget(zoom); }
void CuiWidget3dPaperdollBound::setZoomInterpolating(bool b) { setZoomAnimating(b); }
void CuiWidget3dPaperdollBound::setObjectYaw(float yaw) { setYaw(yaw); }
void CuiWidget3dPaperdollBound::setRotateSpeed(float speed) { CuiWidget3dPaperdoll::setRotateSpeed(speed); }

void CuiWidget3dPaperdollBound::setObject(ClientObject *object, const Vector &cameraOffsetMin, const Vector &cameraOffsetMax)
{
    const float zoomedOut[3] = { cameraOffsetMin.x, cameraOffsetMin.y, cameraOffsetMin.z };
    const float zoomedIn[3] = { cameraOffsetMax.x, cameraOffsetMax.y, cameraOffsetMax.z };
    CuiWidget3dPaperdoll::setObject(object, zoomedOut, zoomedIn);
}

Object *CuiWidget3dPaperdollBound::getDragSourceObject() const { return getObject(); }

// ======================================================================================================================================== object viewer

CuiWidget3dObjectViewerBound::CuiWidget3dObjectViewerBound() : CuiWidget3dObjectViewer() {}
CuiWidget3dObjectViewerBound::~CuiWidget3dObjectViewerBound() {}
UIBaseObject *CuiWidget3dObjectViewerBound::Clone() const { return new CuiWidget3dObjectViewerBound; }
Object *CuiWidget3dObjectViewerBound::getDragSourceObject() const { return getObject(); }

// ======================================================================================================================================== hosts and install

namespace
{
    bool s_installed = false;

    const UIStandardLoader<CuiWidget3dObjectViewerBound> s_objectViewerLoader;
    const UIStandardLoader<CuiWidget3dPaperdollBound> s_paperdollLoader;
    const UIStandardLoader<CuiWidget3dObjectListViewerBound> s_objectListViewerLoader;

    // CuiIconHost with the 3D list viewer factory bound (every other service keeps the logging default of the icons package)
    class IconHost : public CuiIconHost
    {
    public:
        virtual CuiIconViewer *createObjectListViewer() { return new CuiWidget3dObjectListViewerBound; }
    };

    // SwgCuiProviderHost with the CuiInventoryState services bound
    class ProviderHost : public SwgCuiProviderHost
    {
    public:
        virtual void getInventoryState(SwgCuiContainerProvider::ObjectWatcherVector &objects)
        {
            CuiInventoryState::ObjectWatcherVector watchers;
            CuiInventoryState::loadState(watchers);
            objects.clear();
            for (size_t i = 0; i < watchers.size(); ++i)
                objects.push_back(SwgCuiContainerProvider::ObjectWatcher(watchers[i].getPointer() ? watchers[i]->asClientObject() : nullptr));
        }
        virtual void setInventoryState(const SwgCuiContainerProvider::ObjectWatcherVector &objects)
        {
            CuiInventoryState::ObjectWatcherVector watchers;
            for (size_t i = 0; i < objects.size(); ++i)
                watchers.push_back(Watcher<Object>(objects[i].getPointer()));
            CuiInventoryState::saveState(watchers);
        }
#if defined(SWG_CUI_WIDGETS3D_BIND_GAME)
        // live2 fixes 3: without these the logging defaults answered "no player", so SwgCuiInventory::performActivate never set the player's
        // inventory into its container mediator and the next update reported the container as destroyed
        virtual ClientObject *getClientPlayer()                                                      // the NetworkScene's player cast to ClientObject
        {
            Object *const player = Game::getPlayer();
            return player ? player->asClientObject() : nullptr;
        }
        virtual const std::string &getSceneId() { return Game::getSceneId(); }
#endif
    };

    IconHost s_iconHost;
    ProviderHost s_providerHost;

#if defined(SWG_CUI_WIDGETS3D_BIND_GAME)
    bool getPlayerPath(std::string &loginId, std::string &cluster, NetworkId &id)
    {
        Unicode::String playerName;
        return Game::getPlayerPath(loginId, cluster, playerName, id);
    }

    bool getPlayerId(NetworkId &id)                                                                  // Object::getNetworkId
    {
        Object *const player = Game::getPlayer();
        if (!player)
            return false;
        id = player->getNetworkId();
        return true;
    }
#endif
}

void CuiWidgets3dBindings::install()
{
    if (s_installed)
        return;
    s_installed = true;

    // the tags of with the bound classes; CuiWidgets3dSetup then adds CuiGenericRenderer (and nothing for the three tags already present)
    if (!CuiWidgets3dSetup::isRegistered(CuiWidget3dObjectViewer::TypeName))
        UILoaderSetup::registerExtension(CuiWidget3dObjectViewer::TypeName, &s_objectViewerLoader);
    if (!CuiWidgets3dSetup::isRegistered(CuiWidget3dPaperdoll::TypeName))
        UILoaderSetup::registerExtension(CuiWidget3dPaperdoll::TypeName, &s_paperdollLoader);
    if (!CuiWidgets3dSetup::isRegistered(CuiWidget3dObjectListViewer::TypeName))
        UILoaderSetup::registerExtension(CuiWidget3dObjectListViewer::TypeName, &s_objectListViewerLoader);
    CuiWidgets3dSetup::install();

    CuiIconHost::setHost(&s_iconHost);
    SwgCuiProviderHost::setHost(&s_providerHost);
    // the paperdoll's equip / unequip hooks are CuiInventoryManager::unequipItem, equipItem and equipItem(arrangement)
    CuiWidget3dPaperdoll::services().unequipItem = [](ClientObject &object, ClientObject &target) { return CuiInventoryManager::unequipItem(object, target); };
    CuiWidget3dPaperdoll::services().equipItem = [](ClientObject &object, ClientObject &target) { return CuiInventoryManager::equipItem(object, target); };
    CuiWidget3dPaperdoll::services().equipItemInArrangement = [](ClientObject &object, ClientObject &target, int arrangement)
    {
        return CuiInventoryManager::equipItem(object, target, arrangement);
    };
    SwgCuiCoreHost::services().resetInventoryState = []() { CuiInventoryState::save(); };
    // the update step of CuiManagerManager::update (the tenth of its eleven calls) is the same function: every frame the states marked for saving are
    // written (the open containers of the inventory, remembered per character)
    CuiManagerManager::setHandler(CuiManagerManager::Update, 0xa4a320, [](const CuiManagerManager::StepArgs &) { CuiInventoryState::save(); });

#if defined(SWG_CUI_WIDGETS3D_BIND_GAME)
    CuiInventoryState::host().getPlayerPath = &getPlayerPath;
    CuiInventoryState::host().getPlayerId = &getPlayerId;
    CuiWidget3dObjectListViewer::services().getElapsedTime = []() { return Game::getElapsedTime(); };
    CuiWidget3dObjectListViewer::services().isSceneActive = []() { return Game::getScene() != nullptr; };
#endif
}

bool CuiWidgets3dBindings::isInstalled() { return s_installed; }
