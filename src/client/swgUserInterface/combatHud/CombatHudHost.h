// CombatHudHost.h -- the seams between the combat HUD screens (SwgCuiTargets, SwgCuiAllTargets / SwgCuiAllTargetsGround, SwgCuiCombatQueue, SwgCuiIncap,
// SwgCuiSystemMessage, SwgCuiNetStatus) and the parts of the client other libraries own.
//
//
// Object identity: the combat HUD only ever holds objects by network id (the original keeps CachedNetworkIds and resolves them every frame), so the seam
// speaks ObjectId = NetworkId::getValue() (0 = NetworkId::cms_invalid).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDHOST_H

#include "Unicode.h"
#include "UITypes.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

class CuiMediator;
class UIImage;
class UIPage;
class UIText;
class UIWidget;

namespace CombatHud
{
    typedef int64_t ObjectId;                 // NetworkId::getValue (cms_invalid = 0)
    const ObjectId InvalidObjectId = 0;

    // What the HUD asks about an object it holds the id of (the object the id resolves to through CachedNetworkId::getObject).
    struct ObjectFacts
    {
        ObjectFacts() : exists(false), isTangible(false), isCreature(false), isDead(false), invulnerable(false), hasMaxHitPoints(false) {}
        bool exists;             // the id resolves to an Object
        bool isTangible;         // asClientObject()->asTangibleObject() != 0 (virtual slots 17 -> 28)
        bool isCreature;         // Object::getObjectType() == 'SCOT' (0x53434f54), or a dynamic_cast to CreatureObject succeeds
        bool isDead;             // CreatureObject posture byte (+0x3d4) == 14
        bool invulnerable;       // TangibleObject condition (+0x38c) bit 8
        bool hasMaxHitPoints;    // TangibleObject max hit points (+0x2e0) != 0
    };

    // A CuiAction: a named handler of the CuiActionManager.  `performAction` answers true when it handled the action.
    class Action
    {
    public:
        virtual ~Action() {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) = 0;     // vtable slot 1
    };

    // The status screen SwgCuiTargets embeds (SwgCuiStatusGround / SwgCuiStatusSpace): a mediator that shows the health /
    // action / mind bars of one target.  The virtual slots it is driven through are the ones SwgCuiTargets calls.
    class TargetStatusPanel
    {
    public:
        virtual ~TargetStatusPanel() {}
        virtual CuiMediator *getMediator() = 0;
        virtual ObjectId getTargetId() = 0;                                      // vtable slot 14 (+0x38): the id of the current target
        virtual void setTarget(ObjectId tangibleObject) = 0;                     // slot 13 (+0x34)
        virtual void setFullStatus(bool on) = 0;                                 // slot 19 (+0x4c), called once with true by the SwgCuiTargets constructor
        virtual void setBarsVisible(bool health, bool action, bool mind) = 0;    // slot 21 (+0x54)
        virtual void updateNow() = 0;                                            // slot 4 (+0x10) with a frame time of 0
    };

