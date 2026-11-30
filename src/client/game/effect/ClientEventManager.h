// ClientEventManager.h -- maps "events" (a footstep on grass, a blaster hit on a building, ...) to client effects / sounds.
//
#ifndef SWG_CLIENT_GAME_EFFECT_CLIENTEVENTMANAGER_H
#define SWG_CLIENT_GAME_EFFECT_CLIENTEVENTMANAGER_H

#include "CrcStrings.h"
#include "Transform.h"
#include "Vector.h"

#include <string>
#include <vector>

class CellProperty;
class Iff;
class Object;
class TreeFile;

class ClientEventManager
{
public:
    static void install();                 // loads misc/client_event_source_dest_map.iff through the file system set below
    static void remove();
    static bool isInstalled();

    // The file system the event map is read from (the original uses the global TreeFile).
    static void setFileSystem(const TreeFile *fileSystem);

    static bool playEvent(const CrcLowerString &eventType, Object *object, const CrcLowerString &hardpoint);
    static bool playEvent(const CrcLowerString &eventType, Object *object, const Transform &transform);
    static bool playEvent(const CrcLowerString &eventType, Object *objectToPlayEffectOn, const Object *objectWithEventBinding, const CrcLowerString &hardpoint);
    static bool playEvent(const CrcLowerString &eventType, Object *objectToPlayEffectOn, const Object *objectWithEventBinding, const CrcLowerString &hardpoint, const Transform &transform);
    static bool playEvent(const CrcLowerString &sourceType, const CrcLowerString &destType, const CellProperty *cell, const Vector &position, const Vector &up);

    static void getEffectName(const CrcLowerString &eventType, const Object &object, CrcLowerString &effectName);

    // The work of Listener::receiveMessage after the message body is decoded (CombatEffectBindings decodes the messages)
    //   PlayClientEventObjectMessage -> playEvent(eventName, getObjectById(objectId), hardpoint)
    static bool handlePlayClientEventObject(const std::string &eventName, const std::string &hardpoint, Object *object);
    //   PlayClientEventLocMessage -> terrain height, playEvent(sourceName, destName, world cell, (x, height + terrainDelta, z), unitY)
    static bool handlePlayClientEventLoc(const std::string &sourceName, const std::string &destName, const Vector &location, float terrainDelta);

    // test support
    static int getSourceCount();
    static int getEntryCount();
    static bool lookup(const char *source, const char *destination, std::string &effect);   // a read-only lookup (does not insert)
    static void getEntries(std::vector<std::string> &entries);   // "source|destination|effect" of every entry, in map order

private:
    static void load();
    static void load_0000(Iff &iff);
};

#endif
