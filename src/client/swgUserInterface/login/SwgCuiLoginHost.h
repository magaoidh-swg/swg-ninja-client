// SwgCuiLoginHost.h -- the seams between the SwgCui login / character-select screens (this library) and the libraries that own the classes they call into.
//
// Every hook documents the original function it stands for.  The record is process-wide (the original keeps all of this in statics).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINHOST_H

#include "Unicode.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

class CuiMediator;
class GameNetworkMessage;
class UITableModelDefault;
class UIWidget;
namespace MessageDispatch
{
    class Emitter;
    class MessageBase;
    class Receiver;
}

namespace SwgCuiLoginHost
{
    // The three kinds of message a CuiMessageBox emits (strings CLOSED, COMPLETED, PROGRESS_FINISHED).  The original tells them
    // apart with two dynamic_casts: a plain box message is Closed, the derived class is Completed / Progress.
    enum BoxMessageKind { BMK_notABoxMessage, BMK_closed, BMK_derived };

    struct Services
    {
        // GameNetwork
        std::function<void(const std::string &host, unsigned short port)> connectToLoginServer;
        std::function<void()> disconnectLoginServer;
        std::function<void()> disconnectConnectionServer;
        // GameNetwork +0xc != 0 (the login connection object exists)
        std::function<bool()> hasLoginServerConnection;
        // GameNetwork +4 != 0 (the connection server connection exists)
        std::function<bool()> isConnectedToConnectionServer;
        // called by CuiLoginManager: opens the connection server session of a cluster
        std::function<void(const std::string &address, unsigned short port, const std::string &clusterName)> connectToConnectionServer;
        std::function<void(const std::string &)> setLoginUserName;
        std::function<void(const std::string &)> setLoginPassword;
        std::function<std::string()> getLoginUserName;
        std::function<void(bool)> setCharacterSelectedFlag;
        std::function<void(const GameNetworkMessage &, bool reliable)> send;

        // ---- Game statics -------------------------------------------------------------------------------------------------------------------------------------
        std::function<bool()> getSinglePlayer;
        std::function<void(bool)> setSinglePlayer;                                                    // written by the Local button
        std::function<int()> getGameMode;                                                             // 1 disables the cancel button
        std::function<bool()> hasScene;                                                               // != 0 (a GroundScene exists)
        std::function<void()> quitScene;                                                              // vtable[3] (the running scene is told to end)
        std::function<int64_t()> getTimeMs;                                                           // Clock::timeMs (the low 32 bits are used)
        std::function<int()> random;                                                                  // Random::random

        // CuiTransition -
        // startTransition(from, to): with the "ClientUserInterface/transitions" debug flag off (the default) the original activates `to` and deactivates `from`
        // (CuiMediatorFactory::activate / deactivate); a host that has the transition mediator (CuiTransition) installs this hook instead.
        std::function<void(const std::string &from, const std::string &to)> startTransition;
        std::function<void(const std::string &name)> signalTransitionReady;
        std::function<bool()> isTransitionActive;

        // ---- CuiMessageBox -------------------------------------------------------------------------------------------------------------------------------------
        // handles are the CuiMessageBox pointers (opaque here)
        std::function<void *(const Unicode::String &text)> createInfoBox;
        std::function<void *(const Unicode::String &text)> createCancelBox;
        std::function<void *(const Unicode::String &text)> createPlainBox;
        std::function<void *(const Unicode::String &text)> createWaitingBox;                          // CuiMessageBox::createWaitingBox (a Cancel button and the runner)
        std::function<void(void *box)> killBox;
        std::function<void(void *box, const Unicode::String &text)> setBoxText;
        std::function<void(void *box, bool on)> setBoxRunner;                                         // CuiMessageBox::setRunner(on, true): the busy animation of the box
        std::function<void(void *box, MessageDispatch::Receiver &receiver)> connectBoxMessages;       // COMPLETED, CLOSED, PROGRESS_FINISHED
        std::function<void *(const MessageDispatch::MessageBase &message)> boxOfMessage;              // on the BoxMessage the message is
        std::function<BoxMessageKind(const MessageDispatch::MessageBase &message)> boxMessageKind;    // the dynamic_casts described above
        std::function<bool(void *box)> boxResultIsOk;                                                 // the box completed with its OK / default button

