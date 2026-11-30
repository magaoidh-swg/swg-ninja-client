// RemoteShipController.cpp -- see RemoteShipController.h.  The intermediate x87 results of the smoothing keep the evaluation order of the original
// (X87::Rounder).
#include "RemoteShipController.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientShipObjectInterface.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "GameNetwork.h"
#include "Quaternion.h"
#include "ShipDynamicsModel.h"
#include "ShipMessages.h"
#include "ShipObject.h"
#include "X87Precision.h"

namespace
{
    bool s_disableModeling = false;
    bool s_disableSmoothing = false;
    bool s_logHandleNetUpdateTransform = false;
    bool s_renderClientTransform = false;
    bool s_renderServerTransform = false;
    bool s_renderModeledServerTransform = false;
    bool s_renderShipExtent = false;

    double r(double v) { X87::Rounder rounder; return rounder(v); }

    // a + (b - a) * t in the evaluation order of the compiled code: ((b - a) * t) + a
    float lerp(float a, float b, float t)
    {
        return static_cast<float>(r(r(r(static_cast<double>(b) - a) * t) + a));
    }

    // clamp(0, v, 1) with the two tests of the binary
    float clamp01(float v)
    {
        if (0.0f <= v)
            return 1.0f < v ? 1.0f : v;
        return 0.0f;
    }

    // Transform::rotate_l2p(Vector(0, 0, z)) in the order: m02 * z + (m01 + m00) * 0 (the zero terms are in the compiled code)
    double rotatedAxis(const float (*m)[4], int row, double z)
    {
        const double zero = 0.0;
        return r(r(static_cast<double>(m[row][2]) * z) + r(r(static_cast<double>(m[row][1]) + m[row][0]) * zero));
    }
}

const float RemoteShipController::cms_hyperspaceSpeed = 600.0f;
const float RemoteShipController::cms_maximumHyperspaceTimeSeconds = 2.0f;

void RemoteShipController::install()
{
    DebugFlags::registerFlag(s_disableModeling, "ClientGame/RemoteShipController", "disableModeling");
    DebugFlags::registerFlag(s_disableSmoothing, "ClientGame/RemoteShipController", "disableSmoothing");
    DebugFlags::registerFlag(s_logHandleNetUpdateTransform, "ClientGame/RemoteShipController", "logHandleNetUpdateTransform*");
    DebugFlags::registerFlag(s_renderClientTransform, "ClientGame/RemoteShipController", "renderClientTransform");
    DebugFlags::registerFlag(s_renderServerTransform, "ClientGame/RemoteShipController", "renderServerTransform");
    DebugFlags::registerFlag(s_renderModeledServerTransform, "ClientGame/RemoteShipController", "renderModeledServerTransform");
    DebugFlags::registerFlag(s_renderShipExtent, "ClientGame/RemoteShipController", "renderShipExtent");
    ExitChain::add(&RemoteShipController::remove, "RemoteShipController::remove");
}

void RemoteShipController::remove()
{
    DebugFlags::unregisterFlag(s_disableModeling);
    DebugFlags::unregisterFlag(s_disableSmoothing);
    DebugFlags::unregisterFlag(s_logHandleNetUpdateTransform);
    DebugFlags::unregisterFlag(s_renderClientTransform);
    DebugFlags::unregisterFlag(s_renderServerTransform);
    DebugFlags::unregisterFlag(s_renderModeledServerTransform);
    DebugFlags::unregisterFlag(s_renderShipExtent);
}

RemoteShipController::RemoteShipController(ShipObject *owner)
    : ShipController(owner),
      m_serverToClientLastSyncStamp(0),
      m_serverTransform_p(),
      m_isInHyperspace(false),
      m_killShipWhenFinishedHyperspace(false),
      m_totalElapsedTimeInHyperspaceSeconds(0.0f),
      m_transformAfterHyperspace()
{
}

// a ship that is still in hyperspace is put at its final transform
RemoteShipController::~RemoteShipController()
{
    if (m_isInHyperspace && getOwner())
        getOwner()->setTransform_o2p(m_transformAfterHyperspace);
}

void RemoteShipController::endBaselines()
{
    if (getOwner())
        m_serverTransform_p = getOwner()->getTransform_o2p();
    ShipController::endBaselines();
}

// a packet older than (or as old as) the last one is dropped; otherwise the model takes the packet and is advanced by the packet's age
void RemoteShipController::receiveTransform(const ShipUpdateTransformMessage &message)
{
    const uint32_t syncStampLong = message.getSyncStampLong();
    if (m_serverToClientLastSyncStamp != 0
        && static_cast<int>(GameNetwork::syncStampLongDeltaTime(static_cast<int>(m_serverToClientLastSyncStamp), static_cast<int>(syncStampLong))) < 1)
        return;

    m_serverToClientLastSyncStamp = syncStampLong;
    m_serverTransform_p = message.getTransform();
    m_shipDynamicsModel->setTransform(m_serverTransform_p);
    m_shipDynamicsModel->setVelocity(message.getVelocity());
    m_shipDynamicsModel->setYawRate(message.getYawRate());
    m_shipDynamicsModel->setPitchRate(message.getPitchRate());
    m_shipDynamicsModel->setRollRate(message.getRollRate());

    const float deltaTime = GameNetwork::computeDeltaTimeInSeconds(message.getSyncStampLong());
    const ClientShipObjectInterface shipObjectInterface(getShipOwner());
    m_shipDynamicsModel->predict(deltaTime, shipObjectInterface);
}

