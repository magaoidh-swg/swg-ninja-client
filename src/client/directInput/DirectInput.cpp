#include "DirectInput.h"

#include "ConfigClientDirectInput.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "ForceFeedbackEffectTemplate.h"
#include "Iff.h"
#include "IoWinManager.h"

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>

#include <cstring>
#include <map>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#ifdef _MSC_VER
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")
#endif

namespace
{
    const int cms_maxBufferedEventCount = 512;
    const int cms_numberOfJoysticks = 8;
    const int cms_numberOfJoystickAxis = 6;
    const int cms_numberOfJoystickSliders = 2;
    // the DIJOFS_* offsets of x, y, z, rx, ry, rz
    const DWORD cms_axisLookup[6] = {0, 4, 8, 0xc, 0x10, 0x14};
    const float cms_DirectInputAnglesToRadians = 1.74532925199E-4f;   // constant
    const float cms_deadZoneFactor = 10000.0f / 100.0f;                // constant (100.0f)

    class Device;
    class KeyboardDevice;
    class MouseDevice;
    class JoystickDevice;

    // ---- x87 helpers: the retail code runs with the control word of Windows (53 bit precision), so chains of float operations are evaluated in
    // ---- double and rounded to float only where the original stores a float
    inline int ftol(double v) { return static_cast<int>(v); }                                        // __ftol: truncation

    HRESULT WINAPI defaultDirectInput8Create(HINSTANCE h, DWORD v, REFIID r, LPVOID *out, LPUNKNOWN u) { return DirectInput8Create(h, v, r, out, u); }
    BOOL WINAPI defaultGetKeyboardLayoutName(LPSTR name) { return GetKeyboardLayoutNameA(name); }
    int WINAPI defaultGetSystemMetrics(int index) { return GetSystemMetrics(index); }
    const DirectInput::Platform s_defaultPlatform = {&defaultDirectInput8Create, &defaultGetKeyboardLayoutName, &defaultGetSystemMetrics};
    const DirectInput::Platform *s_platform = &s_defaultPlatform;
    DirectInput::FileReader s_fileReader;

    bool                              s_installed = false;
    bool                              s_suspended = false;
    HWND                              s_window = nullptr;
    IDirectInput8A *                  s_directInput = nullptr;
    std::vector<Device *>             s_devices;
    KeyboardDevice *                  s_keyboardDevice = nullptr;
    MouseDevice *                     s_mouseDevice = nullptr;
    JoystickDevice *                  s_joystickDevice[cms_numberOfJoysticks];
    bool                              s_sendInputReset = false;
    DirectInput::IsWindowedFunction   s_isWindowedFunction = nullptr;
    ForceFeedbackEffectTemplate *     s_loadingTemplate = nullptr;
    int                               s_numberOfJoysticksAvailable = 0;
    bool                              s_ignoreLAlt = false;
    std::map<uint8_t, std::string>    s_scanCodeToKeyNameMap;

    void fatalHr(const char *format, HRESULT hr) { Fatal(format, static_cast<int>(hr & 0xffff)); }

    // ------------------------------------------------------------------------------------------------------------------
    // Device: +4 eventCount +8 nextEventIndex +0xc maxBufferedEventCount +0x10 eventData +0x14 IDirectInputDevice8A *  (size 0x18)
    class Device
    {
    public:
        virtual ~Device();
        virtual void update();
        virtual void submitEvent() = 0;            // pure virtual
        virtual void unacquire();
        int getRemainingEventCount() const { return m_nextEventIndex - m_eventCount; }   // negative while events remain
        uint32_t getNextEventSequenceNumber() const { return m_eventData[m_nextEventIndex].dwSequence; }
    protected:
        Device(const GUID &deviceGuid, int maxBufferedEventCount);
        int                    m_eventCount;
        int                    m_nextEventIndex;
        int                    m_maxBufferedEventCount;
        DIDEVICEOBJECTDATA *   m_eventData;
        IDirectInputDevice8A * m_directInputDevice;
    private:
        Device(const Device &);
        Device &operator=(const Device &);
    };

    Device::Device(const GUID &deviceGuid, int maxBufferedEventCount)
    : m_eventCount(0), m_nextEventIndex(0), m_maxBufferedEventCount(maxBufferedEventCount), m_eventData(nullptr), m_directInputDevice(nullptr)
    {
        m_eventData = static_cast<DIDEVICEOBJECTDATA *>(::operator new(static_cast<size_t>(maxBufferedEventCount) * sizeof(DIDEVICEOBJECTDATA)));
        HRESULT hr = s_directInput->CreateDevice(deviceGuid, &m_directInputDevice, nullptr);
        if (FAILED(hr))
            fatalHr("failed to create DirectInput device (%d)", hr);
        DIPROPDWORD dipdw;
        dipdw.diph.dwSize = sizeof(DIPROPDWORD);
        dipdw.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        dipdw.diph.dwObj = 0;
        dipdw.diph.dwHow = DIPH_DEVICE;
        dipdw.dwData = static_cast<DWORD>(maxBufferedEventCount);
        m_directInputDevice->SetProperty(DIPROP_BUFFERSIZE, &dipdw.diph);   // result ignored in the retail build
    }

    // Unacquire + Release, then free the event buffer
    Device::~Device()
    {
        if (m_directInputDevice)
        {
            m_directInputDevice->Unacquire();
            m_directInputDevice->Release();
            m_directInputDevice = nullptr;
        }
        ::operator delete(m_eventData);
        m_eventData = nullptr;
    }