        // ---- UITable widget (type 0x55): the widget is reached through these hooks, its model (UITableModelDefault) directly ------------------------------
        std::function<UITableModelDefault *(UIWidget &table)> tableGetModel;                          // *(table + 0x120)
        std::function<int(UIWidget &table)> tableGetLastSelectedRow;
        std::function<void(UIWidget &table, int row)> tableSelectRow;                                 // -1 clears the selection
        std::function<void(UIWidget &table, bool ignore)> tableSetIgnoreDataChanges;
        std::function<void(UIWidget &table, bool ignore)> tableSetIgnoreSortingChanges;
        std::function<void(UIWidget &table)> tableLink;                                               // UIBaseObject::Link slot 26 (rebuilds the cell widgets)

        // ---- the 3D avatar viewer (CuiWidget3dObjectListViewer, ViewerWidget) ---------------------------------------------------------------------------------
        std::function<void(UIWidget &viewer, void *creature)> viewerAddObject;                        // addObject
        std::function<void(UIWidget &viewer, bool forceTarget)> viewerSetCameraForceTarget;           // setCameraForceTarget
        std::function<void(UIWidget &viewer)> viewerRecomputeZoom;                                    // recomputeZoom
        std::function<void(UIWidget &viewer)> viewerClear;
        std::function<void(UIWidget &viewer, bool paused)> viewerSetPaused;                           // setPaused
        std::function<float(UIWidget &viewer)> viewerGetCameraPitch;                                  // viewer +0x128 (stored as "DefaultViewerPitch" by the constructor)
        std::function<float(UIWidget &viewer)> viewerGetCameraYaw;                                    // viewer +0x124 (stored as "DefaultViewerYaw")
        std::function<void(UIWidget &viewer, float pitch)> viewerSetCameraPitch;                      // from the "DefaultViewerPitch" property
        std::function<void(UIWidget &viewer, float yaw)> viewerSetCameraYaw;                          // from the "DefaultViewerYaw" property, second argument true

        // ping socket (a UDP datagram socket bound to an ephemeral port)
        std::function<bool()> pingSocketCanRead;
        // vtable +4: receives up to `size` bytes; returns the byte count, 0 / negative for none; `fromHost` / `fromPort` identify the sender;
        // -1 is the "connection reset" result (an ICMP port unreachable)
        std::function<int(std::string &fromHost, unsigned short &fromPort, void *buffer, int size)> pingSocketReceive;
        std::function<void(const std::string &host, unsigned short port, const void *data, int size)> pingSocketSend;     // vtable +8

        // ---- objects (ObjectTemplateList / CreatureObject / CuiCachedAvatarManager equipment) ---------------------------------------------------------------
        // ObjectTemplateList::lookUp(crc): the template name, "" when the crc table has no such entry
        std::function<std::string(uint32_t crc)> lookUpObjectTemplateName;
        // the object system parts that CuiLoginManager::createCreature (CuiLoginManager.cpp) calls are these hooks
        std::function<void *(const std::string &templateName)> createObject;                          // ObjectTemplateList fetch + createObject + release; null when it fails
        std::function<void *(void *object)> asCreatureObject;                                         // dynamic_cast<CreatureObject *>; null if not
        std::function<void(void *creature)> createDefaultController;                                  // vtable +0x80
        std::function<void(void *object)> endBaselines;                                               // vtable +0x7c
        std::function<void(void *creature, const Unicode::String &name)> setCreatureName;
        std::function<void(void *creature)> preloadDetailLevels;                                      // appearance vtable +0x78 -> count, isDetailLevelAvailable(i) for every level
        std::function<void(void *creature)> setupLoadout;                                             // CuiCharacterLoadoutManager::setupLoadout (the default clothes of the species)
        std::function<void(void *creature)> destroyAvatarCreature;
        std::function<void(void *object)> destroyObject;                                              // the deleting destructor (vtable +0) of an object that is not a creature
        std::function<void *()> getPlayerCreature;                                                    // Game::getPlayerCreature (CuiCachedAvatarManager::saveCurrentPlayer)
        std::function<std::string(void *creature)> getObjectTemplateName;
        std::function<Unicode::String(void *creature)> getCreatureName;
        std::function<void()> saveMachineOptions;                                                     // writes swgemu_machineoptions.iff (the avatar / cluster the next start offers)
        std::function<std::string(void *creature)> getCustomizationData;
        std::function<void(void *creature, const std::string &customization)> setCustomizationData;
        // the items the player wears (the WEAR form of CuiCachedAvatarManager walks the equipment slots): template name, customization data
        // string and arrangement
        struct WornItem
        {
            std::string templateName;
            std::string customization;
            int arrangement;
            WornItem() : arrangement(0) {}
        };
        std::function<std::vector<WornItem>(void *creature)> getWornItems;
        // reading a cached avatar: creates `item`, applies its customization and puts it into the equipment slot of `creature`
        // (create + setAppearanceData + transfer); false when the template cannot be created or the transfer fails
        std::function<bool(void *creature, const WornItem &item)> equipWornItem;
        // the logged-in player's identity (account name, cluster name, network id); false without a player.  The account name is "default_temporary"
        // when the game network has none
        std::function<bool(std::string &account, std::string &cluster, int64_t &networkId)> getPlayerLoginInfo;
        std::function<std::string()> getSceneId;                                                      // the planet / scene name of the running scene

