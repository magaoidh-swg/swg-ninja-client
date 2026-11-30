// FlyTextHost.cpp -- see FlyTextHost.h.
#include "FlyTextHost.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ControllerWirePayload.h"
#include "CreatureBuildingExternals.h"
#include "CuiObjectTextManager.h"
#include "CuiSystemMessageManager.h"
#include "FadingTextAppearance.h"
#include "NetworkIdManager.h"
#include "SimpleDynamics.h"
#include "StringId.h"
#include "TimerObject.h"

#include <cstring>

namespace
{
    bool s_installed = false;
    void (*s_previous)(ClientController &, int, const MessageQueue::Data *) = nullptr;

    void controllerMessage(ClientController &controller, int message, const MessageQueue::Data *data)
    {
        if (message == 0x1bd)
        {
            if (const ShowFlyTextData *const fly = MessageQueueWirePayload::payloadOf<ShowFlyTextData>(data))
                FlyTextHost::showFlyText(*fly);
            return;
        }
        if (s_previous)
            s_previous(controller, message, data);
    }
}

Object *FlyTextHost::addFlyText(ClientObject &object, const Unicode::String &text, float fadeTime, const VectorArgb &color, float scale, bool flag, bool fading, bool distanceScaled)
{
    if (object.asShipObject())                                         // vtable +0x78: a ship gets no fly text
        return nullptr;
    const Vector head = CuiObjectTextManager::getCurrentObjectHeadPoint_o(&object);

    if (!TimerObject::isInstalled())
        TimerObject::install();
    TimerObject *const timer = new TimerObject(fadeTime, true);        // lifetime, ignore the first alter
    if (ClientObjectExternals::hooks().renderWorldAddObjectNotifications)
        ClientObjectExternals::hooks().renderWorldAddObjectNotifications(*timer);

    uint32_t scaleBits = 0;
    std::memcpy(&scaleBits, &scale, sizeof(scaleBits));
    FadingTextAppearance *const appearance = new FadingTextAppearance(text, color, 1.0f, fadeTime, scaleBits, flag);
    appearance->setFading(fading);
    appearance->setDistanceScaled(distanceScaled);
    timer->setAppearance(appearance);
    timer->attachToObject_p(&object, true);                            // a child object of the creature
    timer->setPosition_p(head);                                        // the translation, then the position change notification (vtable +0x50)
    if (fading)
    {
        SimpleDynamics *const dynamics = new SimpleDynamics(timer);
        dynamics->setCurrentVelocity_p(Vector(0.0f, 0.25f, 0.0f));     // the text rises
        timer->setDynamics(dynamics);
    }
    object.scheduleForAlter();                                         // vtable +0x3c
    return timer;
}

// case 0x1bd
bool FlyTextHost::showFlyText(const ShowFlyTextData &data)
{
    Object *const object = NetworkIdManager::getObjectById(NetworkId(data.target));
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    if (!clientObject)
        return false;
    const PackedRgb rgb(data.r, data.g, data.b);
    const VectorArgb color = rgb.convert(1.0f);
    const Unicode::String text = StringId(data.file, data.text).localize();
    addFlyText(*clientObject, text, 3.0f, color, data.scale, true, true, true);
    if ((data.flags & 2u) != 0)
        CuiSystemMessageManager::sendFakeSystemMessage(text, true);
    return true;
}

void FlyTextHost::install()
{
    if (s_installed)
        return;
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    if (hooks.clientControllerMessage != &controllerMessage)
    {
        s_previous = hooks.clientControllerMessage;
        hooks.clientControllerMessage = &controllerMessage;
    }
    s_installed = true;
}

void FlyTextHost::remove()
{
    if (!s_installed)
        return;
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    if (hooks.clientControllerMessage == &controllerMessage)
        hooks.clientControllerMessage = s_previous;
    s_previous = nullptr;
    s_installed = false;
}

bool FlyTextHost::isInstalled() { return s_installed; }
