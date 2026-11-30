// FlyTextHost.h -- the text that floats up from an object (combat numbers, "evade" ...): ClientObject::addFlyText and the controller message that asks for it.
#ifndef SWG_CLIENT_CUIGAME_HOSTS_FLYTEXTHOST_H
#define SWG_CLIENT_CUIGAME_HOSTS_FLYTEXTHOST_H

#include "Colors.h"
#include "Unicode.h"

class ClientObject;
class Object;
class ShowFlyTextData;

namespace FlyTextHost
{
    // a TimerObject of `fadeTime` seconds attached to the object at the object's head point (CuiObjectTextManager::getCurrentObjectHeadPoint_o), its
    // appearance a FadingTextAppearance; a fading text rises with SimpleDynamics velocity (0, 0.25, 0).  Null for a ShipObject.
    Object *addFlyText(ClientObject &object, const Unicode::String &text, float fadeTime, const VectorArgb &color, float scale, bool flag, bool fading, bool distanceScaled);

    // case 0x1bd; the object is looked up by the id of the message (false when it is not there)
    bool showFlyText(const ShowFlyTextData &data);

    // chains a handler for the controller message 0x1bd in front of CreatureBuildingExternals::clientControllerMessage (idempotent)
    void install();
    void remove();
    bool isInstalled();
}

#endif
