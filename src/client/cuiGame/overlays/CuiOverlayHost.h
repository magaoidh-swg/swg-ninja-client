// CuiOverlayHost.h -- the seams between the world overlay library (names over heads, chat bubbles, socials, consent) and the parts of the client other
// packages own (game objects, the Game singleton, the camera, the collision world, CuiPreferences, the text manager, the command queue ...).
//
// Same approach as CuiChatHost (src/client/swgUserInterface/chat): the overlay code is a faithful
// translation of the original functions; every call that leaves the translated code (a function outside the overlay library's address ranges) is one virtual
// method here.  An object is passed as an opaque ObjectHandle; the questions the original asks an
// object (its virtual slots, its members at a fixed offset) are answered in one go by describe(), which fills an ObjectInfo.
//
// A host implementation is installed with CuiOverlayHost::set().  The default host (used when none is installed) behaves like a client with no game
// world: nothing is found, nothing is drawn, and each call logs "UNIMPLEMENTED: <what>" once (never a silent success).
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUIOVERLAYHOST_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUIOVERLAYHOST_H

#include "StringId.h"
#include "Transform.h"
#include "UITypes.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <vector>

class UIImageStyle;
class UITextStyle;

namespace CuiOverlay
{
    // An opaque handle to a game object (an Object / ClientObject in the executable).  The host decides what it points at; the overlay code only passes
    // it back.  null is "no object".
    typedef const void *ObjectHandle;

    // The flags of the PlayerObject (the "ghost") of a creature: 0x458 bitset (test bit), +0x5f4 privilege byte, +0x414 localized title.
    struct PlayerInfo
    {
        PlayerInfo() : linkDead(false), awayFromKeyBoard(false), helper(false), lookingForGroup(false), displayingFactionRank(false), privilege(0) {}
        bool linkDead;                     // bit 8
        bool awayFromKeyBoard;             // bit 7
        bool helper;                       // bit 1
        bool lookingForGroup;              // bit 0
        bool displayingFactionRank;        // bit 9
        uint8_t privilege;                 // 0x5f4: 1 customer service representative, 2 developer
        Unicode::String title;             // +0x414 / +0x418 (the localized title)
    };

    // Everything the overlay code asks an object.  The comments give the original accessor.
    struct ObjectInfo
    {
        ObjectInfo()
            : id(0), authServerProcessId(0), objectTypeTag(0), gameObjectType(0), isClientObject(false), isCreature(false), isTangible(false), isShip(false),
              isInWorld(true), isPlayerCharacter(false), guildId(0), groupId(0), lookAtTargetId(0), mounted(false), riderDriverId(0), pvpFaction(0),
              hasPlayerObject(false), shipPilotId(0), parentCell(nullptr), uprightPosture(true), swimming(false), hasController(false), currentSpeed(0.0f),
              hasSkeletalAppearance(false), isChildObject(false), condition(0), hasContainerProperty(false), containerOwnerIsClientObject(false), containerOwnerGameObjectType(0)
        {
        }
        int64_t id;                        // Object::getNetworkId
        int32_t authServerProcessId;       // ClientObject +0x23c (AutoDeltaVariable m_authServerProcessId), printed by the draw-network-ids mode
        uint32_t objectTypeTag;            // Object::getObjectType: 'SBOT' 0x53424f54 building, 'STOT' 0x53544f54 tangible
        uint32_t gameObjectType;           // ClientObject::getGameObjectType: 0x200f GOT_misc_sign, 0x402 / 0x403 droid creatures
        bool isClientObject;               // Object::asClientObject (vtable +0x40)
        bool isCreature;                   // ClientObject::asCreatureObject (vtable +0x5c / +0x60)
        bool isTangible;                   // ClientObject::asTangibleObject (vtable +0x6c / +0x70)
        bool isShip;                       // ClientObject::asShipObject (vtable +0x74 / +0x78)
        bool isInWorld;                    // Object::isInWorld (flag byte +0xc, bit 0)
        bool isPlayerCharacter;            // TangibleObject::isPlayer: flag bit 0x10 at +0x3a0, or the object is the player
        int32_t guildId;                   // CreatureObject +0x874
        int64_t groupId;                   // CreatureObject +0x7b8 (the CachedNetworkId of the group object)
        int64_t lookAtTargetId;            // CreatureObject +0x598 (the look-at target)
        bool mounted;                      // CreatureObject::getState (0x1c) MountedCreature
        int64_t riderDriverId;             // CreatureObject::getRiderDriverCreature, 0 when none
        uint32_t pvpFaction;               // TangibleObject::getPvpFaction (vtable +0xa4)
        Unicode::String name;              // ClientObject::getLocalizedName
        bool hasPlayerObject;              // CreatureObject::getPlayerObject
        PlayerInfo player;
        int64_t shipPilotId;               // ShipObject +0x3cc (the pilot), 0 when none
        Unicode::String shipPilotName;     // the pilot's localized name
        Transform o2w;                     // Object::getTransform_o2w
        ObjectHandle parentCell;           // Object::getParentCell
        bool uprightPosture;               // CreatureObject +0x3d4 (the visual posture) == Postures::Upright
        bool swimming;                     // CreatureObject::getState (0x12) Swimming
        bool hasController;                // Object +0x2c (the CreatureController)
        float currentSpeed;                // CreatureController::getCurrentSpeed (vtable +0x30)
        bool hasSkeletalAppearance;        // Appearance::asSkeletalAppearance2 (vtable +0x78 of the appearance at +0x28)
        bool isChildObject;                // Object::isChildObject (flag byte +0xc, bit 4)
        uint32_t condition;                // TangibleObject::m_condition (+0x38c)
        bool hasContainerProperty;         // Object +0x88 (the container property: the object is contained in something)
        bool containerOwnerIsClientObject; // the container's owner (Property +4) as a ClientObject (vtable +0x40)
        uint32_t containerOwnerGameObjectType;   // its ClientObject::getGameObjectType
    };

