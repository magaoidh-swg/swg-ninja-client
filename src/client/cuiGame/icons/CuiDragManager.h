// CuiDragManager.h -- what dropping a dragged game object on another object does: move it into the container / slot, trade it, merge resource containers, apply a
// powerup, or give it.  (The drag and drop of the inventory windows, the paperdoll and the world.)
//
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIDRAGMANAGER_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIDRAGMANAGER_H

#include <string>

class ClientObject;
class CreatureObject;
class CuiDragInfo;

class CuiDragManager
{
public:
    // TargetInfo layout of the original: +0 creature, +4 volume container object, +8 slotted container object, +0xC slot name, +0x18 powerup
    struct TargetInfo
    {
        TargetInfo() : creature(nullptr), volumeContainerObject(nullptr), slottedContainerObject(nullptr), powerup(false) {}
        CreatureObject *creature;
        ClientObject *volumeContainerObject;
        ClientObject *slottedContainerObject;
        std::string slotName;
        bool powerup;
    };

    static bool handleDrop(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName);
    static bool handleDrop(ClientObject &source, ClientObject &destination, const std::string &slotName);
    static bool isDropOk(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName);
    static bool findTarget(ClientObject &source, ClientObject &destination, TargetInfo &targetInfo, bool warning = false);
};

#endif
