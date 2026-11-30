// CuiMissionHost.h -- what the mission terminal screens (SwgCuiMissionBrowser, SwgCuiMissionDetails, CuiMissionManager) of this library need from the rest of the client.
//
// The screens talk to classes outside this library (CuiMessageBox: the wait / confirm boxes and their message dispatch, the 3d object viewer widget
// CuiWidget3dObjectListViewer, ObjectTemplateList::createObject, ClientRegionManager) and to game state that is reached through the executable (the local
// player's controller, position and the scene id).  Those neighbours are reached through this single interface, like the other libraries do with their Host classes
// (CuiManagersHost, SwgCuiCharacterHost, CuiOverlayHost).  Every method has a default; where the default cannot do the job it logs "UNIMPLEMENTED: ..." once and answers
// neutrally -- nothing ever succeeds silently.  The default of appendPlayerMessage is a real implementation: it builds the ObjController wire message of the request and
// hands it to GameNetwork::send through CuiManagersHost (which the executable backs with the network hub).  Tests install a recording host.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_CUIMISSIONHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_CUIMISSIONHOST_H

#include "MessageQueue.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientMissionObject;
class ClientWaypointObject;
class Object;
class UIWidget;
namespace MessageDispatch { class MessageBase; class Receiver; }

// The 3d object viewer widget of the details page ("viewer", CuiWidget3dObjectListViewer, a UIWidget): the calls the page makes on it (constructor, setSharedDetails
// addTargetToDetails, clearDetails, performActivate / performDeactivate).
class CuiMissionViewer
{
public:
    virtual ~CuiMissionViewer() {}
    virtual void setCameraLodBias(float bias) { (void)bias; }
    virtual float getCameraPitch() { return 0.0f; }                            // viewer +0x128
    virtual void setLocalTooltip(const Unicode::String &text) { (void)text; }  // UIWidget::SetLocalTooltip
    virtual void setAutoZoomOutOnly(bool b) { (void)b; }
    virtual void setCameraZoomInWhileTurn(bool b) { (void)b; }
    virtual void setAlterObjects(bool b) { (void)b; }
    virtual void setCameraLookAtCenter(bool b) { (void)b; }
    virtual void setDragYawOk(bool b) { (void)b; }
    virtual void setPaused(bool b) { (void)b; }
    virtual void setDragable(bool b) { (void)b; }                              // UIWidget::SetDragable
    virtual void setContextCapable(bool a, bool b) { (void)a; (void)b; }      // UIWidget::SetContextCapable
    virtual void setRotateSpeed(float speed) { (void)speed; }
    virtual void setCameraForceTarget(bool b) { (void)b; }
    virtual void setCameraTransformToObject(bool b) { (void)b; }
    virtual void setCameraLodBiasOverride(bool b) { (void)b; }
    virtual void clearObjects() {}
    virtual void setObject(Object *object) { (void)object; }
    virtual void recomputeZoom() {}
};

class CuiMissionHost
{
public:
    typedef void *BoxHandle;          // a CuiMessageBox *

    // what a message that arrived at the manager's listener is (the CuiMessageBox::BoxMessage / CompletedMessage dynamic_casts of CuiMissionManager's listener)
    struct BoxMessage
    {
        enum Kind { K_none, K_completed, K_closed };
        BoxMessage() : box(nullptr), kind(K_none), buttonType(0) {}
        BoxHandle box;          // BoxMessage::getMessageBox (the message cast to BoxMessage, box = +0x8)
        Kind kind;              // "CuiMessageBox::Messages::COMPLETED" / "CuiMessageBox::Messages::CLOSED"
        int buttonType;         // CompletedMessage::getButtonType (+0xc): 1 == CuiMessageBox::GBT_Ok
    };

    virtual ~CuiMissionHost() {}

    // ---- the local player ---------------------------------------------------------------------------------------------------------------------------------
    // Game::getPlayer->getController->appendMessage(message, 0, data, flags).  False when the player or its controller is missing; the
    // payload is deleted in that case.  Ownership of `data` passes to the callee either way.  Default: ObjController wire message through CuiManagersHost::sendNetworkMessage.
    virtual bool hasPlayerController();                                       // Game::getPlayer != 0 && its controller (Object +0x2c) != 0
    virtual bool appendPlayerMessage(int message, MessageQueue::Data *data, uint32_t flags);
    virtual bool getPlayerPosition(Vector &out);                              // Game::getPlayer->getTransform_o2w position; false without a player
    virtual std::string getSceneId();                                         // Game::getSceneId
    virtual StringId getRegionAtPoint(const std::string &sceneId, const Vector &coordinates);   // ClientRegionManager::getRegionAtPoint (invalid StringId = none)

    // ---- message boxes (CuiMessageBox) --------------------------------------------------------------------------------------------------
    virtual BoxHandle createWaitBox(const Unicode::String &text);             // CuiMessageBox::createMessageBox(text, 0, 1, 0) + setRunner(true, true)
    virtual BoxHandle createConfirmBox(const Unicode::String &text);          // CuiMessageBox::createOkCancelBox(text, 0, 1)
    virtual void closeBox(BoxHandle box);                                     // CuiMessageBox::closeMessageBox
    virtual void connectBox(BoxHandle box, MessageDispatch::Receiver &receiver);   // CuiMessageBox::connectToMessages
    virtual void createInfoBox(const Unicode::String &text);                  // CuiMessageBox::createInfoBox(text, 0, 1)
    virtual bool decodeBoxMessage(const MessageDispatch::MessageBase &message, BoxMessage &out);   // see BoxMessage; false when `message` is no box message

    // ---- the mission details page ---------------------------------------------------------------------------------------------------------------------------
    virtual CuiMissionViewer &getViewer(UIWidget &widget);                    // the CuiWidget3dObjectListViewer behind the "viewer" CodeData widget (null object by default)
    // ObjectTemplateList::lookUp(crc) + ObjectTemplateList::createObject + endBaselines (slot 0x7c): the target object the viewer shows; nullptr when
    // the crc names no template.  The page owns the object and releases it through destroyTargetObject.
    virtual Object *createTargetObject(uint32_t appearanceCrc);
    virtual void destroyTargetObject(Object *object);                         // the object's deleting destructor (slot 0)
    // Container iteration of the mission (ContainerInterface::getContainer + Container::begin / end) with the ClientWaypointObject dynamic_cast (typeinfo)
    // and the invisible colour test of ClientMissionObject's waypoint: the mission's waypoint object when it has a visible one.  The mission is the page's argument.
    virtual ClientWaypointObject *findMissionWaypoint(const ClientMissionObject &mission);
    // The mission is in the player's datapad: ContainerInterface::getContainedByProperty + ContainedByProperty::getContainedBy == CuiInventoryManager::getPlayerDatapad
    virtual bool isMissionInPlayerDatapad(const ClientMissionObject &mission);
    // ClientWaypointObject::setWaypointActive (the active list and world object maintenance are outside this library)
    virtual void setWaypointActive(ClientWaypointObject &waypoint, bool active);
    // ContainerInterface::getContainer(mission) != 0 (setDetails closes the page when the mission has no container)
    virtual bool missionHasContainer(const ClientMissionObject &mission);

    // ---- reporting ---------------------------------------------------------------------------------------------------------------------------------------------
    static void unimplemented(const char *what);                              // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(CuiMissionHost *host);                                // nullptr restores the default
    static CuiMissionHost &get();
};

#endif