    // The state the damage numbers read (globals and the config float, accessor).
    struct DamageDisplaySettings
    {
        DamageDisplaySettings() : flyTextScale(1.0f), showForSelf(true), showForOthers(true), deferTime(0.0f) {}
        float flyTextScale;                // the size handed to ClientObject::addFlyText
        bool showForSelf;
        bool showForOthers;
        float deferTime;                   // ConfigClientUserInterface: the wait before the damage of a frame is shown
    };

    // What the best-fit head box asks the appearance / skeleton / collision property of an object.
    struct ObjectExtentInfo
    {
        ObjectExtentInfo() : hasAppearance(false), isSkeletal(false), hasHeadJoint(false), hasCollisionSphere(false), sphereRadius(0.0f) {}
        bool hasAppearance;                // Object +0x28 (the appearance) != 0
        Vector boxMin, boxMax;             // Object::getTangibleExtent
        bool isSkeletal;                   // Appearance::asSkeletalAppearance2 (vtable +0x74)
        bool hasHeadJoint;                 // SkeletalAppearance2::getDisplayLodSkeleton + Skeleton::findTransform ("head")
        Vector headPosition;               // the head transform's translation (+0xc / +0x1c / +0x2c)
        bool hasCollisionSphere;           // CollisionProperty +0x8c -> extent of type 9 (Simple) whose shape base type is a sphere
        Vector sphereCenter;               // the bounding sphere (vtable +0x34)
        float sphereRadius;
    };

    // the appearance of one node of the hierarchy
    struct AppearanceBox
    {
        AppearanceBox() : hasAppearance(false), isSkeletal(false), isFadingText(false), isRibbon(false), isParticleEffect(false), hasBox(false) {}
        bool hasAppearance;                // Object +0x28 != 0
        bool isSkeletal;                   // asSkeletalAppearance2 (vtable +0x74): the extent of the skeleton appearance is a BoxExtent
        bool isFadingText;                 // dynamic_cast<FadingTextAppearance *>
        bool isRibbon;                     // dynamic_cast<RibbonAppearance *>
        bool isParticleEffect;             // dynamic_cast<ParticleEffectAppearance *>
        bool hasBox;                       // the appearance's extent is a BoxExtent (dynamic_cast)
        Vector boxMin, boxMax;
    };

