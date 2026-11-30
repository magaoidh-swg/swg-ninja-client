// SwgCuiOptExternals.cpp -- see SwgCuiOptExternals.h.
#include "SwgCuiOptExternals.h"

#include "Audio.h"
#include "Bloom.h"
#include "CharacterLodManager.h"
#include "ClientHeadTracking.h"
#include "ClientObjectServices.h"
#include "ClientProceduralTerrainAppearance.h"
#include "CockpitCamera.h"
#include "ConfigClientGame.h"
#include "ConfigClientSkeletalAnimation.h"
#include "ConfigClientTerrain.h"
#include "ConfigClientUserInterface.h"
#include "ConfigClientUserInterfaceChat.h"
#include "CuiChatBubbleManager.h"
#include "CuiChatManager.h"
#include "CuiCombatManager.h"
#include "CuiIconManager.h"
#include "CuiIoWin.h"
#include "CuiMediatorHost.h"
#include "CuiPreferences.h"
#include "DetailAppearance.h"
#include "DirectInput.h"
#include "FreeChaseCamera.h"
#include "Game.h"
#include "Graphics.h"
#include "GroundScene.h"
#include "NebulaManagerClient.h"
#include "OverheadMap.h"
#include "ParticleEffectAppearance.h"
#include "PlayerCreatureController.h"
#include "ShadowManager.h"
#include "SkeletalAppearance2.h"
#include "TerrainEnvironmentConfig.h"
#include "TerrainObject.h"
#include "WorldSnapshot.h"

#include <algorithm>
#include <string>

namespace SwgCuiOptExternals
{
    namespace
    {
        Slot s_slots[EO_count];
        bool s_bound = false;
        Hooks s_hooks;

        const char *const s_names[EO_count] = {
#define SWGCUIOPT_X(name, kind) #name,
            SWGCUIOPT_EXTERNAL_SLOTS(SWGCUIOPT_X)
#undef SWGCUIOPT_X
        };

        const char s_kinds[EO_count + 1] = {
#define SWGCUIOPT_X(name, kind) #kind[0],
            SWGCUIOPT_EXTERNAL_SLOTS(SWGCUIOPT_X)
#undef SWGCUIOPT_X
            0
        };

        // ---- binding helpers ----------------------------------------------------------------------------------------------------------------------
        void bindBool(Id id, std::function<void(bool)> set, std::function<bool()> get, std::function<bool()> def)
        {
            Slot &s = s_slots[id];
            s.bound = true;
            s.setBool = set;
            s.getBool = get;
            s.getDefaultBool = def;
        }

        void bindFloat(Id id, std::function<void(float)> set, std::function<float()> get, std::function<float()> def)
        {
            Slot &s = s_slots[id];
            s.bound = true;
            s.setFloat = set;
            s.getFloat = get;
            s.getDefaultFloat = def;
        }

        void bindInt(Id id, std::function<void(int)> set, std::function<int()> get, std::function<int()> def)
        {
            Slot &s = s_slots[id];
            s.bound = true;
            s.setInt = set;
            s.getInt = get;
            s.getDefaultInt = def;
        }

        // a setting whose owner has no reconstructed setter: the value is kept here; `initial` reads the owner's current value when there is a getter
        void standInBool(Id id, bool initial, bool def, const char *what)
        {
            Slot &s = s_slots[id];
            s.bound = false;
            s.standInBool = initial;
            const std::string message = std::string(what) + ": the change is not applied";
            s.setBool = [id, message](bool v) { s_slots[id].standInBool = v; unimplemented(message.c_str()); };
            s.getBool = [id]() { return s_slots[id].standInBool; };
            s.getDefaultBool = [def]() { return def; };
        }

        void standInFloat(Id id, std::function<float()> initial, std::function<float()> def, const char *what)
        {
            Slot &s = s_slots[id];
            s.bound = false;
            s.standInFloat = 0.0f;
            const std::string message = std::string(what) + ": the change is not applied";
            s.setFloat = [id, message](float v) {
                s_slots[id].standInFloat = v;
                s_slots[id].standInInt = 1;
                unimplemented(message.c_str());
            };
            s.getFloat = [id, initial]() {
                Slot &slotRef = s_slots[id];
                if (!slotRef.standInInt)
                {
                    slotRef.standInFloat = initial();
                }
                return slotRef.standInFloat;
            };
            s.getDefaultFloat = def;
            s.standInInt = 0;      // 0: the stand-in has not been written yet and follows the owner's getter
        }

