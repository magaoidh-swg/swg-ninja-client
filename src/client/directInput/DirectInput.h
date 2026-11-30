// DirectInput.h -- low-level keyboard / mouse / joystick / force feedback input through DirectInput 8, delivered to the IoWinManager event queue.
#ifndef SWG_CLIENT_DIRECTINPUT_DIRECTINPUT_H
#define SWG_CLIENT_DIRECTINPUT_DIRECTINPUT_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class ForceFeedbackEffectTemplate;
struct IDirectInputEffect;

class DirectInput
{
public:
    // Force feedback effect (vtable: [0] deleting dtor, [1] play, [2] stop, [3] isPlaying -- pure virtual in the base)
    class ForceFeedbackEffect
    {
    public:
        virtual ~ForceFeedbackEffect();
        virtual bool play(int iterations) const = 0;
        virtual bool stop() const = 0;
        virtual bool isPlaying() const = 0;
    protected:
        ForceFeedbackEffect();
    };

    typedef bool (*ScreenShotFunction)();
    typedef void (*ToggleWindowedModeFunction)();
    typedef bool (*IsWindowedFunction)();
    typedef void (*RequestDebugMenuFunction)();

    // Replaceable operating system entry points (tests); the defaults are the real Win32 / dinput8 functions.
    struct Platform
    {
        HRESULT (WINAPI *directInput8Create)(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
        BOOL (WINAPI *getKeyboardLayoutName)(LPSTR);
        int (WINAPI *getSystemMetrics)(int);
    };
    static const Platform &getDefaultPlatform();
    static void setPlatform(const Platform *platform);     // nullptr restores the default
    // logical path -> file bytes (the original opens an Iff through TreeFile); used for datatables/scancode_map/scancode_map.iff
    typedef std::function<bool(const char *path, std::vector<uint8_t> &out)> FileReader;
    static void setFileReader(const FileReader &reader);

    static void install(HINSTANCE instanceHandle, HWND window, DWORD menuKey, IsWindowedFunction isWindowedFunction);
    static void remove();
    static bool isInstalled();
    static void suspendInput();
    static void resumeInput();
    static bool getFullscreenWindowsKeyEnabled();                              // KeyboardDevice
    static void setFullscreenWindowsKeyEnabled(bool enabled);
    static bool getWindowedWindowsKeyEnabled();
    static void setWindowedWindowsKeyEnabled(bool enabled);
    static void setScreenShotFunction(ScreenShotFunction f);
    static void setToggleWindowedModeFunction(ToggleWindowedModeFunction f);
    static void setRequestDebugMenuFunction(RequestDebugMenuFunction f);
    static void unacquireAllDevices();
    static void inputLanguageChanged();                                        // KeyboardDevice::loadTranslationTable
    static bool getScanCodeKeyName(uint8_t scanCode, std::string &keyName);
    static bool enumForceFeedbackEffectIntoTemplate(const std::string &file, ForceFeedbackEffectTemplate *effectTemplate);
    static bool destroyForceFeedbackEffect(ForceFeedbackEffect *effect);
    static void update();
    static int  getMaximumNumberOfJoysticks();
    static int  getMaximumNumberOfSlidersPerJoystick();
    static int  getNumberOfJoysticksAvailable();
    static bool isJoystickAvailable(int joystickIndex);
    static void setJoystickTranslationRange(int joystickIndex, float xCenterVal, float xHalfRange, bool xFlip, float yCenterVal, float yHalfRange, bool yFlip,
                                            float zCenterVal, float zHalfRange, bool zFlip);
    static void setJoystickTranslationDeadZone(int joystickIndex, float xPercentAroundCenter, float yPercentAroundCenter, float zPercentAroundCenter);
    static void setJoystickTranslationSaturation(int joystickIndex, float xSaturationPercent, float ySaturationPercent, float zSaturationPercent);
    static void setJoystickRotationRange(int joystickIndex, float xCenterVal, float xHalfRange, bool xFlip, float yCenterVal, float yHalfRange, bool yFlip,
                                         float zCenterVal, float zHalfRange, bool zFlip);
    static void setJoystickRotationDeadZone(int joystickIndex, float xPercentAroundCenter, float yPercentAroundCenter, float zPercentAroundCenter);
    static void setJoystickRotationSaturation(int joystickIndex, float xSaturationPercent, float ySaturationPercent, float zSaturationPercent);
    static void setJoystickSliderRange(int joystickIndex, int sliderIndex, float centerVal, float halfRange, bool flip);
    static void setJoystickSliderDeadZone(int joystickIndex, int sliderIndex, float percentAroundCenter);
    static void setJoystickSliderSaturation(int joystickIndex, int sliderIndex, float saturationPercent);
    static bool isMouseAvailable();
    static void setMouseScale(float xMickeysPerUnit, bool xFlip, float yMickeysPerUnit, bool yFlip, float zMickeysPerUnit, bool zFlip);
    // Test seam (no counterpart in the original): restores the static state of a freshly started process. DirectInput::remove deliberately
    // leaves the device pointers and the joystick count behind (as the original does), so several install/remove rounds in one process need this.
    static void resetForTesting();
    static void setIgnoreLAlt(bool ignoreLAlt);                                // stored, no reader in the retail binary
};

#endif
