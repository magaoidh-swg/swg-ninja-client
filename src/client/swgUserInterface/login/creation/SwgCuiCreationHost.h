// SwgCuiCreationHost.h -- the seams between the character creation flow (SwgCuiAvatarCreationHelper and the SetupProf / Location2 / Summary / BiographyEdit
// screens) and the libraries that own the classes it calls into.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREATIONHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREATIONHOST_H

#include "Unicode.h"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace SwgCuiCreationHost
{
    // StartingLocationData (0x48 bytes in the binary: name +0, planet +0xc, x / y / z +0x18 .. +0x20, cellId +0x24, image +0x30, descriptionId +0x3c)
    struct StartingLocationData
    {
        std::string name;
        std::string planet;
        float x, y, z;
        std::string cellId;
        std::string image;
        std::string descriptionId;
        StartingLocationData() : x(0.0f), y(0.0f), z(0.0f) {}
    };
    // SwgCuiAvatarLocation2::LocationStatus (0x4c bytes: the data and the "available" byte at +0x48)
    typedef std::pair<StartingLocationData, bool> LocationStatus;
    typedef std::vector<LocationStatus> LocationStatusVector;

    struct Point { int x, y; };

    struct Services
    {
        // ---- CreatureObject (handle = CreatureObject *) -----------------------------------------------------------------------------------------------------
        std::function<std::string(const void *creature)> getObjectTemplateName;                        // the shared template name
        std::function<Unicode::String(const void *creature)> getObjectName;
        std::function<void(void *creature, const Unicode::String &name)> setObjectName;
        std::function<float(const void *creature)> getScaleFactor;                                     // creature +0x734
        std::function<void(void *creature, float scale)> setScaleFactor;
        // fetch + writeLocalDataToString: false when the object has no customization data
        std::function<bool(const void *object, std::string &customization)> getCustomization;
        std::function<void(void *creature, const std::string &customization)> setCustomization;
        std::function<void *(const void *creature)> getHairObject;                                     // the object in the "hair" slot, null when none
        // creates a copy of the hair of `src` (same template, same customization, endBaselines) and equips it on `dst` (CuiCharacterHairManager::replaceHair)
        std::function<void(void *src, void *dst)> copyHair;
        // up to the scale: a new creature of the same object template as `base`, with a CreatureController and endBaselines
        std::function<void *(const void *base)> createCreatureLike;
        std::function<bool(void *creature, float seconds)> alterCreature;                              // vtable +0x10 (true: conclude must follow)
        std::function<void(void *creature)> concludeCreature;                                          // vtable +0x14
        // every detail level of the creature's (and its worn items') skeletal appearance is available (rebuilds the appearance when dirty)
        std::function<bool(void *creature)> areAllDetailLevelsAvailable;
        std::function<void(void *creature)> destroyCreature;                                           // vtable +0 (deleting destructor)
        // The original keeps the active creature in a Watcher<CreatureObject>, while the
        // duplicate pool is an ordinary pointer vector. Opaque handles preserve that
        // ownership distinction without imposing engine objects on UI-only hosts.
        std::function<void *(void *creature)> createCreatureWatcher;
        std::function<void *(const void *watcher)> getWatchedCreature;
        std::function<void(void *watcher)> destroyCreatureWatcher;
        std::function<void(void *dst, const void *src)> copyObjectScale;                               // Object::setScale(src +0x44)
        std::function<void(void *creature)> resetRotateTranslate;                                      // vtable +0x58: identity transform
        std::function<float(const void *creature)> getAppearanceSphereRadius;
        std::function<void *(const std::string &sharedTemplateName)> createCreature;                   // ObjectTemplate::createObject by name, null on failure
        std::function<void(void *creature, const std::string &profession)> setupPlayer;                // PlayerCreationManagerClient::setupPlayer
        std::function<std::vector<std::string>(const void *creature)> getSkillNames;                   // creature +0x604 skill set, in set order
        std::function<int(const void *creature, int attribute)> getAttribute;                          // creature +0x410 + 4 * attribute
        // the pedestal object (object/tangible/ui/shared_ui_char_cust_pedestal.iff); null on failure
        std::function<void *(const std::string &sharedTemplateName)> createPedestal;
        std::function<void(void *object)> destroyObject;                                               // vtable +0 (deleting destructor) of the pedestal
        // helpers: the equipment / hair customization copy of duplicateCreatureWithClothesAndCustomization
        std::function<void(void *src, void *dst)> copyClothes;
        // first gives the copy a client side network id (ClientImageDesignerManager + Object::setNetworkId): the worn objects it then puts into
        // the copy's slots are contained by that id (with the invalid id of a new object their containedBy does not change, so they are never worn)
        std::function<void(void *creature)> assignClientNetworkId;
        // fetch + loadLocalDataFromString + release: the string goes into the customization data only (not setAppearanceData)
        std::function<void(void *object, const std::string &customization)> loadCustomization;

        // ---- the biography editor (SwgCuiBiographyEdit; handles are PlayerObject * / CreatureObject *, network ids are the 64 bit ids) ----------------------------
        std::function<bool()> isAdminEnabled;                                                          // ConfigClientGame ([ClientGame] 0fd345d9, default false)
        std::function<void *(int64_t networkId)> findPlayerObject;                                     // the cached id's object -> creature -> PlayerObject, null when out of range
        std::function<bool(int64_t networkId)> isNetworkIdValid;                                       // CachedNetworkId::isValid
        std::function<void *(const void *player)> getPlayerCreature;                                   // the creature that contains the PlayerObject
        std::function<int64_t(const void *creature)> getCreatureNetworkId;                             // family
        std::function<void(void *creature, int64_t networkId)> setCreatureNetworkId;                   // brackets cache save with the created id
        std::function<Unicode::String(const void *creature)> getCreatureLocalizedName;
        std::function<bool(const void *player)> playerHaveBiography;
        std::function<Unicode::String(const void *player)> playerGetBiography;
        std::function<void(const void *player, bool have)> playerSetHaveBiography;
        // ClientCommandQueue::enqueueCommand(hash, target, params)
        std::function<void(uint32_t crcHash, int64_t target, const Unicode::String &params)> enqueueCommandTarget;

        // the summary screen's CuiCreatureAttributes and CuiCreatureSkillsList: mediators built on a page of the screen
        std::function<void *(void *page, bool skillsList)> creatureWidgetCreate;                       // new + CuiMediator::fetch (page = UIPage *)
        std::function<void(void *widget)> creatureWidgetRelease;
        std::function<void(void *widget)> creatureWidgetActivate;
        std::function<void(void *widget)> creatureWidgetDeactivate;
        std::function<void(void *widget, void *creature)> creatureWidgetUpdate;                        // attributes / skills
        std::function<void(void *widget, bool visible)> creatureWidgetSetPageVisible;                  // widget->getPage().SetVisible
        std::function<void(void *attributes, bool flag)> creatureAttributesSetFlag;

        // ---- CuiWidget3dObjectListViewer (handle = the viewer widget) -----------------------------------------------------------------------------------------
        std::function<void(void *viewer, void *object)> viewerAddObject;
        std::function<void(void *viewer, void *object)> viewerRemoveObject;
        std::function<void(void *viewer)> viewerClearObjects;
        std::function<void(void *viewer, bool paused)> viewerSetPaused;
        std::function<void(void *viewer, bool b)> viewerSetViewDirty;
        std::function<void(void *viewer, bool b)> viewerSetCameraForceTarget;
        std::function<void(void *viewer)> viewerRecomputeZoom;
        std::function<void(void *viewer, float x, float y, float z)> viewerSetCameraLookAt;            // setCameraLookAt(Vector, true)
        std::function<void(void *viewer, float bias)> viewerSetCameraLodBias;
        std::function<void(void *viewer, bool b)> viewerSetCameraLodBiasOverride;
        std::function<void(void *viewer, float pitch)> viewerSetCameraPitch;
        std::function<void *(void *viewer, const Point &p)> viewerGetObjectAt;

        // ---- CuiTurntableAdapter (handle = the adapter) ------------------------------------------------------------------------------------------------------
        std::function<void *(void *viewer)> turntableCreate;
        std::function<void(void *turntable)> turntableDestroy;
        std::function<void(void *turntable)> turntableArrange;
        std::function<void(void *turntable, int index, bool playSound)> turntableTurnTo;
        std::function<void(void *turntable, float seconds)> turntableUpdate;
        std::function<void *(void *turntable)> turntableGetCurrentObject;
        std::function<void(void *turntable, float spacing)> turntableSetSpacingModifier;
        std::function<void(void *turntable, bool b)> turntableSetTurnToFace;

        // animation / emotes (CuiAvatarCreationEmotes, CuiAnimationManager::attemptPlayEmote) -
        std::function<bool(const std::string &group, const std::string &profession, std::string &emote)> findRandomEmote;
        std::function<void(void *creature, const std::string &emote)> playEmote;

        // ---- game data -----------------------------------------------------------------------------------------------------------------------------------------
        std::function<std::vector<std::string>()> getProfessionNames;                                  // PlayerCreationManager::getProfessionVector(sv, "")
        std::function<bool(const std::string &profession)> professionSkillExists;                      // SkillManager::getSkill != null
        std::function<Unicode::String(const std::string &skill)> localizeSkillName;
        std::function<Unicode::String(const std::string &skill)> localizeSkillDescription;
        std::function<LocationStatusVector()> getStartingLocations;                                    // StartingLocationManager::getLocations (all available)
        std::function<void *(const std::string &planetName)> createPlanetObject;                       // PlanetInfoManagerClient::createObjectForPlanet(name, true)
        std::function<std::string(const void *planetObject)> getPlanetName;                            // the object's debug name
        std::function<Unicode::String(const void *planetObject)> getPlanetLocalizedName;
        std::function<Unicode::String(const void *planetObject)> getPlanetLocalizedDescription;
        std::function<std::string()> getDefaultStartLocation;                                          // ConfigClientGame::getDefaultStartLocation ("bestine")
        std::function<std::string()> getPlayerName;                                                    // ConfigClientGame::getPlayerName (single player name)
        std::function<bool()> getUseNewbieTutorial;                                                    // CuiPreferences
        std::function<void(bool)> setUseNewbieTutorial;                                                // CuiPreferences
        std::function<void(uint32_t crcHash, const Unicode::String &params)> enqueueCommand;            // ClientCommandQueue (target NetworkId::cms_invalid)
        std::function<std::string()> getCentralServerName;                                             // GameNetwork::getCentralServerName

        // ---- scenes / flow ---------------------------------------------------------------------------------------------------------------------------------------
        // SwgCuiSceneSelection::startScene(templateName, creature) on the mediator CuiMediatorFactory::get("SceneSelection"): single player only, true when the scene started and now owns the creature
        std::function<bool(const std::string &templateName, void *creature)> startScene;
        // SwgCuiHudFactory::findMediatorForCurrentHud + activate (false when there is none)
        std::function<bool()> activateCurrentHud;
        std::function<void(bool)> exitGame;                                                            // CuiManager::exitGame
        std::function<bool()> hasScene;
        // CuiMediatorFactory::activate(name, 0, true) (the default when the hook is missing)
        std::function<void(const char *name)> activateMediator;

        // ---- time / audio (stopMusic / restartMusic) -------------------------------------------------------------------------------------------------------
        std::function<double()> getElapsedSeconds;                                                     // PerformanceTimer (monotonic seconds)
        std::function<void(int ms)> sleepMs;                                                           // Sleep(5)
        std::function<bool()> isMusicPlaying;                                                          // Audio::isSoundPlaying(creation music)
        std::function<void(float fadeSeconds)> stopMusicSound;                                         // Audio::stopSound(creation music, fade)
        std::function<void(float deltaSeconds)> audioAlter;                                            // Audio::alter(dt, 0)
        std::function<void(bool)> restartMainMusic;                                                    // CuiManager::restartMusic
        std::function<float(float lo, float hi)> randomReal;                                           // Random::random * 1.3504178e-09 + 0.1 (seconds)
    };

    Services &services();                       // process-wide; filled in by the application / tests
    void reset();                               // all hooks off
    // logs "UNIMPLEMENTED: <what>" once per distinct text (shares the set of SwgCuiLoginHost::unimplementedReports())
    void unimplemented(const char *what);
}

#endif
