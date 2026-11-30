// w8_17_settings_unit_test -- ConfigClientUserInterface, CuiPreferences and CuiSettings.
//
// Expectations are derived from the behaviour of the original client
//   [1] ConfigClientUserInterface  defaults and ConfigFile overrides of every key
//   [2] CuiPreferences             state, clamps, callbacks, scene-indexed values, palettes
//   [3] CuiSettings                semantics (dirty rules, empty values, prefix, four maps) and the settings files it writes and loads
#include "TestHarness.h"

#include "Callback.h"
#include "ConfigClientUserInterface.h"
#include "ConfigFile.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiSettingsExternals.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "LocalMachineOptionManager.h"
#include "MemoryBlockManager.h"
#include "OptionManager.h"
#include "PerThreadData.h"
#include "UIManager.h"
#include "UINamespace.h"
#include "UIPage.h"
#include "UIPalette.h"
#include "UIString.h"
#include "UnicodeUtils.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    bool readFile(const std::string &path, std::vector<uint8_t> &out)
    {
        std::ifstream f(path.c_str(), std::ios::binary);
        if (!f)
            return false;
        out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        return true;
    }

    bool writeFile(const std::string &path, const std::vector<uint8_t> &bytes)
    {
        std::ofstream f(path.c_str(), std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        if (!bytes.empty())
            f.write(reinterpret_cast<const char *>(&bytes[0]), static_cast<std::streamsize>(bytes.size()));
        return static_cast<bool>(f);
    }

    struct CountingReceiver : public CallbackReceiver
    {
        int count;
        CountingReceiver() : count(0) {}
        virtual void performCallback() { ++count; }
    };

    // the actions the preferences perform
    std::vector<std::pair<std::string, std::string> > g_actions;
    int g_sceneType = 0;
    bool g_hasForce = false;
    int g_joysticks = 0;
    bool g_pointerActive = false;
    int g_mouseLook = 0;
    std::vector<float> g_inertia;
    std::vector<float> g_tooltip;
    std::vector<bool> g_toggled;

    void installHooks()
    {
        CuiSettingsExternals::resetHooks();
        CuiSettingsExternals::Hooks &h = CuiSettingsExternals::hooks();
        h.getSceneType = []() { return g_sceneType; };
        h.performAction = [](const std::string &id, const std::string &params) { g_actions.push_back(std::make_pair(id, params)); return true; };
        h.setTooltipDelay = [](float s) { g_tooltip.push_back(s); };
        h.getJoystickCount = []() { return g_joysticks; };
        h.playerHasForce = []() { return g_hasForce; };
        h.setCameraInertia = [](float f) { g_inertia.push_back(f); };
        h.setPointerToggledOn = [](bool b) { g_toggled.push_back(b); };
        h.getPointerInputActive = []() { return g_pointerActive; };
        h.getMouseLookState = []() { return g_mouseLook; };
    }

    template <class T> bool sameBits(T a, T b) { return std::memcmp(&a, &b, sizeof(T)) == 0; }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    // [1] ConfigClientUserInterface
    void testConfig()
    {
        std::printf("[1] ConfigClientUserInterface\n");
        ConfigClientUserInterface::installDefaults();
        typedef ConfigClientUserInterface C;
        CHECK(sameBits(C::getCameraInertia(), 3.5f));
        CHECK(sameBits(C::getFirstPersonCameraInertia(), 5.0f));
        CHECK(sameBits(C::getDamageOverHeadSizeModifier(), 1.5f));
        CHECK(sameBits(C::getObjectNameRange(), 32.0f));
        CHECK(sameBits(C::getDamageDelay(), 0.75f));
        CHECK(sameBits(C::getHudOpacity(), 1.0f));
        CHECK(sameBits(C::getTooltipDelaySecs(), 0.66f));
        CHECK(sameBits(C::getObjectNameFontSizeFactor(), 0.8f));
        CHECK(sameBits(C::getNumberOfSecondsUntilCuiSave(), 600.0f));
        int x = 0, y = 0;
        C::getReticleDeadZoneSize(x, y);
        CHECK(x == 200 && y == 200);
        CHECK(C::getDrawNetworkIds() == 0 && C::getConnectionServerPingPeriodMs() == 1000 && C::getConnectionServerPingWindow() == 20 && C::getSplashTimeoutSeconds() == 5);
        CHECK(!C::getDrawObjectNames() && !C::getDrawSelfName() && !C::getAllowRadialMenuPickup() && !C::getAllowTargetAnything() && !C::getDebugExamine());
        CHECK(!C::getEnableStartupBugReporting() && C::getShowDamageOverHeadOthers() && C::getShowDamageOverHeadSelf() && C::getAutoJoinChatRoomOnCreate());
        CHECK(!C::getAlwaysSetMouseCursor() && !C::getTestGroupWithNpcs() && !C::getTestImageDesignWithNpcs() && !C::getJoystickMovesPointer() && C::getConfirmObjDelete());
        CHECK(C::getSettingsEnabled() && !C::getNetStatusEnabled() && C::getPointerModeMouseCameraEnabled() && !C::getMouseModeDefault() && !C::getTurnStrafesDuringMouseModeToggle());
        CHECK(C::getUseNewbieTutorial() && !C::getUseExpMonitor() && C::getTargetNothingUntargets() && C::getGroundRadarTerrainEnabled() && !C::getModalChat());
        CHECK(C::getDrawObjectNamesPlayers() && C::getDrawObjectNamesGroup() && !C::getDrawObjectNamesNpcs() && C::getDrawObjectNamesGuild());
        CHECK(!C::getFatalOnBadKnowledgeBaseEntry() && !C::getFatalOnBadPoiEntry() && !C::getDisplayLoadingBoxes());
        CHECK_STR(C::getUiRootName().c_str(), "ui_root.ui");
        CHECK_STR(C::getUiRootPath().c_str(), "ui/");
        CHECK_STR(C::getIconPathState().c_str(), "/styles.icon.state");
        CHECK_STR(C::getIconPathPosture().c_str(), "/styles.icon.posture");
        CHECK_STR(C::getIconPathCommand().c_str(), "/styles.icon.command");
        CHECK_STR(C::getPaletteName().c_str(), "alpha_blue");
        CHECK(C::getMessageOfTheDayTable().empty());
        CHECK_STR(C::getSectionName(), "ClientUserInterface");

        ConfigFile cfg;
        cfg.loadString("[ClientUserInterface]\n"
                       "\tcameraInertia=7.25\n\tfirstPersonameraInertia=1.5\n\tdrawNetworkIds=3\n\tdrawObjectNames=1\n\tobjectNameRange=64\n\treticleDeadZoneSizeX=11\n\treticleDeadZoneSizeY=22\n"
                       "\tuiRootName=other.ui\n\tuiRootPath=ui2/\n\tpaletteName=imperial\n\tsettingsEnabled=0\n\tnumberOfSecondsUntilCuiSave=30\n\tmessageOfTheDayTable=motd\n"
                       "\tdrawObjectNamesNpcs=1\n\tdrawObjectNamesPlayers=0\n\ttooltipDelaySecs=1.25\n\thudOpacity=0.5\n\tmodalChat=1\n\tdamageOverHeadSizeModifer=2.5\n",
                       ".");
        ConfigClientUserInterface::install(cfg);
        CHECK(sameBits(C::getCameraInertia(), 7.25f) && sameBits(C::getFirstPersonCameraInertia(), 1.5f) && C::getDrawNetworkIds() == 3 && C::getDrawObjectNames());
        CHECK(sameBits(C::getObjectNameRange(), 64.0f));
        C::getReticleDeadZoneSize(x, y);
        CHECK(x == 11 && y == 22);
        CHECK_STR(C::getUiRootName().c_str(), "other.ui");
        CHECK_STR(C::getUiRootPath().c_str(), "ui2/");
        CHECK_STR(C::getPaletteName().c_str(), "imperial");
        CHECK(!C::getSettingsEnabled() && sameBits(C::getNumberOfSecondsUntilCuiSave(), 30.0f) && C::getDrawObjectNamesNpcs() && !C::getDrawObjectNamesPlayers());
        CHECK(sameBits(C::getTooltipDelaySecs(), 1.25f) && sameBits(C::getHudOpacity(), 0.5f) && C::getModalChat() && sameBits(C::getDamageOverHeadSizeModifier(), 2.5f));
        CHECK_STR(C::getMessageOfTheDayTable().c_str(), "motd");
        // a key that is not in the file keeps its default, a key that is removed returns to the default
        ConfigClientUserInterface::installDefaults();
        CHECK(sameBits(C::getCameraInertia(), 3.5f));
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    // [2] CuiPreferences
    UIPalette *addPalette(UIBaseObject &folder, const char *name, bool spaceEnabled)
    {
        UIPalette *const p = new UIPalette;
        p->SetName(name);
        if (spaceEnabled)
            p->SetProperty(UIPalette::PropertyName::SpaceEnabled, UIString(Unicode::narrowToWide("true")));
        folder.AddChild(p);
        return p;
    }

    void testPreferences()
    {
        std::printf("[2] CuiPreferences\n");
        installHooks();
        Callback::install();
        OptionManager::setOptionManagersEnabled(true);
        LocalMachineOptionManager::install();
        CurrentUserOptionManager::install();
        ConfigClientUserInterface::installDefaults();
        CuiPreferences::install(nullptr);
        CHECK(CuiPreferences::isInstalled());

        // ---- the values install takes from ConfigClientUserInterface and the constants it assigns ----------------------------------------------------------------
        CHECK(sameBits(CuiPreferences::getCameraInertia(), 3.5f) && sameBits(CuiPreferences::getFirstPersonCameraInertia(), 5.0f));
        CHECK(!CuiPreferences::getDrawObjectNames() && CuiPreferences::getDrawObjectNamesSigns() && !CuiPreferences::getUseWaypointMonitor() && !CuiPreferences::getShowGroupWaypoints());
        CHECK(CuiPreferences::getShowSystemMessages() && CuiPreferences::getChatAutoEmote() && CuiPreferences::getConfirmCrafting() && CuiPreferences::getShowPopupHelp());
        CHECK(sameBits(CuiPreferences::getObjectIconSize(), 1.0f) && sameBits(CuiPreferences::getSystemMessageDuration(), 1.0f) && sameBits(CuiPreferences::getSpaceCameraElasticity(), 0.3f));
        CHECK(!CuiPreferences::getMouseModeDefault() && !CuiPreferences::getModalChat());
        g_sceneType = 1;
        CHECK(!CuiPreferences::getMouseModeDefault() && CuiPreferences::getModalChat());   // modalChat[Game::ST_space] starts true
        g_sceneType = 0;
        CHECK(CuiPreferences::getShowGameObjectArrowsOnRadar());
        CHECK(!CuiPreferences::getAutoInviteRejectDefault() && !CuiPreferences::getShipAutolevelDefault());   // no [ClientGame] config: both keys at their default false

        // the clamps
        CountingReceiver icon, elasticity, reticle, reticleSelect, radarSelect, modifiers, interesting, expMonitor, waypointMonitor, groupWaypoints, palette;
        CuiPreferences::getObjectIconCallback().attachReceiver(icon);
        CuiPreferences::getSpaceCameraElasticityCallback().attachReceiver(elasticity);
        CuiPreferences::getVariableTargetingReticlePercentageCallback().attachReceiver(reticle);
        CuiPreferences::getReticleSelectCallback().attachReceiver(reticleSelect);
        CuiPreferences::getRadarSelectCallback().attachReceiver(radarSelect);
        CuiPreferences::getModifiersWindowCallback().attachReceiver(modifiers);
        CuiPreferences::getShowInterestingAppearanceCallback().attachReceiver(interesting);
        CuiPreferences::getUseExpMonitorCallback().attachReceiver(expMonitor);
        CuiPreferences::getUseWaypointMonitorCallback().attachReceiver(waypointMonitor);
        CuiPreferences::getShowGroupWaypointsCallback().attachReceiver(groupWaypoints);
        CuiPreferences::getPaletteChangedCallback().attachReceiver(palette);

        CuiPreferences::setObjectIconSize(3.0f);
        CHECK(sameBits(CuiPreferences::getObjectIconSize(), 2.0f) && icon.count == 1);
        CuiPreferences::setObjectIconSize(0.1f);
        CHECK(sameBits(CuiPreferences::getObjectIconSize(), 0.5f) && icon.count == 2);
        CuiPreferences::setObjectIconSize(1.25f);
        CHECK(sameBits(CuiPreferences::getObjectIconSize(), 1.25f));
        CuiPreferences::setObjectIconSize(0.5f);
        CHECK(sameBits(CuiPreferences::getObjectIconSize(), 0.5f));
        CuiPreferences::setObjectIconSize(2.0f);
        CHECK(sameBits(CuiPreferences::getObjectIconSize(), 2.0f));
        CuiPreferences::setObjectIconSize(std::numeric_limits<float>::quiet_NaN());
        CHECK(std::isnan(CuiPreferences::getObjectIconSize()));    // a NaN passes both comparisons
        CuiPreferences::setShowIconNames(false);
        CuiPreferences::setRotateInventoryObjects(false);
        CHECK(icon.count == 8 && !CuiPreferences::getShowIconNames() && !CuiPreferences::getRotateInventoryObjects());

        CuiPreferences::setSpaceCameraElasticity(0.3f);   // equal: nothing happens
        CHECK(elasticity.count == 0);
        CuiPreferences::setSpaceCameraElasticity(0.9f);
        CHECK(sameBits(CuiPreferences::getSpaceCameraElasticity(), 0.5f) && elasticity.count == 1);
        CuiPreferences::setSpaceCameraElasticity(-1.0f);
        CHECK(sameBits(CuiPreferences::getSpaceCameraElasticity(), 0.0f) && elasticity.count == 2);
        CuiPreferences::setSpaceCameraElasticity(0.125f);
        CHECK(sameBits(CuiPreferences::getSpaceCameraElasticity(), 0.125f) && elasticity.count == 3);
        CuiPreferences::setSpaceCameraElasticity(0.125f);
        CHECK(elasticity.count == 3);
        CuiPreferences::setSpaceCameraElasticity(std::numeric_limits<float>::quiet_NaN());
        CHECK(sameBits(CuiPreferences::getSpaceCameraElasticity(), 0.0f) && elasticity.count == 4);

        CuiPreferences::setVariableTargetingReticlePercentage(0.1f);
        CHECK(sameBits(CuiPreferences::getVariableTargetingReticlePercentage(), 0.25f) && reticle.count == 1);
        CuiPreferences::setVariableTargetingReticlePercentage(2.0f);
        CHECK(sameBits(CuiPreferences::getVariableTargetingReticlePercentage(), 1.0f) && reticle.count == 2);
        CuiPreferences::setVariableTargetingReticlePercentage(0.7f);
        CHECK(sameBits(CuiPreferences::getVariableTargetingReticlePercentage(), 0.7f) && reticle.count == 3);

        CuiPreferences::setReticleSelect(2);
        CuiPreferences::setRadarSelect(3);
        CuiPreferences::setShowModifiersWindow(true);
        CuiPreferences::setShowInterestingAppearance(true);    // unchanged (installs true): no callback
        CuiPreferences::setShowInterestingAppearance(false);
        CHECK(reticleSelect.count == 1 && radarSelect.count == 1 && modifiers.count == 1 && interesting.count == 1);
        CHECK(CuiPreferences::getReticleSelect() == 2 && CuiPreferences::getRadarSelect() == 3 && CuiPreferences::getShowModifiersWindow() && !CuiPreferences::getShowInterestingAppearance());

        // ---- actions and the saved options ---------------------------------------------------------------------------------------------------------------------
        g_actions.clear();
        CuiPreferences::setNetStatusEnabled(false);   // already false: nothing
        CHECK(g_actions.empty());
        CuiPreferences::setNetStatusEnabled(true);
        CuiPreferences::setNetStatusEnabled(true);
        CuiPreferences::setNetStatusEnabled(false);
        CHECK(g_actions.size() == 2 && g_actions[0].first == "netStatus" && g_actions[0].second == "1" && g_actions[1].second == "0");
        g_actions.clear();
        CuiPreferences::setUseExpMonitor(true);
        CuiPreferences::setUseExpMonitor(true);
        CuiPreferences::setUseWaypointMonitor(true);
        CuiPreferences::setShowGroupWaypoints(true);
        CuiPreferences::setShowGroupWaypoints(true);
        CHECK(expMonitor.count == 1 && waypointMonitor.count == 1 && groupWaypoints.count == 1);
        CHECK(g_actions.size() == 2 && g_actions[0].first == "expMonitor" && g_actions[0].second.empty() && g_actions[1].first == "waypointMonitor");
        CuiPreferences::signalKeybindingsChanged();
        CHECK(expMonitor.count == 2);      // fires the callback, not the keybindings one
        CuiPreferences::setCameraInertia(2.0f);
        CuiPreferences::setTooltipDelaySecs(1.5f);
        CHECK(!g_inertia.empty() && g_inertia.back() == 2.0f && !g_tooltip.empty() && g_tooltip.back() == 1.5f);

        // ---- the scene indexed values ---------------------------------------------------------------------------------------------------------------------
        for (int scene = 0; scene < 3; ++scene)
        {
            g_sceneType = scene;
            g_toggled.clear();
            CuiPreferences::setMouseModeDefault(scene != 1);
            CHECK(CuiPreferences::getMouseModeDefault() == (scene != 1));
            CHECK(g_toggled.empty());            // CuiManager is not installed
        }
        g_sceneType = 3;
        CHECK(!CuiPreferences::getMouseModeDefault() && !CuiPreferences::getModalChat());
        CuiPreferences::setMouseModeDefault(true);
        CuiPreferences::setModalChat(true);
        g_sceneType = 2;
        CHECK(CuiPreferences::getMouseModeDefault());    // [2] was set to true by the loop, the scene-3 setters did nothing
        g_sceneType = 0;
        CuiPreferences::setUseModelessInterface(true);    // also modalChat[scene] = true
        CHECK(CuiPreferences::getModalChat() && CuiPreferences::getUseModelessInterface());
        CuiPreferences::setModalChat(false);
        CHECK(CuiPreferences::getModalChat());            // forced while modeless
        g_sceneType = 1;
        CHECK(!CuiPreferences::getUseModelessInterface());   // "lies" in the space scene
        g_sceneType = 0;
        CuiPreferences::setUseModelessInterface(false);
        CuiPreferences::setModalChat(false);
        CHECK(!CuiPreferences::getModalChat());

        // isTurnStrafe
        CuiPreferences::setTurnStrafesDuringMouseModeToggle(false);
        CHECK(!CuiPreferences::isTurnStrafe());
        CuiPreferences::setTurnStrafesDuringMouseModeToggle(true);
        CuiPreferences::setMouseModeDefault(false);
        for (int pointer = 0; pointer < 2; ++pointer)
            for (int look = 0; look < 4; ++look)
                for (int def = 0; def < 2; ++def)
                {
                    CuiPreferences::setMouseModeDefault(def != 0);
                    g_pointerActive = pointer != 0;
                    g_mouseLook = look;
                    const bool expected = (def != pointer) ? true : (look == 2 || look == 3);
                    CHECK(CuiPreferences::isTurnStrafe() == expected);
                }

        // ---- pilot mouse mode / refreshValues ----------------------------------------------------------------------------------------------------------------------
        g_joysticks = 0;
        CuiPreferences::setPilotMouseMode(CuiPreferences::PMM_automatic);
        CHECK(CuiPreferences::getPilotMouseModeResolved() == CuiPreferences::PMM_virtualJoystick);
        g_joysticks = 2;
        CHECK(CuiPreferences::getPilotMouseModeResolved() == CuiPreferences::PMM_cockpitCamera);
        CuiPreferences::setPilotMouseMode(CuiPreferences::PMM_none);
        CHECK(CuiPreferences::getPilotMouseModeResolved() == CuiPreferences::PMM_none);
        CuiPreferences::setPilotMouseMode(CuiPreferences::PMM_cockpitCamera);
        g_joysticks = 0;
        g_inertia.clear();
        g_tooltip.clear();
        g_sceneType = 0;
        CuiPreferences::setMouseModeDefault(true);
        const float rememberedInertia = CuiPreferences::getCameraInertia();
        CuiPreferences::refreshValues();
        CHECK(CuiPreferences::getPilotMouseMode() == CuiPreferences::PMM_virtualJoystick);
        CHECK(g_inertia.size() == 1 && g_inertia[0] == rememberedInertia && g_tooltip.size() == 1);
        g_joysticks = 1;
        CuiPreferences::setPilotMouseMode(CuiPreferences::PMM_cockpitCamera);
        CuiPreferences::refreshValues();
        CHECK(CuiPreferences::getPilotMouseMode() == CuiPreferences::PMM_cockpitCamera);

        // ---- the pov hat angle ---------------------------------------------------------------------------------------------------------------------------------------
        CuiPreferences::setPovHatSnapAngleDegrees(60.0f);
        const float expectedAngle = (3.14159274101257f * 60.0f) * 0.00555555569008f;
        CHECK(sameBits(CuiPreferences::getPovHatSnapAngle(), expectedAngle));
        CuiPreferences::setPovHatSnapAngle(1.0f);
        CHECK(CuiPreferences::getPovHatSnapAngle() == 1.0f);

        // palettes
        UIPage *const root = new UIPage;
        root->SetName("ui_root");
        UINamespace *const styles = new UINamespace;
        styles->SetName("styles");
        root->AddChild(styles);
        UINamespace *const groundFolder = new UINamespace;
        groundFolder->SetName("palette");
        styles->AddChild(groundFolder);
        UINamespace *const space = new UINamespace;
        space->SetName("space");
        styles->AddChild(space);
        UINamespace *const spaceFolder = new UINamespace;
        spaceFolder->SetName("palette");
        space->AddChild(spaceFolder);
        addPalette(*groundFolder, "alpha_blue", true);
        addPalette(*groundFolder, "imperial", false);
        addPalette(*groundFolder, "force_jedi", false);
        addPalette(*spaceFolder, "Alpha_Blue", true);
        addPalette(*spaceFolder, "space_red", true);
        addPalette(*spaceFolder, "ground_only", false);
        UIManager::gUIManager().SetRootPage(root);

        g_sceneType = 0;
        g_hasForce = false;
        std::vector<std::string> names = CuiPreferences::getPaletteNames(false);
        CHECK(names.size() == 3 && names[0] == "alpha_blue" && names[1] == "imperial" && names[2] == "force_jedi");
        names = CuiPreferences::getPaletteNames(true);
        CHECK(names.size() == 2 && names[0] == "alpha_blue" && names[1] == "imperial");
        g_hasForce = true;
        CHECK(CuiPreferences::getPaletteNames(true).size() == 3);
        g_sceneType = 1;
        names = CuiPreferences::getPaletteNames(false);
        CHECK(names.size() == 2 && names[0] == "Alpha_Blue" && names[1] == "space_red");   // only the space enabled ones

        g_sceneType = 0;
        g_hasForce = false;
        palette.count = 0;
        CHECK(!CuiPreferences::setPaletteName("", false));
        CHECK(!CuiPreferences::setPaletteName("missing", false));
        CHECK(!CuiPreferences::setPaletteName("force_jedi", true));        // no force
        CHECK(CuiPreferences::setPaletteName("force_jedi", false));
        CHECK(palette.count == 1 && CuiPreferences::getPaletteName() == "force_jedi");
        CHECK(CuiPreferences::setPaletteName("imperial", true, false));    // setName == false: no callback, the name stays
        CHECK(palette.count == 1 && CuiPreferences::getPaletteName() == "force_jedi");
        CHECK(CuiPreferences::setPaletteName("imperial", true));
        CHECK(palette.count == 2 && CuiPreferences::getPaletteName() == "imperial");
        UIString path;
        CHECK(root->GetProperty(UILowerString("palette"), path) && Unicode::wideToNarrow(path) == "/styles.palette.imperial");
        CHECK(UIPalette::GetDefaultPalette() && UIPalette::GetDefaultPalette()->GetName() == "imperial");
        g_sceneType = 1;
        CHECK(CuiPreferences::setPaletteName("ground_only", false));        // not space enabled: the override palette (Alpha_Blue) is applied, nothing is renamed
        CHECK(CuiPreferences::getPaletteName() == "imperial" && palette.count == 2);
        CHECK(UIPalette::GetDefaultPalette() && UIPalette::GetDefaultPalette()->GetName() == "Alpha_Blue");
        CHECK(CuiPreferences::setPaletteName("space_red", false));
        CHECK(UIPalette::GetDefaultPalette()->GetName() == "space_red" && CuiPreferences::getPaletteName() == "space_red");
        g_sceneType = 0;
        CuiPreferences::setPaletteName("imperial", false);
        CuiPreferences::refreshValues();     // re-applies the palette name
        CHECK(UIPalette::GetDefaultPalette()->GetName() == "imperial");
        UIManager::gUIManager().SetRootPage(nullptr);
        CHECK(!CuiPreferences::setPaletteName("imperial", false));      // no palette folder any more

        CuiPreferences::remove();
        CHECK(!CuiPreferences::isInstalled());
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    // [3] CuiSettings
    void testSettingsSemantics()
    {
        std::printf("[3] CuiSettings\n");
        installHooks();
        ConfigClientUserInterface::installDefaults();
        CuiSettings::install();
        CuiSettings::clear();
        CHECK(!CuiSettings::isDirty());

        // saveSize does not set the dirty flag, saveLocation does; saveData does not; saveString / saveInteger / saveBoolean do
        CuiSettings::saveSize("A", UISize(10, 20));
        CHECK(!CuiSettings::isDirty());
        CuiSettings::saveData("A", "blob", std::string("\0\1\2", 3));
        CHECK(!CuiSettings::isDirty());
        CuiSettings::saveLocation("A", UIPoint(3, 4));
        CHECK(CuiSettings::isDirty());
        CuiSettings::setDirty(false);
        CuiSettings::saveString("A", "s", Unicode::narrowToWide("hello"));
        CHECK(CuiSettings::isDirty());
        CuiSettings::setDirty(false);
        CuiSettings::saveInteger("A", "i", -5);
        CuiSettings::setDirty(false);
        CuiSettings::saveBoolean("A", "b", true);
        CHECK(CuiSettings::isDirty());

        UISize size;
        UIPoint location;
        Unicode::String text;
        std::string blob;
        int integer = 0;
        bool boolean = false;
        CHECK(CuiSettings::loadSize("A", size) && size.x == 10 && size.y == 20);
        CHECK(CuiSettings::loadLocation("A", location) && location.x == 3 && location.y == 4);
        CHECK(CuiSettings::loadString("A", "s", text) && text == Unicode::narrowToWide("hello"));
        CHECK(CuiSettings::loadData("A", "blob", blob) && blob == std::string("\0\1\2", 3));
        CHECK(CuiSettings::loadInteger("A", "i", integer) && integer == -5);
        CHECK(CuiSettings::loadBoolean("A", "b", boolean) && boolean);
        CHECK(CuiSettings::loadBoolean("A", "i", boolean) && boolean);          // any non-zero integer is true
        CHECK(!CuiSettings::loadSize("B", size) && !CuiSettings::loadInteger("A", "nope", integer) && !CuiSettings::loadString("B", "s", text));
        CHECK(!CuiSettings::loadLocation("B", location));

        // an empty string / data value erases the key; an integer is always stored
        CuiSettings::saveString("A", "s", Unicode::String());
        CHECK(!CuiSettings::loadString("A", "s", text));
        CuiSettings::saveData("A", "blob", std::string());
        CHECK(!CuiSettings::loadData("A", "blob", blob));
        CuiSettings::saveInteger("A", "zero", 0);
        CHECK(CuiSettings::loadInteger("A", "zero", integer) && integer == 0);

        // the prefix string applies to the owner name of every call
        CuiSettings::setPrefixString("P_");
        CHECK(!CuiSettings::loadSize("A", size));
        CuiSettings::saveSize("A", UISize(1, 2));
        CHECK(CuiSettings::loadSize("A", size) && size.x == 1 && size.y == 2);
        CuiSettings::setPrefixString("");
        CHECK(CuiSettings::loadSize("A", size) && size.x == 10);
        CuiSettings::setPrefixString("P_");
        CuiSettings::clearDataForOwner("A");
        CHECK(!CuiSettings::loadSize("A", size));
        CuiSettings::setPrefixString("");
        CHECK(CuiSettings::loadSize("A", size));
        CuiSettings::setDirty(false);
        CuiSettings::clearDataForOwner("nobody");
        CHECK(!CuiSettings::isDirty());       // nothing was cleared
        CuiSettings::clearDataForOwner("A");
        CHECK(CuiSettings::isDirty() && !CuiSettings::loadSize("A", size));

        // clear() empties every owner, the file name and the dirty flag
        CuiSettings::saveSize("C", UISize(5, 6));
        CuiSettings::clear();
        CHECK(!CuiSettings::loadSize("C", size) && !CuiSettings::isDirty() && CuiSettings::getCurrentFilename().empty());

        // update(): the elapsed time accumulates and a dirty save happens once it exceeds the configured period (600 s)
        CuiSettings::setDirty(true);
        CuiSettings::update(599.0f);
        CHECK(CuiSettings::isDirty());
        CuiSettings::update(2.0f);              // > 600: save() runs (no file name: nothing is written) and the dirty flag is cleared first
        CHECK(!CuiSettings::isDirty());
    }

    // builds the bytes of a settings file by hand, from the format recovered from the loader / writer (not by the code under test)
    struct IffBuilder
    {
        std::vector<uint8_t> data;
        std::vector<size_t> open;
        static void be32(std::vector<uint8_t> &v, uint32_t x) { v.push_back(uint8_t(x >> 24)); v.push_back(uint8_t(x >> 16)); v.push_back(uint8_t(x >> 8)); v.push_back(uint8_t(x)); }
        void form(const char *type)
        {
            data.insert(data.end(), { 'F', 'O', 'R', 'M' });
            open.push_back(data.size());
            be32(data, 0);
            data.insert(data.end(), type, type + 4);
        }
        void chunk(const char *tag)
        {
            data.insert(data.end(), tag, tag + 4);
            open.push_back(data.size());
            be32(data, 0);
        }
        void exit()
        {
            const size_t at = open.back();
            open.pop_back();
            const uint32_t size = static_cast<uint32_t>(data.size() - at - 4);
            data[at] = uint8_t(size >> 24); data[at + 1] = uint8_t(size >> 16); data[at + 2] = uint8_t(size >> 8); data[at + 3] = uint8_t(size);
        }
        void i32(int32_t v) { for (int i = 0; i < 4; ++i) data.push_back(uint8_t(uint32_t(v) >> (8 * i))); }
        void cstr(const std::string &s) { data.insert(data.end(), s.begin(), s.end()); data.push_back(0); }
        void wstr(const std::string &s) { i32(static_cast<int32_t>(s.size())); for (size_t i = 0; i < s.size(); ++i) { data.push_back(uint8_t(s[i])); data.push_back(0); } }
    };

    std::string g_tmpRoot;

    void setupPlayer(const std::string &login, const std::string &cluster, int64_t id)
    {
        CuiSettingsExternals::hooks().getPlayerPath = [login, cluster, id](CuiSettingsExternals::PlayerPath &p)
        {
            p.loginId = login;
            p.clusterName = cluster;
            p.id = NetworkId(id);
            return true;
        };
    }

    void testSettingsFiles()
    {
        std::printf("[3b] CuiSettings files\n");
        installHooks();
        ConfigClientUserInterface::installDefaults();
        int resolutionX = 1024, resolutionY = 768;
        CuiSettingsExternals::hooks().getScreenResolution = [&resolutionX, &resolutionY](int &w, int &h) { w = resolutionX; h = resolutionY; };
        setupPlayer("acct", "Test Galaxy", 281474993559938LL);

        CreateDirectoryA(g_tmpRoot.c_str(), nullptr);
        char oldDir[MAX_PATH];
        GetCurrentDirectoryA(MAX_PATH, oldDir);
        SetCurrentDirectoryA(g_tmpRoot.c_str());

        std::string name;
        CHECK(CuiSettings::createFilename(name) && name == "profiles/acct/Test Galaxy/281474993559938.uis");

        // ---- save then load ----------------------------------------------------------------------------------------------------------------------------------------
        CuiSettings::load();       // no file yet
        CHECK(CuiSettings::isNewPlayer() && CuiSettings::getCurrentFilename() == name);
        CuiSettings::saveSize("SwgCuiTest", UISize(300, 200));
        CuiSettings::saveLocation("SwgCuiTest", UIPoint(5, 6));
        CuiSettings::saveString("SwgCuiTest", "title", Unicode::narrowToWide("Wide"));
        CuiSettings::saveData("SwgCuiTest", "bytes", std::string("a\0b", 3));
        CuiSettings::saveInteger("SwgCuiTest", "n", 42);
        CuiSettings::saveBoolean("Other", "flag", true);
        CuiSettings::save();
        CHECK(!CuiSettings::isDirty());
        std::vector<uint8_t> written;
        CHECK(readFile("profiles/acct/Test Galaxy/281474993559938.uis", written));

        // the same bytes built by hand from the recovered format
        IffBuilder b;
        b.form("UIST");
        b.form("0003");
        b.chunk("RESO"); b.i32(1024); b.i32(768); b.exit();
        b.form("OWNE");     // "Other" sorts before "SwgCuiTest"
        b.chunk("NAME"); b.cstr("Other"); b.exit();
        b.form("STRS"); b.exit();
        b.form("DATS"); b.exit();
        b.form("INTS"); b.chunk("DATA"); b.cstr("flag"); b.i32(1); b.exit(); b.exit();
        b.exit();
        b.form("OWNE");
        b.chunk("NAME"); b.cstr("SwgCuiTest"); b.exit();
        b.chunk("SIZE"); b.i32(300); b.i32(200); b.exit();
        b.chunk("LOCA"); b.i32(5); b.i32(6); b.exit();
        b.form("STRS"); b.chunk("DATA"); b.cstr("title"); b.wstr("Wide"); b.exit(); b.exit();
        b.form("DATS"); b.chunk("DATA"); b.cstr("bytes"); b.i32(3); b.data.push_back('a'); b.data.push_back(0); b.data.push_back('b'); b.exit(); b.exit();
        b.form("INTS"); b.chunk("DATA"); b.cstr("n"); b.i32(42); b.exit(); b.exit();
        b.exit();
        b.exit();
        b.exit();
        CHECK(written == b.data);

        CuiSettings::clear();
        CuiSettings::load();
        CHECK(!CuiSettings::isNewPlayer());
        UISize size;
        UIPoint location;
        Unicode::String text;
        std::string blob;
        int integer = 0;
        CHECK(CuiSettings::loadSize("SwgCuiTest", size) && size.x == 300 && size.y == 200);
        CHECK(CuiSettings::loadLocation("SwgCuiTest", location) && location.x == 5 && location.y == 6);
        CHECK(CuiSettings::loadString("SwgCuiTest", "title", text) && text == Unicode::narrowToWide("Wide"));
        CHECK(CuiSettings::loadData("SwgCuiTest", "bytes", blob) && blob == std::string("a\0b", 3));
        CHECK(CuiSettings::loadInteger("SwgCuiTest", "n", integer) && integer == 42);
        CHECK(!CuiSettings::isDirty());

        // ---- a different screen resolution keeps the strings and integers but drops the sizes and locations ---------------------------------------------------------------
        resolutionX = 1280;
        CuiSettings::load();
        CHECK(!CuiSettings::loadSize("SwgCuiTest", size) && !CuiSettings::loadLocation("SwgCuiTest", location));
        CHECK(CuiSettings::loadString("SwgCuiTest", "title", text) && CuiSettings::loadInteger("SwgCuiTest", "n", integer));
        resolutionX = 1024;

        // ---- reset for the player truncates the file at the next save ---------------------------------------------------------------------------------------------------------
        CuiSettings::load();
        CuiSettings::resetForPlayer();
        CHECK(CuiSettings::isResettingForPlayer());
        std::vector<uint8_t> truncated;
        CHECK(readFile("profiles/acct/Test Galaxy/281474993559938.uis", truncated) && truncated.empty());

        // ---- versions: < 0003 and unknown are refused, duplicates keep the first -----------------------------------------------------------------------------------------
        for (int variant = 0; variant < 5; ++variant)
        {
            IffBuilder v;
            v.form("UIST");
            const char *const versions[] = { "0002", "0004", "0001", "0003", "ABCD" };
            const char *version = versions[variant];
            v.form(version);
            if (variant != 3)
            {   // the owner "Old" is in a version the loader refuses (< 0003, > 0003, not a number)
                v.form("OWNE"); v.chunk("NAME"); v.cstr("Old"); v.exit(); v.form("INTS"); v.chunk("DATA"); v.cstr("k"); v.i32(7); v.exit(); v.exit(); v.exit();
            }
            else
            {
                v.chunk("RESO"); v.i32(1024); v.i32(768); v.exit();
                v.form("OWNE"); v.chunk("NAME"); v.cstr("Dup"); v.exit();
                v.form("INTS");
                v.chunk("DATA"); v.cstr("k"); v.i32(1); v.exit();
                v.chunk("DATA"); v.cstr("k"); v.i32(2); v.exit();
                v.exit();
                v.exit();
            }
            v.exit();
            v.exit();
            CHECK(writeFile("profiles/acct/Test Galaxy/281474993559938.uis", v.data));
            CuiSettings::load();
            int k = 0;
            if (variant == 3)
            {
                CHECK(!CuiSettings::isNewPlayer() && CuiSettings::loadInteger("Dup", "k", k) && k == 1);
            }
            else
            {
                CHECK(CuiSettings::isNewPlayer() && !CuiSettings::loadInteger("Old", "k", k));
            }
        }

        // ---- a corrupt file ----------------------------------------------------------------------------------------------------------------------------------------------------
        std::vector<uint8_t> junk(100, 0x55);
        CHECK(writeFile("profiles/acct/Test Galaxy/281474993559938.uis", junk));
        CuiSettings::load();
        CHECK(CuiSettings::isNewPlayer());

        // ---- settingsEnabled = false: no file at all ----------------------------------------------------------------------------------------------------------------------------
        ConfigFile cfg;
        cfg.loadString("[ClientUserInterface]\nsettingsEnabled=0\n", ".");
        ConfigClientUserInterface::install(cfg);
        DeleteFileA("profiles/acct/Test Galaxy/281474993559938.uis");
        CuiSettings::load();
        CuiSettings::saveSize("X", UISize(1, 1));
        CuiSettings::save();
        std::vector<uint8_t> none;
        CHECK(!readFile("profiles/acct/Test Galaxy/281474993559938.uis", none));
        ConfigClientUserInterface::installDefaults();

        SetCurrentDirectoryA(oldDir);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    {
        char cwd[MAX_PATH];
        GetCurrentDirectoryA(MAX_PATH, cwd);
        g_tmpRoot = std::string(cwd) + "/w8_17_tmp";
    }
    PerThreadData::install();
    MemoryBlockManager::install(false);
    testConfig();
    testPreferences();
    testSettingsSemantics();
    testSettingsFiles();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
