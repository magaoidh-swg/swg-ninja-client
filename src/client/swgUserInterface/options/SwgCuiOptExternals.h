// SwgCuiOptExternals.h -- the seams between the options screens and the systems whose settings they edit.
//
//
// The panes register the template trampolines getBool<Id>() / setBool<Id>(bool) / getDefaultBool<Id>() ... which are plain function pointers, like the originals.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTEXTERNALS_H
#define SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTEXTERNALS_H

#include <functional>

// X(name, kind) with kind b (bool), f (float) or i (int)
#define SWGCUIOPT_EXTERNAL_SLOTS(X)                                                                                                                                       \
    X(winKeyWindowed, b) X(winKeyFullscreen, b) X(overheadMapAllowRotate, b)                                                                                              \
    X(resEntangleResistance, b) X(resColdResist, b) X(resConductivity, b) X(resDecayResist, b) X(resFlavor, b) X(resHeatResist, b) X(resMalleability, b)                   \
    X(resPotentialEnergy, b) X(resOverallQuality, b) X(resShockResistance, b) X(resToughness, b)                                                                          \
    X(terrainThresholdHigh, f) X(terrainThreshold, f) X(floraFarRadial, b) X(floraNearRadial, b) X(floraNonCollidable, b) X(floraNearRadialDistance, f)                    \
    X(floraNonCollidableDistance, f) X(waterDetail, f)                                                                                                                    \
    X(volumeEffects, f) X(volumeMaster, f) X(volumeMusicBg, f) X(volumeMusicPlayer, f) X(volumeUi, f) X(soundEnabled, b) X(soundMaxSamples, i)                              \
    X(showCockpit, b)                                                                                                                                                     \
    X(brightness, f) X(contrast, f) X(gamma, f) X(fieldOfView, f) X(farPlane, f) X(staticLodBias, f) X(characterLodBias, f) X(particleLodBias, f)                         \
    X(nebulaDensity, f) X(renderShadows, b) X(shadowsCharNone, b) X(shadowsCharSimple, b) X(shadowsCharVolume, b) X(shadowsNonCharNone, b) X(shadowsNonCharVolume, b)       \
    X(worldDetailBias, f) X(shadowDetail, f) X(batchRenderer, b) X(characterLodManager, b) X(simpleCameraCollision, b) X(screenshotBmp, b) X(screenshotTga, b)             \
    X(screenshotJpg, b) X(screenshotQuality, i) X(fadeObjects, b) X(crossFadeDetailLevels, b) X(bloom, b)                                                                \
    X(cameraZoomSpeed, f) X(mouseSensitivity, f) X(deadZone, i) X(invertMouseLook, b) X(runDefault, b) X(trackIr, b) X(autoInviteRejectDefault, b)                        \
    X(shipAutolevelDefault, b)                                                                                                                                            \
    X(damageNumSize, f) X(damageNumOthers, b) X(damageNumSelf, b)                                                                                                         \
    X(chatBoxFontSizeDefault, i) X(chatBubbleDuration, f) X(chatBubbleFontSize, f) X(chatBubbleRangeFactor, f) X(chatBoxKeyClick, b) X(chatBrief, b) X(chatDiku, b)       \
    X(chatProse, b) X(chatBubbleEmotes, b) X(chatBubbleProse, b) X(chatBubbleShowAll, b) X(chatBubbleShowGroup, b) X(chatBubbleShowGuild, b) X(chatBubbleShowNpc, b)      \
    X(chatBubbleShowPlayer, b) X(chatBubbleShowSelf, b) X(chatBubbleSocials, b) X(chatBubblesEnable, b) X(chatTimestamp, b) X(profanity, b)

namespace SwgCuiOptExternals
{
    enum Id
    {
#define SWGCUIOPT_X(name, kind) EO_##name,
        SWGCUIOPT_EXTERNAL_SLOTS(SWGCUIOPT_X)
#undef SWGCUIOPT_X
        EO_count
    };

    struct Slot
    {
        const char *name;                 // the setting
        char kind;                        // 'b', 'f' or 'i'
        bool bound;                       // the accessors call the reconstructed owner (false: the value lives in `standIn*`)
        std::function<void(bool)> setBool;
        std::function<bool()> getBool;
        std::function<bool()> getDefaultBool;
        std::function<void(float)> setFloat;
        std::function<float()> getFloat;
        std::function<float()> getDefaultFloat;
        std::function<void(int)> setInt;
        std::function<int()> getInt;
        std::function<int()> getDefaultInt;
        bool standInBool;
        float standInFloat;
        int standInInt;
    };

    Slot &slot(Id id);                    // binds every slot on first use
    void resetSlots();                    // back to the default bindings (tests)
    const char *getName(Id id);

    template <int I> void setBool(bool v) { slot(static_cast<Id>(I)).setBool(v); }
    template <int I> bool getBool() { return slot(static_cast<Id>(I)).getBool(); }
    template <int I> bool getDefaultBool() { return slot(static_cast<Id>(I)).getDefaultBool(); }
    template <int I> void setFloat(float v) { slot(static_cast<Id>(I)).setFloat(v); }
    template <int I> float getFloat() { return slot(static_cast<Id>(I)).getFloat(); }
    template <int I> float getDefaultFloat() { return slot(static_cast<Id>(I)).getDefaultFloat(); }
    template <int I> void setInt(int v) { slot(static_cast<Id>(I)).setInt(v); }
    template <int I> int getInt() { return slot(static_cast<Id>(I)).getInt(); }
    template <int I> int getDefaultInt() { return slot(static_cast<Id>(I)).getDefaultInt(); }

    // fixed answers of the default getters of the original ("getTrue", "getFalse", "getOne")
    inline bool getTrue() { return true; }
    inline bool getFalse() { return false; }
    inline float getOne() { return 1.0f; }

    // Game::gameOptionChanged / setter: the function the Game calls when an option changed behind the window's back (brightness / contrast / gamma, an alarm added by
    // the command parser, ...) so that the visible options pane reads its widgets again.  SwgCuiOpt installs queryWidgetValues of its active pane with hooks().setOptionsChangedCallback
    // the hosts that implement Game::gameOptionChanged (AlarmManager::Host, SwgCuiCommandParserDefault, the Game's brightness setters) call invokeOptionsChangedCallback.
    typedef void (*OptionsChangedCallback)();
    struct Hooks
    {
        std::function<void(OptionsChangedCallback)> setOptionsChangedCallback;
    };
    Hooks &hooks();
    OptionsChangedCallback getOptionsChangedCallback();
    void invokeOptionsChangedCallback();

    void unimplemented(const char *what);                       // "UNIMPLEMENTED: <what>" once per distinct text
}

#endif
