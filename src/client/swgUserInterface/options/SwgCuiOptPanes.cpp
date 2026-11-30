// SwgCuiOptPanes.cpp -- see SwgCuiOptPanes.h.
#include "SwgCuiOptPanes.h"

#include "Bloom.h"
#include "ClientHeadTracking.h"
#include "ClientProceduralTerrainAppearance.h"
#include "Audio.h"
#include "Callback.h"
#include "ConfigClientUserInterface.h"
#include "CuiPreferences.h"
#include "Fatal.h"
#include "Graphics.h"
#include "SwgCuiOptExternals.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "ConfigClientUserInterfaceChat.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    using SwgCuiOptExternals::getFalse;
    using SwgCuiOptExternals::getOne;
    using SwgCuiOptExternals::getTrue;

    // the default getter of the many check boxes without a configured default
    int getOneInt() { return 1; }

    Unicode::String wide(const std::string &narrow) { return Unicode::narrowToWide(narrow); }

#define XB(id) &SwgCuiOptExternals::setBool<SwgCuiOptExternals::EO_##id>, &SwgCuiOptExternals::getBool<SwgCuiOptExternals::EO_##id>, &SwgCuiOptExternals::getDefaultBool<SwgCuiOptExternals::EO_##id>
#define XF(id) &SwgCuiOptExternals::setFloat<SwgCuiOptExternals::EO_##id>, &SwgCuiOptExternals::getFloat<SwgCuiOptExternals::EO_##id>, &SwgCuiOptExternals::getDefaultFloat<SwgCuiOptExternals::EO_##id>
#define XI(id) &SwgCuiOptExternals::setInt<SwgCuiOptExternals::EO_##id>, &SwgCuiOptExternals::getInt<SwgCuiOptExternals::EO_##id>, &SwgCuiOptExternals::getDefaultInt<SwgCuiOptExternals::EO_##id>
}

// the lookups of a widget of the page's CodeData (FATAL when it is missing: family)
#define OPT_SLIDER(var, name) UISliderbar *var = nullptr; getCodeDataObject(TUISliderbar, var, name, false)
#define OPT_CHECK(var, name) UICheckbox *var = nullptr; getCodeDataObject(TUICheckbox, var, name, false)
#define OPT_COMBO(var, name) UIComboBox *var = nullptr; getCodeDataObject(TUIComboBox, var, name, false)

// =================================================================================================================================================================================
// SwgCuiOptUi
// =================================================================================================================================================================================

int SwgCuiOptUi::getIndexForPalette(const std::string &name)
{
    const CuiPreferences::StringVector &names = CuiPreferences::getPaletteNames(true);
    int index = 0;
    for (CuiPreferences::StringVector::const_iterator it = names.begin(); it != names.end(); ++it, ++index)
    {
        if (_stricmp(it->c_str(), name.c_str()) == 0)
            return index;
    }
    Warning("SwgCuiOptUi::getIndexForPalette no such palette '%s'", name.c_str());
    return 0;
}

void SwgCuiOptUi::fillPaletteCombo(UIComboBox &combo)
{
    combo.Clear();
    const CuiPreferences::StringVector &names = CuiPreferences::getPaletteNames(true);
    for (CuiPreferences::StringVector::const_iterator it = names.begin(); it != names.end(); ++it)
        combo.AddItem(wide(*it), *it);
}

namespace
{
    int getPaletteComboIndex(const SwgCuiOptBase &, const UIComboBox &) { return SwgCuiOptUi::getIndexForPalette(CuiPreferences::getPaletteName()); }
    int getPaletteComboDefault(const SwgCuiOptBase &, const UIComboBox &) { return SwgCuiOptUi::getIndexForPalette(ConfigClientUserInterface::getPaletteName()); }

    void setPaletteComboIndex(const SwgCuiOptBase &, const UIComboBox &, int index)
    {
        const CuiPreferences::StringVector &names = CuiPreferences::getPaletteNames(true);
        int i = 0;
        for (CuiPreferences::StringVector::const_iterator it = names.begin();; ++it, ++i)
        {
            if (it == names.end())
            {
                Warning("SwgCuiOptUi::onComboPaletteSet no such palette index");
                return;
            }
            if (i == index)
            {
                CuiPreferences::setPaletteName(*it, true, true);
                return;
            }
        }
    }

    bool getModifiersWindowDefault() { return CuiPreferences::getShowModifiersWindow(); }                 // also the setter's fallback: the default is the current value
    bool getInterestingAppearanceDefault() { return CuiPreferences::getShowInterestingAppearance(); }
    float getSpaceCameraElasticityDefault() { return CuiPreferences::getSpaceCameraElasticityDefault(); }
}