float RemoteShipController::realAlter(float elapsedTime)
{
    ShipObject *const owner = getShipOwner();
    if (owner && owner->isInitialized())
    {
        {
            const ClientShipObjectInterface shipObjectInterface(owner);
            m_shipDynamicsModel->predict(elapsedTime, shipObjectInterface);
        }

        if (!m_isInHyperspace)
        {
            const Transform &serverTransform = s_disableModeling ? m_serverTransform_p : m_shipDynamicsModel->getTransform();
            if (s_disableSmoothing)
            {
                owner->setTransform_o2p(serverTransform);
            }
            else if (!owner->getTransform_o2p().approximates(serverTransform, 0.001f, 0.001f))
            {
                // the server position into world space through the owner's cell (the cell object's o2w)
                const CellProperty *const cell = owner->getParentCell();
                const Vector serverPosition_p = serverTransform.getPosition_p();
                const Vector serverPosition_w = cell ? cell->getOwner().getTransform_o2w().rotateTranslate_l2p(serverPosition_p) : serverPosition_p;
                const Vector clientPosition_w = owner->getTransform_o2w().getPosition_p();

                const float t = clamp01(static_cast<float>(r(static_cast<double>(elapsedTime) + elapsedTime)));
                Vector position_w;
                position_w.z = lerp(clientPosition_w.z, serverPosition_w.z, t);
                position_w.y = lerp(clientPosition_w.y, serverPosition_w.y, t);
                position_w.x = lerp(clientPosition_w.x, serverPosition_w.x, t);

                const Quaternion startOrientation(owner->getTransform_o2p());
                const Quaternion endOrientation(serverTransform);
                const Quaternion orientation(startOrientation.slerp(endOrientation, t));
                Transform transform_p;
                orientation.getTransform(&transform_p);
                transform_p.reorthonormalize();
                transform_p.setPosition_p(position_w);
                owner->setTransform_o2p(transform_p);
            }
        }
        else
        {
            const float previous = m_totalElapsedTimeInHyperspaceSeconds;
            m_totalElapsedTimeInHyperspaceSeconds = static_cast<float>(r(static_cast<double>(elapsedTime) + previous));
            if (m_totalElapsedTimeInHyperspaceSeconds < cms_maximumHyperspaceTimeSeconds)
            {
                const float distanceToMove = static_cast<float>(r(static_cast<double>(elapsedTime) * 600.0));
                owner->move_o(Vector(0.0f, 0.0f, distanceToMove));
                m_shipDynamicsModel->setTransform(owner->getTransform_o2p());
            }
            else
            {
                owner->setTransform_o2p(m_transformAfterHyperspace);
                m_isInHyperspace = false;
                if (m_killShipWhenFinishedHyperspace)
                {
                    m_killShipWhenFinishedHyperspace = false;
                    owner->kill();   // vtable +0x18
                }
                m_shipDynamicsModel->setTransform(owner->getTransform_o2p());
            }
        }
    }

    float alterResult = ShipController::realAlter(elapsedTime);
    AlterResult::incorporateAlterResult(alterResult, 0.0f);
    return alterResult;
}

// `ret 4` (the server never sends the creature style transforms to a ship)
void RemoteShipController::handleNetUpdateTransform(const MessageQueueDataTransform &) {}
void RemoteShipController::handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &) {}

// the ship starts 1200 m behind its final transform (it is moved back along its own z axis) and flies in
void RemoteShipController::enterByHyperspace()
{
    m_isInHyperspace = true;
    m_killShipWhenFinishedHyperspace = false;
    m_totalElapsedTimeInHyperspaceSeconds = 0.0f;
    ShipObject *const owner = getShipOwner();
    if (owner)
    {
        m_transformAfterHyperspace = owner->getTransform_o2p();
        const float (*const m)[4] = owner->getTransform_o2p().getMatrix();
        const Vector v(static_cast<float>(rotatedAxis(m, 0, -1200.0)), static_cast<float>(rotatedAxis(m, 1, -1200.0)), static_cast<float>(rotatedAxis(m, 2, -1200.0)));
        owner->move_p(v);
    }
}

// the final transform is 1200 m ahead of the ship, along its own z axis
void RemoteShipController::leaveByHyperspace()
{
    m_isInHyperspace = true;
    m_killShipWhenFinishedHyperspace = true;
    m_totalElapsedTimeInHyperspaceSeconds = 0.0f;
    ShipObject *const owner = getShipOwner();
    if (owner)
    {
        m_transformAfterHyperspace = owner->getTransform_o2p();
        float (*const m)[4] = m_transformAfterHyperspace.getMatrix();
        for (int row = 0; row < 3; ++row)
            m[row][3] = static_cast<float>(r(rotatedAxis(m, row, 1200.0) + m[row][3]));
    }
}