    // The state of the preferences the object text reads (CuiPreferences).
    struct NamePreferences
    {
        NamePreferences()
            : objectNameRange(0.0f), drawNetworkIds(0), drawObjectNames(false), drawSelfName(false), allowTargetAnything(false), drawPlayers(false), drawGroup(false),
              drawNpcs(false), drawGuild(false), drawSigns(false)
        {
        }
        float objectNameRange;             // getObjectNameRange
        int drawNetworkIds;
        bool drawObjectNames;
        bool drawSelfName;
        bool allowTargetAnything;
        bool drawPlayers;
        bool drawGroup;
        bool drawNpcs;
        bool drawGuild;
        bool drawSigns;
    };

    struct TextEnqueueInfo
    {
        enum TextWeight { TW_normal = 0, TW_heavy = 1, TW_starwars = 2 };
        TextEnqueueInfo()
            : worldDistance(0.0f), opacity(1.0f), backgroundOpacity(1.0f), textColor(0, 0, 0, 255), textWeight(TW_normal), textSize(1.0f), imageStyle(nullptr),
              imageStyle2(nullptr), id(0), updateOffset(true)
        {
        }
        Vector screenVect;                 // +0x00
        float worldDistance;               // +0x0c
        float opacity;                     // +0x10
        float backgroundOpacity;           // +0x14
        UIColor textColor;                 // +0x18
        int textWeight;                    // +0x1c
        float textSize;                    // +0x20
        UIImageStyle *imageStyle;          // +0x24
        UIImageStyle *imageStyle2;         // +0x28
        int64_t id;                        // +0x2c
        bool updateOffset;                 // +0x34
    };

    class CuiOverlayHost
    {
    public:
        virtual ~CuiOverlayHost() {}

        // ---- the Game singleton --------------------------------------------------------------------------------------------------------------------
        virtual ObjectHandle getPlayer() = 0;                           // Game::getPlayer
        virtual ObjectHandle getPlayerCreature() = 0;                   // Game::getPlayerCreature
        virtual ObjectHandle getClientPlayer() = 0;                     // Game::getClientPlayer
        virtual ObjectHandle getCamera() = 0;                           // Game::getCamera
        virtual bool isViewFirstPerson() = 0;                           // Game::isViewFirstPerson
        virtual bool getSinglePlayer() = 0;
        virtual float getElapsedTime() = 0;                             // Game::getElapsedTime
        virtual float getFrameTime() = 0;                               // Clock::frameTime
        virtual void getRenderTargetSize(int &width, int &height) = 0;  // Graphics::getCurrentRenderTargetWidth / Height
        virtual bool hasScene() = 0;                                    // Game::getScene != null

        // ---- objects -------------------------------------------------------------------------------------------------------------------------------
        virtual ObjectHandle findObject(int64_t id) = 0;                // CachedNetworkId::getObject; null when not (or no longer) known
        virtual bool describe(ObjectHandle object, ObjectInfo &info) = 0;
        virtual bool describeExtent(ObjectHandle object, ObjectExtentInfo &info) = 0;
        virtual int getNumberOfChildObjects(ObjectHandle object) = 0;   // Object::getNumberOfChildObjects
        virtual ObjectHandle getChildObject(ObjectHandle object, int index) = 0;   // Object::getChildObject
        virtual Transform getTransformO2P(ObjectHandle object) = 0;     // Object::getTransform_o2p (+0x50)
        virtual bool describeAppearanceBox(ObjectHandle object, AppearanceBox &info) = 0;
        // ClientWorld::findObjectsInRange
        virtual void findObjectsInRange(const Vector &position, float range, std::vector<ObjectHandle> &out) = 0;
        // ClientWorld::findObjectByLocalizedAbbrev around a world position
        virtual ObjectHandle findObjectByLocalizedAbbrev(const Vector &around, const Unicode::String &abbrev, float range, bool searchQueued) = 0;
        // ClientWorld::collide from start to end with the opaque-solid / high-quality parameters and the flags 0x45
        // (terrain | interior geometry | tangible); true when something was hit, hit is that object
        virtual bool collide(ObjectHandle cell, const Vector &start, const Vector &end, ObjectHandle &hit) = 0;
        // Appearance::isLoaded of the object's appearance
        virtual bool isAppearanceLoaded(ObjectHandle object) = 0;
        // CuiGameColorManager::findColorForObject
        virtual UIColor findColorForObject(ObjectHandle object, bool ignoreTarget) = 0;
        // CuiTextManager::enqueueText
        virtual void enqueueText(const Unicode::String &text, const TextEnqueueInfo &info) = 0;
        // CuiTextManager::getTextStyle: the text style closest to a pixel height
        virtual UITextStyle *getTextStyle(long height) = 0;
        // GuildObject::getGuildAbbrevUnicode
        virtual Unicode::String getGuildAbbrev(int guildId) = 0;
        // CreatureObject::getLocalizedGcwRankString for the creature's current rank / faction
        virtual Unicode::String getLocalizedFactionRank(ObjectHandle creature) = 0;
        // GroupObject::findMember of the group object `groupId` (0 -> false)
        virtual bool groupHasMember(int64_t groupId, int64_t member) = 0;

