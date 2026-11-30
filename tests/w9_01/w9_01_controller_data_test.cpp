// w9_01_controller_data_test.cpp -- the ObjControllerMessage payload -> MessageQueue::Data bridge (ControllerWireBridge::makeQueueData) that binds GameNetworkExternals::
// makeControllerData, and the delivery of received controller messages to an object's controller (GameNetwork::receiveObjControllerMessage).
//
// Expectations come from the wire layout of the payloads (the independent hand written values below) and from the constructors of the queue classes in the original
// (MessageQueueDataTransform(syncStamp, transform, sequenceNumber) ... see MessageQueueDataTransform.h), not from the bridge itself:
//   * the payload of every wire form the bridge maps becomes the queue class with exactly the wire values (the speed float travels as the bits of the sequence number),
//   * the inverse direction (ControllerWireBridge::build, the controller's send path) followed by makeQueueData returns the original values,
//   * a payload without a queue class is not delivered (GameNetwork::getDroppedControllerPayloadCount), the controller's queue stays as it was.
#include "TestHarness.h"

#include "ClientController.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ControllerPayloads.h"
#include "ControllerWireBridge.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "MessageQueueDataCreature.h"
#include "MessageQueueDataTransform.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerMessageData.h"
#include "Quaternion.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace
{
    uint32_t bitsOf(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }

    NetTransform makeNetTransform()
    {
        // 40 degrees about +y: (0, sin 20, 0, cos 20), position (1.5, -2.25, 300.0)
        NetTransform t;
        t.rotation.x = 0.0f;
        t.rotation.y = std::sin(20.0f * 3.14159265358979f / 180.0f);
        t.rotation.z = 0.0f;
        t.rotation.w = std::cos(20.0f * 3.14159265358979f / 180.0f);
        t.position.x = 1.5f;
        t.position.y = -2.25f;
        t.position.z = 300.0f;
        return t;
    }

    bool near(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) <= eps; }

    // the rotation of a Transform as a quaternion compared up to sign
    bool sameRotation(const Transform &t, const NetTransform &net)
    {
        const Quaternion q(t);
        const float dot = q.x * net.rotation.x + q.y * net.rotation.y + q.z * net.rotation.z + q.w * net.rotation.w;
        return near(std::fabs(dot), 1.0f, 1e-5f);
    }

    void testMapping()
    {
        std::printf("-- makeQueueData: the wire payloads that have a queue class\n");
        const NetTransform net = makeNetTransform();
        // DataTransform 0x71: counter 77, speed 4.5
        {
            ObjControllerMessage m(0x23, 1234, std::shared_ptr<ControllerMessageData>(new DataTransformData(77, net, 4.5f)), bitsOf(1.0f));
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            const MessageQueueDataTransform *const t = dynamic_cast<const MessageQueueDataTransform *>(data.get());
            CHECK(t != 0);
            if (t)
            {
                CHECK_EQ(t->getSyncStamp(), 77u);
                CHECK_EQ(t->getSequenceNumber(), bitsOf(4.5f));
                CHECK(near(t->getTransform().matrix[0][3], 1.5f) && near(t->getTransform().matrix[1][3], -2.25f) && near(t->getTransform().matrix[2][3], 300.0f, 1e-3f));
                CHECK(sameRotation(t->getTransform(), net));
            }
        }
        // DataTransformWithParent 0xf1
        {
            ObjControllerMessage m(0x0b, 1234, std::shared_ptr<ControllerMessageData>(new DataTransformWithParentData(78, 5550001, net, 2.0f)), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            const MessageQueueDataTransformWithParent *const t = dynamic_cast<const MessageQueueDataTransformWithParent *>(data.get());
            CHECK(t != 0);
            if (t)
            {
                CHECK_EQ(t->getSyncStamp(), 78u);
                CHECK_EQ(t->getParent().getValue(), static_cast<int64_t>(5550001));
                CHECK_EQ(t->getSequenceNumber(), bitsOf(2.0f));
                CHECK(sameRotation(t->getTransform(), net));
            }
        }
        // CommandQueueEnqueue 0x116 / CommandQueueRemove 0x117 / TeleportAck 0x13f / TargetUpdate 0x126
        {
            ObjControllerMessage m(0x23, 1, std::shared_ptr<ControllerMessageData>(new CommandQueueEnqueueData(9, 0x7C8D63D4u, 4242, u"0 0 0 0 1 hello")), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            const MessageQueueCommandQueueEnqueue *const e = dynamic_cast<const MessageQueueCommandQueueEnqueue *>(data.get());
            CHECK(e != 0);
            if (e)
            {
                CHECK_EQ(e->getSequenceId(), 9u);
                CHECK_EQ(e->getCommandHash(), 0x7C8D63D4u);
                CHECK_EQ(e->getTargetId().getValue(), static_cast<int64_t>(4242));
                CHECK(e->getParams() == Unicode::String(u"0 0 0 0 1 hello"));
            }
        }
        {
            CommandQueueRemoveData *const remove = new CommandQueueRemoveData;
            remove->sequenceId = 31;
            ObjControllerMessage m(0x23, 1, std::shared_ptr<ControllerMessageData>(remove), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            const MessageQueueCommandQueueRemove *const r = dynamic_cast<const MessageQueueCommandQueueRemove *>(data.get());
            CHECK(r != 0 && r->getSequenceId() == 31u);
        }
        {
            ObjControllerMessage m(0x23, 1, std::shared_ptr<ControllerMessageData>(new TeleportAckData(5)), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            const MessageQueueDataIntResponse *const a = dynamic_cast<const MessageQueueDataIntResponse *>(data.get());
            CHECK(a != 0 && a->getValue() == 5);
        }
        {
            ObjControllerMessage m(0x23, 1, std::shared_ptr<ControllerMessageData>(new TargetUpdateData(888)), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            const MessageQueueDataId *const id = dynamic_cast<const MessageQueueDataId *>(data.get());
            CHECK(id != 0 && id->getId().getValue() == 888);
        }

        std::printf("-- makeQueueData: payloads without a queue class\n");
        const int unmappedBefore = ControllerWireBridge::getUnmappedPayloadCount();
        {
            ObjControllerMessage m(0x0b, 1, std::shared_ptr<ControllerMessageData>(new UnknownControllerData(0x7777, std::vector<uint8_t>(4, 2))), 0);   // Posture has a queue class now
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            CHECK(data.get() == 0);
        }
        {
            ObjControllerMessage m(0x0b, 1, std::shared_ptr<ControllerMessageData>(new UnknownControllerData(0x140, std::vector<uint8_t>(8, 1))), 0);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            CHECK(data.get() == 0);
        }
        CHECK_EQ(ControllerWireBridge::getUnmappedPayloadCount(), unmappedBefore + 2);
        {
            ObjControllerMessage m(0x0b, 1, std::shared_ptr<ControllerMessageData>(), 0);   // no payload at all
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(m));
            CHECK(data.get() == 0);
            CHECK_EQ(ControllerWireBridge::getUnmappedPayloadCount(), unmappedBefore + 2);   // not an unmapped payload
        }
    }

    void testRoundTrip()
    {
        std::printf("-- build (the controller's send) followed by makeQueueData returns what was sent\n");
        const Transform transform = [] {
            Transform t;
            t.yaw_l(0.7f);
            t.setPosition_p(10.0f, 20.0f, -30.0f);
            return t;
        }();
        MessageQueueDataTransform *const sent = new MessageQueueDataTransform(1234, transform, bitsOf(5.25f));
        ControllerSendRequest request;
        request.networkId = NetworkId(4321);
        request.message = ControllerMessageId::DataTransform;
        request.value = 0.0f;
        request.flags = 0x23;
        request.data = sent;
        std::unique_ptr<ObjControllerMessage> message = ControllerWireBridge::build(request);
        CHECK(message.get() != 0);
        if (message)
        {
            // the wire form goes through the packed bytes and back, as it does between the two clients' connections
            const Archive::ByteStream packed = message->pack();
            Archive::ReadIterator ri = packed.begin();
            ObjControllerMessage received(ri);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(received));
            const MessageQueueDataTransform *const back = dynamic_cast<const MessageQueueDataTransform *>(data.get());
            CHECK(back != 0);
            if (back)
            {
                CHECK_EQ(back->getSyncStamp(), 1234u);
                CHECK_EQ(back->getSequenceNumber(), bitsOf(5.25f));
                for (int row = 0; row < 3; ++row)
                    for (int col = 0; col < 4; ++col)
                        CHECK(near(back->getTransform().matrix[row][col], transform.matrix[row][col], 1e-4f));
            }
        }
        delete sent;
    }

    // ---- delivery to a controller (GameNetwork::receiveObjControllerMessage)
    Controller *createController(Object &owner) { return new ClientController(&owner); }

    MessageDispatch::Emitter &emitter() { static MessageDispatch::Emitter e; return e; }
    void emitGame(const GameNetworkMessage &m)
    {
        GameMessageEnvelope envelope(m);
        emitter().emitMessage(envelope);
    }

    void testDelivery()
    {
        std::printf("-- delivery to the controller of the object\n");
        GameNetworkExternals::resetHooks();
        GameNetworkExternals::hooks().makeControllerData = &ControllerWireBridge::makeQueueData;
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().createClientController = &createController;
        GameNetwork::install();

        ClientObjectTemplate *tmpl = new ClientObjectTemplate("object/test/shared_w9_01.iff");
        ClientObject *object = new ClientObject(tmpl);
        object->setNetworkId(NetworkId(31337));
        NetworkIdManager::addObject(*object);

        const NetTransform net = makeNetTransform();
        emitGame(ObjControllerMessage(0x0b, 31337, std::shared_ptr<ControllerMessageData>(new DataTransformData(5, net, 3.0f)), bitsOf(2.0f)));
        CHECK(object->getController() != 0);
        if (Controller *c = object->getController())
        {
            c->getMessageQueue()->beginFrame();
            CHECK_EQ(c->getNumberOfMessages(), 1);
            int message = 0;
            float value = 0.0f;
            uint32_t flags = 0;
            MessageQueue::Data *data = 0;
            c->getMessage(0, &message, &value, &data, &flags);
            CHECK_EQ(message, 0x71);
            CHECK_EQ(flags, (0x0bu & ~1u) | 4u);
            const MessageQueueDataTransform *const t = dynamic_cast<const MessageQueueDataTransform *>(data);
            CHECK(t != 0);
            if (t)
            {
                CHECK_EQ(t->getSyncStamp(), 5u);
                CHECK_EQ(t->getSequenceNumber(), bitsOf(3.0f));
            }
            c->getMessageQueue()->beginFrame();   // consumes the frame

            // a payload without a queue class: not delivered, counted
            const uint32_t droppedBefore = GameNetwork::getDroppedControllerPayloadCount();
            emitGame(ObjControllerMessage(0x0b, 31337, std::shared_ptr<ControllerMessageData>(new UnknownControllerData(0x7777, std::vector<uint8_t>(4, 2))), 0));   // Posture has a queue class now
            c->getMessageQueue()->beginFrame();
            CHECK_EQ(c->getNumberOfMessages(), 0);
            CHECK_EQ(GameNetwork::getDroppedControllerPayloadCount(), droppedBefore + 1);
        }
        NetworkIdManager::removeObject(*object);
        delete object;
        delete tmpl;
        GameNetwork::remove();
        ClientObjectExternals::resetHooks();
        GameNetworkExternals::resetHooks();
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    FoundationDebug::setReportSink([](int, const char *) {});
    testMapping();
    testRoundTrip();
    testDelivery();
    std::printf("w9_01_controller_data_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