        // ---- scenes ---------------------------------------------------------------------------------------------------------------------------------------------
        // creates the GroundScene of the chosen terrain and makes it the game scene (the "Please Wait.  Loading Scene..." box is shown first)
        std::function<bool(const std::string &terrainFile, const std::string &avatarTemplate)> startGroundScene;
        // style CodeData lookups are done by CuiMediator::getCodeDataObject; this one is the SceneSelection list data (UIList items)
        std::function<bool(const std::string &terrainFile)> isTerrainFileValid;
        // the local time zone offset the cluster time zone column compares against (seconds)
        std::function<int()> getLocalTimeZoneOffset;
        // dynamic_cast<LoginConnection *>(emitter): true when the emitter of a "ConnectionClosed" message is the login server connection
        std::function<bool(const MessageDispatch::Emitter &emitter)> isLoginConnection;
        // ---- the scene list (UIListbox, type 0x18, reached through these hooks) and the one-frame render -----------------------------------------------------
        std::function<int(UIWidget &listbox)> listboxGetSelectedIndex;                                // listbox +0x114 (-1: none)
        std::function<void(UIWidget &listbox, int index)> listboxSelectIndex;
        std::function<void()> renderUiOnce;                                                           // draws one UI frame (the "Please Wait" box is visible while the scene loads)

        // ---- splash ----------------------------------------------------------------------------------------------------------------------------------------------
        std::function<std::string()> getLanguage;                                                     // UIManager +0xf0 (compared with "ja")
        std::function<unsigned int()> getGameFeatureBits;                                             // bit 0x10: Jump to Lightspeed
        std::function<std::string()> getVersionString;                                                // the part of the application version marker after the last '.'
        std::function<void()> openNextIoWinAfterSplash;                                               // new object 0x454 bytes + IoWinManager::open

        // ---- misc -----------------------------------------------------------------------------------------------------------------------------------------------
        std::function<void(const std::string &)> logWarning;                                          // Warning() sink for tests (the production Warning is used otherwise)
    };

    Services &services();                                    // process-wide; filled in by the application / tests

    // ---- helpers the screens call (each one stands for one original function and reports UNIMPLEMENTED when its hook is missing) --------------------------------
    // with the "ClientUserInterface/transitions" debug flag off (the default) CuiMediatorFactory::activate(to) then deactivate(from); the transition
    // mediator (CuiTransition) lives in another library, so a host that has it installs startTransition instead
    void startTransition(const char *from, const char *to);
    void signalTransitionReady(const char *name);
    // written by the cluster screens, read by the avatar creation screen: only a Jedi may be created on this cluster
    void setJediOnlyCharacterCreation(bool b);
    bool getJediOnlyCharacterCreation();
    // the box factories: returns the handle (null when the hook is missing)
    void *createInfoBox(const Unicode::String &text);
    void *createCancelBox(const Unicode::String &text);
    void *createPlainBox(const Unicode::String &text);
    void *createWaitingBox(const Unicode::String &text);
    void killBox(void *box);
    void setBoxText(void *box, const Unicode::String &text);
    void setBoxRunner(void *box, bool on);
    void connectBoxMessages(void *box, MessageDispatch::Receiver &receiver);
    void reset();                                            // all hooks off, UNIMPLEMENTED log cleared
    // Logs "UNIMPLEMENTED: <what>" once per distinct text (to stderr) and keeps the set for tests.
    void reportUnimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();
}

#endif