        // ---- the camera ----------------------------------------------------------------------------------------------------------------------------
        // Camera::projectInCameraSpace; point is in the camera's space.  z may be null.
        virtual bool projectInCameraSpace(ObjectHandle camera, const Vector &point, float *x, float *y, float *z, bool clip) = 0;

        // ---- preferences ---------------------------------------------------------------------------------------------------------------------------
        virtual NamePreferences getNamePreferences() = 0;

        // ---- the Config / LocalMachineOptionManager values the chat bubbles read -------------------------------------------------------------------
        virtual bool getChatBubblesMinimized() = 0;                     // ConfigClientUserInterface
        virtual bool getChatBubblesEnabled() = 0;
        virtual bool getChatBubbleEmotesEnabled() = 0;
        virtual float getChatBubbleDurationScale() = 0;
        virtual float getChatBubbleDurationMin() = 0;
        virtual float getChatBubbleDurationMax() = 0;
        virtual float getChatBubbleFontSize() = 0;
        virtual float getChatBubbleRangeFactor() = 0;
        virtual int getChatBubblesMaxStackHeight() = 0;
        // LocalMachineOptionManager::registerOption (int flags / float): the values read back from / written to the local machine options
        virtual void registerIntOption(int *value, const char *section, const char *name) = 0;
        virtual void registerFloatOption(float *value, const char *section, const char *name) = 0;

        // ---- socials / emotes ----------------------------------------------------------------------------------------------------------------------
        // CreatureController::face towards a world position
        virtual void faceTowards(ObjectHandle creatureOwner, const Vector &worldPosition) = 0;
        // CreatureController::playAnimationWithFaceTracking: `emote` is the CrcLowerString, target the object to track
        virtual void playAnimationWithFaceTracking(ObjectHandle source, const std::string &emote, ObjectHandle target) = 0;
        // SkeletalAppearance2's animation resolver playAction
        virtual void playAction(ObjectHandle source, const std::string &emote) = 0;
        // ClientCommandQueue::enqueueCommand
        virtual void enqueueCommand(uint32_t commandHash, int64_t targetId, const Unicode::String &params) = 0;
        // the conversation: the look-at target, the player object's consent forms ... (CuiConsent)
        virtual void sendConsentResponse(int64_t playerId, int32_t consentId, bool accepted) = 0;        // ClientCommandQueue / GameNetwork::send
        virtual void sendConsentResponseLocal(int32_t consentId, bool accepted) = 0;

        // ClientObject::addFlyText: the text floats up from the object for fadeTime seconds in the colour (a, r, g, b)
        virtual void addFlyText(ObjectHandle object, const Unicode::String &text, float fadeTime, const float argb[4], float scale, bool isPlayer, bool fading, bool distanceScaled) = 0;
        virtual DamageDisplaySettings getDamageDisplaySettings() = 0;

        // a place to report work the host could not do
        virtual void reportUnimplemented(const char *what) = 0;

        static CuiOverlayHost &get();
        static void set(CuiOverlayHost *host);       // null restores the default host
    };
}

#endif