SwgCuiOptUi::SwgCuiOptUi(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptUi", page), m_comboPalette(nullptr)
{
    OPT_SLIDER(sliderHudOpacity, "sliderHudOpacity");
    registerSlider(*sliderHudOpacity, &CuiPreferences::setHudOpacity, &CuiPreferences::getHudOpacity, &ConfigClientUserInterface::getHudOpacity, 0.1f, 1.0f);

    OPT_CHECK(checkRadarTerrain, "checkRadarTerrain");
    registerCheckbox(*checkRadarTerrain, &CuiPreferences::setGroundRadarTerrainEnabled, &CuiPreferences::getGroundRadarTerrainEnabled, &ConfigClientUserInterface::getGroundRadarTerrainEnabled);

    OPT_CHECK(checkWinKeyWindowed, "checkWinKeyWindowed");
    registerCheckbox(*checkWinKeyWindowed, XB(winKeyWindowed));
    OPT_CHECK(checkWinKeyFullscreen, "checkWinKeyFullscreen");
    registerCheckbox(*checkWinKeyFullscreen, XB(winKeyFullscreen));

    OPT_CHECK(checkShowPopupHelp, "checkShowPopupHelp");
    registerCheckbox(*checkShowPopupHelp, &CuiPreferences::setShowPopupHelp, &CuiPreferences::getShowPopupHelp, &getTrue);
    OPT_CHECK(checkShowGameObjectArrowsOnRadar, "checkShowGameObjectArrowsOnRadar");
    registerCheckbox(*checkShowGameObjectArrowsOnRadar, &CuiPreferences::setShowGameObjectArrowsOnRadar, &CuiPreferences::getShowGameObjectArrowsOnRadar, &getTrue);
    OPT_CHECK(checkShowRadarNPCs, "checkShowRadarNPCs");
    registerCheckbox(*checkShowRadarNPCs, &CuiPreferences::setShowRadarNPCs, &CuiPreferences::getShowRadarNPCs, &getTrue);

    getCodeDataObject(TUIComboBox, m_comboPalette, "comboPalette", false);
    fillPaletteCombo(*m_comboPalette);
    registerComboBox(*m_comboPalette, &setPaletteComboIndex, &getPaletteComboIndex, &getPaletteComboDefault);

    OPT_CHECK(checkIconNames, "checkIconNames");
    registerCheckbox(*checkIconNames, &CuiPreferences::setShowIconNames, &CuiPreferences::getShowIconNames, &getTrue);
    OPT_SLIDER(sliderObjectIconSize, "sliderObjectIconSize");
    registerSlider(*sliderObjectIconSize, &CuiPreferences::setObjectIconSize, &CuiPreferences::getObjectIconSize, &getOne, CuiPreferences::getObjectIconMinSize(), CuiPreferences::getObjectIconMaxSize());

    OPT_CHECK(checkAllowOverheadMapRotation, "checkAllowOverheadMapRotation");
    registerCheckbox(*checkAllowOverheadMapRotation, XB(overheadMapAllowRotate));
    OPT_CHECK(checkRotateInventoryObjects, "checkRotateInventoryObjects");
    registerCheckbox(*checkRotateInventoryObjects, &CuiPreferences::setRotateInventoryObjects, &CuiPreferences::getRotateInventoryObjects, &getTrue);
    OPT_CHECK(checkShowModifierWindow, "checkShowModifierWindow");
    registerCheckbox(*checkShowModifierWindow, &CuiPreferences::setShowModifiersWindow, &CuiPreferences::getShowModifiersWindow, &getModifiersWindowDefault);
    OPT_CHECK(checkShowInterestingAppearance, "checkShowInterestingAppearance");
    registerCheckbox(*checkShowInterestingAppearance, &CuiPreferences::setShowInterestingAppearance, &CuiPreferences::getShowInterestingAppearance, &getInterestingAppearanceDefault);

    OPT_CHECK(resEntangle, "entangle_resistance");
    registerCheckbox(*resEntangle, XB(resEntangleResistance));
    OPT_CHECK(resCold, "res_cold_resist");
    registerCheckbox(*resCold, XB(resColdResist));
    OPT_CHECK(resConductivity, "res_conductivity");
    registerCheckbox(*resConductivity, XB(resConductivity));
    OPT_CHECK(resDecay, "res_decay_resist");
    registerCheckbox(*resDecay, XB(resDecayResist));
    OPT_CHECK(resFlavor, "res_flavor");
    registerCheckbox(*resFlavor, XB(resFlavor));
    OPT_CHECK(resHeat, "res_heat_resist");
    registerCheckbox(*resHeat, XB(resHeatResist));
    OPT_CHECK(resMalleability, "res_malleability");
    registerCheckbox(*resMalleability, XB(resMalleability));
    OPT_CHECK(resPotentialEnergy, "res_potential_energy");
    registerCheckbox(*resPotentialEnergy, XB(resPotentialEnergy));
    OPT_CHECK(resQuality, "res_quality");
    registerCheckbox(*resQuality, XB(resOverallQuality));
    OPT_CHECK(resShock, "res_shock_resistance");
    registerCheckbox(*resShock, XB(resShockResistance));
    OPT_CHECK(resToughness, "res_toughness");
    registerCheckbox(*resToughness, XB(resToughness));

    OPT_SLIDER(sliderSpaceCameraElasticity, "sliderSpaceCameraElasticity");
    registerSlider(*sliderSpaceCameraElasticity, &CuiPreferences::setSpaceCameraElasticity, &CuiPreferences::getSpaceCameraElasticity, &getSpaceCameraElasticityDefault,
                   CuiPreferences::getSpaceCameraElasticityMinSize(), CuiPreferences::getSpaceCameraElasticityMaxSize());
    OPT_SLIDER(sliderVariableTargetingReticlePercentage, "sliderVariableTargetingReticlePercentage");
    registerSlider(*sliderVariableTargetingReticlePercentage, &CuiPreferences::setVariableTargetingReticlePercentage, &CuiPreferences::getVariableTargetingReticlePercentage,
                   &CuiPreferences::getVariableTargetingReticlePercentage, CuiPreferences::getVariableTargetingReticlePercentageMinimumSize(),
                   CuiPreferences::getVariableTargetingReticlePercentageMaximumSize());
    OPT_CHECK(checkRenderVariableTargetingReticle, "checkRenderVariableTargetingReticle");
    registerCheckbox(*checkRenderVariableTargetingReticle, &CuiPreferences::setRenderVariableTargetingReticle, &CuiPreferences::getRenderVariableTargetingReticle, &getFalse);
    OPT_CHECK(checkAutoSortInventoryContents, "checkAutoSortInventoryContents");
    registerCheckbox(*checkAutoSortInventoryContents, &CuiPreferences::setAutoSortInventoryContents, &CuiPreferences::getAutoSortInventoryContents, &getTrue);
    OPT_CHECK(checkAutoSortDataPadContents, "checkAutoSortDataPadContents");
    registerCheckbox(*checkAutoSortDataPadContents, &CuiPreferences::setAutoSortDataPadContents, &CuiPreferences::getAutoSortDataPadContents, &getTrue);
}

void SwgCuiOptUi::performActivate()
{
    fillPaletteCombo(*m_comboPalette);
    SwgCuiOptBase::performActivate();
}

// =================================================================================================================================================================================
// SwgCuiOptTerrain
// =================================================================================================================================================================================

SwgCuiOptTerrain::SwgCuiOptTerrain(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptTerrain", page)
{
    OPT_SLIDER(sliderTerrainThresholdHigh, "sliderTerrainThresholdHigh");
    registerSlider(*sliderTerrainThresholdHigh, XF(terrainThresholdHigh), 1.0f, ClientProceduralTerrainAppearance::getDetailLevelFloraValue0(), 20.0f);
    OPT_SLIDER(sliderTerrainThreshold, "sliderTerrainThreshold");
    registerSlider(*sliderTerrainThreshold, XF(terrainThreshold), 1.0f, ClientProceduralTerrainAppearance::getDetailLevelFloraValue1(), 6.0f);

    OPT_CHECK(checkFloraFarRadial, "checkFloraFarRadial");
    registerCheckbox(*checkFloraFarRadial, XB(floraFarRadial));
    OPT_CHECK(checkFloraNearRadial, "checkFloraNearRadial");
    registerCheckbox(*checkFloraNearRadial, XB(floraNearRadial));
    OPT_CHECK(checkFloraNonCollidable, "checkFloraNonCollidable");
    registerCheckbox(*checkFloraNonCollidable, XB(floraNonCollidable));

    OPT_SLIDER(sliderFloraNearRadialDistance, "sliderFloraNearRadialDistance");
    registerSlider(*sliderFloraNearRadialDistance, XF(floraNearRadialDistance), 16.0f, 64.0f);
    OPT_SLIDER(sliderFloraNonCollidableDistance, "sliderFloraNonCollidableDistance");
    registerSlider(*sliderFloraNonCollidableDistance, XF(floraNonCollidableDistance), 32.0f, 128.0f);
    OPT_SLIDER(sliderWater, "sliderWater");
    registerSlider(*sliderWater, XF(waterDetail), 0.0f, 1.0f);
}

// =================================================================================================================================================================================
// SwgCuiOptSound
// =================================================================================================================================================================================

namespace
{
    const int s_simulatedSounds[3] = {16, 32, 64};
    int getSimulatedSoundComboIndex(const SwgCuiOptBase &, const UIComboBox &) { return SwgCuiOptSound::getSimulatedSoundIndex(); }
    void setSimulatedSoundComboIndex(const SwgCuiOptBase &, const UIComboBox &, int index) { SwgCuiOptSound::setSimulatedSoundIndex(index); }
    int getSimulatedSoundComboDefault(const SwgCuiOptBase &, const UIComboBox &) { return getOneInt(); }
}

int SwgCuiOptSound::getSimulatedSoundCount() { return 3; }

int SwgCuiOptSound::getSimulatedSoundValue(int index) { return s_simulatedSounds[index]; }

int SwgCuiOptSound::getSimulatedSoundIndex()
{
    const int current = SwgCuiOptExternals::getInt<SwgCuiOptExternals::EO_soundMaxSamples>();
    for (int i = 0; i < 3; ++i)
    {
        if (s_simulatedSounds[i] == current)
            return i;
    }
    return 0;
}

void SwgCuiOptSound::setSimulatedSoundIndex(int index)
{
    if (index > -1 && index < 3)
        SwgCuiOptExternals::setInt<SwgCuiOptExternals::EO_soundMaxSamples>(s_simulatedSounds[index]);
}

SwgCuiOptSound::SwgCuiOptSound(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptSound", page)
{
    OPT_SLIDER(sliderVolumeEffects, "sliderVolumeEffects");
    registerSlider(*sliderVolumeEffects, XF(volumeEffects), 0.0f, 1.0f);
    OPT_SLIDER(sliderVolumeMaster, "sliderVolumeMaster");
    registerSlider(*sliderVolumeMaster, XF(volumeMaster), 0.0f, 1.0f);
    OPT_SLIDER(sliderVolumeMusicBg, "sliderVolumeMusicBg");
    registerSlider(*sliderVolumeMusicBg, XF(volumeMusicBg), 0.0f, 1.0f);
    OPT_SLIDER(sliderVolumeMusicPlayer, "sliderVolumeMusicPlayer");
    registerSlider(*sliderVolumeMusicPlayer, XF(volumeMusicPlayer), 0.0f, 1.0f);
    OPT_SLIDER(sliderVolumeUi, "sliderVolumeUi");
    registerSlider(*sliderVolumeUi, XF(volumeUi), 0.0f, 1.0f);

    OPT_CHECK(checkEnable, "checkEnable");
    registerCheckbox(*checkEnable, XB(soundEnabled));
    // the original sets the box to the opposite of the audio state and then to the state, both times with the callbacks
    const bool enabled = SwgCuiOptExternals::getBool<SwgCuiOptExternals::EO_soundEnabled>();
    checkEnable->SetChecked(!enabled, true);
    checkEnable->SetChecked(enabled, true);

    OPT_COMBO(comboSim, "comboSim");
    comboSim->Clear();
    for (int i = 0; i < 3; ++i)
    {
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "%3d", s_simulatedSounds[i]);
        comboSim->AddItem(wide(buffer), buffer);
    }
    registerComboBox(*comboSim, &setSimulatedSoundComboIndex, &getSimulatedSoundComboIndex, &getSimulatedSoundComboDefault);
}

// =================================================================================================================================================================================
// SwgCuiOptMisc
// =================================================================================================================================================================================

class SwgCuiOptMisc::WaypointReceiver : public CallbackReceiver
{
public:
    explicit WaypointReceiver(SwgCuiOptMisc &pane) : m_pane(pane) {}
    virtual void performCallback() { m_pane.onWaypointMonitorChanged(); }
private:
    SwgCuiOptMisc &m_pane;
};

void SwgCuiOptMisc::onWaypointMonitorChanged()
{
    deactivate();
    activate(nullptr);
}

SwgCuiOptMisc::SwgCuiOptMisc(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptMisc", page), m_receiver(nullptr)
{
    m_receiver = new WaypointReceiver(*this);
    CuiPreferences::getUseWaypointMonitorCallback().attachReceiver(*m_receiver);

    OPT_CHECK(checkAutoInviteReject, "checkAutoInviteReject");
    registerCheckbox(*checkAutoInviteReject, &CuiPreferences::setAutoInviteReject, &CuiPreferences::getAutoInviteReject, &SwgCuiOptExternals::getDefaultBool<SwgCuiOptExternals::EO_autoInviteRejectDefault>);
    OPT_CHECK(checkNetStatus, "checkNetStatus");
    registerCheckbox(*checkNetStatus, &CuiPreferences::setNetStatusEnabled, &CuiPreferences::getNetStatusEnabled, &ConfigClientUserInterface::getNetStatusEnabled);
    OPT_CHECK(checkConfirmObjDelete, "checkConfirmObjDelete");
    registerCheckbox(*checkConfirmObjDelete, &CuiPreferences::setConfirmObjDelete, &CuiPreferences::getConfirmObjDelete, &ConfigClientUserInterface::getConfirmObjDelete);
    OPT_CHECK(checkConfirmCrafting, "checkConfirmCrafting");
    registerCheckbox(*checkConfirmCrafting, &CuiPreferences::setConfirmCrafting, &CuiPreferences::getConfirmCrafting, &getTrue);

    OPT_SLIDER(sliderObjectNameFontSize, "sliderObjectNameFontSize");
    registerSlider(*sliderObjectNameFontSize, &CuiPreferences::setObjectNameFontSizeFactor, &CuiPreferences::getObjectNameFontSizeFactor, &ConfigClientUserInterface::getObjectNameFontSizeFactor, 0.25f, 4.0f);
    OPT_SLIDER(sliderObjectNameRange, "sliderObjectNameRange");
    registerSlider(*sliderObjectNameRange, &CuiPreferences::setObjectNameRange, &CuiPreferences::getObjectNameRange, &ConfigClientUserInterface::getObjectNameRange, 8.0f, 128.0f);

    OPT_CHECK(checkObjectNameShowAll, "checkObjectNameShowAll");
    registerCheckbox(*checkObjectNameShowAll, &CuiPreferences::setDrawObjectNames, &CuiPreferences::getDrawObjectNames, &ConfigClientUserInterface::getDrawObjectNames);
    OPT_CHECK(checkObjectNameShowPlayers, "checkObjectNameShowPlayers");
    registerCheckbox(*checkObjectNameShowPlayers, &CuiPreferences::setDrawObjectNamesPlayers, &CuiPreferences::getDrawObjectNamesPlayers, &ConfigClientUserInterface::getDrawObjectNamesPlayers);
    OPT_CHECK(checkObjectNameShowGroup, "checkObjectNameShowGroup");
    registerCheckbox(*checkObjectNameShowGroup, &CuiPreferences::setDrawObjectNamesGroup, &CuiPreferences::getDrawObjectNamesGroup, &ConfigClientUserInterface::getDrawObjectNamesGroup);
    OPT_CHECK(checkObjectNameShowGuild, "checkObjectNameShowGuild");
    registerCheckbox(*checkObjectNameShowGuild, &CuiPreferences::setDrawObjectNamesGuild, &CuiPreferences::getDrawObjectNamesGuild, &ConfigClientUserInterface::getDrawObjectNamesGuild);
    OPT_CHECK(checkObjectNameShowNpcs, "checkObjectNameShowNpcs");
    registerCheckbox(*checkObjectNameShowNpcs, &CuiPreferences::setDrawObjectNamesNpcs, &CuiPreferences::getDrawObjectNamesNpcs, &ConfigClientUserInterface::getDrawObjectNamesNpcs);
    OPT_CHECK(checkObjectNameShowSigns, "checkObjectNameShowSigns");
    registerCheckbox(*checkObjectNameShowSigns, &CuiPreferences::setDrawObjectNamesSigns, &CuiPreferences::getDrawObjectNamesSigns, &getTrue);
    OPT_CHECK(checkShowSystemMessages, "checkShowSystemMessages");
    registerCheckbox(*checkShowSystemMessages, &CuiPreferences::setShowSystemMessages, &CuiPreferences::getShowSystemMessages, &getTrue);
    OPT_SLIDER(sliderSystemMessageTimeout, "sliderSystemMessageTimeout");
    registerSlider(*sliderSystemMessageTimeout, &CuiPreferences::setSystemMessageDuration, &CuiPreferences::getSystemMessageDuration, &getOne, 0.1f, 2.0f);
    OPT_CHECK(checkWaypointMonitor, "checkWaypointMonitor");
    registerCheckbox(*checkWaypointMonitor, &CuiPreferences::setUseWaypointMonitor, &CuiPreferences::getUseWaypointMonitor, &getTrue);
    OPT_CHECK(checkWaypointOnscreen, "checkWaypointOnscreen");
    registerCheckbox(*checkWaypointOnscreen, &CuiPreferences::setShowWaypointArrowsOnscreen, &CuiPreferences::getShowWaypointArrowsOnscreen, &getTrue);
    OPT_CHECK(checkScreenShake, "checkScreenShake");
    registerCheckbox(*checkScreenShake, &CuiPreferences::setScreenShake, &CuiPreferences::getScreenShake, &getTrue);
    OPT_CHECK(checkShowCockpit, "checkShowCockpit");
    registerCheckbox(*checkShowCockpit, XB(showCockpit));
}

SwgCuiOptMisc::~SwgCuiOptMisc()
{
    CuiPreferences::getUseWaypointMonitorCallback().detachReceiver(*m_receiver);
    delete m_receiver;
    m_receiver = nullptr;
}

// =================================================================================================================================================================================
// SwgCuiOptGraphics
// =================================================================================================================================================================================

namespace
{
    bool s_detailObjects = false;       // zero in the image (the "detail objects" box has no owner: the flag is written and read only by the pane's own functions)
    void setDetailObjects(bool b) { s_detailObjects = b; }
    bool getDetailObjects() { return s_detailObjects; }
}

SwgCuiOptGraphics::SwgCuiOptGraphics(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptGraphics", page), m_sliderBrightness(nullptr), m_sliderContrast(nullptr), m_sliderGamma(nullptr)
{
    getCodeDataObject(TUISliderbar, m_sliderBrightness, "brightnessSlider", false);
    registerSlider(*m_sliderBrightness, XF(brightness), 0.5f, 1.5f);
    getCodeDataObject(TUISliderbar, m_sliderContrast, "contrastSlider", false);
    registerSlider(*m_sliderContrast, XF(contrast), 0.5f, 1.5f);
    getCodeDataObject(TUISliderbar, m_sliderGamma, "gammaSlider", false);
    registerSlider(*m_sliderGamma, XF(gamma), 0.5f, 1.5f);

    OPT_SLIDER(sliderFov, "sliderFov");
    registerSlider(*sliderFov, XF(fieldOfView), 60.0f, 120.0f);
    OPT_SLIDER(sliderFarPlane, "sliderFarPlane");
    registerSlider(*sliderFarPlane, XF(farPlane), 512.0f, 2048.0f);
    OPT_SLIDER(sliderStaticLodBias, "sliderStaticLodBias");
    registerSlider(*sliderStaticLodBias, XF(staticLodBias), 0.5f, 2.0f);
    OPT_SLIDER(sliderCharacterLodBias, "sliderCharacterLodBias");
    registerSlider(*sliderCharacterLodBias, XF(characterLodBias), 0.5f, 2.0f);
    OPT_SLIDER(sliderParticleLodBias, "sliderParticleLodBias");
    registerSlider(*sliderParticleLodBias, XF(particleLodBias), 0.25f, 1.0f);
    OPT_SLIDER(sliderNebulaDensity, "sliderNebulaDensity");
    registerSlider(*sliderNebulaDensity, XF(nebulaDensity), 30.0f, 120.0f);

    OPT_CHECK(checkDetailObjects, "checkDetailObjects");
    registerCheckbox(*checkDetailObjects, &setDetailObjects, &getDetailObjects, &getTrue);
    OPT_CHECK(checkRenderShadows, "checkRenderShadows");
    registerCheckbox(*checkRenderShadows, XB(renderShadows));
    OPT_CHECK(radioShadowsCharNone, "radioShadowsCharNone");
    registerCheckbox(*radioShadowsCharNone, XB(shadowsCharNone));
    OPT_CHECK(radioShadowsCharSimple, "radioShadowsCharSimple");
    registerCheckbox(*radioShadowsCharSimple, XB(shadowsCharSimple));
    OPT_CHECK(radioShadowsCharVolume, "radioShadowsCharVolume");
    registerCheckbox(*radioShadowsCharVolume, XB(shadowsCharVolume));
    OPT_CHECK(radioShadowsNonCharNone, "radioShadowsNonCharNone");
    registerCheckbox(*radioShadowsNonCharNone, XB(shadowsNonCharNone));
    OPT_CHECK(radioShadowsNonCharVolume, "radioShadowsNonCharVolume");
    registerCheckbox(*radioShadowsNonCharVolume, XB(shadowsNonCharVolume));

    OPT_SLIDER(sliderWorldDetailBias, "sliderWorldDetailBias");
    registerSlider(*sliderWorldDetailBias, XF(worldDetailBias), 0.0f, 1.0f);
    OPT_SLIDER(sliderShadowDetail, "sliderShadowDetail");
    registerSlider(*sliderShadowDetail, XF(shadowDetail), 0.0f, 1.0f);

    OPT_CHECK(checkBatchRenderer, "checkBatchRenderer");
    registerCheckbox(*checkBatchRenderer, XB(batchRenderer));
    OPT_CHECK(checkCharacterLodManager, "checkCharacterLodManager");
    registerCheckbox(*checkCharacterLodManager, XB(characterLodManager));
    OPT_CHECK(checkSimpleCameraCollision, "checkSimpleCameraCollision");
    registerCheckbox(*checkSimpleCameraCollision, XB(simpleCameraCollision));
    OPT_CHECK(checkScreenshotTypeBmp, "checkScreenshotTypeBmp");
    registerCheckbox(*checkScreenshotTypeBmp, XB(screenshotBmp));
    OPT_CHECK(checkScreenshotTypeTga, "checkScreenshotTypeTga");
    registerCheckbox(*checkScreenshotTypeTga, XB(screenshotTga));
    OPT_CHECK(checkScreenshotTypeJpg, "checkScreenshotTypeJpg");
    registerCheckbox(*checkScreenshotTypeJpg, XB(screenshotJpg));
    OPT_SLIDER(sliderScreenShotQuality, "sliderScreenShotQuality");
    registerSlider(*sliderScreenShotQuality, XI(screenshotQuality), 1, 100);

    OPT_CHECK(checkFadeObjects, "checkFadeObjects");
    registerCheckbox(*checkFadeObjects, XB(fadeObjects));
    if (Graphics::getShaderCapability() < 0x101)
        checkFadeObjects->SetEnabled(false);
    OPT_CHECK(checkCrossFadeDetailLevels, "checkCrossFadeDetailLevels");
    registerCheckbox(*checkCrossFadeDetailLevels, XB(crossFadeDetailLevels));
    if (Graphics::getShaderCapability() < 0x101)
        checkCrossFadeDetailLevels->SetEnabled(false);
    OPT_CHECK(checkEnableBloom, "checkEnableBloom");
    registerCheckbox(*checkEnableBloom, XB(bloom));
    if (!Bloom::isSupported())
        checkEnableBloom->SetEnabled(false);
}

void SwgCuiOptGraphics::performActivate()
{
    SwgCuiOptBase::performActivate();
    const bool fullScreen = !Graphics::isWindowed();
    m_sliderBrightness->SetEnabled(fullScreen);
    m_sliderContrast->SetEnabled(fullScreen);
    m_sliderGamma->SetEnabled(fullScreen);
}

// =================================================================================================================================================================================
// SwgCuiOptControls
// =================================================================================================================================================================================

namespace
{
    // the pilot mouse mode / pov hat mode boxes (and their getters ..)
    void setPilotMouseModeAuto(bool b) { if (b) CuiPreferences::setPilotMouseMode(1); }
    bool getPilotMouseModeAuto() { return CuiPreferences::getPilotMouseMode() == 1; }
    void setPilotMouseModeVirtualJoystick(bool b) { if (b) CuiPreferences::setPilotMouseMode(2); }
    bool getPilotMouseModeVirtualJoystick() { return CuiPreferences::getPilotMouseMode() == 2; }
    void setPilotMouseModeCockpitCamera(bool b) { if (b) CuiPreferences::setPilotMouseMode(3); }
    bool getPilotMouseModeCockpitCamera() { return CuiPreferences::getPilotMouseMode() == 3; }
    void setPovHatModeSnap(bool b) { if (b) CuiPreferences::setPovHatMode(2); }
    bool getPovHatModeSnap() { return CuiPreferences::getPovHatMode() == 2; }
    void setPovHatModePan(bool b) { if (b) CuiPreferences::setPovHatMode(1); }
    bool getPovHatModePan() { return CuiPreferences::getPovHatMode() == 1; }

    float getJoystickDeadZoneDefault() { return 0.1f; }
    float getPovHatSnapAngleDefault() { return 60.0f; }
    float getPovHatSnapAngleDegrees()   // fld 180 / fdiv pi / fmul the stored radians; the caller stores the register as a float
    {
        X87::Rounder q;
        return static_cast<float>(q(q(180.0 / static_cast<double>(3.14159274f)) * static_cast<double>(CuiPreferences::getPovHatSnapAngle())));
    }
}

SwgCuiOptControls::SwgCuiOptControls(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptControls", page)
{
    OPT_SLIDER(sliderCameraZoomSpeed, "sliderCameraZoomSpeed");
    registerSlider(*sliderCameraZoomSpeed, XF(cameraZoomSpeed), 0.05f, 1.0f);
    OPT_SLIDER(sliderMouseSensitivity, "sliderMouseSensitivity");
    registerSlider(*sliderMouseSensitivity, XF(mouseSensitivity), 0.2f, 3.0f);
    OPT_SLIDER(sliderMouseInertia, "sliderMouseInertia");
    registerSlider(*sliderMouseInertia, &CuiPreferences::setCameraInertia, &CuiPreferences::getCameraInertia, &ConfigClientUserInterface::getCameraInertia, 0.0f, 30.0f);
    OPT_SLIDER(sliderDeadZone, "sliderDeadZone");
    registerSlider(*sliderDeadZone, XI(deadZone), 0, 0x2bc);

    OPT_CHECK(checkInvertMouseLook, "checkInvertMouseLook");
    registerCheckbox(*checkInvertMouseLook, XB(invertMouseLook));
    OPT_CHECK(checkMouseMode, "checkMouseMode");
    registerCheckbox(*checkMouseMode, &CuiPreferences::setMouseModeDefault, &CuiPreferences::getMouseModeDefault, &ConfigClientUserInterface::getMouseModeDefault);
    OPT_CHECK(checkRunDefault, "checkRunDefault");
    registerCheckbox(*checkRunDefault, XB(runDefault));
    OPT_CHECK(checkTargetUntargets, "checkTargetUntargets");
    registerCheckbox(*checkTargetUntargets, &CuiPreferences::setTargetNothingUntargets, &CuiPreferences::getTargetNothingUntargets, &ConfigClientUserInterface::getTargetNothingUntargets);
    OPT_CHECK(checkTurnStrafes, "checkTurnStrafes");
    registerCheckbox(*checkTurnStrafes, &CuiPreferences::setTurnStrafesDuringMouseModeToggle, &CuiPreferences::getTurnStrafesDuringMouseModeToggle,
                     &ConfigClientUserInterface::getTurnStrafesDuringMouseModeToggle);
    OPT_CHECK(checkShipAutolevel, "checkShipAutolevel");
    registerCheckbox(*checkShipAutolevel, &CuiPreferences::setShipAutolevel, &CuiPreferences::getShipAutolevel, &SwgCuiOptExternals::getDefaultBool<SwgCuiOptExternals::EO_shipAutolevelDefault>);

    OPT_CHECK(checkPilotMouseModeAuto, "checkPilotMouseModeAuto");
    registerCheckbox(*checkPilotMouseModeAuto, &setPilotMouseModeAuto, &getPilotMouseModeAuto, &getTrue);
    OPT_CHECK(checkPilotMouseModeVirtualJoystick, "checkPilotMouseModeVirtualJoystick");
    registerCheckbox(*checkPilotMouseModeVirtualJoystick, &setPilotMouseModeVirtualJoystick, &getPilotMouseModeVirtualJoystick, &getFalse);
    OPT_CHECK(checkPilotMouseModeCockpitCamera, "checkPilotMouseModeCockpitCamera");
    registerCheckbox(*checkPilotMouseModeCockpitCamera, &setPilotMouseModeCockpitCamera, &getPilotMouseModeCockpitCamera, &getFalse);
    OPT_CHECK(checkJoystickInvert, "checkJoystickInvert");
    registerCheckbox(*checkJoystickInvert, &CuiPreferences::setJoystickInverted, &CuiPreferences::isJoystickInverted, &getFalse);
    OPT_SLIDER(sliderJoystickSensitivity, "sliderJoystickSensitivity");
    registerSlider(*sliderJoystickSensitivity, &CuiPreferences::setJoystickSensitivity, &CuiPreferences::getJoystickSensitivity, &getOne, 0.1f, 2.0f);
    OPT_SLIDER(sliderJoystickDeadzone, "sliderJoystickDeadzone");
    registerSlider(*sliderJoystickDeadzone, &CuiPreferences::setJoystickDeadZone, &CuiPreferences::getJoystickDeadZone, &getJoystickDeadZoneDefault, 0.0f, 0.5f);
    OPT_CHECK(checkPovHatModeSnap, "checkPovHatModeSnap");
    registerCheckbox(*checkPovHatModeSnap, &setPovHatModeSnap, &getPovHatModeSnap, &getTrue);
    OPT_SLIDER(sliderPovHatModeSnapAngle, "sliderPovHatModeSnapAngle");
    registerSlider(*sliderPovHatModeSnapAngle, &CuiPreferences::setPovHatSnapAngleDegrees, &getPovHatSnapAngleDegrees, &getPovHatSnapAngleDefault, 30.0f, 180.0f);
    OPT_CHECK(checkPovHatModePan, "checkPovHatModePan");
    registerCheckbox(*checkPovHatModePan, &setPovHatModePan, &getPovHatModePan, &getFalse);
    OPT_SLIDER(sliderPovHatModePanSpeed, "sliderPovHatModePanSpeed");
    registerSlider(*sliderPovHatModePanSpeed, &CuiPreferences::setPovHatPanSpeed, &CuiPreferences::getPovHatPanSpeed, &getOne, 0.1f, 2.0f);
    OPT_CHECK(checkCockpitCameraRecenter, "checkCockpitCameraRecenter");
    registerCheckbox(*checkCockpitCameraRecenter, &CuiPreferences::setCockpitCameraRecenterOnShipMovement, &CuiPreferences::getCockpitCameraRecenterOnShipMovement, &getTrue);
    OPT_SLIDER(sliderCockpitCameraSnapSpeed, "sliderCockpitCameraSnapSpeed");
    registerSlider(*sliderCockpitCameraSnapSpeed, &CuiPreferences::setCockpitCameraSnapSpeed, &CuiPreferences::getCockpitCameraSnapSpeed, &getOne, 0.1f, 2.0f);
    OPT_SLIDER(sliderCockpitCameraYOffset, "sliderCockpitCameraYOffset");
    registerSlider(*sliderCockpitCameraYOffset, &CuiPreferences::setCockpitCameraYOffset, &CuiPreferences::getCockpitCameraYOffset, &getOne, -10.0f, 10.0f);
    OPT_SLIDER(sliderCockpitCameraZoomMultiplier, "sliderCockpitCameraZoomMultiplier");
    registerSlider(*sliderCockpitCameraZoomMultiplier, &CuiPreferences::setCockpitCameraZoomMultiplier, &CuiPreferences::getCockpitCameraZoomMultiplier, &getOne, 1.0f, 3.0f);

    OPT_CHECK(checkTrackIr, "checkTrackIr");
    registerCheckbox(*checkTrackIr, XB(trackIr));
    if (!ClientHeadTracking::isSupported())
        checkTrackIr->SetEnabled(false);
}

// =================================================================================================================================================================================
// SwgCuiOptCombat
// =================================================================================================================================================================================

SwgCuiOptCombat::SwgCuiOptCombat(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptCombat", page)
{
    OPT_SLIDER(sliderDamageNumSize, "sliderDamageNumSize");
    registerSlider(*sliderDamageNumSize, XF(damageNumSize), 0.25f, 2.0f);
    OPT_CHECK(checkDamageNumOthers, "checkDamageNumOthers");
    registerCheckbox(*checkDamageNumOthers, XB(damageNumOthers));
    OPT_CHECK(checkDamageNumSelf, "checkDamageNumSelf");
    registerCheckbox(*checkDamageNumSelf, XB(damageNumSelf));
}

// =================================================================================================================================================================================
// SwgCuiOptChat
// =================================================================================================================================================================================

SwgCuiOptChat::SwgCuiOptChat(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptChat", page)
{
    OPT_SLIDER(sliderChatBoxFontSizeDefault, "sliderChatBoxFontSizeDefault");
    registerSlider(*sliderChatBoxFontSizeDefault, XI(chatBoxFontSizeDefault), 0, ConfigClientUserInterfaceChat::getChatWindowFontSizesCount());
    OPT_SLIDER(sliderChatBubbleDuration, "sliderChatBubbleDuration");
    registerSlider(*sliderChatBubbleDuration, XF(chatBubbleDuration), 0.0f, 1.0f);
    OPT_SLIDER(sliderChatBubbleFontSize, "sliderChatBubbleFontSize");
    registerSlider(*sliderChatBubbleFontSize, XF(chatBubbleFontSize), 0.1f, 3.0f);
    OPT_SLIDER(sliderChatBubbleRangeFactor, "sliderChatBubbleRangeFactor");
    registerSlider(*sliderChatBubbleRangeFactor, XF(chatBubbleRangeFactor), 0.1f, 2.0f);

    OPT_CHECK(checkChatBoxKeyClick, "checkChatBoxKeyClick");
    registerCheckbox(*checkChatBoxKeyClick, XB(chatBoxKeyClick));
    OPT_CHECK(checkChatBrief, "checkChatBrief");
    registerCheckbox(*checkChatBrief, XB(chatBrief));
    OPT_CHECK(checkChatDiku, "checkChatDiku");
    registerCheckbox(*checkChatDiku, XB(chatDiku));
    OPT_CHECK(checkChatProse, "checkChatProse");
    registerCheckbox(*checkChatProse, XB(chatProse));
    OPT_CHECK(checkChatBubbleEmotes, "checkChatBubbleEmotes");
    registerCheckbox(*checkChatBubbleEmotes, XB(chatBubbleEmotes));
    OPT_CHECK(checkChatBubbleProse, "checkChatBubbleProse");
    registerCheckbox(*checkChatBubbleProse, XB(chatBubbleProse));
    OPT_CHECK(checkChatBubbleShowAll, "checkChatBubbleShowAll");
    registerCheckbox(*checkChatBubbleShowAll, XB(chatBubbleShowAll));
    OPT_CHECK(checkChatBubbleShowGroup, "checkChatBubbleShowGroup");
    registerCheckbox(*checkChatBubbleShowGroup, XB(chatBubbleShowGroup));
    OPT_CHECK(checkChatBubbleShowGuild, "checkChatBubbleShowGuild");
    registerCheckbox(*checkChatBubbleShowGuild, XB(chatBubbleShowGuild));
    OPT_CHECK(checkChatBubbleShowNPC, "checkChatBubbleShowNPC");
    registerCheckbox(*checkChatBubbleShowNPC, XB(chatBubbleShowNpc));
    OPT_CHECK(checkChatBubbleShowPlayer, "checkChatBubbleShowPlayer");
    registerCheckbox(*checkChatBubbleShowPlayer, XB(chatBubbleShowPlayer));
    OPT_CHECK(checkChatBubbleShowSelf, "checkChatBubbleShowSelf");
    registerCheckbox(*checkChatBubbleShowSelf, XB(chatBubbleShowSelf));
    OPT_CHECK(checkChatBubbleSocials, "checkChatBubbleSocials");
    registerCheckbox(*checkChatBubbleSocials, XB(chatBubbleSocials));
    OPT_CHECK(checkShowAFKSpeech, "checkShowAFKSpeech");
    registerCheckbox(*checkShowAFKSpeech, &CuiPreferences::setShowAFKSpeech, &CuiPreferences::getShowAFKSpeech, &getTrue);
    OPT_CHECK(checkChatBubblesEnable, "checkChatBubblesEnable");
    registerCheckbox(*checkChatBubblesEnable, XB(chatBubblesEnable));
    OPT_CHECK(checkChatTimestamp, "checkChatTimestamp");
    registerCheckbox(*checkChatTimestamp, XB(chatTimestamp));
    OPT_CHECK(checkProfanity, "checkProfanity");
    registerCheckbox(*checkProfanity, XB(profanity));
    OPT_CHECK(checkChatAutoEmote, "checkChatAutoEmote");
    registerCheckbox(*checkChatAutoEmote, &CuiPreferences::setChatAutoEmote, &CuiPreferences::getChatAutoEmote, &getTrue);
}
