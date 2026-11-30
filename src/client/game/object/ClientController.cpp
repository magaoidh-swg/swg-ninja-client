// ClientController.cpp -- see ClientController.h.  Every member carries the address of the original function it was reconstructed from.
#include "ClientController.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "CreatureBuildingExternals.h"
#include "Fatal.h"
#include "MessageQueueDataTransform.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
    CreatureBuildingExternals::Hooks &hooks() { return CreatureBuildingExternals::hooks(); }

    // the id of the owner for the warnings ("<null owner>" without an owner)
    std::string ownerText(const Object *owner)
    {
        return owner ? owner->getNetworkId().getValueString() : std::string("<null owner>");   // string
    }

    const int s_messageDataTransform = 0x71;
    const int s_messageDataTransformWithParent = 0xf1;
}

ClientController::ClientController(Object *newOwner)
    : NetworkController(newOwner),
      m_endBaselinesReceived(false),
      m_sequenceNumber(0)
{
    setAuthoritative(true);   // called through the non virtual path in the constructor
}

ClientController::~ClientController() {}

void ClientController::endBaselines() { m_endBaselinesReceived = true; }

// fld; ret -- the data word is zero in the image (.rdata float 0.0)
float ClientController::getTransformSendSpeed() const { return 0.0f; }

bool ClientController::isOwnerSettingBaselines() const
{
    const Object *const owner = const_cast<ClientController *>(this)->getOwner();
    const ClientObject *const clientObject = owner ? owner->asClientObject() : 0;
    return clientObject && clientObject->isSettingBaselines();
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// sending

void ClientController::sendTransformMessage(int messageId, const Transform &transform, const NetworkId *parentId, bool reliable)
{
    ControllerSendRequest request;
    request.networkId = getOwner()->getNetworkId();
    request.message = messageId;
    request.flags = reliable ? 0x23u : 0x21u;

    const uint32_t syncStamp = hooks().getSyncStamp();   // the value of the ObjControllerMessage
    std::memcpy(&request.value, &syncStamp, sizeof(float));

    const float speed = getTransformSendSpeed();          // slot 12 (+0x30)
    const uint32_t counter = static_cast<uint32_t>(nextSequenceNumber());
    uint32_t speedBits = 0;
    std::memcpy(&speedBits, &speed, sizeof(float));

    if (parentId)
    {
        MessageQueueDataTransformWithParent data(counter, *parentId, transform, speedBits);
        request.data = &data;
        sendControllerMessage(request);   // slot 6 (+0x18)
    }
    else
    {
        MessageQueueDataTransform data(counter, transform, speedBits);
        request.data = &data;
        sendControllerMessage(request);
    }
}

void ClientController::sendNetUpdateTransform(const Transform &transform, bool reliable)
{
    const Object *const parent = getOwner()->getAttachedTo();   // [owner + 0x34]
    if (parent)
    {
        const NetworkId parentId = parent->getNetworkId();
        sendTransformMessage(s_messageDataTransformWithParent, transform, &parentId, reliable);
    }
    else
        sendTransformMessage(s_messageDataTransform, transform, 0, reliable);
}

void ClientController::sendNetUpdateTransform(const Transform &transform, const NetworkId &parentId, bool reliable)
{
    if (parentId.isValid())   // *param_2 != 0 || param_2[1] != 0
        sendTransformMessage(s_messageDataTransformWithParent, transform, &parentId, reliable);
    else
        sendTransformMessage(s_messageDataTransform, transform, 0, reliable);
}

// messages that are marked for the server (one of the bits 0xe0) go to the connection; bit 2 makes the send reliable
void ClientController::sendControllerMessage(const ControllerSendRequest &request)
{
    const uint32_t flags = request.flags;   // message + 0x40
    if ((flags & MF_sendMask) != 0)
        hooks().sendControllerMessage(request, (flags & 2u) != 0);   // GameNetwork::send when a connection exists
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// receiving

// apply the queued messages of this frame
float ClientController::realAlter(float time)
{
    Object *const owner = getOwner();
    const int count = getNumberOfMessages();
    for (int i = 0; i < count; ++i)
    {
        int message = 0;
        float value = 0.0f;
        MessageQueue::Data *data = 0;
        uint32_t flags = 0;
        getMessage(i, &message, &value, &data, &flags);
        if (message == 0)
            continue;

        bool dispatch;
        bool authoritativeOnly = false;
        if ((flags & MF_authoritativeOnly) != 0 && owner->isAuthoritative())
            authoritativeOnly = true;

        if ((flags & MF_nonAuthoritativeOrCached) == 0)
            dispatch = authoritativeOnly;
        else if (!owner->isAuthoritative())
            dispatch = true;
        else
        {
            // authoritative: only client cached objects still get the message
            const ClientObject *const clientObject = owner->asClientObject();
            dispatch = (clientObject && clientObject->isClientCached()) || authoritativeOnly;
        }

        if (dispatch)
            handleMessage(message, value, data, flags);   // slot 8 (+0x20)
    }
    return NetworkController::realAlter(time);   // AlterResult::cms_keepNoAlter
}

void ClientController::handleNetUpdateTransform(const MessageQueueDataTransform &message)
{
    Object *const owner = getOwner();
    const Transform &transform = message.getTransform();   // message + 8

    if (ObjectExternals::hooks().terrainIsInstalled())   // TerrainObject::getInstance
    {
        const Vector position = transform.getPosition_p();
        if (!hooks().terrainIsPositionValid(position))
        {
            const std::string text = ownerText(owner);
            Warning("handleNetUpdateTransform(): object id=[%s] received invalid objectToParent position x=[%0.2f], y=[%.2f], z=[%0.2f], ignoring.", text.c_str(),
                    static_cast<double>(position.x), static_cast<double>(position.y), static_cast<double>(position.z));
            return;
        }
    }

    if (owner->getAttachedTo())
        owner->setParentCell(CellProperty::getWorldCellProperty());   // vtable +0x34

    CellProperty::setPortalTransitionsEnabled(false);
    owner->setTransform_o2p(transform);                  // copy of the 12 floats into +0x50, vtable +0x58 positionAndRotationChanged(false, oldPosition)
    CellProperty::setPortalTransitionsEnabled(true);
}

void ClientController::handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message)
{
    Object *const owner = getOwner();
    const Transform &transform = message.getTransform();   // message + 0x10
    const Vector position = transform.getPosition_p();     // +0x1c, +0x2c, +0x3c
    const NetworkId &parentId = message.getParent();       // message + 8

    bool valid = true;
    if (!parentId.isValid())
    {
        // no parent cell: a position in the world (is the invalid network id)
        if (ObjectExternals::hooks().terrainIsInstalled() && !hooks().terrainIsPositionValid(position))
            valid = false;
    }
    else
    {
        // a position in cell space must not exceed CellProperty::getMaximumValidCellSpaceCoordinate() (512)
        const float limit = CellProperty::getMaximumValidCellSpaceCoordinate();
        if (limit < std::fabs(position.x) || limit < std::fabs(position.y) || limit < std::fabs(position.z))
            valid = false;
    }
    if (!valid)
    {
        const std::string text = ownerText(owner);
        Warning("handleNetUpdateTransformWithParent(): object id=[%s] received invalid objectToParent position x=[%0.2f], y=[%0.2f], z=[%0.2f], ignoring.",
                text.c_str(), static_cast<double>(position.x), static_cast<double>(position.y), static_cast<double>(position.z));
        return;
    }

    const Object *const attached = owner->getAttachedTo();
    if (!attached || attached->getNetworkId() != parentId)
    {
        Object *const parent = NetworkIdManager::getObjectById(parentId);
        if (!parent)
            return;
        CellProperty *const cell = parent->getCellProperty();
        if (!cell)
            return;
        owner->setParentCell(cell);                                          // vtable +0x34
    }

    CellProperty::setPortalTransitionsEnabled(false);
    owner->setTransform_o2p(transform);
    CellProperty::setPortalTransitionsEnabled(true);
}

void ClientController::handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags)
{
    switch (message)
    {
    case 0x127:
    case 0xe3:
        return;
    case 0xcc:
    case 0xee:
    case 0x102:
    case 0x103:
    case 0x10c:
    case 0x113:
    case 0x140:
    case 0x1bd:
    case 0x1be:
    case 0x1c2:
    case 0x22b:
    case 0x22c:
        // user interface / combat / fly text consumers of the controller messages: 0xcc combat action, 0xee, 0x102
        // 0x103, 0x10c, 0x113, 0x140 weapon ranges (stores the five words into the WeaponObject the message names, +0x3c8 ..)
        // 0x1bd fly text (ClientObject::addFlyText), 0x1be, 0x1c2, 0x22b (CuiRadialMenuManager::setObjectMenuDirty of the
        // owner's id), 0x22c (ObjectAttributeManager::setObjectAttributesDirty of the owner's id).  The consumers live in libraries above this one: 0x140 / 0x22b
        // 0x22c are bound by ControllerMessageBindings (swgUserInterface/core; final dropped the identical second 0x140 consumer of CombatFlowBindings); the others by
        // their hosts' install functions.
        hooks().clientControllerMessage(*this, message, data);
        return;
    default:
        NetworkController::handleMessage(message, value, data, flags);
        return;
    }
}