        // the owner has a setter but no reconstructed getter: the setter is called and the value is mirrored here (the original reads the owner's global)
        void bindBoolMirror(Id id, bool initial, std::function<void(bool)> set, std::function<bool()> def)
        {
            Slot &s = s_slots[id];
            s.bound = true;
            s.standInBool = initial;
            s.setBool = [id, set](bool v) { s_slots[id].standInBool = v; set(v); };
            s.getBool = [id]() { return s_slots[id].standInBool; };
            s.getDefaultBool = def;
        }

        void bindFloatMirror(Id id, float initial, std::function<void(float)> set, std::function<float()> def)
        {
            Slot &s = s_slots[id];
            s.bound = true;
            s.standInFloat = initial;
            s.setFloat = [id, set](float v) { s_slots[id].standInFloat = v; set(v); };
            s.getFloat = [id]() { return s_slots[id].standInFloat; };
            s.getDefaultFloat = def;
        }

        void bindAll()
        {
            for (int i = 0; i < EO_count; ++i)
            {
                s_slots[i] = Slot();
                s_slots[i].name = s_names[i];
                s_slots[i].kind = s_kinds[i];
            }

            // ---- ui -----------------------------------------------------------------------------------------------------------------------------------
            bindBool(EO_winKeyWindowed, [](bool v) { DirectInput::setWindowedWindowsKeyEnabled(v); }, []() { return DirectInput::getWindowedWindowsKeyEnabled(); }, getFalse);
            bindBool(EO_winKeyFullscreen, [](bool v) { DirectInput::setFullscreenWindowsKeyEnabled(v); }, []() { return DirectInput::getFullscreenWindowsKeyEnabled(); }, getFalse);
            bindBool(EO_overheadMapAllowRotate, [](bool v) { OverheadMap::setAllowRotate(v); }, []() { return OverheadMap::getAllowRotate(); }, getTrue);
            bindBool(EO_resEntangleResistance, [](bool v) { CuiIconManager::setEntangleResistance(v); }, []() { return CuiIconManager::getEntangleResistance(); }, getFalse);
            bindBool(EO_resColdResist, [](bool v) { CuiIconManager::setColdResist(v); }, []() { return CuiIconManager::getColdResist(); }, getFalse);
            bindBool(EO_resConductivity, [](bool v) { CuiIconManager::setConductivity(v); }, []() { return CuiIconManager::getConductivity(); }, getFalse);
            bindBool(EO_resDecayResist, [](bool v) { CuiIconManager::setDecayResist(v); }, []() { return CuiIconManager::getDecayResist(); }, getFalse);
            bindBool(EO_resFlavor, [](bool v) { CuiIconManager::setFlavor(v); }, []() { return CuiIconManager::getFlavor(); }, getFalse);
            bindBool(EO_resHeatResist, [](bool v) { CuiIconManager::setHeatResist(v); }, []() { return CuiIconManager::getHeatResist(); }, getFalse);
            bindBool(EO_resMalleability, [](bool v) { CuiIconManager::setMalleability(v); }, []() { return CuiIconManager::getMalleability(); }, getFalse);
            bindBool(EO_resPotentialEnergy, [](bool v) { CuiIconManager::setPotentialEnergy(v); }, []() { return CuiIconManager::getPotentialEnergy(); }, getFalse);
            bindBool(EO_resOverallQuality, [](bool v) { CuiIconManager::setOverallQuality(v); }, []() { return CuiIconManager::getOverallQuality(); }, getFalse);
            bindBool(EO_resShockResistance, [](bool v) { CuiIconManager::setShockResistance(v); }, []() { return CuiIconManager::getShockResistance(); }, getFalse);
            bindBool(EO_resToughness, [](bool v) { CuiIconManager::setToughness(v); }, []() { return CuiIconManager::getToughness(); }, getFalse);

            // ---- terrain ------------------------------------------------------------------------------------------------------------------------------
            bindFloat(EO_terrainThresholdHigh, [](float v) { TerrainObject::setHighLevelOfDetailThreshold(v); }, []() { return TerrainObject::getHighLevelOfDetailThreshold(); },
                      []() { return TerrainEnvironmentConfig::get().highLevelOfDetailThreshold; });
            bindFloat(EO_terrainThreshold, [](float v) { TerrainObject::setLevelOfDetailThreshold(v); }, []() { return TerrainObject::getLevelOfDetailThreshold(); },
                      []() { return TerrainEnvironmentConfig::get().threshold; });
            bindBool(EO_floraFarRadial, [](bool v) { ClientProceduralTerrainAppearance::setDynamicFarFloraEnabled(v); }, []() { return ClientProceduralTerrainAppearance::getDynamicFarFloraEnabled(); },
                     []() { return TerrainEnvironmentConfig::get().dynamicFarFloraEnabled; });
            bindBool(EO_floraNearRadial, [](bool v) { ClientProceduralTerrainAppearance::setDynamicNearFloraEnabled(v); }, []() { return ClientProceduralTerrainAppearance::getDynamicNearFloraEnabled(); },
                     []() { return TerrainEnvironmentConfig::get().dynamicNearFloraEnabled; });
            bindBool(EO_floraNonCollidable, [](bool v) { ClientProceduralTerrainAppearance::setStaticNonCollidableFloraEnabled(v); },
                     []() { return ClientProceduralTerrainAppearance::getStaticNonCollidableFloraEnabled(); }, []() { return TerrainEnvironmentConfig::get().staticNonCollidableFloraEnabled; });
            bindFloat(EO_floraNearRadialDistance, [](float v) { ClientProceduralTerrainAppearance::setDynamicNearFloraDistance(v); },
                      []() { return ClientProceduralTerrainAppearance::getDynamicNearFloraDistance(); }, []() { return 32.0f; });
            bindFloat(EO_floraNonCollidableDistance, [](float v) { ClientProceduralTerrainAppearance::setStaticNonCollidableFloraDistance(v); },
                      []() { return ClientProceduralTerrainAppearance::getStaticNonCollidableFloraDistance(); }, []() { return 64.0f; });
            bindFloat(EO_waterDetail, [](float v) { ConfigClientTerrain::setWaterDetailLevel(v); }, []() { return ConfigClientTerrain::getWaterDetailLevel(); },
                      []() { return ConfigClientTerrain::getDefaultWaterDetailLevel(); });

            // ---- sound --------------------------------------------------------------------------------------------------------------------------------
            bindFloat(EO_volumeEffects, [](float v) { Audio::setSoundEffectVolume(v); }, []() { return Audio::getSoundEffectVolume(); }, []() { return 1.0f; });                      // sound category 1
            bindFloat(EO_volumeMaster, [](float v) { Audio::setMasterVolume(v); }, []() { return Audio::getMasterVolume(); }, []() { return 1.0f; });
            bindFloat(EO_volumeMusicBg, [](float v) { Audio::setBackGroundMusicVolume(v); }, []() { return Audio::getBackGroundMusicVolume(); }, []() { return 0.75f; });             // sound category 8
            bindFloat(EO_volumeMusicPlayer, [](float v) { Audio::setPlayerMusicVolume(v); }, []() { return Audio::getPlayerMusicVolume(); }, []() { return 0.5f; });                  // sound category 9
            bindFloat(EO_volumeUi, [](float v) { Audio::setUserInterfaceVolume(v); }, []() { return Audio::getUserInterfaceVolume(); }, []() { return 0.75f; });                      // sound category 4
            bindBool(EO_soundEnabled, [](bool v) { Audio::setEnabled(v); }, []() { return Audio::isEnabled(); }, []() { return Audio::isEnabled(); });
            bindInt(EO_soundMaxSamples, [](int v) { Audio::setRequestedMaxNumberOfSamples(v); }, []() { return Audio::getRequestedMaxNumberOfSamples(); }, []() { return 32; });

            // ---- misc ---------------------------------------------------------------------------------------------------------------------------------
            bindBool(EO_showCockpit, [](bool v) { CockpitCamera::setShowCockpit(v); }, []() { return CockpitCamera::getShowCockpit(); }, getTrue);

            // ---- graphics -----------------------------------------------------------------------------------------------------------------------------
            bindFloat(EO_brightness,
                      [](float v) { Game::setBrightnessContrastGammaStatics(Game::isSpace(), v, Game::getContrast(), Game::getGamma()); Graphics::setBrightness(v); },
                      []() { return Game::getBrightness(); }, []() { return Game::getDefaultBrightness(); });
            bindFloat(EO_contrast,
                      [](float v) { Game::setBrightnessContrastGammaStatics(Game::isSpace(), Game::getBrightness(), v, Game::getGamma()); Graphics::setContrast(v); },
                      []() { return Game::getContrast(); }, []() { return Game::getDefaultContrast(); });
            bindFloat(EO_gamma,
                      [](float v) { Game::setBrightnessContrastGammaStatics(Game::isSpace(), Game::getBrightness(), Game::getContrast(), v); Graphics::setGamma(v); },
                      []() { return Game::getGamma(); }, []() { return Game::getDefaultGamma(); });
            bindFloat(EO_fieldOfView, &GroundScene::setFieldOfViewDegrees, &GroundScene::getFieldOfViewDegrees, &ConfigClientGame::getCameraFieldOfView);
            bindFloat(EO_farPlane, &GroundScene::setFarPlane, &GroundScene::getFarPlane, &ConfigClientGame::getCameraFarPlane);
            bindFloat(EO_staticLodBias, [](float v) { DetailAppearance::setDetailLevelBias(v); }, []() { return DetailAppearance::getDetailLevelBias(); },
                      []() { return ClientObjectConfig::getDetailLevelBias(); });
            bindFloat(EO_characterLodBias, [](float v) { SkeletalAppearance2::setDetailLevelBias(v); }, []() { return SkeletalAppearance2::getDetailLevelBias(); },
                      []() { return ClientObjectConfig::getDetailLevelBias(); });
            bindFloat(EO_particleLodBias, [](float v) { ParticleEffectAppearance::setGlobalLodBias(v); }, []() { return ParticleEffectAppearance::getGlobalLodBias(); },
                      []() { return ClientObjectConfig::getDetailLevelBias(); });
            bindFloat(EO_nebulaDensity, [](float v) { CuiPreferences::setGlobalNebulaDensity(v); NebulaManagerClient::Config::setRegenerate(true); },
                      []() { return CuiPreferences::getGlobalNebulaDensity(); }, []() { return CuiPreferences::getGlobalNebulaDensityDefault(); });
            bindBool(EO_renderShadows, [](bool v) { ShadowManager::setEnabled(v); }, []() { return ShadowManager::getEnabled(); }, getTrue);
            bindBool(EO_shadowsCharNone, [](bool v) { ShadowManager::setSkeletalShadowsNone(v); }, []() { return ShadowManager::getSkeletalShadowsNone(); }, getTrue);
            bindBool(EO_shadowsCharSimple, [](bool v) { ShadowManager::setSkeletalShadowsSimple(v); }, []() { return ShadowManager::getSkeletalShadowsSimple(); }, getFalse);
            bindBool(EO_shadowsCharVolume, [](bool v) { ShadowManager::setSkeletalShadowsVolumetric(v); }, []() { return ShadowManager::getSkeletalShadowsVolumetric(); }, getFalse);
            bindBool(EO_shadowsNonCharNone, [](bool v) { ShadowManager::setMeshShadowsNone(v); }, []() { return !ShadowManager::getMeshShadowsVolumetric(); }, getTrue);
            bindBool(EO_shadowsNonCharVolume, [](bool v) { ShadowManager::setMeshShadowsVolumetric(v); }, []() { return ShadowManager::getMeshShadowsVolumetric(); }, getFalse);
            bindFloat(EO_worldDetailBias, [](float v) { WorldSnapshot::setDetailLevelBias(v); }, []() { return WorldSnapshot::getDetailLevelBias(); },
                      []() { return 0.0f; });
            bindFloat(EO_shadowDetail, [](float v) { ShadowManager::setShadowDetailLevel(v); }, []() { return ShadowManager::getShadowDetailLevel(); }, []() { return 0.0f; });
            bindBool(EO_batchRenderer,
                     [](bool v) {
                         bool enabled = true;
                         float fraction = 0.0f;
                         SkeletalAppearance2::getBatchRenderScreenFraction(enabled, fraction);
                         SkeletalAppearance2::setBatchRenderScreenFraction(v, fraction);
                     },
                     []() {
                         bool enabled = true;
                         float fraction = 0.0f;
                         SkeletalAppearance2::getBatchRenderScreenFraction(enabled, fraction);
                         return enabled;
                     },
                     getFalse);
            bindBool(EO_characterLodManager,
                     [](bool v) {
                         bool enabled = ConfigClientSkeletalAnimation::getLodManagerEnable();
                         float first = ConfigClientSkeletalAnimation::getLodManagerFirstLodCount();
                         int every = ConfigClientSkeletalAnimation::getLodManagerEveryOtherFrameSkinningCharacterCount();
                         int hard = ConfigClientSkeletalAnimation::getLodManagerHardSkinningCharacterCount();
                         CharacterLodManager::getConfiguration(enabled, first, every, hard);
                         CharacterLodManager::setConfiguration(v, first, every, hard);
                     },
                     []() {
                         bool enabled = ConfigClientSkeletalAnimation::getLodManagerEnable();
                         float first = ConfigClientSkeletalAnimation::getLodManagerFirstLodCount();
                         int every = ConfigClientSkeletalAnimation::getLodManagerEveryOtherFrameSkinningCharacterCount();
                         int hard = ConfigClientSkeletalAnimation::getLodManagerHardSkinningCharacterCount();
                         CharacterLodManager::getConfiguration(enabled, first, every, hard);
                         return enabled;
                     },
                     []() { return ConfigClientSkeletalAnimation::getLodManagerEnable(); });
            bindBoolMirror(EO_simpleCameraCollision, false, [](bool v) { FreeChaseCamera::setSingleRayCollision(v); }, getFalse);
            bindBool(EO_screenshotBmp, [](bool v) { if (v) Graphics::setScreenShotFormat(static_cast<GlScreenShotFormat>(1)); },
                     []() { return static_cast<int>(Graphics::getScreenShotFormat()) == 1; }, getFalse);
            bindBool(EO_screenshotTga, [](bool v) { if (v) Graphics::setScreenShotFormat(static_cast<GlScreenShotFormat>(0)); },
                     []() { return static_cast<int>(Graphics::getScreenShotFormat()) == 0; }, getFalse);
            bindBool(EO_screenshotJpg, [](bool v) { if (v) Graphics::setScreenShotFormat(static_cast<GlScreenShotFormat>(2)); },
                     []() { return static_cast<int>(Graphics::getScreenShotFormat()) == 2; }, getTrue);
            bindInt(EO_screenshotQuality, [](int v) { Graphics::setScreenShotQuality(v); }, []() { return Graphics::getScreenShotQuality(); }, []() { return 100; });
            bindBool(EO_fadeObjects, [](bool v) { DetailAppearance::setFadeInEnabled(v); }, []() { return DetailAppearance::getFadeInEnabled(); }, getTrue);
            bindBool(EO_crossFadeDetailLevels, [](bool v) { DetailAppearance::setCrossFadeEnabled(v); }, []() { return DetailAppearance::getCrossFadeEnabled(); }, getTrue);
            bindBool(EO_bloom, [](bool v) { Bloom::setEnabled(v); }, []() { return Bloom::getEnabled(); }, getFalse);

            // ---- controls -----------------------------------------------------------------------------------------------------------------------------
            bindFloatMirror(EO_cameraZoomSpeed, ConfigClientGame::getFreeChaseCameraZoomSpeed(), [](float v) { FreeChaseCamera::setZoomSpeed(v); },
                      []() { return ConfigClientGame::getFreeChaseCameraZoomSpeed(); });
            standInFloat(EO_mouseSensitivity, []() { return GroundScene::getMouseSensitivity(); }, []() { return ConfigClientGame::getMouseSensitivity(); },
                         "GroundScene mouse sensitivity");
            bindInt(EO_deadZone, [](int v) { CuiIoWin::setDeadZoneSize(v); }, []() { return CuiIoWin::getDeadZoneSize(); },
                    []() { int x = 0, y = 0; ConfigClientUserInterface::getReticleDeadZoneSize(x, y); return x; });
            bindBool(EO_invertMouseLook, [](bool v) { GroundScene::setInvertMouse(v); }, []() { return GroundScene::getInvertMouse(); }, []() { return ConfigClientGame::getInvertMouse(); });
            bindBool(EO_runDefault, [](bool v) { PlayerCreatureController::setRunWhenMoving(v); }, []() { return PlayerCreatureController::getRunWhenMoving(); },
                     []() { return ConfigClientGame::getRunWhenMoving(); });
            bindBool(EO_trackIr, [](bool v) { ClientHeadTracking::setEnabled(v); }, []() { return ClientHeadTracking::getEnabled(); }, getFalse);
            // [ClientGame] autoInviteReject / shipAutolevelDefault (ConfigClientGame) as CuiPreferences::install read them
            bindBool(EO_autoInviteRejectDefault, [](bool) {}, &CuiPreferences::getAutoInviteRejectDefault, &CuiPreferences::getAutoInviteRejectDefault);
            bindBool(EO_shipAutolevelDefault, [](bool) {}, &CuiPreferences::getShipAutolevelDefault, &CuiPreferences::getShipAutolevelDefault);

            // ---- combat -------------------------------------------------------------------------------------------------------------------------------
            // SwgCuiOptCombat: setter / getter / default of each control, bound to the reconstructed owner CuiCombatManager
            // the getters read / 39 / 38 and CuiDamageManager reads the same globals (OverlayScreenHost)
            bindFloat(EO_damageNumSize, [](float v) { CuiCombatManager::setDamageOverHeadSizeModifier(v); }, []() { return CuiCombatManager::getDamageOverHeadSizeModifier(); },
                      []() { return ConfigClientUserInterface::getDamageOverHeadSizeModifier(); });
            bindBool(EO_damageNumOthers, [](bool v) { CuiCombatManager::setShowDamageOverHeadOthers(v); }, []() { return CuiCombatManager::getShowDamageOverHeadOthers(); },
                     []() { return ConfigClientUserInterface::getShowDamageOverHeadOthers(); });
            bindBool(EO_damageNumSelf, [](bool v) { CuiCombatManager::setShowDamageOverHeadSelf(v); }, []() { return CuiCombatManager::getShowDamageOverHeadSelf(); },
                     []() { return ConfigClientUserInterface::getShowDamageOverHeadSelf(); });

            // ---- chat ---------------------------------------------------------------------------------------------------------------------------------
            bindInt(EO_chatBoxFontSizeDefault, [](int v) { CuiChatManager::setChatWindowFontSizeDefaultIndex(v); }, []() { return CuiChatManager::getChatWindowFontSizeDefaultIndex(); }, &ConfigClientUserInterfaceChat::getChatWindowFontSizeDefaultIndex);
            bindFloat(EO_chatBubbleDuration, [](float v) { CuiChatBubbleManager::setBubblesDurationScale(v); }, []() { return CuiChatBubbleManager::getBubblesDurationScale(); },
                      []() { return 0.25f; });
            bindFloat(EO_chatBubbleFontSize, [](float v) { CuiChatBubbleManager::setBubbleFontSize(v); }, []() { return CuiChatBubbleManager::getBubbleFontSize(); }, []() { return 1.0f; });
            bindFloat(EO_chatBubbleRangeFactor, [](float v) { CuiChatBubbleManager::setChatBubbleRangeFactor(v); },
                      []() { X87::Rounder q; return static_cast<float>(q(1.0 / static_cast<double>(CuiChatBubbleManager::getChatBubbleRangeFactor()))); }, []() { return 1.0f; });
            bindBool(EO_chatBoxKeyClick, [](bool v) { CuiChatManager::setChatBoxKeyClick(v); }, []() { return CuiChatManager::getChatBoxKeyClick(); }, &ConfigClientUserInterfaceChat::getChatBoxKeyClick);
            bindBool(EO_chatBrief, [](bool v) { CuiChatManager::setChatBrief(v); }, []() { return CuiChatManager::isChatBrief(); }, []() { return CuiChatManager::isChatBriefDefault(); });
            bindBool(EO_chatDiku, [](bool v) { CuiChatManager::setChatDiku(v); }, []() { return CuiChatManager::isChatDiku(); }, []() { return CuiChatManager::isChatDikuDefault(); });
            bindBool(EO_chatProse, [](bool v) { CuiChatManager::setChatProse(v); }, []() { return CuiChatManager::isChatProse(); }, []() { return CuiChatManager::isChatProseDefault(); });
            bindBool(EO_chatBubbleEmotes, [](bool v) { CuiChatBubbleManager::setBubbleEmotesEnabled(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_enabledEmotes); },
                     []() { return true; });   // [ClientUserInterface] chatBubbleEmotesEnabled, default true: the chat bubble keys are literals here
            bindBool(EO_chatBubbleProse, [](bool v) { CuiChatBubbleManager::setBubbleProse(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_prose); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_prose) != 0; });
            bindBool(EO_chatBubbleShowAll, [](bool v) { CuiChatBubbleManager::setBubbleShowAll(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_showAll); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_showAll) != 0; });
            bindBool(EO_chatBubbleShowGroup, [](bool v) { CuiChatBubbleManager::setBubbleShowGroup(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_showGroup); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_showGroup) != 0; });
            bindBool(EO_chatBubbleShowGuild, [](bool v) { CuiChatBubbleManager::setBubbleShowGuild(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_showGuild); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_showGuild) != 0; });
            bindBool(EO_chatBubbleShowNpc, [](bool v) { CuiChatBubbleManager::setBubbleShowNPC(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_showNPC); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_showNPC) != 0; });
            bindBool(EO_chatBubbleShowPlayer, [](bool v) { CuiChatBubbleManager::setBubbleShowPlayer(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_showPlayer); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_showPlayer) != 0; });
            bindBool(EO_chatBubbleShowSelf, [](bool v) { CuiChatBubbleManager::setBubbleShowSelf(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_showSelf); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_showSelf) != 0; });
            bindBool(EO_chatBubbleSocials, [](bool v) { CuiChatBubbleManager::setBubbleSocialsEnabled(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_enabledSocials); },
                     []() { return (CuiChatBubbleManager::getFlagsDefault() & CuiChatBubbleManager::BF_enabledSocials) != 0; });
            bindBool(EO_chatBubblesEnable, [](bool v) { CuiChatBubbleManager::setBubblesEnabled(v); }, []() { return CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_enabled); },
                     []() { return true; });
            bindBool(EO_chatTimestamp, [](bool v) { CuiChatManager::setChatBoxTimestamp(v); }, []() { return CuiChatManager::getChatBoxTimestamp(); }, &ConfigClientUserInterfaceChat::getChatTimestampEnabled);
            standInBool(EO_profanity, true, true,
                        "Game::setProfanityFiltered: the host of the chat filter is not reconstructed");
            s_bound = true;
        }
    }

    Slot &slot(Id id)
    {
        if (!s_bound)
            bindAll();
        return s_slots[id];
    }

    void resetSlots() { s_bound = false; }

    const char *getName(Id id) { return s_names[id]; }

    Hooks &hooks()
    {
        if (!s_hooks.setOptionsChangedCallback)
            s_hooks.setOptionsChangedCallback = [](OptionsChangedCallback callback) { Game::setGameOptionChangedCallback(callback); };      // Game owns the callback
        return s_hooks;
    }

    OptionsChangedCallback getOptionsChangedCallback() { return Game::getGameOptionChangedCallback(); }

    void invokeOptionsChangedCallback()
    {
        Game::gameOptionChanged();
    }

    void unimplemented(const char *what) { CuiMediatorHost::reportUnimplemented(what ? what : ""); }
}
