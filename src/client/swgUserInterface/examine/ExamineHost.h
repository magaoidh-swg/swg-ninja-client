// ExamineHost.h -- the seams between the examine screens (SwgCuiExamine, SwgCuiInventoryInfo, SwgCuiInventoryEquipment) and the parts of the client that other
// libraries own.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINEHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINEHOST_H

#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientObject;
class NetworkId;
class Object;
class PlayerObject;
class UIWidget;
class Vector;

namespace ExamineHost
{
    // CuiWidget3dObjectListViewer as SwgCuiInventoryInfo drives it.  The 3D widget package derives its widget from UIWidget AND this interface (widget() returns
    // *this); SwgCuiInventoryInfo finds it with dynamic_cast<ObjectViewer *> on the "viewer" widget of its page (the original: __RTDynamicCast to
    // CuiWidget3dObjectListViewer).  Every method names the original function.
    class ObjectViewer
    {
    public:
        virtual ~ObjectViewer() {}
        virtual UIWidget &widget() = 0;
        virtual float getCameraPitch() const = 0;                      // the float at +0x128 (read once by the Info constructor)
        virtual void setCameraLodBias(float bias) = 0;
        virtual void setAutoZoomOutOnly(bool b) = 0;
        virtual void setCameraZoomInWhileTurn(bool b) = 0;
        virtual void setAlterObjects(bool b) = 0;
        virtual void setCameraLookAtCenter(bool b) = 0;
        virtual void setDragYawOk(bool b) = 0;
        virtual void setPaused(bool b) = 0;
        virtual void setRotateSpeed(float speed) = 0;
        virtual void setCameraForceTarget(bool b) = 0;
        virtual void setCameraTransformToObj(bool b) = 0;
        virtual void setCameraLodBiasOverride(bool b) = 0;
        virtual void setCameraPitch(float pitch) = 0;
        virtual void setObject(Object *object) = 0;
        virtual void recomputeZoom() = 0;
    };

    // CuiWidget3dPaperdoll (a CuiWidget3dObjectViewer) as SwgCuiInventoryEquipment drives it: found with dynamic_cast<Paperdoll *> on the "CharacterViewer" widget.
    class Paperdoll
    {
    public:
        virtual ~Paperdoll() {}
        virtual UIWidget &widget() = 0;
        virtual float getObjectYaw() const = 0;                        // the float at +0x19c
        virtual float getTargetZoom() const = 0;                       // the float at +0x1c4
        virtual void setPaused(bool b) = 0;
        virtual void setAutoComputeMinimumVectorFromExtent(bool b) = 0;// flag 2, and the byte +0x1d4 := 1
        virtual void setAlterObject(bool b) = 0;
        // sets the watched object with the camera offset box
        virtual void setObject(ClientObject *object, const Vector &cameraOffsetMin, const Vector &cameraOffsetMax) = 0;
        virtual void setTargetZoom(float zoom) = 0;                    // stores min(max(0, zoom), 1) into +0x1c4
        virtual void setZoomInterpolating(bool b) = 0;
        virtual void setObjectYaw(float yaw) = 0;                      // stored at +0x19c
        virtual void setRotateSpeed(float speed) = 0;                  // stored at +0x1b8
    };

    class Host
    {
    public:
        virtual ~Host() {}

        // Game::isProfanityFiltered
        virtual bool isProfanityFiltered();
        // TextManager::filterText
        virtual Unicode::String filterText(const Unicode::String &text);

        // PlayerObject::requestBiography / PlayerObject::requestBadges
        virtual void requestBiography(PlayerObject &player);
        virtual void requestBadges(PlayerObject &player);
        // the biography of a player object (PlayerObject +0x3f8)
        virtual Unicode::String getBiography(const PlayerObject &player);

        // sends a GuildRequestMessage(id) through GameNetwork::send (reliable)
        virtual void sendGuildRequest(const NetworkId &id);

        // BadgeManager::getBadgeDescriptions (BadgeManager.h, part of this package): the default implementation is the real one; a Host overrides it for tests.
        virtual std::vector<Unicode::String> getBadgeDescriptions(const std::vector<uint32_t> &bitmasks);

        // GameObjectTypes::getLocalizedName(clientObject.getGameObjectType)
        virtual Unicode::String getGameObjectTypeName(const ClientObject &object);

        // DraftSchematicManager::formatDescriptionIfNewer: the examine text of a draft schematic object.  `frame` is in / out (the last frame formatted); false when the
        // object is no draft schematic or nothing newer exists.
        virtual bool formatDraftSchematic(ClientObject &object, Unicode::String &name, Unicode::String &desc, Unicode::String &attribs, int &frame);

        // the header for an object id that has no object (a type with a parent from the object-type table); false when it knows nothing.
        virtual bool formatUnloadedObject(const NetworkId &id, Unicode::String &header);

        // ObjectAttributeManager::formatDebugInfo: the debug text of an object that is no ClientObject
        virtual void formatDebugInfo(Object &object, Unicode::String &out);
    };

    // The installed Host (the default one answers "nothing there" and reports UNIMPLEMENTED once per service).
    Host &host();
    void setHost(Host *host);                            // null restores the default Host
    // the UNIMPLEMENTED reports the default Host has produced (each service once), for tests and the function index
    const std::vector<std::string> &unimplementedReports();
    void clearUnimplementedReports();
}

#endif