    // The scene camera the target screens draw against (Object::getTransform_o2w of the camera object): the 3x4 matrix of the Transform, rows
    // are the x, y, z of the three axes and the position in column 3 (+0x0c / +0x1c / +0x2c), exactly the layout the original indexes.
    struct CameraFrame
    {
        CameraFrame() : valid(false) { for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) matrix[r][c] = r == c ? 1.0f : 0.0f; }
        bool valid;
        float matrix[3][4];
    };

    // What drawTargets asks about one object of the area scan (a TangibleObject reached through asClientObject (slot 17) -> asTangibleObject (slot 28)).
    struct TargetCandidate
    {
        TargetCandidate() : id(InvalidObjectId), inVisibleCell(false), attackable(false), primaryDefender(InvalidObjectId), radius(0.0f)
        {
            position[0] = position[1] = position[2] = 0.0f;
        }
        ObjectId id;                // NetworkId of the object
        ObjectFacts facts;
        bool inVisibleCell;         // the object's cell number is 0 or equals the cell number of its parent cell property
        bool attackable;            // the global "attack everything" debug flag, or (condition bit 8 clear and virtual slot 40 & 1)
        ObjectId primaryDefender;   // the first entry of the object's defender list (+0x2fc / +0x300), invalid when empty
        float position[3];          // world position (Object::getTransform_o2w translation)
        float radius;
    };

    // One entry of the player's waypoint list (8 byte entries, the object pointer at +4)
    struct WaypointInfo
    {
        WaypointInfo() : present(false), hasPlanetRecord(false), planetIsWorld(false)
        {
            position[0] = position[1] = position[2] = 0.0f;
            colorArgb[0] = colorArgb[1] = colorArgb[2] = colorArgb[3] = 1.0f;
        }
        bool present;               // the entry has a waypoint object
        bool hasPlanetRecord;       // the object's +0x394 record exists (the arrow is hidden without it)
        bool planetIsWorld;         // on the record's +0x28 cell: its +0x10 equals the world cell global
        float position[3];
        float colorArgb[4];         // the VectorArgb (a, r, g, b) of the waypoint's colour name (object + 0x370) in the colour map
    };

    // One plane of the camera's clip planes (reads 4 floats per plane from the camera object +0x170)
    struct ClipPlane
    {
        float a, b, c, d;
    };

    struct Services
    {
        // ---- Game ------------------------------------------------------------------------------------------------------------------------------
        std::function<bool()> hasPlayer;                                  // Game::getPlayer != 0
        std::function<bool()> hasPlayerCreature;                          // Game::getPlayerCreature != 0
        std::function<bool()> isSpace;                                    // Game::isSpace
        std::function<float()> getElapsedTime;                            // Game::getElapsedTime
        std::function<bool()> isProfanityFiltered;                        // Game::isProfanityFiltered
        std::function<bool()> isPlayerInNewbieHall;                       // the player's parent cell belongs to "object/building/general/shared_newbie_hall.iff"

        // ---- the player's creature -----------------------------------------------------------------------------------------------------------------
        std::function<bool()> isPlayerIncapacitated;                      // CreatureObject posture byte (+0x3d4) == 13 of the player creature
        std::function<int()> getPlayerIncapacitationCount;                // TangibleObject count (+0x378) of the player creature: the incapacitation time in seconds
        std::function<ObjectId()> getPlayerLookAtTarget;                  // the CachedNetworkId at CreatureObject +0x598
        std::function<ObjectId()> getPlayerPrimaryDefender;               // the first entry of the player's defender list (+0x2fc / +0x300), invalid when empty
        // out = the creature's primary defender (the intended target); result = out is valid || creature->hasState(1 = combat)
        std::function<bool(ObjectId &intendedTarget)> getIntendedTargetAndCombat;
        std::function<bool(const void *creature)> isPlayerCreature;       // creature == Game::getPlayer()

        // ---- other objects -------------------------------------------------------------------------------------------------------------------------
        std::function<ObjectFacts(ObjectId)> getObjectFacts;
        std::function<Unicode::String(ObjectId)> getObjectLocalizedName;  // ClientObject::getLocalizedName; empty when the id does not resolve

        // ---- CuiPreferences ----------------------------------------------------------------------------------------------------------------------
        std::function<bool()> getShowSystemMessages;
        std::function<float()> getSystemMessageDuration;

        // ---- CuiCombatManager --------------------------------------------------------------------------------------------------------------------
        std::function<void()> enqueuePeaceCommand;                        // ClientCommandQueue::enqueueCommand(crc("peace"), cms_invalid, "", false, 0)

        // ---- CuiActionManager ------------------------------------------------------------------------------------------------------------------
        std::function<void(const std::string &name, Action *action)> addAction;
        std::function<void(const std::string &id)> performAction;                  // performs the action with the empty parameter string
        std::function<void(Action *action)> removeAction;

        // ---- icons / status panel -----------------------------------------------------------------------------------------------
        // the icon of the command `commandName` on the image widget (CuiDragInfo type command, "/" + name -> CuiIconManager)
        std::function<void(UIImage &image, const std::string &commandName)> setCommandIcon;
        std::function<TargetStatusPanel *(bool space, UIPage &page)> createStatusPanel;

        // ---- SwgCuiAllTargets (the target brackets) -------------------------------------------------------------------------------------------
        std::function<bool(CameraFrame &frame)> getTargetingCamera;                         // the camera object of the ground scene
        std::function<float()> getTargetingRange;                                           // ClientGame/targetingRangeSpace (default 2048.0) or targetingRangeGround (default 160.0)
        std::function<void(int &x, int &y)> getTargetScreenCenter;                          // on the CuiManager: half the screen size on the ground, the cursor in space
        std::function<void(const float center[3], float radius, std::vector<ObjectId> &out)> findObjectsInSphere;
        std::function<TargetCandidate(ObjectId)> getTargetCandidate;
        std::function<bool(ObjectId)> isTargetSeenFromCamera;                               // the line of sight / visibility cache test
        std::function<bool(ObjectId, int &x, int &y)> projectTargetToScreen;                // the screen point above the object
        std::function<int(ObjectId)> getTargetTextHeight;
        std::function<void(ObjectId, int height)> setTargetTextHeight;
        std::function<bool(ObjectId target, float distance, float &accuracy)> getTargetAccuracy;   // the hit chance, clamped to 0 .. 1
        std::function<bool(const float center[3], float radius)> isSphereInView;            // frustum sphere test
        std::function<bool(ObjectId id, float center[3], float &radius)> getTargetSphere;   // the centre and radius of the object the id resolves to
        std::function<void(std::vector<ClipPlane> &out)> getCameraClipPlanes;               // the camera's clip planes (camera object +0x170: count, pointer)
        std::function<ObjectId()> getPlayerCreatureId;                                      // Game::getPlayerCreature's NetworkId, invalid without one
        std::function<void(float position[3])> getPlayerPosition;                           // Game::getPlayerCreature()'s world position
        std::function<bool()> getShowWaypointArrows;
        std::function<void(std::vector<WaypointInfo> &out)> getWaypoints;
        std::function<CuiMediator *(UIPage &page)> createReticle;
    };

    Services &services();                    // process-wide; filled in by the application / tests
    void reset();                            // all callbacks off, UNIMPLEMENTED log cleared
    // Logs "UNIMPLEMENTED: <what>" once per distinct text (to stderr) and keeps the set for tests.
    void reportUnimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();

    // The callbacks with the neutral answer when not installed (each logs once).
    bool hasPlayer();
    bool hasPlayerCreature();
    bool isSpace();
    float getElapsedTime();
    bool isProfanityFiltered();
    bool isPlayerInNewbieHall();
    bool isPlayerIncapacitated();
    int getPlayerIncapacitationCount();
    ObjectId getPlayerLookAtTarget();
    ObjectId getPlayerPrimaryDefender();
    bool getIntendedTargetAndCombat(ObjectId &intendedTarget);
    bool isPlayerCreature(const void *creature);
    ObjectFacts getObjectFacts(ObjectId id);
    Unicode::String getObjectLocalizedName(ObjectId id);
    bool getShowSystemMessages();
    float getSystemMessageDuration();
    void enqueuePeaceCommand();
    void addAction(const std::string &name, Action *action);
    void removeAction(Action *action);
    void performAction(const std::string &id);
    void setCommandIcon(UIImage &image, const std::string &commandName);
    TargetStatusPanel *createStatusPanel(bool space, UIPage &page);
    bool getTargetingCamera(CameraFrame &frame);
    float getTargetingRange();
    void getTargetScreenCenter(int &x, int &y);
    void findObjectsInSphere(const float center[3], float radius, std::vector<ObjectId> &out);
    TargetCandidate getTargetCandidate(ObjectId id);
    bool isTargetSeenFromCamera(ObjectId id);
    bool projectTargetToScreen(ObjectId id, int &x, int &y);
    int getTargetTextHeight(ObjectId id);
    void setTargetTextHeight(ObjectId id, int height);
    bool getTargetAccuracy(ObjectId target, float distance, float &accuracy);
    bool isSphereInView(const float center[3], float radius);
    bool getTargetSphere(ObjectId id, float center[3], float &radius);
    void getCameraClipPlanes(std::vector<ClipPlane> &out);
    ObjectId getPlayerCreatureId();
    void getPlayerPosition(float position[3]);
    bool getShowWaypointArrows();
    void getWaypoints(std::vector<WaypointInfo> &out);
    CuiMediator *createReticle(UIPage &page);
}

#endif