    void Device::update()
    {
        DWORD count = static_cast<DWORD>(m_maxBufferedEventCount);
        HRESULT hr = m_directInputDevice->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), m_eventData, &count, 0);
        if (FAILED(hr))
        {
            if (hr == static_cast<HRESULT>(0x8007001e) || hr == static_cast<HRESULT>(0x8007000c))   // DIERR_INPUTLOST, DIERR_NOTACQUIRED
            {
                if (!FAILED(m_directInputDevice->Acquire()))
                {
                    s_sendInputReset = true;
                    count = static_cast<DWORD>(m_maxBufferedEventCount);
                    m_directInputDevice->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), m_eventData, &count, 0);   // data is dropped, as in the original
                }
                m_eventCount = 0;
                m_nextEventIndex = 0;
                return;
            }
            fatalHr("failed to get device data (%d)", hr);
        }
        m_eventCount = static_cast<int>(count);
        m_nextEventIndex = 0;
    }

    // IDirectInputDevice8::Unacquire
    void Device::unacquire()
    {
        m_directInputDevice->Unacquire();
    }

    // ------------------------------------------------------------------------------------------------------------------
    // KeyboardDevice: +0x18 menuKey +0x1c mayHaveMenuTap +0x1d mayHaveAltEnter +0x1e shouldDiscardNext (unused)
    // +0x1f windowsKeyEnabledWhenFullscreen +0x20 windowsKeyEnabledWhenWindowed +0x24 screenShot +0x28 toggleWindowed +0x2c requestDebugMenu
    // +0x30 uint8 translationTable[256]
    class KeyboardDevice : public Device
    {
    public:
        KeyboardDevice(const GUID &guid, int maxBufferedEventCount, DWORD menuKey);
        virtual ~KeyboardDevice() {}
        virtual void update();
        virtual void submitEvent();
        void loadTranslationTable();
        bool getFullscreenWindowsKeyEnabled() const { return m_windowsKeyEnabledWhenFullscreen; }
        void setFullscreenWindowsKeyEnabled(bool enabled);
        bool getWindowedWindowsKeyEnabled() const { return m_windowsKeyEnabledWhenWindowed; }
        void setWindowedWindowsKeyEnabled(bool enabled);
        void setScreenShotFunction(DirectInput::ScreenShotFunction f) { m_screenShotFunction = f; }
        void setToggleWindowedModeFunction(DirectInput::ToggleWindowedModeFunction f) { m_toggleWindowedModeFunction = f; }
        void setRequestDebugMenuFunction(DirectInput::RequestDebugMenuFunction f) { m_requestDebugMenuFunction = f; }
    private:
        void setCooperativeLevel();
        DWORD m_menuKey;
        bool  m_mayHaveMenuTap;
        bool  m_mayHaveAltEnter;
        bool  m_shouldDiscardNextKeyboardInput;
        bool  m_windowsKeyEnabledWhenFullscreen;
        bool  m_windowsKeyEnabledWhenWindowed;
        DirectInput::ScreenShotFunction         m_screenShotFunction;
        DirectInput::ToggleWindowedModeFunction m_toggleWindowedModeFunction;
        DirectInput::RequestDebugMenuFunction   m_requestDebugMenuFunction;
        uint8_t m_translationTable[256];
    };

    KeyboardDevice::KeyboardDevice(const GUID &guid, int maxBufferedEventCount, DWORD menuKey)
    : Device(guid, maxBufferedEventCount), m_menuKey(menuKey), m_mayHaveMenuTap(false), m_mayHaveAltEnter(false), m_shouldDiscardNextKeyboardInput(false),
      m_windowsKeyEnabledWhenFullscreen(false), m_windowsKeyEnabledWhenWindowed(false), m_screenShotFunction(nullptr),
      m_toggleWindowedModeFunction(nullptr), m_requestDebugMenuFunction(nullptr)
    {
        std::memset(m_translationTable, 0, sizeof(m_translationTable));
        HRESULT hr = m_directInputDevice->SetDataFormat(&c_dfDIKeyboard);
        if (FAILED(hr))
            fatalHr("failed to set data format for keyboard (%d)", hr);
        m_windowsKeyEnabledWhenFullscreen = ConfigClientDirectInput::getWindowsKeyEnabledWhenFullscreen();
        m_windowsKeyEnabledWhenWindowed = ConfigClientDirectInput::getWindowsKeyEnabledWhenWindowed();
        setCooperativeLevel();
        m_directInputDevice->Acquire();
        loadTranslationTable();
    }

    // DISCL_FOREGROUND | DISCL_NONEXCLUSIVE, plus DISCL_NOWINKEY when the Windows key is disabled for the current display mode
    void KeyboardDevice::setCooperativeLevel()
    {
        const bool windowKeyEnabled = s_isWindowedFunction() ? m_windowsKeyEnabledWhenWindowed : m_windowsKeyEnabledWhenFullscreen;
        const DWORD flags = DISCL_FOREGROUND | DISCL_NONEXCLUSIVE | (windowKeyEnabled ? 0 : DISCL_NOWINKEY);
        HRESULT hr = m_directInputDevice->SetCooperativeLevel(s_window, flags);
        if (FAILED(hr))
            fatalHr("failed to set cooperative level (%d)", hr);
    }

    void KeyboardDevice::setFullscreenWindowsKeyEnabled(bool enabled)
    {
        unacquire();
        m_windowsKeyEnabledWhenFullscreen = enabled;
        setCooperativeLevel();
        m_directInputDevice->Acquire();
    }

    void KeyboardDevice::setWindowedWindowsKeyEnabled(bool enabled)
    {
        unacquire();
        m_windowsKeyEnabledWhenWindowed = enabled;
        setCooperativeLevel();
        m_directInputDevice->Acquire();
    }

    // identity translation, then the rows of datatables/scancode_map/scancode_map.iff whose LayoutId matches the active keyboard layout
    void KeyboardDevice::loadTranslationTable()
    {
        char layoutName[KL_NAMELENGTH];
        if (!s_platform->getKeyboardLayoutName(layoutName))
            return;
        for (int i = 0; i < 256; ++i)
            m_translationTable[i] = static_cast<uint8_t>(i);

        std::vector<uint8_t> bytes;
        if (!s_fileReader || !s_fileReader("datatables/scancode_map/scancode_map.iff", bytes))
        {
            Fatal("unable to open datatables/scancode_map/scancode_map.iff");
            return;
        }
        Iff iff(bytes);
        DataTable dataTable;
        dataTable.load(iff);
        s_scanCodeToKeyNameMap.clear();
        for (int row = 0; row < dataTable.getNumRows(); ++row)
        {
            const std::string layoutId(dataTable.getStringValue("LayoutId", row));
            if (_stricmp(layoutName, layoutId.c_str()) == 0)
            {
                const int fromScanCode = dataTable.getIntValue("FromScanCode", row);
                const int toScanCode = dataTable.getIntValue("ToScanCode", row);
                const std::string fromKeyName = dataTable.getStringValue("FromKeyName", row);
                m_translationTable[fromScanCode] = static_cast<uint8_t>(toScanCode);
                s_scanCodeToKeyNameMap.insert(std::make_pair(static_cast<uint8_t>(toScanCode), fromKeyName));
            }
        }
    }

    // DebugKey::newFrame (an empty stub in the retail build), then Device::update
    void KeyboardDevice::update()
    {
        Device::update();
    }

    void KeyboardDevice::submitEvent()
    {
        const DIDEVICEOBJECTDATA &od = m_eventData[m_nextEventIndex];
        DWORD key = od.dwOfs;
        if (key < 256)
            key = m_translationTable[key];
        const bool pressed = ((od.dwData >> 7) & 1) != 0;
        ++m_nextEventIndex;

        // debug menu: tapping (press + release without another key in between) the menu key
        if (key == m_menuKey)
        {
            if (pressed)
                m_mayHaveMenuTap = true;
            else
            {
                if (m_mayHaveMenuTap && m_requestDebugMenuFunction)
                    m_requestDebugMenuFunction();
                m_mayHaveMenuTap = false;
            }
        }
        else
            m_mayHaveMenuTap = false;

        // Alt+Enter toggles windowed mode
        if (m_toggleWindowedModeFunction && pressed)
        {
            if (key == DIK_LMENU || key == DIK_RMENU)
                m_mayHaveAltEnter = true;
            else
            {
                if (m_mayHaveAltEnter && key == DIK_RETURN)
                    m_toggleWindowedModeFunction();
                m_mayHaveAltEnter = false;
            }
        }
        else
            m_mayHaveAltEnter = false;

        // Print Screen
        if (m_screenShotFunction)
        {
            if (pressed && key == DIK_SYSRQ)
                m_screenShotFunction();
        }

        if (pressed)
            IoWinManager::queueKeyDown(0, static_cast<int>(key));
        else
            IoWinManager::queueKeyUp(0, static_cast<int>(key));
    }

    // ------------------------------------------------------------------------------------------------------------------
    // MouseDevice: +0x18 leftHanded +0x1c/+0x20/+0x24 1/mickeysPerUnit x,y,z +0x28/+0x2c/+0x30 remainders
    class MouseDevice : public Device
    {
    public:
        MouseDevice(const GUID &guid, int maxBufferedEventCount);
        virtual ~MouseDevice() {}
        virtual void submitEvent();
        void setMouseScale(float xMickeysPerUnit, bool xFlip, float yMickeysPerUnit, bool yFlip, float zMickeysPerUnit, bool zFlip);
    private:
        bool  m_leftHanded;
        float m_ooxMickeysPerUnit;
        float m_ooyMickeysPerUnit;
        float m_oozMickeysPerUnit;
        float m_xRemainder;
        float m_yRemainder;
        float m_zRemainder;
    };

    MouseDevice::MouseDevice(const GUID &guid, int maxBufferedEventCount)
    : Device(guid, maxBufferedEventCount), m_leftHanded(s_platform->getSystemMetrics(SM_SWAPBUTTON) == 1), m_ooxMickeysPerUnit(1.0f),
      m_ooyMickeysPerUnit(1.0f), m_oozMickeysPerUnit(1.0f), m_xRemainder(0.0f), m_yRemainder(0.0f), m_zRemainder(0.0f)
    {
        HRESULT hr = m_directInputDevice->SetDataFormat(&c_dfDIMouse);
        if (FAILED(hr))
            fatalHr("failed to set data format for mouse (%d)", hr);
        hr = m_directInputDevice->SetCooperativeLevel(s_window, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
        if (FAILED(hr))
            fatalHr("failed to set cooperative level (%d)", hr);
        m_directInputDevice->Acquire();
    }

    void MouseDevice::submitEvent()
    {
        const DIDEVICEOBJECTDATA &od = m_eventData[m_nextEventIndex];
        ++m_nextEventIndex;
        float *remainder = nullptr;
        float scale = 0.0f;
        int axis = 0;
        switch (od.dwOfs)
        {
        case 0: remainder = &m_xRemainder; scale = m_ooxMickeysPerUnit; axis = 0; break;   // DIMOFS_X
        case 4: remainder = &m_yRemainder; scale = m_ooyMickeysPerUnit; axis = 1; break;   // DIMOFS_Y
        case 8: remainder = &m_zRemainder; scale = m_oozMickeysPerUnit; axis = 2; break;   // DIMOFS_Z
        case 0xc: case 0xd: case 0xe: case 0xf:                                              // DIMOFS_BUTTON0..3
        {
            int button = static_cast<int>(od.dwOfs) - 0xc;
            if (m_leftHanded && button < 2)
                button = 1 - button;
            if (static_cast<char>(od.dwData & 0xff) < 0)   // bit 7
                IoWinManager::queueMouseButtonDown(0, button);
            else
                IoWinManager::queueMouseButtonUp(0, button);
            return;
        }
        default:
            Fatal("unknown mouse input, (dwOfs=%d, dwData=0x%08X)\n", static_cast<int>(od.dwOfs), static_cast<unsigned>(od.dwData));
            return;
        }
        // fild dwData ; fmul oo ; fadd remainder (all in double), ftol, remainder = raw - truncated
        const double raw = static_cast<double>(static_cast<LONG>(od.dwData)) * static_cast<double>(scale) + static_cast<double>(*remainder);
        const int truncated = ftol(raw);
        const double newValue = static_cast<double>(truncated);
        *remainder = static_cast<float>(raw - newValue);
        if (newValue != 0.0)
        {
            const float v = static_cast<float>(truncated);
            if (axis == 0) IoWinManager::queueMouseTranslateX(0, v);
            else if (axis == 1) IoWinManager::queueMouseTranslateY(0, v);
            else IoWinManager::queueMouseTranslateZ(0, v);
        }
    }

    void MouseDevice::setMouseScale(float xMickeysPerUnit, bool xFlip, float yMickeysPerUnit, bool yFlip, float zMickeysPerUnit, bool zFlip)
    {
        if (xMickeysPerUnit == 0.0f)
            Fatal("invalid, xMickeysPerUnit arg set to zero");
        if (yMickeysPerUnit == 0.0f)
            Fatal("invalid, yMickeysPerUnit arg set to zero");
        if (zMickeysPerUnit == 0.0f)
            Fatal("invalid, zMickeysPerUnit arg set to zero");
        m_ooxMickeysPerUnit = static_cast<float>(1.0 / static_cast<double>(xMickeysPerUnit));
        m_ooyMickeysPerUnit = static_cast<float>(1.0 / static_cast<double>(yMickeysPerUnit));
        m_oozMickeysPerUnit = static_cast<float>(1.0 / static_cast<double>(zMickeysPerUnit));
        if (xFlip)
            m_ooxMickeysPerUnit = static_cast<float>((1.0 / static_cast<double>(xMickeysPerUnit)) * -1.0);
        if (yFlip)
            m_ooyMickeysPerUnit = static_cast<float>((1.0 / static_cast<double>(yMickeysPerUnit)) * -1.0);
        if (zFlip)
            m_oozMickeysPerUnit = static_cast<float>((1.0 / static_cast<double>(zMickeysPerUnit)) * -1.0);
    }

    // ------------------------------------------------------------------------------------------------------------------
    // JoystickDevice
    //   +0x18 joystickNumber +0x1c pollIsNeeded +0x1d axisExists[6] +0x24 axisData[6]
    //   +0x3c/+0x40 x device center / 1/half range  +0x44/+0x48 y  +0x4c/+0x50 z  +0x54/+0x58 x client center / half range  +0x5c/+0x60 y  +0x64/+0x68 z
    //   +0x6c/+0x70 rx device  +0x74/+0x78 ry  +0x7c/+0x80 rz  +0x84/+0x88 rx client  +0x8c/+0x90 ry  +0x94/+0x98 rz
    //   +0x9c slider[2] (exists, device center, device half range, client center, client half range; 0x14 bytes each)
    class JoystickDevice : public Device
    {
    public:
        JoystickDevice(const GUID &guid, int maxBufferedEventCount, int joystickNumber);
        virtual ~JoystickDevice() {}
        virtual void update();
        virtual void submitEvent();
        int getNumberOfAxis() const;
        void setJoystickTranslationRange(float xCenter, float xHalfRange, bool xFlip, float yCenter, float yHalfRange, bool yFlip, float zCenter, float zHalfRange, bool zFlip);
        void setJoystickTranslationDeadZone(float x, float y, float z);
        void setJoystickTranslationSaturation(float x, float y, float z);
        void setJoystickRotationRange(float xCenter, float xHalfRange, bool xFlip, float yCenter, float yHalfRange, bool yFlip, float zCenter, float zHalfRange, bool zFlip);
        void setJoystickRotationDeadZone(float x, float y, float z);
        void setJoystickRotationSaturation(float x, float y, float z);
        void setJoystickSliderRange(int sliderIndex, float centerVal, float halfRange, bool flip);
        void setJoystickSliderDeadZone(int sliderIndex, float percent);
        void setJoystickSliderSaturation(int sliderIndex, float percent);
        bool sliderExists(int sliderIndex) const;
        void loadForceFeedbackEffectIntoTemplate(const std::string &file, ForceFeedbackEffectTemplate *effectTemplate);
        bool createEffect(REFGUID guidEffect, LPCDIEFFECT effect, LPDIRECTINPUTEFFECT *out, LPUNKNOWN outer);
        int getJoystickNumber() const { return m_joystickNumber; }
    private:
        void getRangeData();
        void setProperty(REFGUID property, DWORD obj, float percent, const char *failMessage);

        int   m_joystickNumber;
        bool  m_pollIsNeeded;
        bool  m_axisExists[cms_numberOfJoystickAxis];
        DWORD m_axisData[cms_numberOfJoystickAxis];
        float m_xDeviceCenter, m_ooxDeviceHalfRange, m_yDeviceCenter, m_ooyDeviceHalfRange, m_zDeviceCenter, m_oozDeviceHalfRange;
        float m_xClientCenter, m_xClientHalfRange, m_yClientCenter, m_yClientHalfRange, m_zClientCenter, m_zClientHalfRange;
        float m_rxDeviceCenter, m_oorxDeviceHalfRange, m_ryDeviceCenter, m_ooryDeviceHalfRange, m_rzDeviceCenter, m_oorzDeviceHalfRange;
        float m_rxClientCenter, m_rxClientHalfRange, m_ryClientCenter, m_ryClientHalfRange, m_rzClientCenter, m_rzClientHalfRange;
        struct Slider
        {
            bool  exists;
            float deviceCenter;
            float deviceHalfRange;
            float clientCenter;
            float clientHalfRange;
        };
        Slider m_slider[cms_numberOfJoystickSliders];
    };

    JoystickDevice::JoystickDevice(const GUID &guid, int maxBufferedEventCount, int joystickNumber)
    : Device(guid, maxBufferedEventCount), m_joystickNumber(joystickNumber), m_pollIsNeeded(true)
    {
        float oneOver5000;                           // bit pattern 0x3951b717
        const uint32_t oneOver5000Bits = 0x3951b717u;
        std::memcpy(&oneOver5000, &oneOver5000Bits, sizeof(oneOver5000));
        m_ooxDeviceHalfRange = m_ooyDeviceHalfRange = m_oozDeviceHalfRange = oneOver5000;
        m_oorxDeviceHalfRange = m_ooryDeviceHalfRange = m_oorzDeviceHalfRange = oneOver5000;
        m_xClientHalfRange = m_yClientHalfRange = m_zClientHalfRange = 1.0f;
        m_rxClientHalfRange = m_ryClientHalfRange = m_rzClientHalfRange = 1.0f;
        m_xDeviceCenter = m_yDeviceCenter = m_zDeviceCenter = 0.0f;
        m_xClientCenter = m_yClientCenter = m_zClientCenter = 0.0f;
        m_rxDeviceCenter = m_ryDeviceCenter = m_rzDeviceCenter = 0.0f;
        m_rxClientCenter = m_ryClientCenter = m_rzClientCenter = 0.0f;
        for (int i = 0; i < cms_numberOfJoystickAxis; ++i)
        {
            m_axisExists[i] = false;
            m_axisData[i] = 0;
        }
        for (int j = 0; j < cms_numberOfJoystickSliders; ++j)
        {
            m_slider[j].exists = false;
            m_slider[j].deviceCenter = 0.0f;
            m_slider[j].deviceHalfRange = 0.0f;
            m_slider[j].clientCenter = 0.5f;
            m_slider[j].clientHalfRange = 0.5f;
        }
        HRESULT hr = m_directInputDevice->SetDataFormat(&c_dfDIJoystick);
        if (FAILED(hr))
            fatalHr("failed to set data format for mouse (%d)", hr);   // (sic: the retail string says "mouse")
        DIDEVCAPS caps;
        std::memset(&caps, 0, sizeof(caps));
        caps.dwSize = sizeof(DIDEVCAPS);
        hr = m_directInputDevice->GetCapabilities(&caps);
        if (FAILED(hr))
            fatalHr("failed to get joystick device caps (%d)", hr);
        m_pollIsNeeded = (caps.dwFlags & DIDC_POLLEDDATAFORMAT) != 0;
        getRangeData();
        hr = m_directInputDevice->SetCooperativeLevel(s_window, DISCL_FOREGROUND | DISCL_EXCLUSIVE);
        if (FAILED(hr))
            fatalHr("failed to set cooperative level (%d)", hr);
        m_directInputDevice->Acquire();
    }

    // DIPROP_RANGE of x, y, z, rx, ry, rz, slider0, slider1. The 1/half range is `fild (lMax - lMin + 1); fdivr 2.0f; fstp`
    // the integer is NOT rounded to float before the division (matters for ranges wider than 2^24).
    // the z axis seeds axisData[2] from the Y device center, the ry range is stored into the RX device center and its axisData[4] is the
    // (still zero) RY device center.
    void JoystickDevice::getRangeData()
    {
        DIPROPRANGE pr;
        std::memset(&pr, 0, sizeof(pr));
        pr.diph.dwSize = sizeof(DIPROPRANGE);
        pr.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        pr.diph.dwHow = DIPH_BYOFFSET;
        pr.diph.dwObj = 0;

        struct Axis { DWORD offset; const char *failGet; const char *failZero; };
        // x
        HRESULT hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))   // DIERR_OBJECTNOTFOUND
        {
            if (FAILED(hr)) fatalHr("failed to get joystick range for x (%d)", hr);
            m_xDeviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for x");
            m_ooxDeviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
            m_axisExists[0] = true;
            m_axisData[0] = static_cast<DWORD>(ftol(m_xDeviceCenter));
        }
        pr.diph.dwObj = 4;
        hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))
        {
            if (FAILED(hr)) fatalHr("failed to get joystick range for y (%d)", hr);
            m_yDeviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for y");
            m_ooyDeviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
            m_axisExists[1] = true;
            m_axisData[1] = static_cast<DWORD>(ftol(m_yDeviceCenter));
        }
        pr.diph.dwObj = 8;
        hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))
        {
            if (FAILED(hr)) fatalHr("failed to get joystick range for z (%d)", hr);
            m_zDeviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for z");
            m_oozDeviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
            m_axisExists[2] = true;
            m_axisData[2] = static_cast<DWORD>(ftol(m_yDeviceCenter));   // (sic) Y center
        }
        pr.diph.dwObj = 0xc;
        hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))
        {
            if (FAILED(hr)) fatalHr("failed to get joystick range for rx (%d)", hr);
            m_rxDeviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for rx");
            m_oorxDeviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
            m_axisExists[3] = true;
            m_axisData[3] = static_cast<DWORD>(ftol(m_rxDeviceCenter));
        }
        pr.diph.dwObj = 0x10;
        hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))
        {
            if (FAILED(hr)) fatalHr("failed to get joystick range for ry (%d)", hr);
            m_rxDeviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);   // (sic) stored into the RX center
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for ry");
            m_ooryDeviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
            m_axisExists[4] = true;
            m_axisData[4] = static_cast<DWORD>(ftol(m_ryDeviceCenter));          // (sic) the RY center was never assigned
        }
        pr.diph.dwObj = 0x14;
        hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))
        {
            if (FAILED(hr)) fatalHr("failed to get joystick range for rz (%d)", hr);
            m_rzDeviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for rz");
            m_oorzDeviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
            m_axisExists[5] = true;
            m_axisData[5] = static_cast<DWORD>(ftol(m_rzDeviceCenter));
        }
        pr.diph.dwObj = 0x18;   // DIJOFS_SLIDER(0)
        hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))
        {
            if (FAILED(hr)) fatalHr("failed to get joystick slider0 (%d)", hr);
            m_slider[0].deviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for slider0");
            m_slider[0].deviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
            m_slider[0].exists = true;
        }
        pr.diph.dwObj = 0x1c;   // DIJOFS_SLIDER(1)
        hr = m_directInputDevice->GetProperty(DIPROP_RANGE, &pr.diph);
        if (hr != static_cast<HRESULT>(0x80070002))
        {
            if (FAILED(hr)) fatalHr("failed to get joystick slider1 (%d)", hr);
            m_slider[1].deviceCenter = static_cast<float>((pr.lMax + pr.lMin) / 2 + 1);
            if (pr.lMax == pr.lMin) Fatal("zero joystick range for slider0");
            m_slider[1].exists = true;
            m_slider[1].deviceHalfRange = static_cast<float>(2.0 / static_cast<double>(pr.lMax - pr.lMin + 1));
        }
    }

    void JoystickDevice::update()
    {
        if (m_pollIsNeeded)
        {
            HRESULT hr = m_directInputDevice->Poll();
            if (FAILED(hr))
            {
                if (hr != static_cast<HRESULT>(0x8007001e) && hr != static_cast<HRESULT>(0x8007000c))
                    return;
                if (FAILED(m_directInputDevice->Acquire()))
                    return;
                if (FAILED(m_directInputDevice->Poll()))
                    return;
                s_sendInputReset = true;
            }
        }
        Device::update();

        bool axisDataPresent[cms_numberOfJoystickAxis];
        std::memset(axisDataPresent, 0, sizeof(axisDataPresent));
        for (int i = 0; i < m_eventCount; ++i)
        {
            switch (m_eventData[i].dwOfs)
            {
            case 0:    axisDataPresent[0] = true; m_axisData[0] = m_eventData[i].dwData; break;
            case 4:    axisDataPresent[1] = true; m_axisData[1] = m_eventData[i].dwData; break;
            case 8:    axisDataPresent[2] = true; m_axisData[2] = m_eventData[i].dwData; break;
            case 0xc:  axisDataPresent[3] = true; m_axisData[3] = m_eventData[i].dwData; break;
            case 0x10: axisDataPresent[4] = true; m_axisData[4] = m_eventData[i].dwData; break;
            case 0x14: axisDataPresent[5] = true; m_axisData[5] = m_eventData[i].dwData; break;
            default: break;
            }
        }
        // axes that exist but reported nothing are re-sent with their last value, in front of the buffered events
        int inserts = 0;
        for (int j = 0; j < cms_numberOfJoystickAxis; ++j)
            if (m_axisExists[j] && !axisDataPresent[j])
                ++inserts;
        if (inserts && m_eventCount + inserts <= m_maxBufferedEventCount)
        {
            std::memmove(m_eventData + inserts, m_eventData, static_cast<size_t>(m_eventCount) * sizeof(DIDEVICEOBJECTDATA));
            m_eventCount += inserts;
            int slot = 0;
            for (int k = 0; k < cms_numberOfJoystickAxis; ++k)
            {
                if (m_axisExists[k] && !axisDataPresent[k])
                {
                    m_eventData[slot].dwData = m_axisData[k];
                    m_eventData[slot].dwOfs = cms_axisLookup[k];
                    m_eventData[slot].dwSequence = 0;
                    m_eventData[slot].dwTimeStamp = 0;
                    ++slot;
                }
            }
        }
    }

    int JoystickDevice::getNumberOfAxis() const
    {
        int n = 0;
        for (int i = 0; i < cms_numberOfJoystickAxis; ++i)
            if (m_axisExists[i])
                ++n;
        return n;
    }

    // Each axis value is one x87 expression: ((float)(LONG)data - deviceCenter) * oo * clientHalfRange + clientCenter, stored as float.
    void JoystickDevice::submitEvent()
    {
        const DIDEVICEOBJECTDATA &od = m_eventData[m_nextEventIndex];
        ++m_nextEventIndex;
        const DWORD ofs = od.dwOfs;
        const double data = static_cast<double>(static_cast<LONG>(od.dwData));
        if (ofs == 0)
            IoWinManager::queueJoystickTranslateX(m_joystickNumber, static_cast<float>((data - m_xDeviceCenter) * m_ooxDeviceHalfRange * m_xClientHalfRange + m_xClientCenter));
        else if (ofs == 4)
            IoWinManager::queueJoystickTranslateY(m_joystickNumber, static_cast<float>((data - m_yDeviceCenter) * m_ooyDeviceHalfRange * m_yClientHalfRange + m_yClientCenter));
        else if (ofs == 8)
            IoWinManager::queueJoystickTranslateZ(m_joystickNumber, static_cast<float>((data - m_zDeviceCenter) * m_oozDeviceHalfRange * m_zClientHalfRange + m_zClientCenter));
        else if (ofs == 0xc)
            IoWinManager::queueJoystickRotateX(m_joystickNumber, static_cast<float>((data - m_rxDeviceCenter) * m_oorxDeviceHalfRange * m_rxClientHalfRange + m_rxClientCenter));
        else if (ofs == 0x10)
            IoWinManager::queueJoystickRotateY(m_joystickNumber, static_cast<float>((data - m_ryDeviceCenter) * m_ooryDeviceHalfRange * m_ryClientHalfRange + m_ryClientCenter));
        else if (ofs == 0x14)
            IoWinManager::queueJoystickRotateZ(m_joystickNumber, static_cast<float>((data - m_rzDeviceCenter) * m_oorzDeviceHalfRange * m_rzClientHalfRange + m_rzClientCenter));
        else if (ofs >= 0x20 && ofs <= 0x2c)   // DIJOFS_POV(0)..DIJOFS_POV(3)
        {
            const int hat = (static_cast<int>(ofs - 0x20) + ((static_cast<int>(ofs - 0x20) >> 31) & 3)) >> 2;
            if ((od.dwData & 0xffff) == 0xffff)
                IoWinManager::queueJoystickPOVHatCentered(m_joystickNumber, hat);
            else
                IoWinManager::queueJoystickPOVHatOffset(m_joystickNumber, hat,
                    static_cast<float>(static_cast<double>(od.dwData) * static_cast<double>(cms_DirectInputAnglesToRadians)));   // fild qword (unsigned) ; fmul
        }
        else if (ofs >= 0x30 && ofs <= 0x4f)   // DIJOFS_BUTTON(0)..DIJOFS_BUTTON(31)
        {
            const int button = static_cast<int>(ofs) - 0x30;
            if (static_cast<char>(od.dwData & 0xff) < 0)
                IoWinManager::queueJoystickButtonDown(m_joystickNumber, button);
            else
                IoWinManager::queueJoystickButtonUp(m_joystickNumber, button);
        }
        else if (ofs == 0x18)
            IoWinManager::queueJoystickSlider(m_joystickNumber, 0, static_cast<float>((data - m_slider[0].deviceCenter) * m_slider[0].deviceHalfRange * m_slider[0].clientHalfRange + m_slider[0].clientCenter));
        else if (ofs == 0x1c)
            IoWinManager::queueJoystickSlider(m_joystickNumber, 1, static_cast<float>((data - m_slider[1].deviceCenter) * m_slider[1].deviceHalfRange * m_slider[1].clientHalfRange + m_slider[1].clientCenter));
    }

    void JoystickDevice::setJoystickTranslationRange(float xCenter, float xHalfRange, bool xFlip, float yCenter, float yHalfRange, bool yFlip, float zCenter, float zHalfRange, bool zFlip)
    {
        m_xClientCenter = xCenter;
        m_xClientHalfRange = xFlip ? -xHalfRange : xHalfRange;
        m_yClientCenter = yCenter;
        m_yClientHalfRange = yFlip ? -yHalfRange : yHalfRange;
        m_zClientCenter = zCenter;
        m_zClientHalfRange = zFlip ? -zHalfRange : zHalfRange;
    }

    void JoystickDevice::setJoystickRotationRange(float xCenter, float xHalfRange, bool xFlip, float yCenter, float yHalfRange, bool yFlip, float zCenter, float zHalfRange, bool zFlip)
    {
        m_rxClientCenter = xCenter;
        m_rxClientHalfRange = xFlip ? -xHalfRange : xHalfRange;
        m_ryClientCenter = yCenter;
        m_ryClientHalfRange = yFlip ? -yHalfRange : yHalfRange;
        m_rzClientCenter = zCenter;
        m_rzClientHalfRange = zFlip ? -zHalfRange : zHalfRange;
    }

    // DIPROPDWORD dead zone / saturation for one object: dwData = (DWORD)ftol(percent * 100.0f); DIERR_OBJECTNOTFOUND is tolerated
    void JoystickDevice::setProperty(REFGUID property, DWORD obj, float percent, const char *failMessage)
    {
        DIPROPDWORD prop;
        std::memset(&prop, 0, sizeof(prop));
        prop.diph.dwSize = sizeof(DIPROPDWORD);
        prop.diph.dwHeaderSize = sizeof(DIPROPHEADER);
        prop.diph.dwHow = DIPH_BYOFFSET;
        prop.diph.dwObj = obj;
        prop.dwData = static_cast<DWORD>(ftol(static_cast<double>(percent) * static_cast<double>(cms_deadZoneFactor)));
        const HRESULT hr = m_directInputDevice->SetProperty(property, &prop.diph);
        if (hr != static_cast<HRESULT>(0x80070002) && FAILED(hr))
            fatalHr(failMessage, hr);
    }

    void JoystickDevice::setJoystickTranslationDeadZone(float x, float y, float z)
    {
        setProperty(DIPROP_DEADZONE, 0, x, "failed to set joystick dead zone for x (%d)");
        setProperty(DIPROP_DEADZONE, 4, y, "failed to set joystick dead zone for y (%d)");
        setProperty(DIPROP_DEADZONE, 8, z, "failed to set joystick dead zone for z (%d)");
    }
    void JoystickDevice::setJoystickTranslationSaturation(float x, float y, float z)
    {
        setProperty(DIPROP_SATURATION, 0, x, "failed to set joystick saturation for x (%d)");
        setProperty(DIPROP_SATURATION, 4, y, "failed to set joystick saturation for y (%d)");
        setProperty(DIPROP_SATURATION, 8, z, "failed to set joystick saturation for z (%d)");
    }
    void JoystickDevice::setJoystickRotationDeadZone(float x, float y, float z)
    {
        setProperty(DIPROP_DEADZONE, 0xc, x, "failed to set joystick dead zone for rx (%d)");
        setProperty(DIPROP_DEADZONE, 0x10, y, "failed to set joystick dead zone for ry (%d)");
        setProperty(DIPROP_DEADZONE, 0x14, z, "failed to set joystick dead zone for rz (%d)");
    }
    void JoystickDevice::setJoystickRotationSaturation(float x, float y, float z)
    {
        setProperty(DIPROP_SATURATION, 0xc, x, "failed to set joystick saturation for rx (%d)");
        setProperty(DIPROP_SATURATION, 0x10, y, "failed to set joystick saturation for ry (%d)");
        setProperty(DIPROP_SATURATION, 0x14, z, "failed to set joystick saturation for rz (%d)");
    }

    void JoystickDevice::setJoystickSliderRange(int sliderIndex, float centerVal, float halfRange, bool flip)
    {
        Slider &s = m_slider[sliderIndex];
        s.clientCenter = centerVal;
        s.clientHalfRange = flip ? -halfRange : halfRange;
    }
    void JoystickDevice::setJoystickSliderDeadZone(int sliderIndex, float percent)
    {
        setProperty(DIPROP_DEADZONE, static_cast<DWORD>(sliderIndex * 4 + 0x18), percent, "failed to set joystick dead zone for slider (%d)");
    }
    void JoystickDevice::setJoystickSliderSaturation(int sliderIndex, float percent)
    {
        setProperty(DIPROP_SATURATION, static_cast<DWORD>(sliderIndex * 4 + 0x18), percent, "failed to set joystick saturation for slider (%d)");
    }
    bool JoystickDevice::sliderExists(int sliderIndex) const
    {
        if (sliderIndex < 0 || sliderIndex >= cms_numberOfJoystickSliders)
            return false;
        return m_slider[sliderIndex].exists;
    }

    // sets the template; IDirectInputDevice8::EnumEffectsInFile(file, callback, &joystickNumber, DIFEF_MODIFYIFNEEDED = 0x10)
    BOOL CALLBACK enumEffectsInFileIntoTemplateProc(LPCDIFILEEFFECT effect, LPVOID ref);
    void JoystickDevice::loadForceFeedbackEffectIntoTemplate(const std::string &file, ForceFeedbackEffectTemplate *effectTemplate)
    {
        s_loadingTemplate = effectTemplate;
        m_directInputDevice->EnumEffectsInFile(file.c_str(), &enumEffectsInFileIntoTemplateProc, &m_joystickNumber, DIFEF_MODIFYIFNEEDED);
        s_loadingTemplate = nullptr;
    }

    bool JoystickDevice::createEffect(REFGUID guidEffect, LPCDIEFFECT effect, LPDIRECTINPUTEFFECT *out, LPUNKNOWN outer)
    {
        return !FAILED(m_directInputDevice->CreateEffect(guidEffect, effect, out, outer));
    }

    // ------------------------------------------------------------------------------------------------------------------
    // InternalForceFeedbackEffect: +4 IDirectInputEffect *
    class InternalForceFeedbackEffect : public DirectInput::ForceFeedbackEffect
    {
    public:
        explicit InternalForceFeedbackEffect(IDirectInputEffect *effect) : m_effect(effect) {}
        virtual ~InternalForceFeedbackEffect()
        {
            if (m_effect)
            {
                m_effect->Release();
                m_effect = nullptr;
            }
        }
        virtual bool play(int iterations) const                                                 // IDirectInputEffect::Start(iterations, 0)
        {
            if (!m_effect)
                return false;
            return !FAILED(m_effect->Start(static_cast<DWORD>(iterations), 0));
        }
        virtual bool stop() const                                                               // IDirectInputEffect::Stop
        {
            if (!m_effect)
                return false;
            return !FAILED(m_effect->Stop());
        }
        virtual bool isPlaying() const                                                          // GetEffectStatus == DIEGES_PLAYING
        {
            if (!m_effect)
                return false;
            DWORD flags = 0;
            m_effect->GetEffectStatus(&flags);
            return flags == DIEGES_PLAYING;
        }
    private:
        IDirectInputEffect *m_effect;
    };

    BOOL CALLBACK enumEffectsInFileIntoTemplateProc(LPCDIFILEEFFECT effect, LPVOID ref)
    {
        if (s_loadingTemplate)
        {
            const int *joystickIndex = static_cast<const int *>(ref);
            if (DirectInput::isJoystickAvailable(*joystickIndex))
            {
                LPDIRECTINPUTEFFECT newEffect = nullptr;
                if (s_joystickDevice[*joystickIndex]->createEffect(effect->GuidEffect, effect->lpDiEffect, &newEffect, nullptr) && newEffect)
                    s_loadingTemplate->addEffect(new InternalForceFeedbackEffect(newEffect));
            }
        }
        return DIENUM_CONTINUE;
    }

    // ------------------------------------------------------------------------------------------------------------------
    void addDevice(Device *device) { s_devices.push_back(device); }

    void installKeyboardDevice(DWORD menuKey)
    {
        s_keyboardDevice = new KeyboardDevice(GUID_SysKeyboard, cms_maxBufferedEventCount, menuKey);
        addDevice(s_keyboardDevice);
    }

    void installMouseDevice()
    {
        if (ConfigClientDirectInput::getUseMouse())
        {
            s_mouseDevice = new MouseDevice(GUID_SysMouse, cms_maxBufferedEventCount);
            addDevice(s_mouseDevice);
        }
    }

    // no GUID de-duplication in this build; devices with fewer than two axes are discarded
    BOOL CALLBACK enumJoystickDevice(LPCDIDEVICEINSTANCEA instance, LPVOID)
    {
        if (s_numberOfJoysticksAvailable < cms_numberOfJoysticks)
        {
            JoystickDevice *joystick = new JoystickDevice(instance->guidInstance, cms_maxBufferedEventCount, s_numberOfJoysticksAvailable);
            if (joystick->getNumberOfAxis() < 2)
                delete joystick;
            else
            {
                s_joystickDevice[s_numberOfJoysticksAvailable] = joystick;
                addDevice(joystick);
                ++s_numberOfJoysticksAvailable;
            }
        }
        return DIENUM_CONTINUE;
    }

    void installJoystickDevices()
    {
        if (ConfigClientDirectInput::getUseJoysticks())
        {
            HRESULT hr = s_directInput->EnumDevices(DI8DEVCLASS_GAMECTRL, &enumJoystickDevice, nullptr, DIEDFL_ATTACHEDONLY);
            if (FAILED(hr))
                fatalHr("failed to enumerate gamectrl devices (%d)", hr);
        }
    }

    SWG_ORIGINAL_LAYOUT(sizeof(DIDEVICEOBJECTDATA) == 0x14, "DIDEVICEOBJECTDATA is the 0x14 byte record the original indexes with *0x14");
}

// ---------------------------------------------------------------------------------------------------------------------
SWG_ORIGINAL_LAYOUT(sizeof(Device) == 0x18, "Device is 0x18 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(KeyboardDevice) == 0x130, "KeyboardDevice is 0x130 bytes (operator new(0x130))");
SWG_ORIGINAL_LAYOUT(sizeof(MouseDevice) == 0x34, "MouseDevice is 0x34 bytes (operator new(0x34))");
SWG_ORIGINAL_LAYOUT(sizeof(JoystickDevice) == 0xc4, "JoystickDevice is 0xc4 bytes (operator new(0xc4))");

DirectInput::ForceFeedbackEffect::ForceFeedbackEffect() {}
DirectInput::ForceFeedbackEffect::~ForceFeedbackEffect() {}

const DirectInput::Platform &DirectInput::getDefaultPlatform() { return s_defaultPlatform; }
void DirectInput::setPlatform(const Platform *platform) { s_platform = platform ? platform : &s_defaultPlatform; }
void DirectInput::setFileReader(const FileReader &reader) { s_fileReader = reader; }

void DirectInput::install(HINSTANCE instanceHandle, HWND window, DWORD menuKey, IsWindowedFunction isWindowedFunction)
{
    s_window = window;
    s_isWindowedFunction = isWindowedFunction;
    HRESULT hr = s_platform->directInput8Create(instanceHandle, 0x0800, IID_IDirectInput8A, reinterpret_cast<void **>(&s_directInput), nullptr);
    if (FAILED(hr))
        fatalHr("DirectInput8 device could not be created %d", hr);
    s_installed = true;
    ExitChain::add(&DirectInput::remove, "DirectInput::remove", 0, true);
    installKeyboardDevice(menuKey);
    installMouseDevice();
    installJoystickDevices();
    if (isMouseAvailable())
        setMouseScale(1.0f, false, 1.0f, false, 1.0f, false);
    for (int i = 0; i < cms_numberOfJoysticks; ++i)
    {
        if (isJoystickAvailable(i))
        {
            setJoystickTranslationRange(i, 0.0f, 1.0f, false, 0.0f, 1.0f, false, 0.0f, 1.0f, false);
            setJoystickTranslationDeadZone(i, 10.0f, 10.0f, 10.0f);
            setJoystickTranslationSaturation(i, 90.0f, 90.0f, 90.0f);
            setJoystickRotationRange(i, 0.0f, 1.0f, false, 0.0f, 1.0f, false, 0.0f, 1.0f, false);
            setJoystickRotationDeadZone(i, 10.0f, 10.0f, 10.0f);
            setJoystickRotationSaturation(i, 90.0f, 90.0f, 90.0f);
            setJoystickSliderRange(i, 0, 0.5f, 0.5f, true);
        }
    }
}

// devices are destroyed from the back, then the IDirectInput8 is released. The keyboard / mouse / joystick pointers and
// the joystick count are NOT reset (the original leaves them dangling).
void DirectInput::remove()
{
    while (!s_devices.empty())
    {
        Device *dead = s_devices.back();
        s_devices.pop_back();
        delete dead;
    }
    if (s_directInput)
    {
        s_directInput->Release();
        s_directInput = nullptr;
    }
    s_installed = false;
}

bool DirectInput::isInstalled() { return s_installed; }
void DirectInput::suspendInput()
{
    unacquireAllDevices();
    s_suspended = true;
}
void DirectInput::resumeInput() { s_suspended = false; }

bool DirectInput::getFullscreenWindowsKeyEnabled() { return s_keyboardDevice ? s_keyboardDevice->getFullscreenWindowsKeyEnabled() : false; }
void DirectInput::setFullscreenWindowsKeyEnabled(bool enabled) { if (s_keyboardDevice) s_keyboardDevice->setFullscreenWindowsKeyEnabled(enabled); }
bool DirectInput::getWindowedWindowsKeyEnabled() { return s_keyboardDevice ? s_keyboardDevice->getWindowedWindowsKeyEnabled() : false; }
void DirectInput::setWindowedWindowsKeyEnabled(bool enabled) { if (s_keyboardDevice) s_keyboardDevice->setWindowedWindowsKeyEnabled(enabled); }
void DirectInput::setScreenShotFunction(ScreenShotFunction f) { if (s_keyboardDevice) s_keyboardDevice->setScreenShotFunction(f); }
void DirectInput::setToggleWindowedModeFunction(ToggleWindowedModeFunction f) { if (s_keyboardDevice) s_keyboardDevice->setToggleWindowedModeFunction(f); }
void DirectInput::setRequestDebugMenuFunction(RequestDebugMenuFunction f) { if (s_keyboardDevice) s_keyboardDevice->setRequestDebugMenuFunction(f); }

void DirectInput::unacquireAllDevices()
{
    if (s_installed)
    {
        for (std::vector<Device *>::iterator i = s_devices.begin(); i != s_devices.end(); ++i)
            (*i)->unacquire();
        s_sendInputReset = true;
    }
}

void DirectInput::inputLanguageChanged()
{
    if (s_keyboardDevice)
        s_keyboardDevice->loadTranslationTable();
}

bool DirectInput::getScanCodeKeyName(uint8_t scanCode, std::string &keyName)
{
    std::map<uint8_t, std::string>::const_iterator it = s_scanCodeToKeyNameMap.find(scanCode);
    if (it == s_scanCodeToKeyNameMap.end())
        return false;
    keyName = it->second;
    return true;
}

// only one template can load at a time; the effects come from the configured joystick (ClientDirectInput.useJoystick)
bool DirectInput::enumForceFeedbackEffectIntoTemplate(const std::string &file, ForceFeedbackEffectTemplate *effectTemplate)
{
    if (s_loadingTemplate)
        return false;
    const int joystick = ConfigClientDirectInput::getUseJoystick();
    if (isJoystickAvailable(joystick) && s_joystickDevice[joystick])
    {
        s_joystickDevice[joystick]->loadForceFeedbackEffectIntoTemplate(file, effectTemplate);
        return true;
    }
    return false;
}

bool DirectInput::destroyForceFeedbackEffect(ForceFeedbackEffect *effect)
{
    if (!effect)
        return false;
    delete effect;
    return true;
}

void DirectInput::update()
{
    if (s_suspended)
        return;
    for (std::vector<Device *>::iterator i = s_devices.begin(); i != s_devices.end(); ++i)
        (*i)->update();
    if (s_sendInputReset)
    {
        // DebugKey::lostFocus is an empty stub in the retail build
        IoWinManager::queueInputReset();
        s_sendInputReset = false;
    }
    // merge the device buffers chronologically: always take the event with the smallest DirectInput sequence number
    for (;;)
    {
        Device *dataDevice = nullptr;
        uint32_t dataSequenceNumber = 0;
        for (std::vector<Device *>::iterator i = s_devices.begin(); i != s_devices.end(); ++i)
        {
            Device *device = *i;
            if (device->getRemainingEventCount())
            {
                const uint32_t test = device->getNextEventSequenceNumber();
                if (!dataDevice || (dataSequenceNumber != test && -1 < static_cast<int>(dataSequenceNumber - test)))
                {
                    dataDevice = device;
                    dataSequenceNumber = test;
                }
            }
        }
        if (!dataDevice)
            break;
        dataDevice->submitEvent();
    }
    ForceFeedbackEffectTemplate::update();
}

int DirectInput::getMaximumNumberOfJoysticks() { return cms_numberOfJoysticks; }
int DirectInput::getMaximumNumberOfSlidersPerJoystick() { return cms_numberOfJoystickSliders; }
int DirectInput::getNumberOfJoysticksAvailable() { return s_numberOfJoysticksAvailable; }
bool DirectInput::isJoystickAvailable(int joystickIndex) { return s_joystickDevice[joystickIndex] != nullptr; }

void DirectInput::setJoystickTranslationRange(int j, float xc, float xh, bool xf, float yc, float yh, bool yf, float zc, float zh, bool zf)
{ s_joystickDevice[j]->setJoystickTranslationRange(xc, xh, xf, yc, yh, yf, zc, zh, zf); }
void DirectInput::setJoystickTranslationDeadZone(int j, float x, float y, float z) { s_joystickDevice[j]->setJoystickTranslationDeadZone(x, y, z); }
void DirectInput::setJoystickTranslationSaturation(int j, float x, float y, float z) { s_joystickDevice[j]->setJoystickTranslationSaturation(x, y, z); }
void DirectInput::setJoystickRotationRange(int j, float xc, float xh, bool xf, float yc, float yh, bool yf, float zc, float zh, bool zf)
{ s_joystickDevice[j]->setJoystickRotationRange(xc, xh, xf, yc, yh, yf, zc, zh, zf); }
void DirectInput::setJoystickRotationDeadZone(int j, float x, float y, float z) { s_joystickDevice[j]->setJoystickRotationDeadZone(x, y, z); }
void DirectInput::setJoystickRotationSaturation(int j, float x, float y, float z) { s_joystickDevice[j]->setJoystickRotationSaturation(x, y, z); }

// ignored unless the slider exists
void DirectInput::setJoystickSliderRange(int j, int sliderIndex, float centerVal, float halfRange, bool flip)
{
    if (s_joystickDevice[j]->sliderExists(sliderIndex))
        s_joystickDevice[j]->setJoystickSliderRange(sliderIndex, centerVal, halfRange, flip);
}
void DirectInput::setJoystickSliderDeadZone(int j, int sliderIndex, float percent) { s_joystickDevice[j]->setJoystickSliderDeadZone(sliderIndex, percent); }
void DirectInput::setJoystickSliderSaturation(int j, int sliderIndex, float percent) { s_joystickDevice[j]->setJoystickSliderSaturation(sliderIndex, percent); }

bool DirectInput::isMouseAvailable() { return s_mouseDevice != nullptr; }
void DirectInput::setMouseScale(float xm, bool xf, float ym, bool yf, float zm, bool zf) { s_mouseDevice->setMouseScale(xm, xf, ym, yf, zm, zf); }
void DirectInput::setIgnoreLAlt(bool ignoreLAlt) { s_ignoreLAlt = ignoreLAlt; }

void DirectInput::resetForTesting()
{
    s_installed = false;
    s_suspended = false;
    s_window = nullptr;
    s_directInput = nullptr;
    s_devices.clear();
    s_keyboardDevice = nullptr;
    s_mouseDevice = nullptr;
    for (int i = 0; i < cms_numberOfJoysticks; ++i)
        s_joystickDevice[i] = nullptr;
    s_sendInputReset = false;
    s_isWindowedFunction = nullptr;
    s_loadingTemplate = nullptr;
    s_numberOfJoysticksAvailable = 0;
    s_ignoreLAlt = false;
    s_scanCodeToKeyNameMap.clear();
}
